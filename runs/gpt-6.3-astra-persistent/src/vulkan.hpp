#pragma once
#include <vulkan/vulkan.h>
#include "scene.hpp"
#include <fstream>
#include <unordered_map>
#include <filesystem>
#include <memory>

#define VKCHECK(x) do{VkResult _r=(x);if(_r!=VK_SUCCESS)fail(string(#x)+" -> "+std::to_string(int(_r)));}while(0)

struct Buffer{
    VkBuffer handle{};
    VkDeviceMemory mem{};
    VkDeviceAddress addr{};
    size_t bytes=0;
    void* mapped=nullptr;
};
struct Image{
    VkImage handle{};
    VkDeviceMemory mem{};
    VkImageView view{};
    VkSampler sampler{};
    VkExtent3D dim{};
    size_t bytes=0;
};
struct Accel{
    VkAccelerationStructureKHR handle{};
    VkDeviceAddress addr{};
    Buffer storage;
};
struct Push{
    int x=0,y=0,sample=0,pass=0;
    int w=0,h=0,z=0,extra=0;
};
using namespace std::literals;
constexpr auto SSBO=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
constexpr auto SAMP=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
constexpr auto STOR=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
constexpr auto AS_KHR=VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
constexpr auto DEVICE=VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
constexpr VkMemoryPropertyFlags HOST=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
constexpr auto BBDA=VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
constexpr VkBufferUsageFlags DATA=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
constexpr VkBufferUsageFlags GEOM=DATA|BBDA|VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
constexpr auto READ_AS=VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
constexpr auto WRITE_AS=VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
constexpr auto BUILD_AS=VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
constexpr auto COMPUTE=VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
constexpr auto TRANSFER=VK_PIPELINE_STAGE_TRANSFER_BIT;
constexpr size_t MiB=size_t(1)<<20;

struct GPU{
    VkInstance instance{};
    VkPhysicalDevice phys{};
    VkPhysicalDeviceMemoryProperties memProps{};
    VkPhysicalDeviceProperties properties{};
    VkDevice d{};
    VkQueue queue{};
    uint family=~0u;
    VkCommandPool pool{};
    VkCommandBuffer cb{};
    VkFence fence{};
    PFN_vkCreateAccelerationStructureKHR createAS{};
    PFN_vkDestroyAccelerationStructureKHR destroyAS{};
    PFN_vkGetAccelerationStructureBuildSizesKHR getSize{};
    PFN_vkCmdBuildAccelerationStructuresKHR buildAS{};
    PFN_vkGetAccelerationStructureDeviceAddressKHR getAddress{};
    VkDescriptorSetLayout layout{};
    VkPipelineLayout pipelineLayout{};
    VkDescriptorPool descPool{};
    VkDescriptorSet desc{};
    VkPipelineCache pipelineCache{};
    std::unordered_map<string,VkPipeline> pipelines;
    static constexpr VkDescriptorType bindings[]={
        AS_KHR,AS_KHR,SSBO,SSBO,SSBO,SSBO,SSBO,SSBO,SSBO,SSBO,
        SAMP,SAMP,STOR,SAMP,STOR,SAMP,SSBO,SSBO,SSBO,SSBO,
        SAMP,STOR,SAMP,STOR,SAMP,STOR,SAMP,STOR
    };
    size_t allocated=0,peak=0;
    Buffer staging, scratch;
    bool verbose=false;
    double longest=0;
    int submitCount=0;

    GPU(bool verbose=false):verbose(verbose){
        // NVIDIA 的快取也限定在專案目錄內
        auto cache=std::filesystem::absolute("build/driver-cache");
        std::filesystem::create_directories(cache);
        setenv("__GL_SHADER_DISK_CACHE_PATH",cache.c_str(),1);
        setenv("XDG_CACHE_HOME",cache.c_str(),1);
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName="Larch";app.apiVersion=VK_API_VERSION_1_3;
        VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ci.pApplicationInfo=&app;
        VKCHECK(vkCreateInstance(&ci,nullptr,&instance));
        uint n=0;VKCHECK(vkEnumeratePhysicalDevices(instance,&n,nullptr));
        vector<VkPhysicalDevice> devices(n);
        VKCHECK(vkEnumeratePhysicalDevices(instance,&n,devices.data()));
        for(auto p:devices){
            vkGetPhysicalDeviceProperties(p,&properties);
            if(properties.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU&&properties.vendorID==0x10de){
                phys=p;break;
            }
        }
        if(!phys)fail("No NVIDIA Vulkan device available");
        fprintf(stderr,"Vulkan %u.%u.%u • %s\n",VK_VERSION_MAJOR(properties.apiVersion),VK_VERSION_MINOR(properties.apiVersion),VK_VERSION_PATCH(properties.apiVersion),properties.deviceName);
        vkGetPhysicalDeviceMemoryProperties(phys,&memProps);
        vkGetPhysicalDeviceQueueFamilyProperties(phys,&n,nullptr);
        vector<VkQueueFamilyProperties> qp(n);vkGetPhysicalDeviceQueueFamilyProperties(phys,&n,qp.data());
        for(uint i=0;i<n;i++)if(qp[i].queueFlags&VK_QUEUE_COMPUTE_BIT){
            family=i;if(!(qp[i].queueFlags&VK_QUEUE_GRAPHICS_BIT))break;
        }
        if(family==~0u)fail("No compute queue");
        float priority=.45f;
        VkDeviceQueueCreateInfo queueInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        queueInfo.queueFamilyIndex=family;queueInfo.queueCount=1;queueInfo.pQueuePriorities=&priority;
        VkPhysicalDeviceRayQueryFeaturesKHR rq{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
        rq.rayQuery=VK_TRUE;
        VkPhysicalDeviceAccelerationStructureFeaturesKHR as{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR,&rq};
        as.accelerationStructure=VK_TRUE;
        VkPhysicalDeviceVulkan12Features v12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,&as};
        v12.bufferDeviceAddress=VK_TRUE;
        VkPhysicalDeviceFeatures features{};
        features.shaderStorageImageExtendedFormats=VK_TRUE;
        const char* ext[]={"VK_KHR_acceleration_structure","VK_KHR_deferred_host_operations","VK_KHR_ray_query"};
        VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,&v12};
        dc.queueCreateInfoCount=1;dc.pQueueCreateInfos=&queueInfo;
        dc.enabledExtensionCount=std::size(ext);dc.ppEnabledExtensionNames=ext;
        dc.pEnabledFeatures=&features;
        VKCHECK(vkCreateDevice(phys,&dc,nullptr,&d));
        vkGetDeviceQueue(d,family,0,&queue);
#define AS_FN(field,fn) field=(PFN_vk##fn)vkGetDeviceProcAddr(d,"vk" #fn);if(!field)fail(#fn " unavailable")
        AS_FN(createAS,CreateAccelerationStructureKHR);
        AS_FN(getSize,GetAccelerationStructureBuildSizesKHR);
        AS_FN(buildAS,CmdBuildAccelerationStructuresKHR);
        AS_FN(getAddress,GetAccelerationStructureDeviceAddressKHR);
        AS_FN(destroyAS,DestroyAccelerationStructureKHR);
#undef AS_FN
        VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pc.queueFamilyIndex=family;pc.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        VKCHECK(vkCreateCommandPool(d,&pc,nullptr,&pool));
        VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        alloc.commandPool=pool;alloc.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;alloc.commandBufferCount=1;
        VKCHECK(vkAllocateCommandBuffers(d,&alloc,&cb));
        VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VKCHECK(vkCreateFence(d,&fc,nullptr,&fence));
        vector<VkDescriptorSetLayoutBinding> defs;
        std::unordered_map<uint,uint> counts;
        for(auto kind:bindings){defs.push_back({uint(defs.size()),kind,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr});counts[kind]++;}
        VkDescriptorSetLayoutCreateInfo l{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        l.bindingCount=defs.size();l.pBindings=defs.data();
        VKCHECK(vkCreateDescriptorSetLayout(d,&l,nullptr,&layout));
        VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(Push)};
        VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pl.setLayoutCount=1;pl.pSetLayouts=&layout;pl.pushConstantRangeCount=1;pl.pPushConstantRanges=&range;
        VKCHECK(vkCreatePipelineLayout(d,&pl,nullptr,&pipelineLayout));
        vector<VkDescriptorPoolSize> sizes;
        for(auto [kind,c]:counts)sizes.push_back({VkDescriptorType(kind),c});
        VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        dp.maxSets=1;dp.poolSizeCount=sizes.size();dp.pPoolSizes=sizes.data();
        VKCHECK(vkCreateDescriptorPool(d,&dp,nullptr,&descPool));
        VkDescriptorSetAllocateInfo sa{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        sa.descriptorPool=descPool;sa.descriptorSetCount=1;sa.pSetLayouts=&layout;
        VKCHECK(vkAllocateDescriptorSets(d,&sa,&desc));
        VkPipelineCacheCreateInfo pcc{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
        VKCHECK(vkCreatePipelineCache(d,&pcc,nullptr,&pipelineCache));
        staging=buffer(64*MiB,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,HOST);
    }
    ~GPU(){
        if(!d)return;
        vkDeviceWaitIdle(d);
        destroy(staging);destroy(scratch);
        for(auto& kv:pipelines)vkDestroyPipeline(d,kv.second,nullptr);
        vkDestroyPipelineCache(d,pipelineCache,nullptr);
        vkDestroyFence(d,fence,nullptr);
        vkDestroyCommandPool(d,pool,nullptr);vkDestroyDescriptorPool(d,descPool,nullptr);
        vkDestroyPipelineLayout(d,pipelineLayout,nullptr);vkDestroyDescriptorSetLayout(d,layout,nullptr);
        vkDestroyDevice(d,nullptr);vkDestroyInstance(instance,nullptr);
        fprintf(stderr,"GPU peak allocations %.3f GiB, %d batches (longest wait %.1f ms)\n",double(peak)/(1024*MiB),submitCount,longest*1000);
    }
    void begin(){
        VKCHECK(vkResetCommandBuffer(cb,0));
        VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};b.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VKCHECK(vkBeginCommandBuffer(cb,&b));
    }
    void submit(){
        VKCHECK(vkEndCommandBuffer(cb));
        VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};s.commandBufferCount=1;s.pCommandBuffers=&cb;
        VKCHECK(vkResetFences(d,1,&fence));
        double t=now();
        VKCHECK(vkQueueSubmit(queue,1,&s,fence));VKCHECK(vkWaitForFences(d,1,&fence,VK_TRUE,UINT64_MAX));
        double took=now()-t;longest=max(longest,took);submitCount++;
        if(took>.25)fprintf(stderr,"Long batch %d, %.1f ms\n",submitCount,took*1000);
    }
    void barrier(VkPipelineStageFlags src=COMPUTE,VkPipelineStageFlags dst=COMPUTE,
                 VkAccessFlags before=VK_ACCESS_SHADER_WRITE_BIT,VkAccessFlags after=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT){
        VkMemoryBarrier dep{VK_STRUCTURE_TYPE_MEMORY_BARRIER};dep.srcAccessMask=before;dep.dstAccessMask=after;
        vkCmdPipelineBarrier(cb,src,dst,0,1,&dep,0,nullptr,0,nullptr);
    }
    VkDeviceMemory alloc(VkMemoryRequirements req,VkMemoryPropertyFlags flags,bool addr){
        uint index=~0u;
        for(uint i=0;i<memProps.memoryTypeCount;i++){
            auto prop=memProps.memoryTypes[i].propertyFlags;
            if((req.memoryTypeBits&(1u<<i))&&(prop&flags)==flags){
                if(index==~0u)index=i;
                if((flags==HOST&&(prop&VK_MEMORY_PROPERTY_HOST_CACHED_BIT)&&!(prop&DEVICE))||
                   (flags==DEVICE&&!(prop&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT))){index=i;break;}
            }
        }
        if(index==~0u)fail("No suitable Vulkan memory type");
        VkMemoryAllocateFlagsInfo af{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO};
        af.flags=VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
        VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,addr?&af:nullptr};
        a.allocationSize=req.size;a.memoryTypeIndex=index;
        if(allocated+req.size>10800ull*MiB)fail("GPU allocation budget exceeded");
        VkDeviceMemory m{};VKCHECK(vkAllocateMemory(d,&a,nullptr,&m));
        allocated+=req.size;peak=max(allocated,peak);
        return m;
    }
    Buffer buffer(size_t bytes,VkBufferUsageFlags usage,VkMemoryPropertyFlags flags=DEVICE){
        Buffer b{};
        VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        c.size=std::max(bytes,size_t(16));c.usage=usage;c.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        VKCHECK(vkCreateBuffer(d,&c,nullptr,&b.handle));
        VkMemoryRequirements r{};vkGetBufferMemoryRequirements(d,b.handle,&r);
        b.bytes=r.size;
        b.mem=alloc(r,flags,(usage&BBDA)!=0);
        VKCHECK(vkBindBufferMemory(d,b.handle,b.mem,0));
        if(flags&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)VKCHECK(vkMapMemory(d,b.mem,0,VK_WHOLE_SIZE,0,&b.mapped));
        if(usage&BBDA){VkBufferDeviceAddressInfo inf{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO};inf.buffer=b.handle;b.addr=vkGetBufferDeviceAddress(d,&inf);}
        return b;
    }
    void destroy(Buffer& b){
        if(!b.handle)return;
        if(b.mapped)vkUnmapMemory(d,b.mem);
        vkDestroyBuffer(d,b.handle,nullptr);vkFreeMemory(d,b.mem,nullptr);allocated-=b.bytes;b={};
    }
    void upload(Buffer& dest,const void* ptr,size_t bytes){
        if(!bytes)return;
        if(dest.mapped){memcpy(dest.mapped,ptr,bytes);return;}
        for(size_t off=0;off<bytes;){
            size_t n=min(bytes-off,staging.bytes);
            memcpy(staging.mapped,(const char*)ptr+off,n);
            begin();
            VkBufferCopy region{0,off,n};vkCmdCopyBuffer(cb,staging.handle,dest.handle,1,&region);
            barrier(TRANSFER,BUILD_AS|COMPUTE,VK_ACCESS_TRANSFER_WRITE_BIT,READ_AS|VK_ACCESS_SHADER_READ_BIT);
            submit();off+=n;
        }
    }
    template<class T> Buffer loadVector(const vector<T>& data,VkBufferUsageFlags usage=GEOM){
        auto b=buffer(data.size()*sizeof(T),usage);upload(b,data.data(),data.size()*sizeof(T));return b;
    }
    Image image(uint w,uint h,uint depth,VkFormat format,bool repeat,bool wrapX=false,const void* ptr=nullptr,size_t count=0){
        Image im;
        VkImageCreateInfo ic{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ic.imageType=depth==1?VK_IMAGE_TYPE_2D:VK_IMAGE_TYPE_3D;
        ic.extent=im.dim={w,h,depth};ic.format=format;ic.mipLevels=1;ic.arrayLayers=1;ic.samples=VK_SAMPLE_COUNT_1_BIT;
        ic.tiling=VK_IMAGE_TILING_OPTIMAL;ic.usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_STORAGE_BIT;
        ic.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        VKCHECK(vkCreateImage(d,&ic,nullptr,&im.handle));
        VkMemoryRequirements r{};vkGetImageMemoryRequirements(d,im.handle,&r);
        im.mem=alloc(r,DEVICE,false);im.bytes=r.size;
        VKCHECK(vkBindImageMemory(d,im.handle,im.mem,0));
        VkImageViewCreateInfo vc{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vc.image=im.handle;vc.viewType=depth==1?VK_IMAGE_VIEW_TYPE_2D:VK_IMAGE_VIEW_TYPE_3D;
        vc.format=format;vc.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        VKCHECK(vkCreateImageView(d,&vc,nullptr,&im.view));
        VkSamplerCreateInfo sc{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        sc.minFilter=sc.magFilter=VK_FILTER_LINEAR;sc.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sc.addressModeU=repeat||wrapX?VK_SAMPLER_ADDRESS_MODE_REPEAT:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sc.addressModeV=sc.addressModeW=repeat?VK_SAMPLER_ADDRESS_MODE_REPEAT:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        VKCHECK(vkCreateSampler(d,&sc,nullptr,&im.sampler));
        begin();
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;b.newLayout=VK_IMAGE_LAYOUT_GENERAL;
        b.subresourceRange=vc.subresourceRange;b.image=im.handle;
        b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        b.dstAccessMask=ptr?VK_ACCESS_TRANSFER_WRITE_BIT:VK_ACCESS_SHADER_WRITE_BIT;
        vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,ptr?TRANSFER:COMPUTE,0,0,nullptr,0,nullptr,1,&b);
        if(ptr){
            if(count>staging.bytes)fail("Image exceeds staging capacity");
            memcpy(staging.mapped,ptr,count);
            VkBufferImageCopy c{};c.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};c.imageExtent=im.dim;
            vkCmdCopyBufferToImage(cb,staging.handle,im.handle,VK_IMAGE_LAYOUT_GENERAL,1,&c);
            barrier(TRANSFER,COMPUTE,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
        }
        submit();
        return im;
    }
    void destroy(Image& im){
        if(!im.handle)return;
        vkDestroySampler(d,im.sampler,nullptr);vkDestroyImageView(d,im.view,nullptr);
        vkDestroyImage(d,im.handle,nullptr);vkFreeMemory(d,im.mem,nullptr);allocated-=im.bytes;im={};
    }
    Accel accel(VkAccelerationStructureGeometryKHR geom,uint count,bool top=false){
        if(!count)fail("Empty acceleration structure");
        VkAccelerationStructureBuildGeometryInfoKHR info{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
        info.type=top?VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR:VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
        info.flags=VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
        info.mode=VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
        info.geometryCount=1;info.pGeometries=&geom;
        VkAccelerationStructureBuildSizesInfoKHR sizes{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
        getSize(d,VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,&info,&count,&sizes);
        Accel a;
        a.storage=buffer(sizes.accelerationStructureSize,VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR|BBDA);
        VkAccelerationStructureCreateInfoKHR c{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
        c.buffer=a.storage.handle;c.size=sizes.accelerationStructureSize;c.type=info.type;
        VKCHECK(createAS(d,&c,nullptr,&a.handle));
        if(!scratch.handle||sizes.buildScratchSize>scratch.bytes){
            destroy(scratch);
            size_t amount=max(size_t(8*MiB),size_t(sizes.buildScratchSize));
            scratch=buffer(amount,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|BBDA);
        }
        info.dstAccelerationStructure=a.handle;info.scratchData.deviceAddress=scratch.addr;
        VkAccelerationStructureBuildRangeInfoKHR range{count,0,0,0};
        const VkAccelerationStructureBuildRangeInfoKHR* rangePtr=&range;
        begin();
        buildAS(cb,1,&info,&rangePtr);
        barrier(BUILD_AS,BUILD_AS|COMPUTE,WRITE_AS,WRITE_AS|READ_AS);
        submit();
        VkAccelerationStructureDeviceAddressInfoKHR ac{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR};
        ac.accelerationStructure=a.handle;a.addr=getAddress(d,&ac);
        return a;
    }
    Accel bottom(Buffer& vertices,Buffer& faces,const MeshInfo& m){
        VkAccelerationStructureGeometryKHR geom{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
        geom.geometryType=VK_GEOMETRY_TYPE_TRIANGLES_KHR;
        geom.flags=VK_GEOMETRY_OPAQUE_BIT_KHR;
        auto& g=geom.geometry.triangles;g.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
        g.vertexFormat=VK_FORMAT_R32G32B32_SFLOAT;g.vertexData.deviceAddress=vertices.addr;
        g.vertexStride=sizeof(Vertex);g.maxVertex=m.start+m.size-1;
        g.indexType=VK_INDEX_TYPE_UINT32;g.indexData.deviceAddress=faces.addr+m.first*sizeof(Tr);
        auto a=accel(geom,m.tris);
        if(verbose)fprintf(stderr,"BLAS %-18s %9u tris %.1f MiB\n",m.name.c_str(),m.tris,double(a.storage.bytes)/MiB);
        return a;
    }
    Accel top(const vector<Accel>& models,const vector<MeshInfo>& mesh,const vector<Instance>& placements,vector<array<uint,4>>& meta,uint offset=0){
        vector<VkAccelerationStructureInstanceKHR> list;list.reserve(placements.size());
        for(auto& it:placements){
            auto t=it.m.transpose();auto p=it.origin;
            VkAccelerationStructureInstanceKHR row{};
            row.transform=VkTransformMatrixKHR{{{t.x.x,t.x.y,t.x.z,p.x},{t.y.x,t.y.y,t.y.z,p.y},{t.z.x,t.z.y,t.z.z,p.z}}};
            if(meta.size()>=1<<24)fail("instance count limit");
            row.instanceCustomIndex=uint(meta.size())+offset;row.mask=it.mask;
            row.flags=VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
            row.accelerationStructureReference=models[it.mesh].addr;
            meta.push_back({mesh[it.mesh].first,it.key,it.tint,uint(it.mesh)});
            list.push_back(row);
        }
        auto ins=loadVector(list);
        VkAccelerationStructureGeometryKHR geom{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
        geom.geometryType=VK_GEOMETRY_TYPE_INSTANCES_KHR;
        geom.flags=VK_GEOMETRY_OPAQUE_BIT_KHR;
        auto& g=geom.geometry.instances;g.sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
        g.arrayOfPointers=VK_FALSE;g.data.deviceAddress=ins.addr;
        auto out=accel(geom,list.size(),true);
        destroy(ins);return out;
    }
    void destroy(Accel& a){
        if(!a.handle)return;
        destroyAS(d,a.handle,nullptr);destroy(a.storage);a={};
    }
    VkWriteDescriptorSet descriptor(int slot){
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet=desc;w.dstBinding=slot;w.descriptorCount=1;w.descriptorType=bindings[slot];return w;
    }
    void bind(int slot,Accel& a){
        auto w=descriptor(slot);assert(w.descriptorType==AS_KHR);
        VkWriteDescriptorSetAccelerationStructureKHR b{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR};
        b.accelerationStructureCount=1;b.pAccelerationStructures=&a.handle;w.pNext=&b;
        vkUpdateDescriptorSets(d,1,&w,0,nullptr);
    }
    void bind(int slot,Buffer& b){
        auto w=descriptor(slot);assert(w.descriptorType==SSBO);
        VkDescriptorBufferInfo i{b.handle,0,VK_WHOLE_SIZE};w.pBufferInfo=&i;
        vkUpdateDescriptorSets(d,1,&w,0,nullptr);
    }
    void bind(int slot,Image& im){
        auto w=descriptor(slot);assert(w.descriptorType==STOR||w.descriptorType==SAMP);
        VkDescriptorImageInfo i{w.descriptorType==STOR?VK_NULL_HANDLE:im.sampler,im.view,VK_IMAGE_LAYOUT_GENERAL};w.pImageInfo=&i;
        vkUpdateDescriptorSets(d,1,&w,0,nullptr);
    }
    VkPipeline program(const string& name){
        if(auto it=pipelines.find(name);it!=pipelines.end())return it->second;
        double t=now();
        std::ifstream f("build/"+name+".spv",std::ios::binary|std::ios::ate);
        if(!f)fail("Missing shader "+name);
        auto bytes=size_t(f.tellg());vector<uint> code(bytes/4);f.seekg(0);f.read((char*)code.data(),bytes);
        VkShaderModuleCreateInfo m{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};m.codeSize=bytes;m.pCode=code.data();
        VkShaderModule mod;VKCHECK(vkCreateShaderModule(d,&m,nullptr,&mod));
        VkComputePipelineCreateInfo p{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        p.layout=pipelineLayout;p.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        p.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;p.stage.module=mod;p.stage.pName="main";
        VkPipeline pipeline;
        VKCHECK(vkCreateComputePipelines(d,pipelineCache,1,&p,nullptr,&pipeline));
        vkDestroyShaderModule(d,mod,nullptr);
        if(verbose||now()-t>.05)fprintf(stderr,"Program %-14s %7.1f KiB %.2fs\n",name.c_str(),bytes/1024.,now()-t);
        pipelines[name]=pipeline;return pipeline;
    }
    void use(VkPipeline pipe){
        vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipe);
        vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pipelineLayout,0,1,&desc,0,nullptr);
    }
    void dispatch(Push p,int nx,int ny,int nz=1){
        vkCmdPushConstants(cb,pipelineLayout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(Push),&p);
        vkCmdDispatch(cb,nx,ny,nz);
    }
    // 8×8 的群組。依區塊送出，避免霸佔桌面的繪圖佇列
    void run(const string& name,int w,int h,Push p={},int tile=512,int batch=4,int depth=1){
        auto pipe=program(name);p.w=w;p.h=h;
        if((tile%8)!=0)fail("tile must be divisible by eight");
        int active=0;
        for(int y=0;y<h;y+=tile)for(int x=0;x<w;x+=tile){
            if(!active){begin();use(pipe);}
            p.x=x;p.y=y;
            dispatch(p,(min(w-x,tile)+7)/8,(min(h-y,tile)+7)/8,depth);
            if(++active>=batch){barrier();submit();active=0;}
        }
        if(active){barrier();submit();}
    }
};
