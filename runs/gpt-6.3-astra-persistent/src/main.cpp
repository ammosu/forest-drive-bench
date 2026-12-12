#include "vulkan.hpp"
#include "route.hpp"
#include "sampling.hpp"
#include <png.h>
#include <iomanip>
#include <sstream>
#include <future>
#include <cerrno>
#include <malloc.h>
#include <sys/resource.h>
#include <map>

static double epochSeconds(){
    using namespace std::chrono;
    return duration<double>(system_clock::now().time_since_epoch()).count();
}
static int pilot(int spp){
    return std::clamp(int(std::bit_floor(uint(spp/4))),64,128);
}

static string pathOf(const Config& c,int frame){
    if(c.count==1&&c.output.ends_with(".png"))return c.output;
    std::ostringstream str;str<<c.output<<std::setfill('0')<<std::setw(5)<<frame<<(c.raw?".rgb48":".png");return str.str();
}
static void saveImage(string path,int w,int h,vector<uint16_t> data,bool raw){
    string temp=path+".partial";
    if(raw){
        for(size_t i=0;i<size_t(w)*h;i++){
            data[i*3]=data[i*4];data[i*3+1]=data[i*4+1];data[i*3+2]=data[i*4+2];
        }
        auto f=fopen(temp.c_str(),"wb");if(!f)fail("Cannot open "+path);
        if(fwrite(data.data(),6,size_t(w)*h,f)!=size_t(w)*h)fail("Write failed "+path);
        if(fclose(f))fail("Close failed "+path);
    }else{
        vector<unsigned char> rgb(size_t(w)*h*3);
        for(size_t i=0;i<size_t(w)*h;i++)
            for(int k=0;k<3;k++)rgb[3*i+k]=(unsigned(data[4*i+k])+128)/257;
        png_image p{};p.version=PNG_IMAGE_VERSION;p.width=w;p.height=h;p.format=PNG_FORMAT_RGB;
        if(!png_image_write_to_file(&p,temp.c_str(),0,rgb.data(),0,nullptr))fail("PNG "+string(p.message));
    }
    std::filesystem::rename(temp,path);
}
struct Renderer{
    const Config& c;
    GPU gpu;
    vector<Accel> blas;
    vector<Accel> times;
    Accel cabin;
    vector<MeshInfo> models;
    vector<Instance> carLayout,worldLayout;
    vector<Moving> motion;
    uint metaBase=0;
    Buffer verts,faces,metadata,params,film,output,bloom,extra,lens,readback,ord,axisData;
    Image noise2,noise3,sky,fog,vapor,roadlight,dust,glasslight;
    Renderer(Config& cfg,Scene& scene):c(cfg),gpu(c.verbose){
        auto& g=gpu;
        double t=now();
        verts=g.loadVector(scene.vertices);vector<Vertex>().swap(scene.vertices);
        faces=g.loadVector(scene.faces);vector<Tr>().swap(scene.faces);
        g.bind(2,verts);g.bind(3,faces);
        for(auto& m:scene.meshes)blas.push_back(g.bottom(verts,faces,m));
        vector<array<uint,4>> meta;
        times.resize(scene.motion.empty()?1:cfg.quality>1?MOTION_STEPS:4);
        times[0]=g.top(blas,scene.meshes,scene.world,meta);
        worldLayout=std::move(scene.world);motion=std::move(scene.motion);
        models=scene.meshes;carLayout=scene.car;metaBase=uint(meta.size());
        cabin=g.top(blas,models,carLayout,meta);
        g.bind(0,times[0]);g.bind(1,cabin);
        metadata=g.loadVector(meta,DATA);g.bind(4,metadata);
        g.destroy(g.scratch);
        fprintf(stderr,"AS build and upload %.3fs, %.2f GiB\n",now()-t,g.allocated/double(MiB*1024));
        size_t n=size_t(c.width)*c.height;
        params=g.buffer(sizeof(Frame),DATA,HOST);g.bind(5,params);
        film=g.buffer(n*16,DATA);g.bind(6,film);
        output=g.buffer(n*8,DATA|VK_BUFFER_USAGE_TRANSFER_SRC_BIT);g.bind(7,output);
        bloom=g.buffer((n+65536)*16,DATA);g.bind(8,bloom);
        extra=g.buffer((n+65536)*16,DATA);g.bind(9,extra);
        readback=g.buffer(n*8,VK_BUFFER_USAGE_TRANSFER_DST_BIT,HOST);
        lens=g.buffer(256*1024,DATA,HOST);g.bind(16,lens);
        memset(lens.mapped,0,256*1024);
        ord=g.loadVector(sampling::make(c.spp),DATA);g.bind(17,ord);
        vector<uint> nr(2048*2048);Rng r(284503);
        for(auto& p:nr)p=r.bits();
        noise2=g.image(2048,2048,1,VK_FORMAT_R8G8B8A8_UNORM,true,true,nr.data(),4*nr.size());
        noise3=g.image(128,128,128,VK_FORMAT_R8G8B8A8_UNORM,true,true,nr.data(),4*128*128*128);
        g.bind(10,noise2);g.bind(11,noise3);
        vapor=g.image(144,144,144,VK_FORMAT_R8G8B8A8_UNORM,true);
        g.bind(20,vapor);g.bind(21,vapor);
        const int density=c.quality>1?88:48;
        const int rows=density*48+2;
        vector<V4> route;
        for(int i=0;i<16;i++)for(int j=0;j<rows;j++){
            float z=(i*48-96)+(j-.5f)/density;
            route.emplace_back(road::center(z),road::grade(z),z,road::width(z));
        }
        axisData=g.loadVector(route,DATA);g.bind(18,axisData);
        roadlight=g.image(density*8,rows,16,VK_FORMAT_R16G16B16A16_SFLOAT,false);
        g.bind(22,roadlight);g.bind(23,roadlight);
        dust=g.image(4096,2048,1,VK_FORMAT_R8G8B8A8_UNORM,false);
        glasslight=g.image(208,104,1,VK_FORMAT_R16G16B16A16_SFLOAT,false);
        g.bind(24,dust);g.bind(25,dust);
        g.bind(26,glasslight);g.bind(27,glasslight);
        sky=g.image(SKY_X,SKY_Y,1,VK_FORMAT_R16G16B16A16_SFLOAT,false,true);
        g.bind(12,sky);g.bind(13,sky);
        int divisor=c.quality>1?4:6;
        fog=g.image((c.width+divisor-1)/divisor,(c.height+divisor-1)/divisor,c.quality>1?138:96,VK_FORMAT_R16G16B16A16_SFLOAT,false);
        g.bind(14,fog);g.bind(15,fog);
        // 靜態天空與每鏡頭固定的快取
        update(c.frameAt(0));
        g.run("glass",dust.dim.width,dust.dim.height,{},256,4);
        g.run("vapor",144,144,{},32,2,144);
        g.run("sky",SKY_X,SKY_Y,{},176,4);
        double before=now();
        g.run("roadlight",roadlight.dim.width,roadlight.dim.height,{},64,2,16);
        fprintf(stderr,"Road illumination %.3fs\n",now()-before);
        g.program("trace");g.program("resolve");g.program("fog");g.program("meter");g.program("pyramid");
        fprintf(stderr,"Setup %.3fs, %.2f GiB resident\n",now()-t,g.allocated/double(MiB*1024));
    }
    ~Renderer(){
        auto& g=gpu;
        for(auto& tree:times)g.destroy(tree);
        g.destroy(cabin);
        for(auto& a:blas)g.destroy(a);
        for(auto b:{&verts,&faces,&metadata,&params,&film,&output,&bloom,&extra,&lens,&readback,&ord,&axisData})g.destroy(*b);
        for(auto im:{&noise2,&noise3,&sky,&fog,&vapor,&roadlight,&dust,&glasslight})g.destroy(*im);
    }
    void update(int k){
        auto block=camera(c,k);gpu.upload(params,&block,sizeof(block));
        // 車身和路線共用同一組姿態；輪圈額外依方向機轉角旋轉
        for(auto& x:carLayout){
            auto& model=models[x.mesh].name;
            if(model=="steering wheel"){
                V normal=turn(X,road::wheelTilt)*Z;
                x.m=turn(normal,block.f[29].x);
                x.origin=road::wheelPivot-x.m*road::wheelPivot;
            }else if(model=="speed hand"||model=="tachometer hand"){
                float reading=model=="speed hand"?block.f[29].z/200.f:block.f[29].y/8000.f;
                x.m=turn(X,road::dialTilt)*turn(Z,2.36f-4.72f*reading);
            }
        }
        vector<array<uint,4>> empty;
        if(!motion.empty())for(size_t i=0;i<times.size();i++){
            float t=k/c.fps+(c.shutter/c.fps)*((i+.5f)/times.size()-.5f);
            for(auto& moving:motion)moving.update(worldLayout,t);
            gpu.destroy(times[i]);
            times[i]=gpu.top(blas,models,worldLayout,empty);
            empty.clear();
        }
        gpu.bind(0,times[times.size()/2]);
        gpu.destroy(cabin);
        cabin=gpu.top(blas,models,carLayout,empty,metaBase);gpu.bind(1,cabin);
    }
    int passes=0;
    vector<uint16_t> render(int frame,int limit,double stopAt){
        auto& g=gpu;int w=c.width,h=c.height;
        update(frame);
        double t=now();
        g.run("glasslight",glasslight.dim.width,glasslight.dim.height,{},64,1);
        if(c.mode!=2)g.run("fog",fog.dim.width,fog.dim.height,{},64,4);
        double t0=now(),lastGroup=t0;
        int baseline=c.initial?c.initial:pilot(c.spp);
        bool adaptive=c.adaptive>0;
        passes=limit;
        for(int i=0;i<=limit;i++){
            // 只在整組 32 條低差異序列結束時檢查時間。每組均勻涵蓋整段快門。
            bool finish=i==limit;
            if(adaptive&&i>=64&&!(i%32)&&stopAt>0.){
                // 以最近一組的耗時四捨五入，避免前段逐格超用預算。
                double stamp=now();
                double period=(stamp-lastGroup)*(i==64?.5:1.);
                finish|=stamp+.46*period>=stopAt;
                lastGroup=stamp;
            }
            if(adaptive&&(i==baseline||(finish&&i<baseline))){
                Push p{};p.sample=i;
                g.run("adapt",w,h,p);
            }
            if(finish){
                passes=i;
                break;
            }
            // Sobol 第一維的高四位決定快門時段。像素內另行打散低位，
            // 攝影機、反射及陰影因此共用相同的動態物件時間。
            static_assert(MOTION_STEPS==16);
            uint sampleTime=sampling::reverse(uint(i^(i>>1))^SHUTTER_SHIFT);
            size_t slice=(uint64_t(sampleTime)*times.size())>>32;
            gpu.bind(0,times[slice]);
            Push p{};p.sample=i;p.pass=adaptive?(i<baseline?1:2):0;
            g.run("trace",w,h,p,c.tile,8);
        }
        if(adaptive){
            Push p{};p.pass=1;p.sample=passes;
            g.run("adapt",w,h,p);
        }
        double t1=now();
        Push meter{};meter.sample=passes;g.run("meter",8,8,meter);
        if(adaptive&&c.reconstruct>0){
            Push p{};g.run("reconstruct",w,h,p,384,4);
            p.pass=1;g.run("reconstruct",w,h,p,384,4);
        }
        for(int level=1,width=w;level<=12;level++){
            width=(width+1)/2;
            Push p{};p.pass=level;
            g.run("pyramid",width,(h+1)/2,p,512,6);
        }
        g.run("resolve",w,h,{},384,5);
        size_t n=size_t(w)*h;
        g.begin();
        g.barrier(COMPUTE,TRANSFER,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
        VkBufferCopy r{0,0,n*8};vkCmdCopyBuffer(g.cb,output.handle,readback.handle,1,&r);
        g.barrier(TRANSFER,VK_PIPELINE_STAGE_HOST_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_HOST_READ_BIT);
        g.submit();
        vector<uint16_t> pixels(n*4);
        memcpy(pixels.data(),readback.mapped,n*8);
        if(c.verbose)fprintf(stderr,"sun %.3f | samples %.2f | ",((float*)lens.mapped)[2],((float*)lens.mapped)[12]);
        if(c.verbose)fprintf(stderr,"fog %.2f ms, trace %.2f ms, post+read %.2f ms\n",(t0-t)*1000,(t1-t0)*1000,(now()-t1)*1000);
        return pixels;
    }
};
Config parse(int argc,char** argv){
    Config c;
    auto next=[&](int& i){if(i+1>=argc)fail("missing argument");return string(argv[++i]);};
    for(int i=1;i<argc;i++){
        string p=argv[i];
        if(p=="--stats")c.stats=next(i);
        else if(p=="-w")c.width=stoi(next(i));
        else if(p=="-h")c.height=stoi(next(i));
        else if(p=="-f")c.first=stoi(next(i));
        else if(p=="-n")c.count=stoi(next(i));
        else if(p=="-s")c.spp=stoi(next(i));
        else if(p=="-q")c.quality=stoi(next(i));
        else if(p=="-d")c.step=stoi(next(i));
        else if(p=="-m")c.mode=stoi(next(i));
        else if(p=="-o")c.output=next(i);
        else if(p=="--adaptive")c.adaptive=stof(next(i));
        else if(p=="--filter")c.reconstruct=stof(next(i));
        else if(p=="--pilot")c.initial=stoi(next(i));
        else if(p=="--until")c.until=stod(next(i));
        else if(p=="--caps")c.caps=next(i);
        else if(p=="--pick"){
            std::ifstream list(next(i));int k;
            if(!list)fail("Cannot open frame list");
            while(list>>k){
                if(k<0||std::find(c.picked.begin(),c.picked.end(),k)!=c.picked.end())fail("Invalid or repeated frame in selection");
                c.picked.push_back(k);
            }
            if(!list.eof()||c.picked.empty())fail("Invalid frame selection");
        }
        else if(p=="--tile")c.tile=stoi(next(i));
        else if(p=="--fps")c.fps=stof(next(i));
        else if(p=="--shutter")c.shutter=stof(next(i));
        else if(p=="--exposure")c.exposure=stof(next(i));
        else if(p=="--aperture")c.aperture=stof(next(i));
        else if(p=="--raw")c.raw=true;
        else if(p=="--resume")c.resume=true;
        else if(p=="--geom")c.geomOnly=true;
        else if(p=="-v")c.verbose=true;
        else if(p=="--help"){
            fprintf(stderr,"larch [-w width] [-h height] [-f start] [-n frames] [-d step] [--pick frames.txt] [-s samples] [-q quality] [-m mode] [-o prefix] [--raw] [--stats file.csv] [--resume] [--adaptive target] [--filter strength] [--pilot 64|128] [--until epoch | --caps previous.csv] [--fps rate] [--tile size] [-v] [--exposure n] [--shutter fraction] [--aperture n] [--geom]\n");
            exit(0);
        }else fail("Unknown argument "+p);
    }
    if(c.width<16||c.width>8192||c.height<16||c.height>4320||c.count<=0||c.spp<=0||c.tile<32||c.tile>512||c.fps<=0)fail("invalid arguments");
    if(c.spp<128)c.adaptive=0;
    if(!(c.reconstruct>=0&&c.reconstruct<=1)||((c.reconstruct>0||c.initial)&&!(c.adaptive>0)))fail("--filter [0,1] and --pilot need adaptive sampling");
    if(c.initial&&c.initial!=64&&c.initial!=128)fail("Use --pilot 64 or --pilot 128");
    if(!c.picked.empty()){
        if(c.first||c.step!=1||c.count!=1)fail("Use --pick without -f, -n or -d");
        c.count=int(c.picked.size());
    }
    if((c.until||!c.caps.empty())&&(!(c.adaptive>0)||c.stats.empty()||(c.until&&!c.caps.empty())))fail("--until and --caps each require --adaptive and --stats, and are mutually exclusive");
    if(c.until&&(!std::isfinite(c.until)||c.until<=0.))fail("invalid deadline");
    if(c.resume&&(!c.raw||c.stats.empty()||c.step<1||c.geomOnly))fail("--resume needs --raw --stats and positive steps");
    if(c.output.empty()||c.output.front()=='/'||c.output.find("..")!=string::npos)fail("use relative project output");
    if(!c.stats.empty()&&(c.stats.front()=='/'||c.stats.find("..")!=string::npos||!c.stats.ends_with(".csv")))fail("use relative CSV path");
    return c;
}
constexpr auto csvHeader="frame,seconds,sunX,sunY,visible,EV,high,low,frameTime,maxRSSKiB,allocatedMiB,gpuWaitMs,meanSamples,fullFraction,passes";
static std::map<int,int> readCaps(const Config& c){
    std::map<int,int> caps;
    if(c.caps.empty())return caps;
    if(c.stats==c.caps)fail("Choose a different output CSV for replay");
    std::ifstream input(c.caps);
    string line;
    if(!std::getline(input,line)||line!=csvHeader)fail("Invalid replay CSV");
    while(std::getline(input,line)){
        if(std::count(line.begin(),line.end(),',')!=14)fail("Malformed caps record");
        int k=stoi(line),p=stoi(line.substr(line.rfind(',')+1));
        if(p<64||p>c.spp||(p!=c.spp&&p%32!=0)||!caps.emplace(k,p).second)fail("Invalid cap or repeated frame");
    }
    for(int i=0;i<c.count;i++)if(!caps.contains(c.frameAt(i)))fail("Missing sample count in replay CSV");
    return caps;
}
static string signature(const Config& c){
    // 參數及實際執行檔的指紋，防止續算時意外混入另一版本。
    namespace fs=std::filesystem;
    vector<fs::path> binaries={"build/larch"};
    for(auto& path:fs::directory_iterator("build"))
        if(path.path().extension()==".spv")binaries.push_back(path.path());
    std::sort(binaries.begin(),binaries.end());
    uint64_t hash=14695981039346656037ull;
    for(auto& path:binaries){
        std::ifstream stream(path,std::ios::binary);if(!stream)fail("Cannot fingerprint "+path.string());
        char chunk[32768];
        while(stream){
            stream.read(chunk,sizeof(chunk));
            for(int i=0;i<stream.gcount();i++){hash^=uint8_t(chunk[i]);hash*=1099511628211ull;}
        }
    }
    std::ostringstream out;
    out<<c.output<<' '<<c.width<<' '<<c.height<<' '<<c.quality<<' '<<c.mode<<' '<<c.spp<<' '<<c.first<<' '<<c.step<<' '
       <<std::setprecision(9)<<c.fps<<' '<<c.shutter<<' '<<c.aperture<<' '<<c.exposure<<' '<<c.adaptive<<' '<<c.reconstruct<<' '<<c.initial<<' '<<std::hex<<hash;
    for(int k:c.picked)out<<' '<<std::dec<<k;
    return out.str();
}
static void checkpoint(Config& c){
    namespace fs=std::filesystem;
    string stamp=signature(c),marker=c.stats+".config",buffer;
    if(fs::exists(marker)){
        std::ifstream meta(marker);
        std::getline(meta,buffer);
        if(buffer!=stamp)fail("Incompatible renderer/configuration for "+c.stats);
    }else{
        if(fs::exists(c.stats))fail("Old CSV has no matching configuration. Select another --stats file");
        std::ofstream out(marker+".new");
        out<<stamp<<'\n';out.close();
        if(!out)fail("Cannot write render configuration");
        fs::rename(marker+".new",marker);
    }
    vector<string> keep;
    std::ifstream csv(c.stats);
    if(std::getline(csv,buffer)&&buffer==csvHeader){
        while(std::getline(csv,buffer)){
            if(int(keep.size())>=c.count)break;
            int number=c.frameAt(int(keep.size()));
            std::istringstream values(buffer);float value=0;
            bool ok=true;int col=0;
            while(values>>value){
                if(!std::isfinite(value)||(!col&&value!=float(number))){ok=false;break;}
                col++;
                if(values.eof())break;
                if(values.get()!=','){ok=false;break;}
            }
            auto path=pathOf(c,number);
            if(!ok||col!=15||!fs::is_regular_file(path)||fs::file_size(path)!=6ull*c.width*c.height)break;
            keep.push_back(buffer);
        }
    }
    if(int(keep.size())>=c.count){c.count=0;return;}
    csv.close();
    std::ofstream write(c.stats+".new");
    write<<csvHeader<<'\n';
    for(auto& line:keep)write<<line<<'\n';
    write.close();if(!write)fail("Cannot write resume checkpoint");
    fs::rename(c.stats+".new",c.stats);
    if(c.picked.empty())c.first+=int(keep.size())*c.step;
    else c.picked.erase(c.picked.begin(),c.picked.begin()+keep.size());
    c.count-=int(keep.size());
    fprintf(stderr,"Resume: %zu complete frames, next %d, %d more\n",keep.size(),c.frameAt(0),c.count);
}
int main(int argc,char** argv){
    try{
        auto c=parse(argc,argv);
        auto caps=readCaps(c);
        if(c.resume){
            auto parent=std::filesystem::path(c.stats).parent_path();
            if(!parent.empty())std::filesystem::create_directories(parent);
            checkpoint(c);
            if(!c.count){fprintf(stderr,"All frames accounted for.\n");return 0;}
        }
        double started=now();
        Scene s;createScene(s,c);
        s.stats("scene");
        fprintf(stderr,"Geometry generated %.3fs\n",now()-started);
        if(c.geomOnly)return 0;
        auto parent=std::filesystem::path(c.output).parent_path();
        if(!parent.empty())std::filesystem::create_directories(parent);
        Renderer r(c,s);s=Scene{};malloc_trim(0);
        std::ofstream stats;
        if(!c.stats.empty()){
            stats.open(c.stats,c.resume?std::ios::app:std::ios::trunc);
            if(!stats)fail("Cannot create stats");
            if(!c.resume)stats<<csvHeader<<'\n';
        }
        std::future<void> io;
        fprintf(stderr,"%dx%d %d spp | %d frames @ %.3f fps\n",c.width,c.height,c.spp,c.count,c.fps);
        double begin=now();
        for(int j=0;j<c.count;j++){
            int k=c.frameAt(j);
            string path=pathOf(c,k);
            double t=now();
            int left=c.count-j;
            double stopAt=0;
            if(c.until>0.){
                double slot=std::max(.01,(c.until-epochSeconds())/left-.055);
                double slack=1.+.018*std::clamp((left-4.)/48.,0.,1.);
                stopAt=t+slot*slack;
            }
            auto pixels=r.render(k,caps.empty()?c.spp:caps.at(k),stopAt);
            if(io.valid())io.get();
            io=std::async(std::launch::async,saveImage,path,c.width,c.height,std::move(pixels),c.raw);
            double mean=(now()-begin)/(j+1);
            if(stats.is_open()){
                rusage use{};getrusage(RUSAGE_SELF,&use);
                auto a=static_cast<const float*>(r.lens.mapped);
                stats<<k<<','<<double(k)/c.fps<<','<<a[0]<<','<<a[1]<<','<<a[2]<<','<<a[8]<<','<<a[10]<<','<<a[11]<<','
                     <<(now()-t)<<','<<use.ru_maxrss<<','<<r.gpu.peak/double(MiB)<<','<<r.gpu.longest*1000<<','<<a[12]<<','<<a[14]<<','<<r.passes<<std::endl;
            }
            if(c.count<41||c.verbose||j%12==0||j==c.count-1)fprintf(stderr,"frame %04d  %7.3fs | avg %.3fs | remaining %.1fs | %s\n",k,now()-t,mean,mean*(c.count-j-1),path.c_str());
        }
        if(io.valid())io.get();
        rusage end{};getrusage(RUSAGE_SELF,&end);
        fprintf(stderr,"Max host RSS %.2f GiB\n",end.ru_maxrss/1048576.);
        fprintf(stderr,"Finished in %.3fs\n",now()-started);
    }catch(const std::exception& e){
        fprintf(stderr,"ERROR %s\n",e.what());return 1;
    }
}
