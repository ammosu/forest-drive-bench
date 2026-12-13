// Post: HDR frames -> anamorphic lens artifacts (streak flare, ghosts, bloom, halation, CA, vignette), film tone curve, grain -> rgb24 on stdout
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
#include <algorithm>
#include <immintrin.h>
#include <omp.h>

struct Img { int w = 0, h = 0; std::vector<float> d; Img() {} Img(int W, int H) : w(W), h(H), d((size_t)W * H * 3, 0.0f) {} float* px(int x, int y) { return &d[((size_t)y * w + x) * 3]; } const float* px(int x, int y) const { return &d[((size_t)y * w + x) * 3]; } };
static inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
static inline float smooth(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }

static bool loadFrame(const std::string& fn, Img& im) {
    FILE* f = fopen(fn.c_str(), "rb"); if (!f) return false; int w, h; if (fread(&w, 4, 1, f) != 1 || fread(&h, 4, 1, f) != 1) { fclose(f); return false; }
    std::vector<uint16_t> buf((size_t)w * h * 3); size_t n = fread(buf.data(), 2, buf.size(), f); fclose(f); if (n != buf.size()) return false;
    im = Img(w, h);
    #pragma omp parallel for
    for (int y = 0; y < h; y++) { size_t o = (size_t)y * w * 3; size_t cnt = (size_t)w * 3; size_t i = 0;
        for (; i + 8 <= cnt; i += 8) _mm256_storeu_ps(&im.d[o + i], _mm256_cvtph_ps(_mm_loadu_si128((const __m128i*)&buf[o + i])));
        for (; i < cnt; i++) im.d[o + i] = _cvtsh_ss(buf[o + i]); }
    return true;
}
static void sampleBilinear(const Img& im, float x, float y, float* out) {
    x = clampf(x, 0, im.w - 1.001f); y = clampf(y, 0, im.h - 1.001f); int x0 = (int)x, y0 = (int)y; float tx = x - x0, ty = y - y0;
    const float* a = im.px(x0, y0), *b = im.px(x0 + 1, y0), *c = im.px(x0, y0 + 1), *d = im.px(x0 + 1, y0 + 1);
    for (int k = 0; k < 3; k++) out[k] = (a[k] * (1 - tx) + b[k] * tx) * (1 - ty) + (c[k] * (1 - tx) + d[k] * tx) * ty;
}
static Img down2(const Img& s) {
    Img r(std::max(1, s.w / 2), std::max(1, s.h / 2));
    #pragma omp parallel for
    for (int y = 0; y < r.h; y++) for (int x = 0; x < r.w; x++) { int x0 = std::min(2 * x, s.w - 1), x1 = std::min(2 * x + 1, s.w - 1), y0 = std::min(2 * y, s.h - 1), y1 = std::min(2 * y + 1, s.h - 1);
        for (int k = 0; k < 3; k++) r.px(x, y)[k] = 0.25f * (s.px(x0, y0)[k] + s.px(x1, y0)[k] + s.px(x0, y1)[k] + s.px(x1, y1)[k]); }
    return r;
}
static void gauss(Img& im, float sx, float sy) {
    auto pass = [&](bool horiz, float sigma) { if (sigma <= 0.01f) return; int R = (int)std::ceil(sigma * 3); std::vector<float> k(2 * R + 1); float sum = 0; for (int i = -R; i <= R; i++) { k[i + R] = std::exp(-0.5f * i * i / (sigma * sigma)); sum += k[i + R]; } for (auto& v : k) v /= sum;
        Img t(im.w, im.h);
        #pragma omp parallel for
        for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) { float a[3] = {0, 0, 0};
            for (int i = -R; i <= R; i++) { int xx = horiz ? std::clamp(x + i, 0, im.w - 1) : x, yy = horiz ? y : std::clamp(y + i, 0, im.h - 1); const float* p = im.px(xx, yy); float w = k[i + R]; a[0] += p[0] * w; a[1] += p[1] * w; a[2] += p[2] * w; }
            float* o = t.px(x, y); o[0] = a[0]; o[1] = a[1]; o[2] = a[2]; }
        im.d.swap(t.d); };
    pass(true, sx); pass(false, sy);
}
// two-sided exponential blur along x: kernel exp(-|x|/lambda), normalised
static Img expBlurX(const Img& s, float lambda) {
    Img r(s.w, s.h); float a = std::exp(-1.0f / lambda); float norm = (1 - a) / (1 + a);
    #pragma omp parallel for
    for (int y = 0; y < s.h; y++) { std::vector<float> f((size_t)s.w * 3); float acc[3] = {0, 0, 0};
        for (int x = 0; x < s.w; x++) { const float* p = s.px(x, y); for (int k = 0; k < 3; k++) { acc[k] = acc[k] * a + p[k]; f[x * 3 + k] = acc[k]; } }
        acc[0] = acc[1] = acc[2] = 0;
        for (int x = s.w - 1; x >= 0; x--) { const float* p = s.px(x, y); float* o = r.px(x, y); for (int k = 0; k < 3; k++) { o[k] = (f[x * 3 + k] + acc[k]) * norm; acc[k] = (acc[k] + p[k]) * a; } } }
    return r;
}
static void addUpsampled(Img& dst, const Img& src, float wr, float wg, float wb) {
    float sx = (float)src.w / dst.w, sy = (float)src.h / dst.h;
    #pragma omp parallel for
    for (int y = 0; y < dst.h; y++) for (int x = 0; x < dst.w; x++) { float c[3]; sampleBilinear(src, (x + 0.5f) * sx - 0.5f, (y + 0.5f) * sy - 0.5f, c); float* o = dst.px(x, y); o[0] += c[0] * wr; o[1] += c[1] * wg; o[2] += c[2] * wb; }
}
static inline uint32_t hashu(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static inline float hashf(uint32_t x) { return (hashu(x) >> 8) * (1.0f / 16777216.0f); }

static inline float sq(float x) { return x * x; }
struct Opt { float wb[3] = {0.925f, 1.0f, 1.12f}; float split = 1.6f; float fade = 1.0f; float keyTarget = 0.18f, autoStrength = 0.55f; float exposure = 1.0f, streak = 1.0f, bloom = 1.0f, ghost = 1.0f, grain = 1.0f, ca = 1.0f, vig = 1.0f, sat = 1.0f; };

static void tonemap(float* c) {
    // ACES fitted (Hill) with RRT/ODT approximations
    float r = c[0], g = c[1], b = c[2];
    float a0 = 0.59719f * r + 0.35458f * g + 0.04823f * b, a1 = 0.07600f * r + 0.90834f * g + 0.01566f * b, a2 = 0.02840f * r + 0.13383f * g + 0.83777f * b;
    auto rrt = [](float v) { float a = v * (v + 0.0245786f) - 0.000090537f; float bb = v * (0.983729f * v + 0.4329510f) + 0.238081f; return a / bb; };
    a0 = rrt(a0); a1 = rrt(a1); a2 = rrt(a2);
    c[0] = 1.60475f * a0 - 0.53108f * a1 - 0.07367f * a2; c[1] = -0.10208f * a0 + 1.10813f * a1 - 0.00605f * a2; c[2] = -0.00327f * a0 - 0.07276f * a1 + 1.07602f * a2;
    for (int k = 0; k < 3; k++) c[k] = clampf(c[k], 0, 1);
}

static void process(Img& im, int frame, const Opt& o, std::vector<uint8_t>& out) {
    int W = im.w, H = im.h; float sc = W / 1920.0f;
    // ---- firefly filter: isolated single-pixel outliers (rare specular paths) are pulled down to their neighbourhood
    { Img src = im;
      #pragma omp parallel for
      for (int y = 1; y < H - 1; y++) for (int x = 1; x < W - 1; x++) { const float* p = src.px(x, y); float l = 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2]; if (l < 0.5f) continue; float mx = 0;
          for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { if (!i && !j) continue; const float* q2 = src.px(x + i, y + j); mx = std::max(mx, 0.2126f * q2[0] + 0.7152f * q2[1] + 0.0722f * q2[2]); }
          if (l > 3.0f * mx + 0.4f) { float k = (1.5f * mx + 0.1f) / l; float* o2 = im.px(x, y); o2[0] *= k; o2[1] *= k; o2[2] *= k; } } }
    #pragma omp parallel for
    for (size_t i = 0; i < im.d.size(); i++) im.d[i] *= o.exposure;
    // ---- highlights buffer (quarter res), with soft compression of extreme values (the sun)
    Img half = down2(im); Img q = down2(half);
    Img bright(q.w, q.h);
    #pragma omp parallel for
    for (int i = 0; i < q.w * q.h; i++) { float* p = &q.d[(size_t)i * 3]; float l = 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2]; float t = std::max(l - 24.0f, 0.0f); float w = t / (l + 1e-6f); w *= w;
        float comp = 1.0f / (1.0f + l / 300.0f); for (int k = 0; k < 3; k++) bright.d[(size_t)i * 3 + k] = p[k] * w * comp; }
    // streak sources: only very intense, compact highlights (sun disc, specular glints)
    Img hot(q.w, q.h), core(q.w, q.h);
    #pragma omp parallel for
    for (int i = 0; i < q.w * q.h; i++) { float* p = &q.d[(size_t)i * 3]; float l = 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
        float t = std::max(l - 150.0f, 0.0f); float v = t / (1.0f + t / 1200.0f); float sc2 = v / (l + 1e-6f); for (int k = 0; k < 3; k++) hot.d[(size_t)i * 3 + k] = p[k] * sc2;
        t = std::max(l - 2200.0f, 0.0f); v = t / (1.0f + t / 4000.0f); sc2 = v / (l + 1e-6f); for (int k = 0; k < 3; k++) core.d[(size_t)i * 3 + k] = p[k] * sc2; }
    // ---- bloom pyramid on the full image (energy from everything, mostly highlights)
    Img bloom(W, H);
    { Img cur = half; float wts[6] = {0.30f, 0.22f, 0.18f, 0.13f, 0.10f, 0.07f};
      for (int l = 0; l < 6; l++) { Img b = cur; gauss(b, 1.6f, 1.6f); addUpsampled(bloom, b, wts[l], wts[l], wts[l]); if (cur.w < 8 || cur.h < 8) break; cur = down2(b); } }
    // ---- anamorphic streaks: long horizontal exponential tails, blue-cyan
    Img streak(q.w, q.h);
    { Img s1 = expBlurX(hot, 6.0f * sc), s2 = expBlurX(core, 30.0f * sc), s3 = expBlurX(core, 140.0f * sc), s4 = expBlurX(core, 420.0f * sc);
      #pragma omp parallel for
      for (size_t i = 0; i < streak.d.size(); i += 3) { for (int k = 0; k < 3; k++) streak.d[i + k] = 0.050f * s1.d[i + k] + 0.030f * s2.d[i + k] + 0.010f * s3.d[i + k] + 0.0030f * s4.d[i + k]; }
      gauss(streak, 0.0f, 0.35f * sc); }
    // ---- ghosts: reflections of highlights through the optical centre
    Img ghost(q.w, q.h);
    { Img b = bright; gauss(b, 2.5f * sc, 5.0f * sc); Img b2 = down2(b); gauss(b2, 3.0f * sc, 6.0f * sc);
      struct G { float scale; float tint[3]; float w; int big; }; const G gs[6] = {{-0.55f, {0.25f, 0.55f, 1.0f}, 0.05f, 0}, {-1.25f, {0.9f, 0.5f, 0.2f}, 0.016f, 1}, {0.42f, {0.3f, 0.9f, 0.6f}, 0.025f, 0}, {-0.22f, {1.0f, 0.4f, 0.7f}, 0.03f, 1}, {-1.9f, {0.3f, 0.4f, 1.0f}, 0.02f, 1}, {0.75f, {0.9f, 0.8f, 0.3f}, 0.015f, 1}};
      #pragma omp parallel for
      for (int y = 0; y < q.h; y++) for (int x = 0; x < q.w; x++) { float u = (x + 0.5f) / q.w - 0.5f, v = (y + 0.5f) / q.h - 0.5f; float* o3 = ghost.px(x, y);
          for (auto& g : gs) { float su = u / g.scale + 0.5f, sv = v / g.scale + 0.5f; if (su < 0 || su > 1 || sv < 0 || sv > 1) continue; float c[3]; const Img& src = g.big ? b2 : b; sampleBilinear(src, su * src.w - 0.5f, sv * src.h - 0.5f, c);
              float edge = smooth(0.5f, 0.35f, std::max(std::fabs(su - 0.5f), std::fabs(sv - 0.5f))); for (int k = 0; k < 3; k++) o3[k] += c[k] * g.tint[k] * g.w * edge; } } }
    // ---- halation (red-orange glow hugging highlights)
    Img hal = bright; { Img hh = down2(half);
      #pragma omp parallel for
      for (int i = 0; i < hh.w * hh.h; i++) { float* p = &hh.d[(size_t)i * 3]; float l = 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2]; float w = smooth(0.8f, 3.0f, l) / (1.0f + l / 60.0f); for (int k = 0; k < 3; k++) hal.d[(size_t)i * 3 + k] = p[k] * w; }
      gauss(hal, 2.2f * sc, 2.2f * sc); }
    // ---- anamorphic edge softness: the frame edges smear slightly (mostly horizontally)
    Img soft = im; gauss(soft, 2.2f * sc, 0.8f * sc);
    // ---- composite
    Img res(W, H);
    float cx = W * 0.5f, cy = H * 0.5f; float invDiag = 1.0f / std::sqrt(cx * cx + cy * cy);
    #pragma omp parallel for
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float dx = x - cx, dy = y - cy; float r = std::sqrt(dx * dx + dy * dy) * invDiag; float r2 = r * r;
        // lateral chromatic aberration (stronger horizontally, as on anamorphic glass)
        float ca = 0.0011f * o.ca * r2 * 1.6f; float c[3], t[3];
        sampleBilinear(im, cx + dx * (1 + ca * 1.3f), cy + dy * (1 + ca * 0.6f), t); c[0] = t[0];
        sampleBilinear(im, (float)x, (float)y, t); c[1] = t[1];
        sampleBilinear(im, cx + dx * (1 - ca * 1.3f), cy + dy * (1 - ca * 0.6f), t); c[2] = t[2];
        { float ex = std::fabs(dx) / cx; float es = 0.55f * smooth(0.55f, 1.0f, ex) + 0.25f * smooth(0.7f, 1.2f, r * 1.2f); const float* sp = soft.px(x, y); for (int k = 0; k < 3; k++) c[k] += (sp[k] - c[k]) * es; }
        float bl[3]; const float* bp = bloom.px(x, y); bl[0] = bp[0]; bl[1] = bp[1]; bl[2] = bp[2];
        float st[3], gh[3], ha[3]; float qx = (x + 0.5f) * q.w / W - 0.5f, qy = (y + 0.5f) * q.h / H - 0.5f;
        sampleBilinear(streak, qx, qy, st); sampleBilinear(ghost, qx, qy, gh); sampleBilinear(hal, qx, qy, ha);
        const float bw = 0.055f * o.bloom;
        float sl = (st[0] + st[1] + st[2]) / 3.0f;
        float v3[3];
        v3[0] = c[0] * (1 - bw) + bl[0] * bw + o.streak * (0.10f * sl + 0.05f * st[0]) + o.ghost * gh[0] * 0.5f + ha[0] * 0.20f * o.bloom;
        v3[1] = c[1] * (1 - bw) + bl[1] * bw + o.streak * (0.26f * sl + 0.05f * st[1]) + o.ghost * gh[1] * 0.5f + ha[1] * 0.06f * o.bloom;
        v3[2] = c[2] * (1 - bw) + bl[2] * bw + o.streak * (0.62f * sl + 0.05f * st[2]) + o.ghost * gh[2] * 0.5f + ha[2] * 0.02f * o.bloom;
        // vignette (oval, anamorphic)
        float vx = dx / cx, vy = dy / cy; float vr = vx * vx * 0.85f + vy * vy * 0.55f; float vg = 1.0f / (1.0f + 0.42f * o.vig * vr * vr + 0.10f * o.vig * vr);
        for (int k = 0; k < 3; k++) v3[k] = std::max(v3[k] * vg, 0.0f);
        // grade: gentle split tone before the film curve
        v3[0] *= o.wb[0]; v3[1] *= o.wb[1]; v3[2] *= o.wb[2];
        float l = 0.2126f * v3[0] + 0.7152f * v3[1] + 0.0722f * v3[2];
        float shadow = 1.0f - smooth(0.0f, 0.35f, l);
        v3[0] *= 1.0f - 0.10f * o.split * shadow; v3[1] *= 1.0f + 0.01f * o.split * shadow; v3[2] *= 1.0f + 0.14f * o.split * shadow;
        for (int k = 0; k < 3; k++) v3[k] = l + (v3[k] - l) * o.sat * 1.10f;
        for (int k = 0; k < 3; k++) v3[k] = std::max(v3[k], 0.0f) * 1.0f;
        tonemap(v3);
        for (int k = 0; k < 3; k++) v3[k] *= o.fade;
        float* op = res.px(x, y); op[0] = v3[0]; op[1] = v3[1]; op[2] = v3[2];
    }
    // ---- output transform + grain
    out.resize((size_t)W * H * 3);
    #pragma omp parallel for
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float* p = res.px(x, y); float l = 0.2126f * p[0] + 0.7152f * p[1] + 0.0722f * p[2];
        // film grain: blend of two scales, stronger in midtones
        auto gn = [&](int gx, int gy, uint32_t ch) { uint32_t h1 = hashu((uint32_t)gx * 73856093u ^ (uint32_t)gy * 19349663u ^ (uint32_t)frame * 83492791u ^ ch * 2654435761u); float a = (h1 & 0xffff) / 65535.0f, b = (h1 >> 16) / 65535.0f; return (a + b - 1.0f); };
        // grain size follows the frame size (smoothly interpolated lattice) so 4K masters keep the same texture
        auto gsm = [&](float fx, float fy, uint32_t ch) { int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy); float tx = fx - x0, ty = fy - y0; return (gn(x0, y0, ch) * (1 - tx) + gn(x0 + 1, y0, ch) * tx) * (1 - ty) + (gn(x0, y0 + 1, ch) * (1 - tx) + gn(x0 + 1, y0 + 1, ch) * tx) * ty; };
        float gsz = std::max(1.0f, W / 1920.0f);
        float g1 = gsz <= 1.01f ? gn(x, y, 0) : gsm(x / gsz, y / gsz, 0) * 1.5f, g2 = gsm(x / (2.0f * gsz), y / (2.0f * gsz), 5) * 1.4f;
        float gl = (0.65f * g1 + 0.55f * g2) * 0.026f * o.grain * (0.35f + 1.3f * std::sqrt(std::max(l, 0.0f)) * (1.0f - 0.6f * l));
        for (int k = 0; k < 3; k++) { float v = p[k]; float gc = gl + gn(x, y, 11 + k) * 0.006f * o.grain;
            v = v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
            v = v + gc; float d = (hashf((uint32_t)(x + y * W) * 3u + k + (uint32_t)frame * 7919u) - 0.5f) / 255.0f;
            out[((size_t)y * W + x) * 3 + k] = (uint8_t)clampf((v + d) * 255.0f + 0.5f, 0, 255); }
    }
}

int main(int argc, char** argv) {
    std::string dir = "frames"; int f0 = 0, f1 = 1, step = 1; Opt o; std::string single; int fadeFrames = 0, totalFrames = 960;
    for (int i = 1; i < argc; i++) { std::string a = argv[i];
        if (a == "--dir") dir = argv[++i]; else if (a == "--frames") { f0 = atoi(argv[++i]); f1 = atoi(argv[++i]); } else if (a == "--step") step = atoi(argv[++i]); else if (a == "--exposure") o.exposure = atof(argv[++i]);
        else if (a == "--streak") o.streak = atof(argv[++i]); else if (a == "--bloom") o.bloom = atof(argv[++i]); else if (a == "--ghost") o.ghost = atof(argv[++i]); else if (a == "--grain") o.grain = atof(argv[++i]);
        else if (a == "--sat") o.sat = atof(argv[++i]); else if (a == "--file") single = argv[++i]; else if (a == "--wb") { o.wb[0] = atof(argv[++i]); o.wb[1] = atof(argv[++i]); o.wb[2] = atof(argv[++i]); } else if (a == "--split") o.split = atof(argv[++i]); else if (a == "--fade") fadeFrames = atoi(argv[++i]); else if (a == "--total") totalFrames = atoi(argv[++i]); else if (a == "--key") o.keyTarget = atof(argv[++i]); else if (a == "--auto") o.autoStrength = atof(argv[++i]); else if (a == "--vig") o.vig = atof(argv[++i]); else if (a == "--ca") o.ca = atof(argv[++i]); }
    // pass 1: per-frame log-average luminance -> smoothed auto exposure (gentle, like a slow iris pull)
    int nF = (f1 - f0 + step - 1) / step; std::vector<float> key(nF, 0.18f);
    #pragma omp parallel for schedule(dynamic)
    for (int i = 0; i < nF; i++) { char fn[600]; snprintf(fn, sizeof(fn), "%s/f_%05d.hdr16", dir.c_str(), f0 + i * step); FILE* f = fopen(single.empty() ? fn : single.c_str(), "rb"); if (!f) continue; int w, h; fread(&w, 4, 1, f); fread(&h, 4, 1, f);
        std::vector<uint16_t> buf((size_t)w * h * 3); fread(buf.data(), 2, buf.size(), f); fclose(f); double acc = 0; int n = 0;
        for (int y = 0; y < h * 3 / 4; y += 4) for (int x = 0; x < w; x += 4) { const uint16_t* p = &buf[((size_t)y * w + x) * 3]; float l = 0.2126f * _cvtsh_ss(p[0]) + 0.7152f * _cvtsh_ss(p[1]) + 0.0722f * _cvtsh_ss(p[2]); acc += std::log(std::min(l, 50.0f) + 0.02f); n++; }
        key[i] = std::exp(acc / std::max(n, 1)); }
    std::vector<float> expo(nF, 1.0f);
    for (int i = 0; i < nF; i++) { double a2 = 0, w2 = 0; int R = (int)(30.0f / step) + 1; for (int j = -R; j <= R; j++) { int k = std::clamp(i + j, 0, nF - 1); float wgt = std::exp(-0.5f * sq((j * step) / 13.0f)); a2 += std::log(key[k]) * wgt; w2 += wgt; }
        float kk = std::exp(a2 / w2); expo[i] = clampf(std::pow(o.keyTarget / kk, o.autoStrength), 0.45f, 1.8f); }
    if (nF > 0) fprintf(stderr, "post: key[0]=%.3f expo[0]=%.2f\n", key[0], expo[0]);
    std::vector<uint8_t> out; Img last;
    for (int f = f0; f < f1; f += step) {
        char fn[600]; snprintf(fn, sizeof(fn), "%s/f_%05d.hdr16", dir.c_str(), f); Img im;
        if (!loadFrame(single.empty() ? std::string(fn) : single, im)) { fprintf(stderr, "missing %s\n", fn); if (last.w == 0) return 1; im = last; } else last = im;
        if (f == f0) fprintf(stderr, "post: %dx%d\n", im.w, im.h);
        Opt of = o; of.exposure = o.exposure * expo[(f - f0) / step]; if (fadeFrames > 0) { float fi = smooth(0.0f, 1.0f, (f + 1) / (float)fadeFrames), fo = smooth(0.0f, 1.0f, (totalFrames - f) / (float)(fadeFrames * 1.5f)); of.fade = fi * fo; } process(im, f, of, out); fwrite(out.data(), 1, out.size(), stdout);
    }
    return 0;
}
