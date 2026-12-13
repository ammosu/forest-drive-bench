// Baked sunset sky: single-scattering atmosphere + procedural cloud layers -> equirect-ish HDR map.
#pragma once
#include "mathx.h"
#include <omp.h>
#include <immintrin.h>

static inline uint16_t f2h(float f) { return (uint16_t)_cvtss_sh(f, 0); }
static inline float h2f(uint16_t h) { return _cvtsh_ss(h); }

struct Sky {
    int W = 8192, H = 2048; std::vector<uint16_t> data;   // RGBA16F
    V3 sunDir, sunE /*irradiance colour at ground*/, ambient /*mean sky radiance*/, horizonCol;
    static constexpr float EL_MIN = -0.14f;
    static float vToEl(float v) { return EL_MIN + (PI * 0.5f - EL_MIN) * v * v; }

    static constexpr double Rg = 6360e3, Rt = 6440e3;
    static bool sphere(double ox, double oy, double oz, V3 d, double R, double& t0, double& t1) {
        double b = ox * d.x + oy * d.y + oz * d.z, c = ox * ox + oy * oy + oz * oz - R * R, disc = b * b - c; if (disc < 0) return false; double sd = std::sqrt(disc); t0 = -b - sd; t1 = -b + sd; return true;
    }
    static void dens(double h, double& dr, double& dm, double& doz) { dr = std::exp(-h / 8000.0); dm = std::exp(-h / 1300.0); doz = std::max(0.0, 1.0 - std::fabs(h - 25000.0) / 15000.0); }
    V3 betaR = V3(5.8e-6f, 13.5e-6f, 33.1e-6f), betaO = V3(0.65e-6f, 1.881e-6f, 0.085e-6f); float betaM = 9e-6f; float I0 = 22.0f;
    V3 transmittance(V3 o, V3 d, int steps = 24) const {
        double t0, t1; if (!sphere(o.x, o.y + Rg, o.z, d, Rt, t0, t1)) return V3(1, 1, 1);
        double g0, g1; if (sphere(o.x, o.y + Rg, o.z, d, Rg - 500, g0, g1) && g0 > 0) return V3(0, 0, 0);
        double dt = t1 / steps, oR = 0, oM = 0, oO = 0;
        for (int i = 0; i < steps; i++) { double t = (i + 0.5) * dt; double px = o.x + d.x * t, py = o.y + Rg + d.y * t, pz = o.z + d.z * t; double h = std::sqrt(px * px + py * py + pz * pz) - Rg; double dr, dm, doz; dens(h, dr, dm, doz); oR += dr * dt; oM += dm * dt; oO += doz * dt; }
        return V3(std::exp(-(betaR.x * oR + betaM * 1.1 * oM + betaO.x * oO)), std::exp(-(betaR.y * oR + betaM * 1.1 * oM + betaO.y * oO)), std::exp(-(betaR.z * oR + betaM * 1.1 * oM + betaO.z * oO)));
    }
    V3 scatter(V3 d) const {
        V3 o(0, 300, 0); double t0, t1; sphere(o.x, o.y + Rg, o.z, d, Rt, t0, t1); double tmax = t1;
        double g0, g1; if (sphere(o.x, o.y + Rg, o.z, d, Rg, g0, g1) && g0 > 0) tmax = g0;
        const int N = 48; double oR = 0, oM = 0, oO = 0; V3 sumR, sumM;
        // exponential step distribution for better near-horizon accuracy
        double prev = 0;
        for (int i = 0; i < N; i++) { double f = (i + 1.0) / N; double tn = tmax * f * f; double dt = tn - prev; double t = prev + dt * 0.5; prev = tn;
            V3 p(o.x + d.x * (float)t, o.y + d.y * (float)t, o.z + d.z * (float)t); double px = p.x, py = p.y + Rg, pz = p.z; double h = std::sqrt(px * px + py * py + pz * pz) - Rg;
            double dr, dm, doz; dens(h, dr, dm, doz); oR += dr * dt; oM += dm * dt; oO += doz * dt;
            V3 Ts = transmittance(p, sunDir, 10);
            V3 Tv(std::exp(-(betaR.x * oR + betaM * 1.1 * oM + betaO.x * oO)), std::exp(-(betaR.y * oR + betaM * 1.1 * oM + betaO.y * oO)), std::exp(-(betaR.z * oR + betaM * 1.1 * oM + betaO.z * oO)));
            // crude multiple scattering: a bit of isotropic bluish fill that survives in earth shadow
            V3 ms = V3(0.035f, 0.05f, 0.085f) * (float)std::exp(-h / 12000.0) * 0.55f;
            sumR += (Ts + ms) * Tv * (float)(dr * dt); sumM += Ts * Tv * (float)(dm * dt); }
        float mu = dot(d, sunDir); float pr = 3.0f / (16 * PI) * (1 + mu * mu); float g = 0.78f; float pm = 3.0f / (8 * PI) * ((1 - g * g) * (1 + mu * mu)) / ((2 + g * g) * std::pow(1 + g * g - 2 * g * mu, 1.5f));
        return (sumR * betaR * pr + sumM * (betaM * pm)) * I0;
    }
    static float cnoise(float x, float y, int oct) { return fbm2(x, y, oct) * 0.5f + 0.5f; }
    void bake(V3 sun) {
        sunDir = normalize(sun); double t0 = omp_get_wtime();
        sunE = transmittance(V3(0, 300, 0), sunDir, 64) * I0;
        // low-res clear sky
        const int LW = 1024, LH = 384; std::vector<V3> low(LW * LH);
        #pragma omp parallel for schedule(dynamic, 4)
        for (int y = 0; y < LH; y++) for (int x = 0; x < LW; x++) { float el = vToEl((y + 0.5f) / LH), az = (x + 0.5f) / LW * 2 * PI; V3 d(std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el)); low[y * LW + x] = scatter(d); }
        auto lowAt = [&](float u, float v) { float fx = u * LW - 0.5f, fy = clampf(v * LH - 0.5f, 0, LH - 1.001f); int x0 = (int)std::floor(fx); float tx = fx - x0; int y0 = (int)fy; float ty = fy - y0; int xa = ((x0 % LW) + LW) % LW, xb = (xa + 1) % LW;
            return mix(mix(low[y0 * LW + xa], low[y0 * LW + xb], tx), mix(low[(y0 + 1) * LW + xa], low[(y0 + 1) * LW + xb], tx), ty); };
        data.resize((size_t)W * H * 4);
        float sunAz = std::atan2(sunDir.x, sunDir.z);
        V3 sunXZ = normalize(V3(sunDir.x, 0, sunDir.z));
        V3 sunCloud = V3(std::pow(sunE.x / I0, 0.55f), std::pow(sunE.y / I0, 0.62f), std::pow(sunE.z / I0, 0.72f)) * I0;   // light on cloud bases: less attenuated than at ground
        V3 zen = lowAt(0.25f, 0.8f);
        double ax = 0, ay = 0, az_ = 0, aw = 0;
        #pragma omp parallel for schedule(dynamic, 8) reduction(+:ax, ay, az_, aw)
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            float v = (y + 0.5f) / H, u = (x + 0.5f) / W; float el = vToEl(v), az = u * 2 * PI; V3 d(std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el));
            V3 c = lowAt(u, v);
            if (el > 0.004f) {
                float mu = dot(d, sunDir);
                // layers far -> near
                struct Layer { float h, scale, cov, soft, k, stretch; int oct; float seed; };
                const Layer layers[3] = {{10500, 1.0f / 9000, 0.50f, 0.30f, 0.55f, 3.2f, 6, 3.7f}, {6500, 1.0f / 14000, 0.47f, 0.20f, 2.4f, 2.2f, 7, 21.9f}, {4300, 1.0f / 6000, 0.57f, 0.14f, 2.8f, 1.6f, 7, 11.3f}};
                for (int li = 0; li < 3; li++) { const Layer& L = layers[li];
                    double a0, a1; sphere(0, Rg + 300, 0, d, Rg + L.h, a0, a1); float t = (float)a1; V3 p = d * t;
                    // rotate so streaks run roughly toward the sun azimuth
                    float cs = std::cos(sunAz + 0.5f), sn = std::sin(sunAz + 0.5f); float qx = (p.x * cs - p.z * sn) * L.scale / L.stretch, qz = (p.x * sn + p.z * cs) * L.scale;
                    auto cov = [&](float ox, float oz) { float wx = cnoise(qx * 0.7f + ox + L.seed, qz * 0.7f + oz, 3); float n = cnoise(qx + ox + 2.3f * wx + L.seed * 2, qz + oz + 1.7f * wx + L.seed, L.oct);
                        float big = cnoise(qx * 0.21f + ox * 0.21f + L.seed * 5, qz * 0.21f + oz * 0.21f, 3); return smoothstep(L.cov, L.cov + L.soft, n * 0.72f + big * 0.42f); };
                    float cv = cov(0, 0); if (cv <= 0.001f) continue;
                    // offsets toward sun in noise space
                    float sx = (sunXZ.x * cs - sunXZ.z * sn) / L.stretch, sz = (sunXZ.x * sn + sunXZ.z * cs);
                    float occ = cov(sx * 0.12f, sz * 0.12f) * 0.5f + cov(sx * 0.3f, sz * 0.3f) * 0.3f + cov(sx * 0.65f, sz * 0.65f) * 0.2f;
                    float clear = 0.30f + 0.70f * smoothstep(0.998f, 0.80f, mu);   // thin out right around the sun
                    float tau = cv * L.k * clear / std::max(d.y + 0.12f, 0.12f) * 0.42f; float alpha = 1 - std::exp(-tau);
                    float g = 0.55f; float hg = (1 - g * g) / std::pow(1 + g * g - 2 * g * mu, 1.5f) * 0.25f;
                    float shade = std::exp(-occ * L.k * 1.5f);
                    float thin = std::exp(-tau * 1.2f);
                    float away = clampf(0.5f - 0.5f * mu, 0, 1); float sl = (sunCloud.x + sunCloud.y + sunCloud.z) / 3.0f;
                    V3 warm = mix(sunCloud * V3(1.10f, 0.92f, 0.78f), V3(1.50f, 0.46f, 0.40f) * sl, 0.30f + 0.62f * away);   // pinker away from the sun
                    V3 lit = warm * (0.175f * mixf(shade, 1.0f, 0.06f) + 0.12f * hg * mixf(shade, 1.0f, thin * 0.6f) * thin);
                    V3 amb = zen * 0.42f + V3(0.008f, 0.011f, 0.022f);
                    V3 cc = lit + amb * (0.55f + 0.45f * (1 - cv));
                    float fade = std::exp(-t / 110000.0f);
                    c = mix(c, mix(c, cc, fade), alpha);
                }
            }
            size_t o = ((size_t)y * W + x) * 4; data[o] = f2h(c.x); data[o + 1] = f2h(c.y); data[o + 2] = f2h(c.z); data[o + 3] = f2h(1);
            if (el > 0.05f && (x & 7) == 0 && (y & 7) == 0) { float w = std::cos(el) * 2 * v * std::max(d.y, 0.0f); ax += c.x * w; ay += c.y * w; az_ += c.z * w; aw += w; }
        }
        ambient = V3((float)(ax / aw), (float)(ay / aw), (float)(az_ / aw));
        horizonCol = lowAt(0.5f + sunAz / (2 * PI), 0.29f);
        fprintf(stderr, "sky baked %.1fs  sunE=(%.2f %.2f %.2f) ambient=(%.3f %.3f %.3f)\n", omp_get_wtime() - t0, sunE.x, sunE.y, sunE.z, ambient.x, ambient.y, ambient.z);
    }
};
