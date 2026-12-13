// Car interior + hood, in car space: x right, y up, z forward. Driver eye near (-0.37, 1.20, 0).
#pragma once
#include "scene.h"

template <class F> static void addSurf(Mesh& m, int nu, int nv, F f, bool storeUV = true) {
    uint32_t base = (uint32_t)m.v.size(); const float e = 1e-3f;
    for (int j = 0; j <= nv; j++) for (int i = 0; i <= nu; i++) { float u = (float)i / nu, v = (float)j / nv; V3 p = f(u, v);
        V3 du = f(std::min(u + e, 1.0f), v) - f(std::max(u - e, 0.0f), v), dv = f(u, std::min(v + e, 1.0f)) - f(u, std::max(v - e, 0.0f));
        m.add(p, normalize(cross(du, dv)), storeUV ? u : 0, storeUV ? v : 0); }
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) { uint32_t a = base + j * (nu + 1) + i; m.quad(a, a + 1, a + nu + 2, a + nu + 1); }
}
static V3 catmull(const std::vector<V3>& p, float t) {
    int n = (int)p.size(); float f = clampf(t, 0, 0.9999f) * (n - 1); int i = (int)f; float u = f - i;
    V3 p0 = p[std::max(i - 1, 0)], p1 = p[i], p2 = p[std::min(i + 1, n - 1)], p3 = p[std::min(i + 2, n - 1)];
    return 0.5f * ((2.0f * p1) + (p2 - p0) * u + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * (u * u) + (3.0f * p1 - p0 - 3.0f * p2 + p3) * (u * u * u));
}

// rounded (superellipse) flat plate
static void addPlate(Mesh& m, V3 c, V3 ux, V3 uy, V3 n, float hw, float hh, float e) {
    uint32_t b = (uint32_t)m.v.size(); m.add(c, n); const int N = 48;
    for (int i = 0; i < N; i++) { float a = 2 * PI * i / N; float ca = std::cos(a), sa = std::sin(a); float ex = (ca < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(ca), 2.0f / e), ey = (sa < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(sa), 2.0f / e); m.add(c + ux * (ex * hw) + uy * (ey * hh), n); }
    for (int i = 0; i < N; i++) m.tri(b, b + 1 + i, b + 1 + (i + 1) % N);
}
struct CarModels { int body, glass, wheel; V3 wheelC, wheelAxis, wheelE1, wheelE2; };

static V3 glassP(float u, float v) {   // u in [-1,1], v in [0,1]
    float x = u * 0.745f * (1 - 0.07f * v);
    return V3(x, 0.99f + 0.46f * v, 1.02f - 0.62f * v - 0.15f * u * u + 0.03f * std::sin(PI * v));
}
static CarModels buildCar(Scene& sc) {
    CarModels cm;
    Mesh dash, leather, trim, head, paint, mirror, chrome, seat, glassW, glassS, screen;
    dash.mat = M_DASH; leather.mat = M_LEATHER; trim.mat = M_TRIM; head.mat = M_HEADLINER; paint.mat = M_PAINT; mirror.mat = M_MIRROR; chrome.mat = M_CHROME; seat.mat = M_SEAT; glassW.mat = M_WINDSHIELD; glassS.mat = M_SIDEGLASS; screen.mat = M_SCREEN;
    // windshield
    addSurf(glassW, 40, 24, [](float u, float v) { return glassP(u * 2 - 1, v); });
    // dashboard: profile in (z, y) extruded across x
    std::vector<V3> prof = {V3(0, 0.962f, 1.07f), V3(0, 0.985f, 0.93f), V3(0, 0.998f, 0.80f), V3(0, 1.0f, 0.68f), V3(0, 0.985f, 0.615f), V3(0, 0.94f, 0.585f), V3(0, 0.86f, 0.575f), V3(0, 0.72f, 0.60f), V3(0, 0.50f, 0.66f), V3(0, 0.25f, 0.70f)};
    addSurf(dash, 80, 60, [&](float u, float v) { float uu = u * 2 - 1; V3 p = catmull(prof, v); float x = uu * 0.80f;
        float front = 1 - smoothstep(0.0f, 0.45f, v);   // follow the glass curve at the front
        p.z -= 0.15f * uu * uu * front; p.x = x;
        // instrument binnacle hood in front of the driver
        float bx = std::exp(-sq((x + 0.37f) / 0.20f)); float bz = smoothstep(0.86f, 0.68f, p.z) * smoothstep(0.50f, 0.60f, p.z);
        p.y += 0.045f * bx * bz * (v < 0.55f ? 1.0f : 0.0f) * smoothstep(0.55f, 0.42f, v);
        // gentle crown
        p.y += 0.012f * (1 - uu * uu) * front;
        return p; }, true);
    // defroster vent strip + seam
    addBoxA(trim, V3(-0.52f, 0.9905f, 0.88f), V3(0.52f, 0.9955f, 0.92f));
    for (int i = 0; i < 26; i++) { float x = -0.5f + i * 0.04f; addBoxA(dash, V3(x, 0.9905f, 0.88f), V3(x + 0.012f, 0.9975f, 0.92f)); }
    // steering wheel (local: plane XY, axis Z)
    {
        Mesh w; w.mat = M_LEATHER; Mesh wt; wt.mat = M_TRIM; Mesh wc; wc.mat = M_CHROME;
        const float R = 0.186f, r = 0.0165f; int NU = 96, NV = 14;
        addSurf(w, NU, NV, [&](float u, float v) { float a = u * 2 * PI, b = v * 2 * PI; float rr = r * (1 + 0.10f * std::cos(2 * a) * 0); V3 c(std::cos(a), std::sin(a), 0); return c * (R + rr * std::cos(b)) + V3(0, 0, rr * std::sin(b)); }, false);
        // spokes
        float angs[3] = {rad(188), rad(-8), rad(270)};
        for (int k = 0; k < 3; k++) { V3 d(std::cos(angs[k]), std::sin(angs[k]), 0); V3 s = cross(d, V3(0, 0, 1));
            addBox(wt, d * 0.115f + V3(0, 0, 0.012f), d * 0.065f, s * (k == 2 ? 0.02f : 0.026f), V3(0, 0, 0.009f)); }
        // hub
        addSurf(wt, 40, 6, [&](float u, float v) { float a = u * 2 * PI; float rr = 0.072f * std::sin(v * PI * 0.5f + 0.0001f); return V3(std::cos(a) * rr, std::sin(a) * rr - 0.004f, -0.022f * std::cos(v * PI * 0.5f) + 0.03f); }, false);
        addSurf(wt, 40, 2, [&](float u, float v) { float a = u * 2 * PI; return V3(std::cos(a) * 0.072f, std::sin(a) * 0.072f - 0.004f, 0.03f + v * 0.05f); }, false);
        addSurf(wc, 40, 4, [&](float u, float v) { float a = u * 2 * PI, b = v * 2 * PI; return V3(std::cos(a) * (0.022f + 0.003f * std::cos(b)), std::sin(a) * (0.022f + 0.003f * std::cos(b)) - 0.004f, 0.006f + 0.003f * std::sin(b)); }, false);
        cm.wheel = sc.addModel({w, wt, wc});
        cm.wheelC = V3(-0.37f, 0.925f, 0.43f); cm.wheelAxis = normalize(V3(0, 0.40f, -0.92f)); cm.wheelE1 = V3(1, 0, 0); cm.wheelE2 = normalize(cross(cm.wheelE1, cm.wheelAxis)); if (cm.wheelE2.y < 0) cm.wheelE2 = -cm.wheelE2;
    }
    // steering column + stalks
    { V3 c = V3(-0.37f, 0.925f, 0.43f), a = normalize(V3(0, 0.40f, -0.92f)); addTube(trim, {c - a * 0.02f, c - a * 0.33f}, {0.052f, 0.06f}, 16, 0, false);
      V3 sc0 = c - a * 0.09f; addTube(trim, {sc0, sc0 + V3(-0.17f, 0.02f, 0.01f)}, {0.011f, 0.009f}, 8, 0, true); addTube(trim, {sc0, sc0 + V3(0.17f, 0.02f, 0.01f)}, {0.011f, 0.009f}, 8, 0, true); }
    // A-pillars, header, roof
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        std::vector<V3> pts; std::vector<float> rr;
        for (int k = 0; k <= 10; k++) { float v = -0.06f + 1.1f * k / 10.0f; V3 p = glassP((float)sgn * 1.0f, v); p.x += sgn * 0.035f; p.z -= 0.03f; pts.push_back(p); rr.push_back(0.043f); }
        addTube(head, pts, rr, 12, 0, true);
        // door: inner panel, sill, B-pillar, rear
        float x = sgn * 0.79f;
        addBoxA(dash, V3(std::min(x, x + sgn * 0.06f), 0.2f, -2.2f), V3(std::max(x, x + sgn * 0.06f), 0.995f, 1.0f));
        addBoxA(trim, V3(std::min(x - sgn * 0.03f, x + sgn * 0.07f), 0.985f, -2.2f), V3(std::max(x - sgn * 0.03f, x + sgn * 0.07f), 1.005f, 0.98f));
        addBoxA(head, V3(sgn > 0 ? 0.68f : -0.80f, 1.0f, -0.46f), V3(sgn > 0 ? 0.80f : -0.68f, 1.46f, -0.33f));     // B pillar
        addBoxA(head, V3(sgn > 0 ? 0.66f : -0.80f, 1.0f, -2.2f), V3(sgn > 0 ? 0.80f : -0.66f, 1.46f, -1.75f));     // C pillar
        // roof rail above side window
        addBoxA(head, V3(sgn > 0 ? 0.64f : -0.74f, 1.435f, -2.2f), V3(sgn > 0 ? 0.74f : -0.64f, 1.47f, 0.30f));
        // side glass (front + rear), slightly tumbled
        { uint32_t b = (uint32_t)glassS.v.size(); V3 n((float)-sgn, 0.15f, 0); n = normalize(n);
          glassS.add(V3(sgn * 0.775f, 1.0f, 0.90f), n); glassS.add(V3(sgn * 0.775f, 1.0f, -0.33f), n); glassS.add(V3(sgn * 0.70f, 1.44f, -0.33f), n); glassS.add(V3(sgn * 0.70f, 1.44f, 0.25f), n); glassS.quad(b, b + 1, b + 2, b + 3);
          b = (uint32_t)glassS.v.size(); glassS.add(V3(sgn * 0.775f, 1.0f, -0.46f), n); glassS.add(V3(sgn * 0.775f, 1.0f, -1.75f), n); glassS.add(V3(sgn * 0.70f, 1.44f, -1.75f), n); glassS.add(V3(sgn * 0.70f, 1.44f, -0.46f), n); glassS.quad(b, b + 1, b + 2, b + 3); }
        // exterior mirror
        { V3 c(sgn * 0.95f, 1.05f, 0.70f);
          addSurf(paint, 24, 12, [&](float u, float v) { float a = u * 2 * PI, b = v * PI * 0.5f; float ca = std::cos(a), sa = std::sin(a); float ex = (ca < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(ca), 0.6f), ey = (sa < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(sa), 0.6f); float rr = std::cos(b); return c + V3(ex * 0.105f * (0.25f + 0.75f * rr), ey * 0.068f * (0.25f + 0.75f * rr), -0.04f + 0.10f * std::sin(b)); }, false);
          addBoxA(trim, V3(std::min(sgn * 0.80f, sgn * 0.86f), 1.0f, 0.68f), V3(std::max(sgn * 0.80f, sgn * 0.86f), 1.03f, 0.74f));
          V3 eye(-0.37f, 1.2f, 0); V3 mc = c + V3(0, 0, -0.043f); V3 n = normalize(normalize(eye - mc) + V3(0, 0, -1)); V3 ux = normalize(cross(V3(0, 1, 0), n)), uy = cross(n, ux);
          addPlate(mirror, mc, ux, uy, n, 0.092f, 0.056f, 2.6f); }
    }
    // header + roof
    addSurf(head, 20, 4, [](float u, float v) { V3 p = glassP(u * 2 - 1, 1.0f); p.y += 0.012f + 0.02f * v; p.z += 0.03f - 0.16f * v; return p; }, false);
    addBoxA(head, V3(-0.74f, 1.455f, -2.2f), V3(0.74f, 1.50f, 0.34f));
    // interior mirror
    { V3 mc(0.07f, 1.372f, 0.47f); V3 eye(-0.37f, 1.235f, 0); V3 n = normalize(normalize(eye - mc) + normalize(V3(0, -0.06f, -1))); V3 ux = normalize(cross(V3(0, 1, 0), n)), uy = cross(n, ux);
      for (int k = 0; k < 6; k++) addPlate(trim, mc - n * (0.004f + 0.004f * k), ux, uy, n, 0.125f - 0.004f * k * k * 0.5f, 0.036f - 0.002f * k, 3.0f);
      addPlate(mirror, mc + n * 0.0006f, ux, uy, n, 0.117f, 0.029f, 3.0f);
      addTube(trim, {mc - n * 0.02f, V3(0.05f, 1.415f, 0.50f), V3(0.03f, 1.445f, 0.47f)}, {0.011f, 0.011f, 0.014f}, 8, 0, false); }
    // hood
    addSurf(paint, 100, 70, [](float u, float w) { float uu = u * 2 - 1; float x = uu * 0.90f * (1 - 0.06f * w);
        float au = std::fabs(uu);
        float y = 0.972f - 0.018f * w - 0.055f * w * w - 0.030f * uu * uu - 0.16f * std::pow(smoothstep(0.70f, 1.0f, au), 2.5f) + 0.012f * std::exp(-sq(uu / 0.36f)) * sq(std::sin(PI * std::min(w * 1.1f, 1.0f))) - 0.6f * sq(smoothstep(0.90f, 1.0f, w));
        float z = 1.035f - 0.15f * uu * uu * (1 - w) + 1.80f * w - 0.10f * uu * uu * w;
        return V3(x, y, z); }, false);
    // cowl strip under the wipers
    addSurf(trim, 30, 2, [](float u, float v) { float uu = u * 2 - 1; V3 p = glassP(uu, -0.02f); p.y = mixf(0.985f, 0.972f, v); p.z += 0.0f + 0.03f * v; return p; }, false);
    // floor, firewall, rear wall, seats
    addBoxA(trim, V3(-0.8f, 0.18f, -2.2f), V3(0.8f, 0.22f, 1.1f));
    addBoxA(trim, V3(-0.8f, 0.2f, 1.06f), V3(0.8f, 0.955f, 1.10f));
    addBoxA(dash, V3(-0.8f, 0.2f, -2.24f), V3(0.8f, 1.0f, -2.2f));
    { uint32_t b = (uint32_t)glassS.v.size(); V3 n(0, 0, 1); glassS.add(V3(-0.66f, 1.0f, -2.2f), n); glassS.add(V3(0.66f, 1.0f, -2.2f), n); glassS.add(V3(0.66f, 1.44f, -2.2f), n); glassS.add(V3(-0.66f, 1.44f, -2.2f), n); glassS.quad(b, b + 1, b + 2, b + 3); }
    for (int sgn = -1; sgn <= 1; sgn += 2) {   // front seats
        addBoxA(seat, V3(sgn * 0.37f - 0.24f, 0.45f, -0.34f), V3(sgn * 0.37f + 0.24f, 1.02f, -0.20f));
        addBoxA(seat, V3(sgn * 0.37f - 0.13f, 1.06f, -0.33f), V3(sgn * 0.37f + 0.13f, 1.26f, -0.24f));
        addBoxA(seat, V3(sgn * 0.37f - 0.25f, 0.30f, -0.30f), V3(sgn * 0.37f + 0.25f, 0.47f, 0.22f));
    }
    addBoxA(seat, V3(-0.7f, 0.45f, -1.55f), V3(0.7f, 1.05f, -1.38f)); addBoxA(seat, V3(-0.7f, 0.3f, -1.5f), V3(0.7f, 0.48f, -0.95f));
    addBoxA(seat, V3(-0.5f, 1.07f, -1.52f), V3(-0.26f, 1.24f, -1.44f)); addBoxA(seat, V3(0.26f, 1.07f, -1.52f), V3(0.5f, 1.24f, -1.44f));
    addBoxA(dash, V3(-0.13f, 0.3f, -0.4f), V3(0.13f, 0.62f, 0.62f));   // centre console
    for (Mesh* mp : {&dash, &leather, &trim, &head, &paint, &mirror, &chrome, &seat, &glassW, &glassS}) for (auto& v : mp->v) { float ax = std::fabs(v.px); v.px += (v.px < 0 ? -1.0f : 1.0f) * 0.07f * smoothstep(0.3f, 0.7f, ax); }
    cm.body = sc.addModel({dash, leather, trim, head, paint, mirror, chrome, seat});
    cm.glass = sc.addModel({glassW, glassS});
    return cm;
}
