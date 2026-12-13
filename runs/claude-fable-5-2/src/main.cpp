// Forest drive: headless Vulkan ray-query path tracer. Writes HDR frames (half float RGB) for post.
#include "vkutil.h"
#include "scene.h"
#include "car.h"
#include "sky.h"
#include <unistd.h>
#include <string>
#include <fstream>

struct Params {
    float carPos0[4], carX0[4], carY0[4], carZ0[4];
    float carPos1[4], carX1[4], carY1[4], carZ1[4];
    float camPos[4], camX[4], camY[4], camZ[4];
    float sunDir[4], sunE[4], skyAmb[4], fogP[4];
    int32_t frame[4], res[4];
    float misc[4];
};
static void set4(float* d, V3 v, float w = 0) { d[0] = v.x; d[1] = v.y; d[2] = v.z; d[3] = w; }

struct CarPose { V3 p, X, Y, Z; float steer, kappa, s; };
static const float SPEED = 15.5f, S_START = 6.0f, FPS = 24.0f;
static float tnoise(float t, float seed) { return vnoise(t, seed) * 2 - 1; }
static CarPose carPose(const Road& rd, float t) {
    CarPose c; float s = S_START + SPEED * t; c.s = s;
    auto lane = [&](float ss) { V3 p = rd.pos(ss); float th = rd.heading(ss); return p + V3(std::cos(th), 0, -std::sin(th)) * 1.72f; };
    V3 pr = lane(s - 1.3f), pf = lane(s + 1.5f); V3 Z = normalize(pf - pr); V3 X = normalize(cross(V3(0, 1, 0), Z)); V3 Y = cross(Z, X);
    float kappa = (Road::theta(s + 3) - Road::theta(s - 3)) / 6.0f; c.kappa = kappa;
    float roll = -kappa * SPEED * SPEED * 0.014f + 0.0022f * tnoise(t * 1.7f, 11.0f) + 0.0010f * tnoise(t * 6.3f, 12.0f);
    float pitch = 0.0016f * tnoise(t * 1.3f, 21.0f) + 0.0008f * tnoise(t * 5.1f, 22.0f) + 0.012f * (Road::elev(s + 1.5f) - Road::elev(s - 1.3f) - (Road::elev(s + 4.5f) - Road::elev(s + 1.7f))) * 0.0f;
    float heave = 0.005f * tnoise(t * 2.3f, 31.0f) + 0.0022f * tnoise(t * 8.7f, 32.0f);
    Y = normalize(Y * std::cos(roll) + X * std::sin(roll)); X = normalize(cross(Y, Z));
    Z = normalize(Z * std::cos(pitch) + Y * std::sin(pitch)); Y = cross(Z, X);
    c.p = lane(s) + Y * heave; c.X = X; c.Y = Y; c.Z = Z;
    c.steer = -kappa * 2.8f * 14.0f + 0.012f * tnoise(t * 0.9f, 41.0f);
    return c;
}

int main(int argc, char** argv) {
    int W = 1920, H = 804, spp = 64, spd = 2, f0 = 0, f1 = 1, debug = 0, maxB = 3, fstep = 1; bool quick = false; std::string outDir = "frames"; bool freeCam = false; V3 fcPos, fcTgt; float fovDeg = 78.0f;
    float fogScale = 1.0f; bool dumpSky = false; bool noBirds = false;
    for (int i = 1; i < argc; i++) { std::string a = argv[i];
        if (a == "--res") { W = atoi(argv[++i]); H = atoi(argv[++i]); } else if (a == "--spp") spp = atoi(argv[++i]); else if (a == "--spd") spd = atoi(argv[++i]);
        else if (a == "--frames") { f0 = atoi(argv[++i]); f1 = atoi(argv[++i]); } else if (a == "--step") fstep = atoi(argv[++i]); else if (a == "--quick") quick = true; else if (a == "--debug") debug = atoi(argv[++i]);
        else if (a == "--out") outDir = argv[++i]; else if (a == "--bounces") maxB = atoi(argv[++i]); else if (a == "--fov") fovDeg = atof(argv[++i]); else if (a == "--fog") fogScale = atof(argv[++i]); else if (a == "--dumpsky") dumpSky = true; else if (a == "--nobirds") noBirds = true;
        else if (a == "--free") { freeCam = true; fcPos = V3(atof(argv[i + 1]), atof(argv[i + 2]), atof(argv[i + 3])); fcTgt = V3(atof(argv[i + 4]), atof(argv[i + 5]), atof(argv[i + 6])); i += 6; } }
    double T0 = omp_get_wtime();
    // ---- sky
    const float sunAz = rad(-50.0f), sunEl = rad(6.2f);
    V3 sunDir(std::sin(sunAz) * std::cos(sunEl), std::sin(sunEl), std::cos(sunAz) * std::cos(sunEl));
    Sky sky; if (quick) { sky.W = 2048; sky.H = 512; } else if (W > 3000) { sky.W = 16384; sky.H = 4096; } sky.bake(sunDir);
    if (dumpSky) { FILE* f = fopen((outDir + "/sky.hdr16").c_str(), "wb"); int dsx = sky.W / 2048; int sw = sky.W / dsx, sh = sky.H / dsx; fwrite(&sw, 4, 1, f); fwrite(&sh, 4, 1, f); for (int y = sh - 1; y >= 0; y--) for (int x = 0; x < sw; x++) fwrite(&sky.data[((size_t)(y * dsx) * sky.W + x * dsx) * 4], 2, 3, f); fclose(f); }
    // ---- scene
    Scene sc; World world; world.build(sc, quick);
    CarModels cm = buildCar(sc);
    fprintf(stderr, "scene: %zu verts %zu tris %zu geos %zu models; cpu build %.1fs\n", sc.verts.size(), sc.idx.size() / 3, sc.geos.size(), sc.models.size(), omp_get_wtime() - T0);

    VkCtx vk; vk.init();
    const VkBufferUsageFlags geoUse = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
    Buffer vb = vk.uploadBuffer(sc.verts.data(), sc.verts.size() * sizeof(Vert), geoUse);
    Buffer ib = vk.uploadBuffer(sc.idx.data(), sc.idx.size() * 4, geoUse);
    Buffer gb = vk.uploadBuffer(sc.geos.data(), sc.geos.size() * sizeof(GeoInfo), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    // ---- BLAS per model
    std::vector<Accel> blas(sc.models.size());
    for (size_t mi = 0; mi < sc.models.size(); mi++) {
        auto& md = sc.models[mi]; std::vector<VkAccelerationStructureGeometryKHR> gs; std::vector<VkAccelerationStructureBuildRangeInfoKHR> rs;
        for (int g = 0; g < md.nGeo; g++) { auto& gi = sc.geos[md.firstGeo + g];
            VkAccelerationStructureGeometryKHR ge{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR}; ge.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR; ge.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
            auto& t = ge.geometry.triangles; t.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR; t.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT; t.vertexData.deviceAddress = vb.addr + (VkDeviceSize)gi.vertOff * sizeof(Vert); t.vertexStride = sizeof(Vert);
            t.maxVertex = sc.geoVerts[md.firstGeo + g] - 1; t.indexType = VK_INDEX_TYPE_UINT32; t.indexData.deviceAddress = ib.addr + (VkDeviceSize)gi.idxOff * 4;
            gs.push_back(ge); rs.push_back({sc.geoTris[md.firstGeo + g], 0, 0, 0}); }
        if (gs.empty()) continue;
        blas[mi] = vk.buildAccel(VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, gs, rs, VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR);
    }
    auto toVkInst = [&](const Scene::Inst& in) { VkAccelerationStructureInstanceKHR vi{}; memcpy(&vi.transform, in.xf.m, 48); vi.instanceCustomIndex = sc.models[in.model].firstGeo; vi.mask = in.mask; vi.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR; vi.accelerationStructureReference = blas[in.model].addr; return vi; };
    std::vector<VkAccelerationStructureInstanceKHR> worldInst; worldInst.reserve(sc.world.size() + 256); for (auto& in : sc.world) if (blas[in.model].as) worldInst.push_back(toVkInst(in));
    const size_t staticInst = worldInst.size();
    Accel tlasW;
    // geese: a V formation crossing in front of the sunset over the lake (world TLAS is rebuilt per frame to animate them)
    CarPose cref = carPose(world.road, 20.0f); V3 sunAzDir(std::sin(sunAz), 0, std::cos(sunAz)); V3 flockDir = normalize(V3(std::cos(sunAz), 0, -std::sin(sunAz)) * 0.94f + sunAzDir * -0.34f);
    float faz = sunAz + rad(10.0f); V3 flockRef = cref.p + V3(std::sin(faz), 0, std::cos(faz)) * 175.0f + V3(0, 27.0f, 0);
    auto addBirds = [&](float t) {
        worldInst.resize(staticInst); if (noBirds) return;
        V3 fwd = flockDir, right = normalize(cross(V3(0, 1, 0), fwd));
        V3 c = flockRef + fwd * (12.5f * (t - 20.0f)) + V3(0, 1.5f * std::sin(t * 0.21f), 0);
        for (int i = 0; i < 19; i++) { int k = (i + 1) / 2; float side = (i % 2) ? 1.0f : -1.0f; if (i == 0) side = 0; RNG r(4000 + i);
            V3 off = right * (side * k * 1.55f + r.r(-0.3f, 0.3f)) - fwd * (k * 1.9f + r.r(-0.4f, 0.4f)) + V3(0, r.r(-0.5f, 0.5f) + 0.35f * std::sin(t * 0.9f + i), 0);
            if (i > 12) off = off + right * (side * 2.0f) - fwd * 6.0f + V3(0, 2.0f, 0);   // a few stragglers
            V3 p = c + off; float ph = t * 2 * PI * (2.7f + 0.25f * r.f()) + r.r(0, 6.28f); float flap = 0.62f * std::sin(ph) + 0.12f; float sc2 = 1.25f * r.r(0.9f, 1.1f);
            V3 up(0, 1, 0); p.y += 0.10f * std::cos(ph);
            worldInst.push_back(toVkInst({world.birdBody, xfFromBasis(right * sc2, up * sc2, fwd * sc2, p), 1}));
            for (int sgn = -1; sgn <= 1; sgn += 2) { V3 wx = (right * (float)sgn) * std::cos(flap) + up * std::sin(flap); V3 wy = normalize(cross(fwd, wx)); worldInst.push_back(toVkInst({world.birdWing, xfFromBasis(wx * sc2, wy * sc2, fwd * sc2, p + up * (0.03f * sc2)), 1})); }
        } };
    addBirds(0); tlasW = vk.buildTLAS(worldInst);
    fprintf(stderr, "GPU scene ready: %.0f MB device memory, %.1fs\n", vk.totalAlloc / 1048576.0, omp_get_wtime() - T0);
    // ---- images
    Image envTex = vk.uploadTexture(sky.data.data(), sky.W, sky.H, VK_FORMAT_R16G16B16A16_SFLOAT, sky.data.size() * 2);
    Image accum = vk.createImage(W, H, VK_FORMAT_R32G32B32A32_SFLOAT, VK_IMAGE_USAGE_STORAGE_BIT);
    { VkCommandBuffer cb = vk.begin(); vk.transition(cb, accum.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL); vk.submit(cb); }
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; sci.magFilter = sci.minFilter = VK_FILTER_LINEAR; sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT; sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; sci.maxLod = 0;
    VkSampler sampler; VKC(vkCreateSampler(vk.dev, &sci, nullptr, &sampler));
    Buffer ubo = vk.createBuffer(sizeof(Params), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true);
    Buffer readback = vk.createBuffer((VkDeviceSize)W * H * 16, 0, true);
    // ---- pipeline
    VkDescriptorSetLayoutBinding b[8] = {};
    VkDescriptorType types[8] = {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER};
    for (int i = 0; i < 8; i++) { b[i].binding = i; b[i].descriptorType = types[i]; b[i].descriptorCount = 1; b[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT; }
    VkDescriptorSetLayoutCreateInfo dli{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; dli.bindingCount = 8; dli.pBindings = b; VkDescriptorSetLayout dsl; VKC(vkCreateDescriptorSetLayout(vk.dev, &dli, nullptr, &dsl));
    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; pli.setLayoutCount = 1; pli.pSetLayouts = &dsl; VkPipelineLayout pl; VKC(vkCreatePipelineLayout(vk.dev, &pli, nullptr, &pl));
    std::ifstream sf("build/pt.spv", std::ios::binary); std::vector<char> spv((std::istreambuf_iterator<char>(sf)), std::istreambuf_iterator<char>()); if (spv.empty()) { fprintf(stderr, "missing build/pt.spv\n"); return 1; }
    VkShaderModuleCreateInfo smi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; smi.codeSize = spv.size(); smi.pCode = (const uint32_t*)spv.data(); VkShaderModule sm; VKC(vkCreateShaderModule(vk.dev, &smi, nullptr, &sm));
    VkComputePipelineCreateInfo cpi{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO}; cpi.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; cpi.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; cpi.stage.module = sm; cpi.stage.pName = "main"; cpi.layout = pl;
    VkPipeline pipe; VKC(vkCreateComputePipelines(vk.dev, VK_NULL_HANDLE, 1, &cpi, nullptr, &pipe));
    VkDescriptorPoolSize ps[5] = {{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 2}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3}, {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1}};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO}; dpi.maxSets = 1; dpi.poolSizeCount = 5; dpi.pPoolSizes = ps; VkDescriptorPool dp; VKC(vkCreateDescriptorPool(vk.dev, &dpi, nullptr, &dp));
    VkDescriptorSetAllocateInfo dai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO}; dai.descriptorPool = dp; dai.descriptorSetCount = 1; dai.pSetLayouts = &dsl; VkDescriptorSet ds; VKC(vkAllocateDescriptorSets(vk.dev, &dai, &ds));
    auto writeAS = [&](int binding, VkAccelerationStructureKHR as) { VkWriteDescriptorSetAccelerationStructureKHR wa{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR}; wa.accelerationStructureCount = 1; wa.pAccelerationStructures = &as;
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w.dstSet = ds; w.dstBinding = binding; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR; w.pNext = &wa; vkUpdateDescriptorSets(vk.dev, 1, &w, 0, nullptr); };
    auto writeBuf = [&](int binding, Buffer& bf, VkDescriptorType t) { VkDescriptorBufferInfo bi{bf.buf, 0, VK_WHOLE_SIZE}; VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w.dstSet = ds; w.dstBinding = binding; w.descriptorCount = 1; w.descriptorType = t; w.pBufferInfo = &bi; vkUpdateDescriptorSets(vk.dev, 1, &w, 0, nullptr); };
    writeAS(0, tlasW.as);
    { VkDescriptorImageInfo ii{VK_NULL_HANDLE, accum.view, VK_IMAGE_LAYOUT_GENERAL}; VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w.dstSet = ds; w.dstBinding = 2; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE; w.pImageInfo = &ii; vkUpdateDescriptorSets(vk.dev, 1, &w, 0, nullptr); }
    writeBuf(3, vb, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER); writeBuf(4, ib, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER); writeBuf(5, gb, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER); writeBuf(7, ubo, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
    { VkDescriptorImageInfo ii{sampler, envTex.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}; VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w.dstSet = ds; w.dstBinding = 6; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo = &ii; vkUpdateDescriptorSets(vk.dev, 1, &w, 0, nullptr); }

    Accel tlasC; std::vector<uint16_t> out((size_t)W * H * 3);
    for (int frame = f0; frame < f1; frame += fstep) {
        double tf = omp_get_wtime(); float t = frame / FPS; const float shutter = 0.5f / FPS;
        CarPose c0 = carPose(world.road, t), c1 = carPose(world.road, t + shutter);
        if (!noBirds) { vk.destroyAccel(tlasW); addBirds(t); tlasW = vk.buildTLAS(worldInst); writeAS(0, tlasW.as); }
        // car TLAS (steering wheel rotates)
        { vk.destroyAccel(tlasC); std::vector<VkAccelerationStructureInstanceKHR> v;
          v.push_back(toVkInst({cm.body, xfIdentity(), 1})); v.push_back(toVkInst({cm.glass, xfIdentity(), 2}));
          float ph = c0.steer; V3 X = cm.wheelE1 * std::cos(ph) + cm.wheelE2 * std::sin(ph), Y = cm.wheelE2 * std::cos(ph) - cm.wheelE1 * std::sin(ph);
          v.push_back(toVkInst({cm.wheel, xfFromBasis(X, Y, -1.0f * cm.wheelAxis, cm.wheelC), 1}));
          tlasC = vk.buildTLAS(v); writeAS(1, tlasC.as); }
        Params P{};
        set4(P.carPos0, c0.p); set4(P.carX0, c0.X); set4(P.carY0, c0.Y); set4(P.carZ0, c0.Z);
        set4(P.carPos1, c1.p); set4(P.carX1, c1.X); set4(P.carY1, c1.Y); set4(P.carZ1, c1.Z);
        float thx = std::tan(rad(fovDeg) * 0.5f);
        if (freeCam) { V3 Z = normalize(fcTgt - fcPos), X = normalize(cross(V3(0, 1, 0), Z)), Y = cross(Z, X); set4(P.camPos, fcPos, 60.0f); set4(P.camX, X, thx); set4(P.camY, Y, 0.0f); set4(P.camZ, Z, 0.0f); P.misc[0] = 1; }
        else {
            // driver's head: looks slightly into the upcoming curve, small handheld drift
            float s = c0.s; float look = clampf(0.42f * (Road::theta(s + 28) - Road::theta(s + 1)), -0.22f, 0.22f);
            float yaw = look + 0.004f * tnoise(t * 0.7f, 51.0f) + 0.0012f * tnoise(t * 5.0f, 52.0f) + rad(1.0f);
            float pitch = rad(-2.0f) + 0.003f * tnoise(t * 0.6f, 61.0f) + 0.0012f * tnoise(t * 4.3f, 62.0f);
            float rollc = 0.003f * tnoise(t * 0.5f, 71.0f);
            V3 Z(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)); V3 X = normalize(cross(V3(0, 1, 0), Z)); V3 Y = cross(Z, X);
            Y = normalize(Y * std::cos(rollc) + X * std::sin(rollc)); X = normalize(cross(Y, Z));
            V3 pos(-0.37f + 0.004f * tnoise(t * 0.8f, 81.0f), 1.235f + 0.003f * tnoise(t * 1.1f, 82.0f), -0.02f);
            set4(P.camPos, pos, 22.0f); set4(P.camX, X, thx); set4(P.camY, Y, 0.0060f); set4(P.camZ, Z, 0.10f);
        }
        set4(P.sunDir, sunDir, std::cos(rad(0.30f)));
        float sunOmega = 2 * PI * (1 - std::cos(rad(0.30f)));
        V3 sunCol = sky.sunE * V3(1.08f, 0.86f, 0.64f);   // push the low sun toward deep orange
        set4(P.sunE, sunCol, 1.0f / sunOmega * 0.6f);
        set4(P.skyAmb, sky.ambient, t);
        P.fogP[0] = 1.7e-4f * fogScale; P.fogP[1] = 420.0f; P.fogP[2] = 1.1e-3f * fogScale; P.fogP[3] = 14.0f;
        P.res[0] = W; P.res[1] = H; P.res[2] = debug; P.res[3] = maxB;
        { VkCommandBuffer cb = vk.begin(); VkClearColorValue cc{}; VkImageSubresourceRange r{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; vkCmdClearColorImage(cb, accum.img, VK_IMAGE_LAYOUT_GENERAL, &cc, 1, &r); vk.submit(cb); }
        double maxDisp = 0;
        for (int sdone = 0; sdone < spp; sdone += spd) {
            P.frame[0] = frame; P.frame[1] = sdone; P.frame[2] = std::min(spd, spp - sdone); memcpy(ubo.map, &P, sizeof(P));
            double td = omp_get_wtime();
            VkCommandBuffer cb = vk.begin(); vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pipe); vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, nullptr);
            vkCmdDispatch(cb, (W + 7) / 8, (H + 7) / 8, 1); vk.submit(cb);
            maxDisp = std::max(maxDisp, omp_get_wtime() - td);
            usleep(1500);
        }
        { VkCommandBuffer cb = vk.begin(); vk.transition(cb, accum.img, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
          VkBufferImageCopy r{}; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {(uint32_t)W, (uint32_t)H, 1}; vkCmdCopyImageToBuffer(cb, accum.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buf, 1, &r);
          vk.transition(cb, accum.img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL); vk.submit(cb); }
        const float* px = (const float*)readback.map;
        #pragma omp parallel for
        for (int i = 0; i < W * H; i++) { float inv = 1.0f / std::max(px[i * 4 + 3], 1.0f); for (int k = 0; k < 3; k++) out[(size_t)i * 3 + k] = f2h(std::min(px[i * 4 + k] * inv, 60000.0f)); }
        char fn[512]; snprintf(fn, sizeof(fn), "%s/f_%05d.hdr16", outDir.c_str(), frame);
        FILE* f = fopen(fn, "wb"); if (!f) { fprintf(stderr, "cannot write %s\n", fn); return 1; } fwrite(&W, 4, 1, f); fwrite(&H, 4, 1, f); fwrite(out.data(), 2, out.size(), f); fclose(f);
        fprintf(stderr, "frame %d  s=%.0f  %.2fs (max dispatch %.0f ms)\n", frame, c0.s, omp_get_wtime() - tf, maxDisp * 1000);
    }
    vkDeviceWaitIdle(vk.dev);
    return 0;
}
