#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

struct V3 { float x = 0, y = 0, z = 0; V3() {} V3(float a, float b, float c) : x(a), y(b), z(c) {} };
static inline V3 operator+(V3 a, V3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 operator-(V3 a, V3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 operator*(V3 a, float s) { return V3(a.x * s, a.y * s, a.z * s); }
static inline V3 operator*(float s, V3 a) { return V3(a.x * s, a.y * s, a.z * s); }
static inline V3 operator*(V3 a, V3 b) { return V3(a.x * b.x, a.y * b.y, a.z * b.z); }
static inline V3 operator-(V3 a) { return V3(-a.x, -a.y, -a.z); }
static inline V3& operator+=(V3& a, V3 b) { a = a + b; return a; }
static inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 cross(V3 a, V3 b) { return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float length(V3 a) { return std::sqrt(dot(a, a)); }
static inline V3 normalize(V3 a) { float l = length(a); return l > 1e-20f ? a * (1.0f / l) : V3(0, 1, 0); }
static inline V3 mix(V3 a, V3 b, float t) { return a + (b - a) * t; }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
static inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
static inline float smoothstep(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static inline float sq(float x) { return x * x; }
static const float PI = 3.14159265358979f;
static inline float rad(float d) { return d * PI / 180.0f; }

struct RNG {
    uint64_t s;
    RNG(uint64_t seed = 1) : s(seed * 0x9E3779B97F4A7C15ull + 0x1234567ull) { u(); u(); }
    uint32_t u() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return (uint32_t)((s * 0x2545F4914F6CDD1Dull) >> 32); }
    float f() { return (u() >> 8) * (1.0f / 16777216.0f); }
    float r(float a, float b) { return a + (b - a) * f(); }
    V3 sphere() { float z = r(-1, 1), a = r(0, 2 * PI), s2 = std::sqrt(1 - z * z); return V3(s2 * std::cos(a), z, s2 * std::sin(a)); }
};

static inline uint32_t hash2i(int x, int y) { uint32_t h = (uint32_t)x * 0x8da6b343u ^ (uint32_t)y * 0xd8163841u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; h *= 0x27d4eb2du; h ^= h >> 15; return h; }
static inline float hash2f(int x, int y) { return (hash2i(x, y) >> 8) * (1.0f / 16777216.0f); }
// value noise in [0,1]
static inline float vnoise(float x, float y) {
    float fx = std::floor(x), fy = std::floor(y); int ix = (int)fx, iy = (int)fy; float tx = x - fx, ty = y - fy;
    tx = tx * tx * tx * (tx * (tx * 6 - 15) + 10); ty = ty * ty * ty * (ty * (ty * 6 - 15) + 10);
    float a = hash2f(ix, iy), b = hash2f(ix + 1, iy), c = hash2f(ix, iy + 1), d = hash2f(ix + 1, iy + 1);
    return mixf(mixf(a, b, tx), mixf(c, d, tx), ty);
}
// fbm roughly in [-1,1]
static inline float fbm2(float x, float y, int oct) {
    float s = 0, a = 0.5f, n = 0;
    for (int i = 0; i < oct; i++) { s += a * (vnoise(x, y) * 2 - 1); n += a; x = x * 2.03f + 17.3f; y = y * 2.03f - 9.1f; a *= 0.5f; }
    return s / n;
}
static inline float ridged2(float x, float y, int oct) {
    float s = 0, a = 0.5f, n = 0, w = 1;
    for (int i = 0; i < oct; i++) { float r = 1 - std::fabs(vnoise(x, y) * 2 - 1); r = r * r * w; s += a * r; n += a; w = clampf(r * 1.6f, 0, 1); x = x * 2.07f + 31.7f; y = y * 2.07f + 11.9f; a *= 0.55f; }
    return s / n;
}

struct Vert { float px, py, pz, u, nx, ny, nz, v; };
static inline Vert mkv(V3 p, V3 n, float u, float v) { return Vert{p.x, p.y, p.z, u, n.x, n.y, n.z, v}; }
struct Mesh {
    std::vector<Vert> v; std::vector<uint32_t> idx; int mat = 0;
    void tri(uint32_t a, uint32_t b, uint32_t c) { idx.push_back(a); idx.push_back(b); idx.push_back(c); }
    void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { tri(a, b, c); tri(a, c, d); }
    uint32_t add(V3 p, V3 n, float u = 0, float v_ = 0) { v.push_back(mkv(p, n, u, v_)); return (uint32_t)v.size() - 1; }
};

// generalized cylinder along polyline. u = radius, v = param passed (vtag)
static inline void addTube(Mesh& m, const std::vector<V3>& pts, const std::vector<float>& rad, int sides, float vtag = 0, bool cap = true) {
    int n = (int)pts.size(); if (n < 2) return;
    uint32_t base = (uint32_t)m.v.size();
    V3 t0 = normalize(pts[1] - pts[0]);
    V3 nrm = std::fabs(t0.y) < 0.9f ? normalize(cross(t0, V3(0, 1, 0))) : normalize(cross(t0, V3(1, 0, 0)));
    for (int i = 0; i < n; i++) {
        V3 t = normalize((i == n - 1 ? pts[i] : pts[i + 1]) - (i == 0 ? pts[i] : pts[i - 1]));
        nrm = normalize(nrm - t * dot(nrm, t)); V3 bin = cross(t, nrm);
        for (int k = 0; k < sides; k++) { float a = 2 * PI * k / sides; V3 d = nrm * std::cos(a) + bin * std::sin(a); m.add(pts[i] + d * rad[i], d, rad[i], vtag); }
    }
    for (int i = 0; i < n - 1; i++) for (int k = 0; k < sides; k++) { int k1 = (k + 1) % sides; m.quad(base + i * sides + k, base + i * sides + k1, base + (i + 1) * sides + k1, base + (i + 1) * sides + k); }
    if (cap) { V3 t = normalize(pts[n - 1] - pts[n - 2]); uint32_t c = m.add(pts[n - 1] + t * rad[n - 1] * 0.5f, t, rad[n - 1], vtag); for (int k = 0; k < sides; k++) m.tri(base + (n - 1) * sides + k, base + (n - 1) * sides + (k + 1) % sides, c); }
}

static void addBox(Mesh& m, V3 c, V3 hx, V3 hy, V3 hz) {
    V3 ax[3] = {hx, hy, hz};
    for (int a = 0; a < 3; a++) for (int s = -1; s <= 1; s += 2) { V3 n = ax[a] * (float)s, u = ax[(a + 1) % 3], v = ax[(a + 2) % 3]; V3 nn = normalize(n);
        uint32_t i0 = m.add(c + n - u - v, nn, 0, 0), i1 = m.add(c + n + u - v, nn, 1, 0), i2 = m.add(c + n + u + v, nn, 1, 1), i3 = m.add(c + n - u + v, nn, 0, 1); m.quad(i0, i1, i2, i3); }
}
static void addBoxA(Mesh& m, V3 lo, V3 hi) { V3 c = (lo + hi) * 0.5f, h = (hi - lo) * 0.5f; addBox(m, c, V3(h.x, 0, 0), V3(0, h.y, 0), V3(0, 0, h.z)); }

struct Xf { float m[12]; };
static inline Xf xfIdentity() { Xf x{}; x.m[0] = x.m[5] = x.m[10] = 1; return x; }
// columns: X axis, Y axis, Z axis, translation
static inline Xf xfFromBasis(V3 X, V3 Y, V3 Z, V3 t) { Xf x; x.m[0] = X.x; x.m[1] = Y.x; x.m[2] = Z.x; x.m[3] = t.x; x.m[4] = X.y; x.m[5] = Y.y; x.m[6] = Z.y; x.m[7] = t.y; x.m[8] = X.z; x.m[9] = Y.z; x.m[10] = Z.z; x.m[11] = t.z; return x; }
static inline Xf xfTRS(V3 t, float yaw, float scale, V3 up = V3(0, 1, 0), float sy = 1.0f) {
    up = normalize(up); V3 X0(std::cos(yaw), 0, -std::sin(yaw)); V3 Z = normalize(cross(X0, up)); V3 X = cross(up, Z);
    return xfFromBasis(X * scale, up * (scale * sy), Z * scale, t);
}
static inline V3 xfPoint(const Xf& x, V3 p) { return V3(x.m[0] * p.x + x.m[1] * p.y + x.m[2] * p.z + x.m[3], x.m[4] * p.x + x.m[5] * p.y + x.m[6] * p.z + x.m[7], x.m[8] * p.x + x.m[9] * p.y + x.m[10] * p.z + x.m[11]); }
