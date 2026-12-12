// 每色扣回與 GPU 相同的顆粒，稍後只加上乾淨像素的差值。
Color original(Color color,int x,int y,int frame){
    uint32_t h=hash32(uint32_t(x)*0x5a37d8b9u+uint32_t(y)*0x83c49821u)^(uint32_t(frame)*0xa8f3945du);
    Color g={noise(h+167371u),noise(h+34623u),noise(h+958431u)};
    Color n=luma(.74f*g.r+.85f*g.g+.64f*g.b)+g*.25f;
    float f=inverse(lum(color),lum(n))/255;
    return color-n*(.0038f+.007f*sqrt(max(0.f,4*f*(1-f))));
}
struct Tap{int offset;float weight;};
struct Kernel{
    vector<Tap> table;
    void make(int stride,float angle,float sx,float sy){
        float dx=cosf(angle),dy=sinf(angle),total=0;
        for(int j=-5;j<=5;j++)for(int i=-5;i<=5;i++){
            float x=(dx*i+dy*j)/sx,y=(-dy*i+dx*j)/sy;
            float w=expf(-.5f*(x*x+y*y));
            if(w<.008f)continue;
            table.push_back({j*stride+i,w});total+=w;
        }
        for(auto& point:table)point.weight/=total;
    }
    Color sample(const Color* p)const{
        Color c{};
        for(auto [d,w]:table)c=c+p[d]*w;
        return c;
    }
};
struct Tensor{float xx=0,xy=0,yy=0;};
struct Gloss{
    static constexpr int bins=64;
    int w,h;
    array<Kernel,bins> kernels;
    Kernel round,water;
    explicit Gloss(int width,int height,float normal,float tangent):w(width),h(height){
        for(int i=0;i<bins;i++)kernels[i].make(w,i*3.14159265f/bins,normal,tangent);
        float res=std::min(1.f,w/4096.f);
        round.make(w,0,.54f+.346f*res,.54f+.346f*res);
        water.make(w,0,.64f+.255f*res,.5f+.214f*res);
    }
    void apply(vector<Pixel>& pixels,int frame,float intensity,float wet){
        auto guideMap=guide(w,h,frame);
        int W=guideMap.width,H=guideMap.height;
        vector<Color> linear(w*h);
        Plane luminance(w,h);
        #pragma omp parallel for schedule(static)
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            int id=j*w+i;
            Color c=original(decode(pixels[id]),i,j,frame);
            linear[id]=c;
            luminance.p[id]=lum(c);
        }
        auto band=luminance.coarse();
        vector<Tensor> tensor(W*H);
        #pragma omp parallel for schedule(static)
        for(int y=1;y<H-1;y++)for(int x=1;x<W-1;x++){
            int k=y*W+x;
            float dx=band.p[k+1]-band.p[k-1];
            float dy=band.p[k+W]-band.p[k-W];
            tensor[k]={dx*dx,dx*dy,dy*dy};
        }
        struct Guide{
            Tensor g{};
            float body=0,water=0;
            Guide add(const Guide& b)const{
                return {{g.xx+b.g.xx,g.xy+b.g.xy,g.yy+b.g.yy},body+b.body,water+b.water};
            }
            Guide scale(float t)const{
                return {{g.xx*t,g.xy*t,g.yy*t},body*t,water*t};
            }
        };
        vector<Guide> hints(W*H);
        // 車體局部的結構張量決定長軸方向。低梯度處恢復成近圓形。
        // 擋風玻璃覆蓋整個影像，這裡只處理實際近景和反射亮點。
        #pragma omp parallel for schedule(static)
        for(int y=2;y<H-2;y++)for(int x=2;x<W-2;x++){
            int k=y*W+x;
            float body=0,lake=0,brightness=0;
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
                int d=k+j*W+i;
                float u=(i?.25f:.5f)*(j?.25f:.5f);
                body+=u*guideMap.cabin[d];
                lake+=u*guideMap.water[d];
                brightness=max(brightness,band.p[d]);
            }
            if(body<.001f&&lake<.001f)continue;
            lake*=smooth(.58f,.84f,brightness)*wet;
            body*=intensity*(.37f+.63f*smooth(.066f,.236f,brightness));
            if(body<.003f&&lake<.003f)continue;
            Tensor g;
            for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){
                auto a=tensor[k+j*W+i];
                float u=float((3-abs(i))*(3-abs(j)));
                g.xx+=u*a.xx;g.xy+=u*a.xy;g.yy+=u*a.yy;
            }
            hints[k]={g,body,lake};
        }
        // 雙線性還原權重，避免以 2x2 區塊處理時產生微小的網格。
        #pragma omp parallel for schedule(static)
        for(int j=5;j<h-5;j++)for(int v=5;v<w-5;v++){
            int k=(j/2)*W+v/2;
            Guide hint=hints[k];
            Guide right=hints[k+1],down=hints[k+W],corner=hints[k+W+1];
            if(hint.body+hint.water+right.body+right.water+down.body+down.water+corner.body+corner.water<.001f)continue;
            if(v&1)hint=hint.add(right).scale(.5f);
            if(j&1)hint=hint.add((v&1)?down.add(corner).scale(.5f):down).scale(.5f);
            Tensor g=hint.g;
            float trace=g.xx+g.yy+1.e-6f;
            float diff=g.xx-g.yy;
            float coherence=sqrt(diff*diff+4*g.xy*g.xy)/trace;
            float angle=atan2f(2*g.xy,diff)*(.5f*bins/3.14159265359f);
            int i=j*w+v;
            const Color* p=linear.data()+i;
            Color center=*p,change{};
            if(hint.body>.002f){
                float alignment=smooth(.037f,.674f,coherence);
                float q=angle+bins;
                int a=int(q);
                float r=q-a;
                Color c=kernels[a%bins].sample(p)*(1-r)+kernels[(a+1)%bins].sample(p)*r;
                if(alignment<.999f)c=c*alignment+round.sample(p)*(1-alignment);
                change=(c-center)*hint.body;
            }
            if(hint.water>.002f)change=change+(water.sample(p)-center)*hint.water;
            pixels[i]=encode(decode(pixels[i])+change);
        }
    }
};
