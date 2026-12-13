// Procedural cabin ambience for the drive: engine hum, tyre/road noise, wind, guardrail hiss, post whooshes.
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <vector>
#include <algorithm>

static uint32_t rs = 12345u;
static inline float rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs >> 8) * (1.0f / 8388608.0f) - 1.0f; }
struct LP { float y = 0, a; LP(float fc, float sr) { a = 1.0f - std::exp(-2.0f * 3.14159265f * fc / sr); } float operator()(float x) { y += a * (x - y); return y; } };
struct HP { LP lp; HP(float fc, float sr) : lp(fc, sr) {} float operator()(float x) { return x - lp(x); } };
static float smooth(float a, float b, float x) { float t = std::min(std::max((x - a) / (b - a), 0.0f), 1.0f); return t * t * (3 - 2 * t); }
static float theta(float s) {   // same road heading profile as the renderer (degrees)
    float t = 9.0f; t += -37.0f * smooth(140, 300, s); t += 35.0f * smooth(345, 505, s); t += -27.0f * smooth(520, 665, s); t += 30.0f * smooth(720, 900, s); return t;
}

int main(int argc, char** argv) {
    const int SR = 48000; const float DUR = 40.0f; const int N = (int)(SR * DUR); const float PI2 = 6.2831853f;
    std::vector<float> L(N), R(N);
    LP roadL1(900, SR), roadR1(900, SR), roadL2(900, SR), roadR2(900, SR); HP roadHL(90, SR), roadHR(90, SR);
    LP rumL(70, SR), rumR(70, SR), rumL2(70, SR), rumR2(70, SR);
    LP windL(260, SR), windR(260, SR), windL2(260, SR), windR2(260, SR); LP airL(3500, SR), airR(3500, SR); HP airHL(1200, SR), airHR(1200, SR);
    LP gustLP(0.35f, SR), gust2(0.9f, SR); LP railLP(2600, SR); HP railHP(700, SR); LP whLP(2200, SR); HP whHP(500, SR);
    LP engLP(420, SR), engLP2(420, SR); LP wob(1.2f, SR), surf(2.5f, SR);
    double ph = 0; float phs[10] = {0};
    const float harm[10] = {0.35f, 1.0f, 0.42f, 0.62f, 0.2f, 0.3f, 0.1f, 0.14f, 0.05f, 0.06f};
    for (int i = 0; i < N; i++) {
        float t = i / (float)SR; float s = 6.0f + 15.5f * t;
        float kappa = std::fabs(theta(s + 3) - theta(s - 3)) / 6.0f;   // deg per metre
        float gust = gustLP(rnd()) * 28.0f + gust2(rnd()) * 9.0f;
        // engine: slightly wandering low rpm, a little more load in curves
        float f0 = 36.5f * (1.0f + 0.015f * std::sin(t * 0.31f) + 0.004f * wob(rnd()) * 30.0f + 0.03f * kappa);
        ph += f0 / SR; float e = 0;
        for (int k = 0; k < 10; k++) e += harm[k] * std::sin(PI2 * (float)(ph * (k + 1)) + k * 1.3f + 0.25f * std::sin(t * (0.7f + 0.13f * k)));
        e = engLP2(engLP(e)) * 0.055f * (1.0f + 0.5f * kappa);
        // tyres on asphalt: broadband, surface texture varies slowly
        float tex = 1.0f + 0.35f * surf(rnd()) * 22.0f;
        float rl = roadHL(roadL2(roadL1(rnd()))) * 0.55f * tex, rr = roadHR(roadR2(roadR1(rnd()))) * 0.55f * tex;
        float ru = (rumL2(rumL(rnd())) + rumR2(rumR(rnd()))) * 2.6f;
        // wind around the pillars and mirrors
        float wl = windL2(windL(rnd())) * 1.4f * (1.0f + 0.5f * gust), wr = windR2(windR(rnd())) * 1.4f * (1.0f - 0.3f * gust);
        float al = airHL(airL(rnd())) * 0.07f * (1.0f + gust), ar = airHR(airR(rnd())) * 0.07f * (1.0f - 0.5f * gust);
        // guardrail on the left reflects tyre noise back (s in 188..505)
        float rail = smooth(184, 192, s) * (1.0f - smooth(500, 508, s)); float post2 = 0.75f + 0.25f * std::sin(PI2 * s / 2.0f);
        float rh = railHP(railLP(rnd())) * 0.16f * rail * post2;
        // delineator posts whoosh by (every 36 m; right side always, left side outside the guardrail)
        float wh = 0, whl = 0; float sp = std::fmod(s + 60.0f, 36.0f); float dpass = std::min(sp, 36.0f - sp); float env = std::exp(-(dpass * dpass) / (2 * 0.9f * 0.9f));
        float wn = whHP(whLP(rnd())) * 0.22f * env; wh = wn; whl = (s < 178 || s > 515) ? wn * 0.8f : 0;
        float l = e + rl + ru + wl + al + rh + whl + wh * 0.15f, r = e * 0.9f + rr + ru + wr + ar + rh * 0.2f + wh;
        float fade = smooth(0.0f, 0.6f, t) * smooth(DUR, DUR - 0.9f, t);
        L[i] = l * fade; R[i] = r * fade;
    }
    float pk = 0; for (int i = 0; i < N; i++) pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
    float g = 0.5f / pk;
    FILE* f = fopen(argc > 1 ? argv[1] : "out/audio.wav", "wb"); if (!f) return 1;
    uint32_t dataBytes = N * 4, riff = 36 + dataBytes, fmtLen = 16, sr = SR, br = SR * 4; uint16_t pcm = 1, ch = 2, ba = 4, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmtLen, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&dataBytes, 4, 1, f);
    for (int i = 0; i < N; i++) { int16_t s2[2] = {(int16_t)std::lrint(std::max(-1.0f, std::min(1.0f, L[i] * g)) * 32767), (int16_t)std::lrint(std::max(-1.0f, std::min(1.0f, R[i] * g)) * 32767)}; fwrite(s2, 2, 2, f); }
    fclose(f); fprintf(stderr, "audio: peak %.3f gain %.2f\n", pk, g);
    return 0;
}
