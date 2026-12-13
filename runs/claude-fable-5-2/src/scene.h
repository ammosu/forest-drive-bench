// Procedural world: road, terrain, trees, grass, rocks.
#pragma once
#include "mathx.h"
#include <omp.h>
#include <cstdio>

enum Mat { M_GROUND = 0, M_ROAD = 1, M_PINEBARK = 2, M_PINENEEDLE = 3, M_SPRUCEBARK = 4, M_SPRUCENEEDLE = 5, M_GRASS = 6, M_ROCK = 7, M_FAR = 8, M_WATER = 9,
           M_ASPENBARK = 10, M_ASPENLEAF = 11, M_BUSHLEAF = 12, M_DEADWOOD = 13, M_FLOWER = 14, M_STEEL = 15, M_POST = 16, M_SIGN = 17, M_MOTE = 18, M_BIRD = 19,
           M_DASH = 20, M_LEATHER = 21, M_WINDSHIELD = 22, M_PAINT = 23, M_MIRROR = 24, M_TRIM = 25, M_CHROME = 26, M_SCREEN = 27, M_HEADLINER = 28, M_SIDEGLASS = 29, M_SEAT = 30, M_GAUGE = 31 };

struct GeoInfo { uint32_t idxOff, vertOff, mat, pad; };
struct Scene {
    std::vector<Vert> verts; std::vector<uint32_t> idx; std::vector<GeoInfo> geos; std::vector<uint32_t> geoTris, geoVerts;
    struct Model { int firstGeo, nGeo; }; std::vector<Model> models;
    struct Inst { int model; Xf xf; uint32_t mask; }; std::vector<Inst> world, car;
    int addModel(const std::vector<Mesh>& parts) {
        Model md{(int)geos.size(), 0};
        for (auto& p : parts) { if (p.idx.empty()) continue;
            geos.push_back(GeoInfo{(uint32_t)idx.size(), (uint32_t)verts.size(), (uint32_t)p.mat, 0}); geoTris.push_back((uint32_t)p.idx.size() / 3); geoVerts.push_back((uint32_t)p.v.size());
            verts.insert(verts.end(), p.v.begin(), p.v.end()); idx.insert(idx.end(), p.idx.begin(), p.idx.end()); md.nGeo++; }
        models.push_back(md); return (int)models.size() - 1;
    }
};

// ------------------------------------------------------------------ road
struct Road {
    float ds = 0.5f, s0 = -260.0f, s1 = 1150.0f; int n = 0; std::vector<V3> p; std::vector<float> th;
    static float theta(float s) {
        float t = 9.0f;
        t += -37.0f * smoothstep(140, 300, s);
        t += 35.0f * smoothstep(345, 505, s);
        t += -27.0f * smoothstep(520, 665, s);
        t += 30.0f * smoothstep(720, 900, s);
        t += -25.0f * smoothstep(940, 1100, s);
        t += 14.0f * smoothstep(-40, -200, s);
        t += 2.5f * std::sin(s / 47.0f + 0.6f);
        return rad(t);
    }
    static float elev(float s) { return 2.6f * std::sin(s / 95.0f + 0.9f) + 1.3f * std::sin(s / 41.0f) + 0.010f * s; }
    void build() {
        n = (int)((s1 - s0) / ds) + 1; p.resize(n); th.resize(n);
        int i0 = (int)((0 - s0) / ds);
        V3 c(0, 0, 0);
        for (int i = i0; i < n; i++) { float s = s0 + i * ds; th[i] = theta(s); p[i] = V3(c.x, elev(s), c.z); float tm = theta(s + ds * 0.5f); c.x += std::sin(tm) * ds; c.z += std::cos(tm) * ds; }
        c = V3(0, 0, 0);
        for (int i = i0; i >= 0; i--) { float s = s0 + i * ds; th[i] = theta(s); p[i] = V3(c.x, elev(s), c.z); float tm = theta(s - ds * 0.5f); c.x -= std::sin(tm) * ds; c.z -= std::cos(tm) * ds; }
    }
    V3 pos(float s) const { float f = (s - s0) / ds; int i = (int)clampf(std::floor(f), 0, n - 2); float t = f - i; return mix(p[i], p[i + 1], t); }
    float heading(float s) const { return theta(s); }
    // signed lateral distance (+right) and arclength of nearest point
    void nearest(float x, float z, float& d, float& s, int stride = 4) const {
        float best = 1e30f; int bi = 0;
        for (int i = 0; i < n; i += stride) { float dx = x - p[i].x, dz = z - p[i].z; float q = dx * dx + dz * dz; if (q < best) { best = q; bi = i; } }
        int lo = std::max(0, bi - stride), hi = std::min(n - 2, bi + stride);
        best = 1e30f; float bs = 0, bd = 0;
        for (int i = lo; i <= hi; i++) {
            float ax = p[i].x, az = p[i].z, bx = p[i + 1].x - ax, bz = p[i + 1].z - az; float t = clampf(((x - ax) * bx + (z - az) * bz) / (bx * bx + bz * bz), 0, 1);
            float cx = ax + bx * t, cz = az + bz * t; float q = sq(x - cx) + sq(z - cz);
            if (q < best) { best = q; bs = s0 + (i + t) * ds; float cr = bz * (x - cx) - bx * (z - cz); bd = std::sqrt(q) * (cr >= 0 ? 1.0f : -1.0f); }
        }
        d = bd; s = bs;
    }
};

static const float LAKE_Y = -70.0f;
static inline float macroH(float x, float z) {
    float q = sq((x + 2500) / 2100) + sq((z - 3000) / 6500) + 0.30f * fbm2(x / 1900, z / 1900, 3);
    float E = smoothstep(1.0f, 2.8f, q);
    // keep the sunset direction open (sun azimuth ~50 deg left of +Z)
    float px = x + 100, pz = z - 300, pl = std::sqrt(px * px + pz * pz) + 1;
    float ca = (px * -0.766f + pz * 0.643f) / pl;
    float open = smoothstep(0.55f, 0.92f, ca);
    float amp = mixf(1.0f, 0.16f, open) * mixf(0.45f, 1.0f, smoothstep(-6000, 3000, x));
    float rid = ridged2(x / 6500 + 3.1f, z / 6500 + 1.7f, 6);
    float mount = 60 + 1900 * amp * std::pow(rid, 1.35f) + 160 * fbm2(x / 2500, z / 2500, 4) * amp;
    // hero peak
    float dx = x + 2600, dz = z - 14500; float r = std::sqrt(dx * dx + dz * dz);
    float rid2 = ridged2(x / 3800 + 7.7f, z / 3800 + 4.2f, 6);
    float pk = 3100 * std::exp(-sq(r / 4600)) * (0.50f + 0.62f * rid2) + 900 * std::exp(-sq(r / 9000));
    mount += pk;
    // mid-scale ridges and gullies so silhouettes are not smooth
    float det = ridged2(x / 1700 + 9.3f, z / 1700 + 2.1f, 5) - 0.42f; float hmask = smoothstep(150.0f, 900.0f, mount);
    mount += 190.0f * det * hmask * (0.4f + 0.6f * amp) + 60.0f * (ridged2(x / 520 + 1.3f, z / 520 + 8.1f, 4) - 0.4f) * hmask;
    return -95 + E * (mount + 95);
}
struct Terrain {
    const Road* road;
    float height(float x, float z, float* dOut = nullptr, float* sOut = nullptr, int stride = 4) const {
        float d, s; road->nearest(x, z, d, s, stride); if (dOut) *dOut = d; if (sOut) *sOut = s;
        float ad = std::fabs(d);
        float w = smoothstep(150, 650, ad);
        float nearH = 0;
        if (w < 1) {
            float ry = Road::elev(s);
            float slopeMod = 0.7f + 0.6f * vnoise(s / 140.0f, 3.3f);
            float g;
            if (d > 0) { g = 0.20f * slopeMod * std::max(ad - 7.0f, 0.0f); g -= 0.38f * std::exp(-sq((ad - 5.7f) / 1.1f)); }
            else { g = -0.17f * slopeMod * std::max(ad - 6.0f, 0.0f); g -= 0.15f * smoothstep(4.2f, 6.5f, ad); }
            float und = fbm2(x / 70, z / 70, 4) * 4.5f * smoothstep(8, 130, ad) + fbm2(x / 11, z / 11, 3) * 0.45f * smoothstep(4.5f, 16, ad) + fbm2(x / 2.1f, z / 2.1f, 3) * 0.07f * smoothstep(4.2f, 6.5f, ad);
            nearH = ry + g + und;
            if (ad < 4.3f) nearH = ry - 0.07f;
            else nearH = mixf(ry - 0.07f, nearH, smoothstep(4.3f, 5.0f, ad));
        }
        if (w <= 0) return nearH;
        return mixf(nearH, macroH(x, z), w);
    }
};

// ------------------------------------------------------------------ foliage primitives
static inline void addTuft(Mesh& m, V3 base, V3 axis, float len, float needleLen, int n, float width, float tint, RNG& rng, float tiltMin = 0.6f, float tiltMax = 1.25f) {
    axis = normalize(axis);
    V3 a = std::fabs(axis.y) < 0.9f ? normalize(cross(axis, V3(0, 1, 0))) : normalize(cross(axis, V3(1, 0, 0))); V3 b = cross(axis, a);
    for (int i = 0; i < n; i++) {
        float t = rng.f() * len, ph = rng.r(0, 2 * PI), tilt = rng.r(tiltMin, tiltMax);
        V3 radial = a * std::cos(ph) + b * std::sin(ph);
        V3 dir = axis * std::cos(tilt) + radial * std::sin(tilt);
        V3 p0 = base + axis * t; V3 side = normalize(cross(dir, axis)) * (width * 0.5f);
        V3 nrm = normalize(radial * 0.75f + axis * 0.25f + V3(0, 0.35f, 0));
        float l = needleLen * rng.r(0.75f, 1.15f);
        uint32_t i0 = m.add(p0 - side, nrm, tint, 0), i1 = m.add(p0 + side, nrm, tint, 0), i2 = m.add(p0 + dir * l, nrm, tint, 1);
        m.tri(i0, i1, i2);
    }
}
static inline void addLeaf(Mesh& m, V3 c, V3 nrm, V3 along, float size, float tint) {
    nrm = normalize(nrm); V3 a = normalize(along - nrm * dot(along, nrm)); V3 b = cross(nrm, a);
    uint32_t i0 = m.add(c - a * size * 0.55f, nrm, tint, 0), i1 = m.add(c + b * size * 0.45f, nrm, tint, 0.5f), i2 = m.add(c + a * size * 0.55f, nrm, tint, 1), i3 = m.add(c - b * size * 0.45f, nrm, tint, 0.5f);
    m.quad(i0, i1, i2, i3);
}
static inline V3 rotAround(V3 v, V3 axis, float ang) { float c = std::cos(ang), s = std::sin(ang); return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1 - c)); }

struct TrunkCurve { std::vector<V3> pts; std::vector<float> rad;
    V3 at(float t) const { float f = t * (pts.size() - 1); int i = (int)clampf(std::floor(f), 0, pts.size() - 2); return mix(pts[i], pts[i + 1], f - i); }
    float radAt(float t) const { float f = t * (rad.size() - 1); int i = (int)clampf(std::floor(f), 0, rad.size() - 2); return mixf(rad[i], rad[i + 1], f - i); } };
static inline TrunkCurve makeTrunk(float H, float R0, float wander, float topR, RNG& rng, int segs = 18, float flare = 0.45f) {
    TrunkCurve tc; float ax = rng.r(0, 6.28f), az = rng.r(0, 6.28f), fx = rng.r(0.6f, 1.6f), fz = rng.r(0.6f, 1.6f);
    for (int k = 0; k <= segs; k++) { float t = (float)k / segs; float y = H * t;
        V3 p(wander * std::sin(ax + t * 3.0f * fx) * t, y, wander * std::sin(az + t * 3.0f * fz) * t);
        float r = mixf(R0, topR, std::pow(t, 0.9f)) * (1 + flare * std::exp(-y / 0.5f));
        tc.pts.push_back(p - V3(0, k == 0 ? 0.6f : 0, 0)); tc.rad.push_back(r); }
    return tc;
}

// Ponderosa-like pine: tall bare trunk, clumpy crown
static inline std::vector<Mesh> makePine(uint64_t seed, float H) {
    RNG rng(seed); Mesh bark, nd; bark.mat = M_PINEBARK; nd.mat = M_PINENEEDLE;
    float R0 = H * rng.r(0.014f, 0.018f);
    TrunkCurve tc = makeTrunk(H, R0, rng.r(0.2f, 0.9f), 0.03f, rng, 20);
    addTube(bark, tc.pts, tc.rad, 14, 0, true);
    float c0 = rng.r(0.42f, 0.6f);
    // dead stubs
    for (int i = 0; i < 7; i++) { float t = rng.r(0.15f, c0); float az = rng.r(0, 2 * PI); V3 d(std::cos(az), rng.r(-0.1f, 0.3f), std::sin(az)); float l = rng.r(0.3f, 1.4f); V3 s = tc.at(t);
        addTube(bark, {s, s + d * (l * 0.5f) + V3(0, -0.05f, 0), s + d * l + V3(0, -0.12f, 0)}, {0.035f, 0.025f, 0.012f}, 5, 0, true); }
    int nb = (int)(H * rng.r(1.6f, 2.1f));
    float Lmax = H * rng.r(0.15f, 0.2f);
    for (int i = 0; i < nb; i++) {
        float tt = (i + rng.f()) / nb; float t = c0 + (1 - c0) * tt * 0.985f;
        float az = i * 2.39996f + rng.r(-0.5f, 0.5f);
        float prof = 0.3f + 0.7f * std::pow(std::sin(PI * std::min(0.12f + tt * 0.95f, 1.0f)), 0.7f);
        float len = Lmax * prof * rng.r(0.6f, 1.15f);
        float el = mixf(rad(-12), rad(38), tt) + rng.r(-0.2f, 0.2f);
        V3 radial(std::cos(az), 0, std::sin(az));
        V3 dir = normalize(radial * std::cos(el) + V3(0, std::sin(el), 0));
        V3 p = tc.at(t); float r0 = std::min(tc.radAt(t) * 0.55f, 0.02f + 0.022f * len);
        std::vector<V3> pts{p}; std::vector<float> rr{r0}; std::vector<V3> dirs{dir};
        int segs = 7; float sl = len / segs;
        for (int k = 1; k <= segs; k++) { float f = (float)k / segs; dir = normalize(dir + V3(0, (f < 0.5f ? -0.10f : 0.22f), 0) + rng.sphere() * 0.10f); p = p + dir * sl; pts.push_back(p); rr.push_back(mixf(r0, 0.012f, f)); dirs.push_back(dir); }
        addTube(bark, pts, rr, 6, 1, false);
        float tint = rng.f();
        int ns = (int)(4 + len * 2.6f);
        for (int j = 0; j < ns; j++) {
            float f = rng.r(0.25f, 1.0f); float ff = f * segs; int k = std::min((int)ff, segs - 1); V3 bp = mix(pts[k], pts[k + 1], ff - k); V3 bd = dirs[k + 1];
            V3 sd = normalize(rotAround(bd, V3(0, 1, 0), rng.r(-1.3f, 1.3f)) + V3(0, rng.r(-0.1f, 0.55f), 0));
            float l2 = rng.r(0.45f, 1.3f) * (1.15f - 0.45f * f) * (0.6f + 0.4f * len / Lmax);
            V3 e1 = bp + sd * (l2 * 0.5f) + V3(0, -0.03f, 0); V3 sd2 = normalize(sd + V3(0, 0.3f, 0)); V3 e2 = e1 + sd2 * (l2 * 0.5f);
            addTube(bark, {bp, e1, e2}, {0.016f, 0.011f, 0.006f}, 4, 1, false);
            float tn = clampf(tint + rng.r(-0.15f, 0.15f), 0, 1);
            addTuft(nd, e2 - sd2 * 0.12f, sd2, 0.34f, 0.24f, 60, 0.024f, tn, rng);
            int nt = 2 + (int)(rng.f() * 3);
            for (int q = 0; q < nt; q++) { float g = rng.r(0.3f, 0.95f); V3 tp = g < 0.5f ? mix(bp, e1, g * 2) : mix(e1, e2, g * 2 - 1); V3 td = normalize(sd2 + rng.sphere() * 0.9f + V3(0, 0.4f, 0)); float tl = rng.r(0.15f, 0.4f);
                addTube(bark, {tp, tp + td * tl}, {0.007f, 0.004f}, 3, 1, false);
                addTuft(nd, tp + td * (tl - 0.1f), td, 0.30f, 0.22f, 48, 0.024f, tn, rng); }
        }
        addTuft(nd, pts[segs] - dirs[segs] * 0.1f, dirs[segs], 0.36f, 0.25f, 70, 0.024f, tint, rng);
    }
    // leader tuft
    addTuft(nd, tc.at(0.985f), V3(0, 1, 0), 0.5f, 0.24f, 90, 0.024f, 0.5f, rng);
    return {bark, nd};
}

// Spruce / fir: conical with whorled drooping branches
static inline std::vector<Mesh> makeSpruce(uint64_t seed, float H) {
    RNG rng(seed); Mesh bark, nd; bark.mat = M_SPRUCEBARK; nd.mat = M_SPRUCENEEDLE;
    float R0 = H * 0.011f + 0.04f;
    TrunkCurve tc = makeTrunk(H, R0, 0.12f, 0.012f, rng, 16, 0.3f);
    addTube(bark, tc.pts, tc.rad, 10, 0, true);
    float h0 = rng.r(0.06f, 0.16f); float Lbase = H * rng.r(0.15f, 0.19f);
    float spacing = std::max(0.42f, H / 44.0f);
    int nw = (int)(H * (1 - h0) / spacing);
    for (int w = 0; w < nw; w++) {
        float tt = (float)w / nw; float t = h0 + (1 - h0) * tt * 0.99f;
        int nbr = 4 + (int)(rng.f() * 3); float az0 = rng.r(0, 2 * PI);
        for (int b = 0; b < nbr; b++) {
            float az = az0 + b * 2 * PI / nbr + rng.r(-0.3f, 0.3f);
            float len = Lbase * (0.10f + 0.9f * std::pow(1 - tt, 0.8f)) * rng.r(0.75f, 1.12f);
            if (len < 0.12f) continue;
            float el = mixf(rad(-28), rad(40), std::pow(tt, 1.3f)) + rng.r(-0.12f, 0.12f);
            V3 radial(std::cos(az), 0, std::sin(az)); V3 dir = normalize(radial * std::cos(el) + V3(0, std::sin(el), 0));
            V3 p = tc.at(t + rng.r(-0.004f, 0.004f)); float r0 = std::min(tc.radAt(t) * 0.5f, 0.012f + 0.012f * len);
            int segs = 5; float sl = len / segs; std::vector<V3> pts{p}; std::vector<float> rr{r0}; std::vector<V3> dirs{dir};
            for (int k = 1; k <= segs; k++) { float f = (float)k / segs; dir = normalize(dir + V3(0, f < 0.6f ? -0.07f : 0.16f, 0) + rng.sphere() * 0.05f); p = p + dir * sl; pts.push_back(p); rr.push_back(mixf(r0, 0.005f, f)); dirs.push_back(dir); }
            addTube(bark, pts, rr, 4, 1, false);
            float tint = rng.f();
            float tw = 0.2f; int ntw = std::max(1, (int)(len / tw));
            for (int j = 0; j < ntw; j++) {
                float f = (j + 0.6f + rng.r(-0.2f, 0.2f)) / ntw; float ff = clampf(f, 0, 0.999f) * segs; int k = (int)ff; V3 bp = mix(pts[k], pts[k + 1], ff - k); V3 bd = dirs[k + 1];
                V3 side = normalize(cross(bd, V3(0, 1, 0)));
                float tl = std::min(len * 0.45f, 0.75f) * (1.05f - 0.75f * f) * rng.r(0.7f, 1.2f) + 0.08f;
                for (int sgn = -1; sgn <= 1; sgn += 2) {
                    V3 td = normalize(side * (float)sgn * 0.8f + bd * 0.6f + V3(0, rng.r(-0.45f, -0.1f), 0));
                    int nn = (int)(tl * 85) + 6;
                    addTuft(nd, bp, td, tl, 0.075f, nn, 0.022f, clampf(tint + rng.r(-0.12f, 0.12f), 0, 1), rng, 0.7f, 1.4f);
                }
                addTuft(nd, bp, bd, sl * 0.7f, 0.07f, 14, 0.022f, tint, rng, 0.7f, 1.4f);
            }
            addTuft(nd, pts[segs], dirs[segs], 0.18f, 0.07f, 22, 0.022f, tint, rng, 0.5f, 1.2f);
        }
    }
    addTuft(nd, tc.at(0.97f), V3(0, 1, 0), H * 0.035f + 0.2f, 0.07f, 60, 0.022f, 0.5f, rng, 0.6f, 1.3f);
    return {bark, nd};
}

// Aspen / birch: pale slender trunk, golden leaves
static inline std::vector<Mesh> makeAspen(uint64_t seed, float H, int leafMat = M_ASPENLEAF, int barkMat = M_ASPENBARK, float leafSize = 0.085f, float c0 = 0.38f) {
    RNG rng(seed); Mesh bark, lf; bark.mat = barkMat; lf.mat = leafMat;
    float R0 = H * 0.011f + 0.02f;
    TrunkCurve tc = makeTrunk(H, R0, H * 0.03f, 0.012f, rng, 14, 0.25f);
    addTube(bark, tc.pts, tc.rad, 9, 0, true);
    int nb = (int)(H * 2.6f) + 6;
    for (int i = 0; i < nb; i++) {
        float tt = (i + rng.f()) / nb; float t = c0 + (1 - c0) * tt * 0.97f;
        float az = i * 2.39996f + rng.r(-0.4f, 0.4f); float el = rng.r(0.35f, 1.0f);
        float len = H * 0.2f * (0.35f + 0.65f * std::sin(PI * std::min(0.2f + tt * 0.85f, 1.0f))) * rng.r(0.7f, 1.15f);
        V3 dir = normalize(V3(std::cos(az) * std::cos(el), std::sin(el), std::sin(az) * std::cos(el)));
        V3 p = tc.at(t); float r0 = std::min(tc.radAt(t) * 0.5f, 0.012f + 0.012f * len);
        int segs = 5; float sl = len / segs; std::vector<V3> pts{p}; std::vector<float> rr{r0}; std::vector<V3> dirs{dir};
        for (int k = 1; k <= segs; k++) { float f = (float)k / segs; dir = normalize(dir + rng.sphere() * 0.16f + V3(0, 0.04f, 0)); p = p + dir * sl; pts.push_back(p); rr.push_back(mixf(r0, 0.004f, f)); dirs.push_back(dir); }
        addTube(bark, pts, rr, 4, 1, false);
        float tint = rng.f();
        int ntw = (int)(len * 5) + 3;
        for (int j = 0; j < ntw; j++) {
            float f = rng.r(0.2f, 1.0f); float ff = clampf(f, 0, 0.999f) * segs; int k = (int)ff; V3 bp = mix(pts[k], pts[k + 1], ff - k);
            V3 td = normalize(dirs[k + 1] + rng.sphere() * 0.9f); float tl = rng.r(0.25f, 0.7f);
            addTube(bark, {bp, bp + td * tl}, {0.005f, 0.002f}, 3, 1, false);
            int nl = (int)(tl * 46) + 6;
            for (int q = 0; q < nl; q++) { V3 c = bp + td * (tl * rng.r(0.1f, 1.05f)) + rng.sphere() * 0.11f; V3 n = normalize(rng.sphere() + V3(0, 0.5f, 0)); addLeaf(lf, c, n, V3(rng.r(-1, 1), -1.2f, rng.r(-1, 1)), leafSize * rng.r(0.7f, 1.2f), clampf(tint + rng.r(-0.25f, 0.25f), 0, 1)); }
        }
    }
    return {bark, lf};
}
static inline std::vector<Mesh> makeSnag(uint64_t seed, float H) {
    RNG rng(seed); Mesh bark; bark.mat = M_DEADWOOD;
    TrunkCurve tc = makeTrunk(H, H * 0.018f, 0.5f, 0.07f, rng, 12);
    addTube(bark, tc.pts, tc.rad, 10, 0, true);
    for (int i = 0; i < 14; i++) { float t = rng.r(0.3f, 0.95f); float az = rng.r(0, 2 * PI); V3 d = normalize(V3(std::cos(az), rng.r(-0.2f, 0.5f), std::sin(az))); float l = rng.r(0.5f, 3.0f) * (1.2f - t); V3 s = tc.at(t);
        V3 m = s + d * (l * 0.5f) + rng.sphere() * 0.1f; addTube(bark, {s, m, m + normalize(d + V3(0, 0.3f, 0)) * (l * 0.5f)}, {0.05f, 0.03f, 0.008f}, 5, 0, true); }
    return {bark};
}
static inline std::vector<Mesh> makeBush(uint64_t seed, float R) {
    RNG rng(seed); Mesh bark, lf; bark.mat = M_DEADWOOD; lf.mat = M_BUSHLEAF;
    for (int i = 0; i < 14; i++) {
        V3 d = normalize(V3(rng.r(-1, 1), rng.r(0.5f, 1.6f), rng.r(-1, 1))); float l = R * rng.r(0.6f, 1.1f);
        V3 b(rng.r(-0.1f, 0.1f) * R, -0.05f, rng.r(-0.1f, 0.1f) * R); V3 m = b + d * (l * 0.5f); V3 e = m + normalize(d + rng.sphere() * 0.5f) * (l * 0.5f);
        addTube(bark, {b, m, e}, {0.012f, 0.008f, 0.003f}, 3, 1, false);
        float tint = rng.f();
        for (int q = 0; q < 70; q++) { float f = rng.r(0.25f, 1.05f); V3 c = (f < 0.5f ? mix(b, m, f * 2) : mix(m, e, f * 2 - 1)) + rng.sphere() * (0.22f * R); c.y = std::max(c.y, 0.03f);
            addLeaf(lf, c, normalize(rng.sphere() + V3(0, 0.8f, 0)), rng.sphere(), 0.055f * rng.r(0.7f, 1.3f), clampf(tint + rng.r(-0.2f, 0.2f), 0, 1)); }
    }
    return {bark, lf};
}
static inline std::vector<Mesh> makeGrass(uint64_t seed, float R, int nBlades, float hMin, float hMax, float seedHeads, float flowers = 0) {
    RNG rng(seed); Mesh g, fl; g.mat = M_GRASS; fl.mat = M_FLOWER;
    for (int i = 0; i < nBlades; i++) {
        float rr = R * std::sqrt(rng.f()), a = rng.r(0, 2 * PI); V3 b(rr * std::cos(a), -0.03f, rr * std::sin(a));
        float h = rng.r(hMin, hMax) * (1.0f - 0.35f * rr / R); float la = rng.r(0, 2 * PI); float lean = rng.r(0.05f, 0.45f) * h;
        V3 ld(std::cos(la), 0, std::sin(la)); V3 side = cross(ld, V3(0, 1, 0)) ; float w = rng.r(0.008f, 0.016f); float tint = rng.f();
        bool head = rng.f() < seedHeads;
        uint32_t prevL = 0, prevR = 0;
        for (int k = 0; k <= 3; k++) { float f = k / 3.0f; V3 p = b + V3(0, h * f, 0) + ld * (lean * f * f); float ww = w * (1 - 0.8f * f);
            V3 tang = normalize(V3(0, h, 0) + ld * (2 * lean * f)); V3 nrm = normalize(cross(side, tang) * 0.6f + V3(0, 0.8f, 0));
            uint32_t L = g.add(p - side * ww, nrm, tint, f), Rr = g.add(p + side * ww, nrm, tint, f);
            if (k > 0) g.quad(prevL, prevR, Rr, L);
            prevL = L; prevR = Rr; }
        V3 tip = b + V3(0, h, 0) + ld * lean;
        if (head) { V3 up = normalize(V3(0, h, 0) + ld * (2 * lean)); float hl = rng.r(0.05f, 0.11f);
            uint32_t a0 = g.add(tip, V3(0, 1, 0), tint, 1.5f), a1 = g.add(tip + up * (hl * 0.5f) + side * 0.011f, V3(0, 1, 0), tint, 1.5f), a2 = g.add(tip + up * hl, V3(0, 1, 0), tint, 1.5f), a3 = g.add(tip + up * (hl * 0.5f) - side * 0.011f, V3(0, 1, 0), tint, 1.5f);
            g.quad(a0, a1, a2, a3);
            V3 s2 = cross(side, up); uint32_t b1 = g.add(tip + up * (hl * 0.5f) + s2 * 0.011f, V3(0, 1, 0), tint, 1.5f), b3 = g.add(tip + up * (hl * 0.5f) - s2 * 0.011f, V3(0, 1, 0), tint, 1.5f); g.quad(a0, b1, a2, b3); }
        else if (rng.f() < flowers) { float tn = rng.f(); for (int q = 0; q < 5; q++) { float an = q * 1.2566f; V3 n = normalize(V3(std::cos(an) * 0.5f, 1, std::sin(an) * 0.5f)); addLeaf(fl, tip + V3(std::cos(an), 0.2f, std::sin(an)) * 0.016f, n, V3(std::cos(an), 0, std::sin(an)), 0.03f, tn); } }
    }
    return {g, fl};
}
static inline std::vector<Mesh> makeRock(uint64_t seed) {
    RNG rng(seed); Mesh m; m.mat = M_ROCK;
    int N = 20, Mm = 28; float ox = rng.r(0, 100), oy = rng.r(0, 100);
    V3 sc(rng.r(0.7f, 1.2f), rng.r(0.45f, 0.8f), rng.r(0.7f, 1.2f));
    std::vector<V3> P;
    for (int i = 0; i <= N; i++) for (int j = 0; j <= Mm; j++) {
        float th = PI * i / N, ph = 2 * PI * j / Mm; V3 d(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
        float nz = fbm2(d.x * 1.6f + ox + d.y * 0.9f, d.z * 1.6f + oy - d.y * 0.7f, 4); float nz2 = std::fabs(fbm2(d.x * 3 + oy, d.z * 3 + d.y * 2 + ox, 3));
        float r = 1 + 0.30f * nz - 0.18f * nz2; P.push_back(d * r * sc); }
    auto at = [&](int i, int j) { return P[i * (Mm + 1) + ((j % Mm + Mm) % Mm)]; };
    for (int i = 0; i <= N; i++) for (int j = 0; j <= Mm; j++) {
        V3 p = P[i * (Mm + 1) + j]; V3 n;
        if (i == 0) n = V3(0, 1, 0); else if (i == N) n = V3(0, -1, 0);
        else n = normalize(cross(at(i + 1, j) - at(i - 1, j), at(i, j + 1) - at(i, j - 1)));
        if (dot(n, p) < 0) n = -n;
        m.add(p, n, 0, 0); }
    for (int i = 0; i < N; i++) for (int j = 0; j < Mm; j++) { uint32_t a = i * (Mm + 1) + j; m.quad(a, a + 1, a + Mm + 2, a + Mm + 1); }
    return {m};
}
static inline std::vector<Mesh> makeLog(uint64_t seed) {
    RNG rng(seed); Mesh m; m.mat = M_DEADWOOD; float L = rng.r(5, 11); float r = rng.r(0.14f, 0.28f);
    std::vector<V3> pts; std::vector<float> rr; for (int k = 0; k <= 8; k++) { float f = k / 8.0f; pts.push_back(V3((f - 0.5f) * L, r * 0.7f + 0.05f * std::sin(f * 5), 0.15f * std::sin(f * 3))); rr.push_back(r * (1 - 0.4f * f)); }
    addTube(m, pts, rr, 10, 0, true);
    for (int i = 0; i < 5; i++) { float f = rng.r(0.3f, 0.95f); V3 s = mix(pts[0], pts[8], f); V3 d = normalize(V3(rng.r(-0.3f, 0.3f), rng.r(0.3f, 1), rng.r(-1, 1))); float l = rng.r(0.3f, 1.2f); addTube(m, {s, s + d * l}, {0.04f, 0.012f}, 5, 0, true); }
    return {m};
}

// ------------------------------------------------------------------ world assembly
struct World {
    Road road; Terrain terrain; int birdBody = -1, birdWing = -1;
    void build(Scene& sc, bool quick) {
        double t0 = omp_get_wtime();
        road.build(); terrain.road = &road;
        // --- road ribbon
        {
            const int chunk = 400;
            for (int c0 = 0; c0 < road.n - 1; c0 += chunk) {
                Mesh m; m.mat = M_ROAD; int c1 = std::min(road.n - 1, c0 + chunk);
                const int NX = 12;
                for (int i = c0; i <= c1; i++) { float th = road.th[i]; V3 right(std::cos(th), 0, -std::sin(th)); float s = road.s0 + i * road.ds;
                    V3 tang = normalize(road.p[std::min(i + 1, road.n - 1)] - road.p[std::max(i - 1, 0)]); V3 up = normalize(cross(tang, right));
                    for (int k = 0; k <= NX; k++) { float d = -3.6f + 7.2f * k / NX; float crown = -0.018f * std::fabs(d); m.add(road.p[i] + right * d + V3(0, crown, 0), up, d, s); } }
                for (int i = 0; i < c1 - c0; i++) for (int k = 0; k < NX; k++) { uint32_t a = i * (NX + 1) + k; m.quad(a, a + 1, a + NX + 2, a + NX + 1); }
                int id = sc.addModel({m}); sc.world.push_back({id, xfIdentity(), 1});
            }
        }
        // --- roadside furniture: guardrail on the lake side, delineator posts, a curve sign
        {
            Mesh rail; rail.mat = M_STEEL; const float gs0 = 188, gs1 = 505, gd = -4.5f;
            const float prof[8][2] = {{0.0f, 0.45f}, {0.045f, 0.49f}, {0.045f, 0.555f}, {0.0f, 0.595f}, {0.0f, 0.615f}, {0.045f, 0.655f}, {0.045f, 0.72f}, {0.0f, 0.76f}};
            int nseg = (int)(gs1 - gs0);
            Mesh rail2; rail2.mat = M_STEEL; Mesh posts; posts.mat = M_STEEL;
            { // ribbon again, cleanly
                for (int i = 0; i <= nseg; i++) { float sgs = gs0 + i; V3 c = road.pos(sgs); float th = road.heading(sgs); V3 right(std::cos(th), 0, -std::sin(th)); V3 fw(std::sin(th), 0, std::cos(th));
                    V3 gp = c + right * gd; float gy = terrain.height(gp.x, gp.z); float endf = std::min(smoothstep(0, 5, sgs - gs0), smoothstep(0, 5, gs1 - sgs));
                    for (int k = 0; k < 8; k++) { int ka = std::max(k - 1, 0), kb = std::min(k + 1, 7); float dy = prof[kb][1] - prof[ka][1], dx = prof[kb][0] - prof[ka][0]; V3 n = normalize(right * dy + V3(0, -dx, 0));
                        V3 q = gp + right * (prof[k][0] - 0.25f * (1 - endf)); q.y = gy + prof[k][1] * (0.10f + 0.90f * endf) - 0.02f; rail2.add(q, n, sgs, prof[k][1]); }
                    if (i > 0) for (int k = 0; k < 7; k++) { uint32_t a = (i - 1) * 8 + k; rail2.quad(a, a + 1, a + 9, a + 8); }
                    if (i % 2 == 0 && endf > 0.9f) { V3 pc = gp - right * 0.075f; pc.y = gy; addBox(posts, pc + V3(0, 0.22f, 0), right * 0.05f, V3(0, 0.50f, 0), fw * 0.04f); addBox(posts, pc + right * 0.055f + V3(0, 0.60f, 0), right * 0.02f, V3(0, 0.13f, 0), fw * 0.07f); }
                } }
            int id = sc.addModel({rail2, posts}); sc.world.push_back({id, xfIdentity(), 1});
            // delineators
            Mesh post; post.mat = M_POST; addBoxA(post, V3(-0.055f, -0.2f, -0.012f), V3(0.055f, 1.12f, 0.012f)); int pid = sc.addModel({post});
            for (float sp = -60; sp < 1000; sp += 36) for (int side = -1; side <= 1; side += 2) { if (side < 0 && sp > gs0 - 10 && sp < gs1 + 10) continue;
                V3 c = road.pos(sp); float th = road.heading(sp); V3 right(std::cos(th), 0, -std::sin(th)); V3 q = c + right * (side * 4.25f); q.y = terrain.height(q.x, q.z);
                RNG rr((uint64_t)(sp * 7 + side + 1000)); sc.world.push_back({pid, xfTRS(q, th + (side > 0 ? 0.0f : PI) + rr.r(-0.1f, 0.1f), 1.0f, V3(rr.r(-0.04f, 0.04f), 1, rr.r(-0.04f, 0.04f))), 1}); }
            // curve warning sign
            Mesh pole; pole.mat = M_STEEL; addTube(pole, {V3(0, -0.3f, 0), V3(0, 2.45f, 0)}, {0.03f, 0.03f}, 8, 0, true);
            Mesh plate; plate.mat = M_SIGN; { V3 n(0, 0, -1); float hsz = 0.45f; V3 c(0, 2.0f, -0.035f);
                plate.add(c + V3(0, -hsz, 0), n, 0.5f, 0); plate.add(c + V3(hsz, 0, 0), n, 1, 0.5f); plate.add(c + V3(0, hsz, 0), n, 0.5f, 1); plate.add(c + V3(-hsz, 0, 0), n, 0, 0.5f); plate.quad(0, 1, 2, 3); }
            int sid = sc.addModel({pole, plate});
            for (float sp : {118.0f, 500.0f}) { V3 c = road.pos(sp); float th = road.heading(sp); V3 right(std::cos(th), 0, -std::sin(th)); V3 q = c + right * 5.0f; q.y = terrain.height(q.x, q.z); sc.world.push_back({sid, xfTRS(q, th, 1.0f), 1}); }
        }
        // --- near terrain tiles
        float minx = 1e9f, maxx = -1e9f, minz = 1e9f, maxz = -1e9f;
        for (auto& p : road.p) { minx = std::min(minx, p.x); maxx = std::max(maxx, p.x); minz = std::min(minz, p.z); maxz = std::max(maxz, p.z); }
        const float TS = 64.0f; const float NEAR_R = quick ? 500.0f : 900.0f;
        int tx0 = (int)std::floor((minx - NEAR_R) / TS), tx1 = (int)std::ceil((maxx + NEAR_R) / TS), tz0 = (int)std::floor((minz - NEAR_R) / TS), tz1 = (int)std::ceil((maxz + NEAR_R) / TS);
        struct TileJob { int tx, tz; float step; }; std::vector<TileJob> jobs;
        for (int tz = tz0; tz < tz1; tz++) for (int tx = tx0; tx < tx1; tx++) { float cx = (tx + 0.5f) * TS, cz = (tz + 0.5f) * TS; float d, s; road.nearest(cx, cz, d, s, 8); float ad = std::fabs(d);
            if (ad > NEAR_R + TS) continue; bool active = s > -120 && s < 900;
            float step = (ad < 75 && active) ? 0.4f : (ad < 75 ? 1.0f : (ad < 240 ? 2.0f : 4.0f)); if (quick && step < 1) step = 1.0f; jobs.push_back({tx, tz, step}); }
        std::vector<Mesh> tiles(jobs.size());
        #pragma omp parallel for schedule(dynamic)
        for (int j = 0; j < (int)jobs.size(); j++) {
            auto& J = jobs[j]; int n = (int)std::round(TS / J.step); int W = n + 3; std::vector<float> H(W * W), D(W * W), S(W * W);
            for (int iz = 0; iz < W; iz++) for (int ix = 0; ix < W; ix++) { float x = J.tx * TS + (ix - 1) * J.step, z = J.tz * TS + (iz - 1) * J.step; H[iz * W + ix] = terrain.height(x, z, &D[iz * W + ix], &S[iz * W + ix]); }
            Mesh& m = tiles[j]; m.mat = M_GROUND;
            for (int iz = 1; iz <= n + 1; iz++) for (int ix = 1; ix <= n + 1; ix++) { float x = J.tx * TS + (ix - 1) * J.step, z = J.tz * TS + (iz - 1) * J.step;
                V3 nrm = normalize(V3(H[iz * W + ix - 1] - H[iz * W + ix + 1], 2 * J.step, H[(iz - 1) * W + ix] - H[(iz + 1) * W + ix]));
                m.add(V3(x, H[iz * W + ix], z), nrm, D[iz * W + ix], S[iz * W + ix]); }
            for (int iz = 0; iz < n; iz++) for (int ix = 0; ix < n; ix++) { uint32_t a = iz * (n + 1) + ix; m.quad(a, a + n + 1, a + n + 2, a + 1); }
            // skirts
            auto skirt = [&](uint32_t a, uint32_t b) { Vert va = m.v[a], vb = m.v[b]; va.py -= 2.5f * J.step; vb.py -= 2.5f * J.step; uint32_t c = (uint32_t)m.v.size(); m.v.push_back(va); m.v.push_back(vb); m.quad(a, b, c + 1, c); };
            for (int k = 0; k < n; k++) { skirt(k, k + 1); skirt(n * (n + 1) + k, n * (n + 1) + k + 1); skirt(k * (n + 1), (k + 1) * (n + 1)); skirt(k * (n + 1) + n, (k + 1) * (n + 1) + n); }
        }
        for (auto& m : tiles) { int id = sc.addModel({m}); sc.world.push_back({id, xfIdentity(), 1}); }
        tiles.clear(); tiles.shrink_to_fit();
        fprintf(stderr, "near terrain: %zu tiles, %.1fs\n", jobs.size(), omp_get_wtime() - t0);
        // --- far terrain
        {
            const float FS = quick ? 120.0f : 32.0f; const float fx0 = -24000, fx1 = 20000, fz0 = -12000, fz1 = 32000; int nx = (int)((fx1 - fx0) / FS), nz = (int)((fz1 - fz0) / FS);
            int W = nx + 3; std::vector<float> H((size_t)W * (nz + 3)), D((size_t)W * (nz + 3));
            #pragma omp parallel for schedule(dynamic, 8)
            for (int iz = 0; iz < nz + 3; iz++) for (int ix = 0; ix < W; ix++) { float x = fx0 + (ix - 1) * FS, z = fz0 + (iz - 1) * FS; float d, s;
                if (std::fabs(x) > 3500 || z < -3000 || z > 4500) { H[(size_t)iz * W + ix] = macroH(x, z); D[(size_t)iz * W + ix] = 1e5f; }
                else { H[(size_t)iz * W + ix] = terrain.height(x, z, &d, &s, 16); D[(size_t)iz * W + ix] = d; } }
            const int CH = 8; int cw = (nx + CH - 1) / CH, chh = (nz + CH - 1) / CH;
            for (int cz = 0; cz < CH; cz++) for (int cx = 0; cx < CH; cx++) {
                Mesh m; m.mat = M_FAR; int x0 = cx * cw, x1 = std::min(nx, x0 + cw), z0 = cz * chh, z1 = std::min(nz, z0 + chh); if (x1 <= x0 || z1 <= z0) continue; int ww = x1 - x0 + 1;
                for (int iz = z0; iz <= z1; iz++) for (int ix = x0; ix <= x1; ix++) { size_t o = (size_t)(iz + 1) * W + ix + 1; V3 nrm = normalize(V3(H[o - 1] - H[o + 1], 2 * FS, H[o - W] - H[o + W])); m.add(V3(fx0 + ix * FS, H[o], fz0 + iz * FS), nrm, D[o], 0); }
                for (int iz = z0; iz < z1; iz++) for (int ix = x0; ix < x1; ix++) { uint32_t a = (iz - z0) * ww + (ix - x0);
                    auto in = [&](int qx, int qz) { return std::fabs(D[(size_t)(qz + 1) * W + qx + 1]) < NEAR_R - 90; };
                    if (in(ix, iz) && in(ix + 1, iz) && in(ix, iz + 1) && in(ix + 1, iz + 1)) continue;
                    m.quad(a, a + ww, a + ww + 1, a + 1); }
                if (m.idx.empty()) continue;
                int id = sc.addModel({m}); sc.world.push_back({id, xfIdentity(), 1});
            }
            // lake
            Mesh w; w.mat = M_WATER; float L = 40000; w.add(V3(-L, LAKE_Y, -L), V3(0, 1, 0)); w.add(V3(L, LAKE_Y, -L), V3(0, 1, 0)); w.add(V3(L, LAKE_Y, L), V3(0, 1, 0)); w.add(V3(-L, LAKE_Y, L), V3(0, 1, 0)); w.quad(0, 1, 2, 3);
            int id = sc.addModel({w}); sc.world.push_back({id, xfIdentity(), 1});
        }
        fprintf(stderr, "far terrain done %.1fs\n", omp_get_wtime() - t0);
        // --- vegetation models
        std::vector<int> pines, spruces, aspens, snags, bushes, grasses, rocks, logs; int leafModel;
        { Mesh lf; lf.mat = M_ASPENLEAF; addLeaf(lf, V3(0, 0, 0), V3(0, 1, 0), V3(1, 0, 0), 0.075f, 0.5f); leafModel = sc.addModel({lf}); }
        {
            struct Job { int kind; uint64_t seed; float a; }; std::vector<Job> tj;
            int NP = quick ? 2 : 6, NS = quick ? 2 : 5, NA = quick ? 1 : 4;
            for (int i = 0; i < NP; i++) tj.push_back({0, (uint64_t)100 + i, 24.0f + 3.2f * i});
            for (int i = 0; i < NS; i++) tj.push_back({1, (uint64_t)200 + i, 11.0f + 3.5f * i});
            for (int i = 0; i < NA; i++) tj.push_back({2, (uint64_t)300 + i, 9.0f + 2.2f * i});
            for (int i = 0; i < 2; i++) tj.push_back({3, (uint64_t)400 + i, 14.0f + 6 * i});
            for (int i = 0; i < 3; i++) tj.push_back({4, (uint64_t)500 + i, 0.6f + 0.25f * i});
            for (int i = 0; i < 6; i++) tj.push_back({5, (uint64_t)600 + i, (float)i});
            for (int i = 0; i < 4; i++) tj.push_back({6, (uint64_t)700 + i, 0});
            for (int i = 0; i < 2; i++) tj.push_back({7, (uint64_t)800 + i, 0});
            std::vector<std::vector<Mesh>> res(tj.size());
            #pragma omp parallel for schedule(dynamic)
            for (int i = 0; i < (int)tj.size(); i++) { auto& j = tj[i];
                switch (j.kind) { case 0: res[i] = makePine(j.seed, j.a); break; case 1: res[i] = makeSpruce(j.seed, j.a); break; case 2: res[i] = makeAspen(j.seed, j.a); break; case 3: res[i] = makeSnag(j.seed, j.a); break;
                    case 4: res[i] = makeBush(j.seed, j.a); break;
                    case 5: { int v = (int)j.a; if (v == 0) res[i] = makeGrass(j.seed, 0.55f, 260, 0.18f, 0.42f, 0.0f); else if (v == 1) res[i] = makeGrass(j.seed, 0.5f, 200, 0.3f, 0.75f, 0.35f); else if (v == 2) res[i] = makeGrass(j.seed, 0.6f, 180, 0.25f, 0.6f, 0.15f, 0.0f);
                              else if (v == 3) res[i] = makeGrass(j.seed, 0.35f, 90, 0.5f, 1.05f, 0.7f); else if (v == 4) res[i] = makeGrass(j.seed, 0.6f, 300, 0.08f, 0.2f, 0.0f); else res[i] = makeGrass(j.seed, 0.5f, 150, 0.25f, 0.5f, 0.1f, 0.22f); } break;
                    case 6: res[i] = makeRock(j.seed); break; case 7: res[i] = makeLog(j.seed); break; } }
            for (int i = 0; i < (int)tj.size(); i++) { int id = sc.addModel(res[i]); size_t nt = 0; for (auto& m : res[i]) nt += m.idx.size() / 3;
                switch (tj[i].kind) { case 0: pines.push_back(id); break; case 1: spruces.push_back(id); break; case 2: aspens.push_back(id); break; case 3: snags.push_back(id); break; case 4: bushes.push_back(id); break; case 5: grasses.push_back(id); break; case 6: rocks.push_back(id); break; case 7: logs.push_back(id); break; }
                if (tj[i].kind < 3) fprintf(stderr, "  tree kind %d: %zu tris\n", tj[i].kind, nt); }
        }
        fprintf(stderr, "veg models done %.1fs\n", omp_get_wtime() - t0);
        // --- placement
        float bx0 = minx - 1500, bx1 = maxx + 1500, bz0 = minz - 600, bz1 = maxz + 1500;
        {   // trees on a jittered grid
            const float G = 6.5f; int gx = (int)((bx1 - bx0) / G), gz = (int)((bz1 - bz0) / G);
            std::vector<std::vector<Scene::Inst>> rows(gz);
            #pragma omp parallel for schedule(dynamic, 4)
            for (int iz = 0; iz < gz; iz++) { RNG rng(9000 + iz);
                for (int ix = 0; ix < gx; ix++) {
                    float x = bx0 + (ix + rng.f()) * G, z = bz0 + (iz + rng.f()) * G; float r1 = rng.f(), r2 = rng.f(), r3 = rng.f(), r4 = rng.f(), r5 = rng.f();
                    float dens = smoothstep(0.34f, 0.62f, vnoise(x / 110 + 5, z / 110 + 9) * 0.65f + vnoise(x / 37, z / 37) * 0.35f);
                    float p = 0.05f + 0.30f * dens;
                    if (r1 > p + 0.25f) continue;
                    float d, s; float y = terrain.height(x, z, &d, &s, 8); float ad = std::fabs(d);
                    if (ad < 6.8f || ad > (quick ? 420.0f : 1450.0f)) continue; if (y < LAKE_Y + 1.5f) continue;
                    // vista opening on the left (downhill) side
                    float vista = smoothstep(180, 250, s) * (1 - smoothstep(430, 520, s)) + smoothstep(585, 640, s) * (1 - smoothstep(760, 840, s));
                    if (d < 0) p *= mixf(1.0f, 0.10f, vista * (1 - smoothstep(260, 520, ad)));
                    p *= mixf(0.55f, 1.0f, smoothstep(7, 30, ad));
                    if (ad > 500) p *= 1.6f;
                    if (r1 > p) continue;
                    float asp = smoothstep(0.60f, 0.72f, vnoise(x / 55 + 40, z / 55 + 3)) ; float spr = smoothstep(0.5f, 0.7f, vnoise(x / 140 + 11, z / 140 + 70));
                    int model; float scale = mixf(0.78f, 1.22f, r3); float sy = mixf(0.9f, 1.12f, r4);
                    if (r2 < 0.03f) model = snags[(int)(r5 * snags.size())];
                    else if (r2 < 0.03f + 0.75f * asp && ad < 400) { model = aspens[(int)(r5 * aspens.size())]; }
                    else if (r2 < 0.2f + 0.5f * spr) model = spruces[(int)(r5 * spruces.size())];
                    else model = pines[(int)(r5 * pines.size())];
                    V3 up = normalize(V3(rng.r(-0.035f, 0.035f), 1, rng.r(-0.035f, 0.035f)));
                    rows[iz].push_back({model, xfTRS(V3(x, y - 0.1f, z), rng.r(0, 2 * PI), scale, up, sy), 1});
                    bool isAspen = false; for (int am : aspens) if (am == model) isAspen = true;
                    if (isAspen && ad < 45 && s > -20 && s < 760) {   // shed leaves: on the ground around the tree and a few in the air
                        int nl = quick ? 40 : 260;
                        for (int q = 0; q < nl; q++) { float a2 = rng.r(0, 2 * PI), rr = 6.5f * std::sqrt(rng.f()) + 0.3f; float lx = x + std::cos(a2) * rr - 1.5f, lz = z + std::sin(a2) * rr; float ld, ls; float ly = terrain.height(lx, lz, &ld, &ls, 8);
                            if (std::fabs(ld) < 3.6f) ly = Road::elev(ls) - 0.018f * std::fabs(ld) + 0.004f; else ly += 0.012f;
                            rows[iz].push_back({leafModel, xfTRS(V3(lx, ly, lz), rng.r(0, 2 * PI), rng.r(0.7f, 1.2f), normalize(V3(rng.r(-0.25f, 0.25f), 1, rng.r(-0.25f, 0.25f)))), 1}); }
                        for (int q = 0; q < 14; q++) { float a2 = rng.r(0, 2 * PI), rr = rng.r(0.5f, 6.0f); float lx = x + std::cos(a2) * rr - 2.0f, lz = z + std::sin(a2) * rr; float ly = terrain.height(lx, lz, nullptr, nullptr, 8) + rng.r(0.3f, 9.0f * scale);
                            rows[iz].push_back({leafModel, xfTRS(V3(lx, ly, lz), rng.r(0, 2 * PI), rng.r(0.8f, 1.2f), rng.sphere()), 1}); }
                    }
                } }
            size_t nt = 0; for (auto& r : rows) { nt += r.size(); sc.world.insert(sc.world.end(), r.begin(), r.end()); }
            fprintf(stderr, "trees: %zu\n", nt);
        }
        {   // understory: grass, bushes, saplings, rocks, logs
            const float G = quick ? 1.6f : 0.8f; int gx = (int)((bx1 - bx0) / G), gz = (int)((bz1 - bz0) / G);
            std::vector<std::vector<Scene::Inst>> rows(gz);
            #pragma omp parallel for schedule(dynamic, 16)
            for (int iz = 0; iz < gz; iz++) { RNG rng(50000 + iz);
                for (int ix = 0; ix < gx; ix++) {
                    float x = bx0 + (ix + rng.f()) * G, z = bz0 + (iz + rng.f()) * G; float r1 = rng.f(), r2 = rng.f(), r3 = rng.f(), r4 = rng.f();
                    // cheap reject by distance to road using coarse test
                    float d, s; road.nearest(x, z, d, s, 16); float ad = std::fabs(d);
                    if (ad < 4.0f || ad > 260 || s < -150 || s > 1000) continue;
                    float keep = ad < 28 ? 1.0f : (ad < 70 ? 0.42f : (ad < 130 ? 0.12f : 0.035f));
                    if (r1 > keep) continue;
                    float y = terrain.height(x, z); if (y < LAKE_Y + 0.3f) continue;
                    float patch = vnoise(x / 13 + 3, z / 13 + 8) * 0.6f + vnoise(x / 4.1f, z / 4.1f) * 0.4f;
                    float sizeBoost = ad < 28 ? 1.0f : (ad < 70 ? 1.5f : (ad < 130 ? 2.2f : 3.2f));
                    int model; float scale = rng.r(0.8f, 1.3f); V3 up(rng.r(-0.1f, 0.1f), 1, rng.r(-0.1f, 0.1f));
                    if (r2 < 0.0025f) { model = rocks[(int)(r3 * rocks.size())]; scale = rng.r(0.15f, 0.9f) * (r4 < 0.1f ? 2.2f : 1.0f); if (ad < 6 + scale) continue; y -= 0.25f * scale; up = normalize(V3(rng.r(-0.4f, 0.4f), 1, rng.r(-0.4f, 0.4f))); }
                    else if (r2 < 0.0032f && ad > 9) { model = logs[(int)(r3 * logs.size())]; scale = rng.r(0.8f, 1.2f); up = V3(0, 1, 0); }
                    else if (r2 < 0.012f && ad > 6.5f) { model = bushes[(int)(r3 * bushes.size())]; scale = rng.r(0.7f, 1.6f); }
                    else if (r2 < 0.016f && ad > 7.5f) { model = spruces[(int)(r3 * spruces.size())]; scale = rng.r(0.05f, 0.22f); up = V3(0, 1, 0); }
                    else {
                        float edge = smoothstep(4.0f, 5.2f, ad);   // sparse on gravel shoulder
                        if (patch < 0.36f && ad > 9) continue; if (rng.f() > edge) continue;
                        float tall = vnoise(x / 23 + 50, z / 23);
                        int v = ad < 5.6f ? 4 : (r3 < 0.25f ? 0 : (r3 < 0.25f + 0.45f * tall ? 1 : (r3 < 0.85f ? 2 : (r3 < 0.93f ? 3 : 5))));
                        model = grasses[v]; scale *= sizeBoost; }
                    rows[iz].push_back({model, xfTRS(V3(x, y, z), rng.r(0, 2 * PI), scale, up), 1});
                } }
            size_t nt = 0; for (auto& r : rows) { nt += r.size(); sc.world.insert(sc.world.end(), r.begin(), r.end()); }
            fprintf(stderr, "understory: %zu\n", nt);
        }
        {   // bird parts (animated per frame by the renderer)
            Mesh b; b.mat = M_BIRD; std::vector<V3> pts; std::vector<float> rr; for (int k = 0; k <= 6; k++) { float f = k / 6.0f; pts.push_back(V3(0, 0.02f * std::sin(f * 3.0f), -0.38f + 0.85f * f)); rr.push_back(0.012f + 0.075f * std::sin(PI * std::pow(f, 0.8f)) * (f > 0.7f ? 0.55f : 1.0f)); }
            addTube(b, pts, rr, 6, 0, true); birdBody = sc.addModel({b});
            Mesh w; w.mat = M_BIRD; V3 n(0, 1, 0);   // right wing along +X, root at origin
            uint32_t i0 = w.add(V3(0, 0, 0.16f), n), i1 = w.add(V3(0, 0, -0.14f), n), i2 = w.add(V3(0.42f, 0, -0.12f), n), i3 = w.add(V3(0.45f, 0, 0.13f), n), i4 = w.add(V3(0.80f, 0, -0.16f), n), i5 = w.add(V3(0.74f, 0, 0.04f), n);
            w.quad(i0, i1, i2, i3); w.quad(i3, i2, i4, i5); birdWing = sc.addModel({w});
        }
        {   // floating motes (seed fluff, insects) that light up in the low sun
            Mesh mo; mo.mat = M_MOTE; V3 o[6] = {V3(1, 0, 0), V3(-1, 0, 0), V3(0, 1, 0), V3(0, -1, 0), V3(0, 0, 1), V3(0, 0, -1)}; for (int i = 0; i < 6; i++) mo.add(o[i], o[i]);
            int f8[8][3] = {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4}, {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}}; for (auto& t : f8) mo.tri(t[0], t[1], t[2]);
            int mid = sc.addModel({mo}); RNG rng(777); int nm = quick ? 2000 : 9000;
            for (int i = 0; i < nm; i++) { float sp = rng.r(-10, 700); float dd = rng.r(-9, 9); V3 c = road.pos(sp); float th = road.heading(sp); V3 right(std::cos(th), 0, -std::sin(th)); V3 q = c + right * dd; float gy = std::fabs(dd) < 4.3f ? c.y : terrain.height(q.x, q.z);
                q.y = gy + 0.3f + 4.5f * std::pow(rng.f(), 1.6f); float szm = rng.r(0.0025f, 0.007f); sc.world.push_back({mid, xfTRS(q, rng.r(0, 6.28f), szm, normalize(rng.sphere() + V3(0, 1.2f, 0))), 1}); }
        }
        fprintf(stderr, "world built %.1fs: %zu verts, %zu tris, %zu inst\n", omp_get_wtime() - t0, sc.verts.size(), sc.idx.size() / 3, sc.world.size());
    }
};
