// Renders every effect (in the order of the buttons) with its default settings, for the sample GIF.
// Built with all of Ambi/src/effects/*.cpp: the effects register themselves, as on the board.
// Writes fNN.rgb (raw RGB frames, 128x64 unless GW / GH say otherwise) and labels.txt (name <tab> tab row, one line per effect) in the
// current folder. See make_gallery.sh.
// usage: gallery [warm-up seconds] [frames] [steps per frame] [only this one: index, or effect id]
// Settings other than the defaults (for make_variants.py), from the environment: A1, A2, A3 (amount,
// amount2, amount3, amount4, 0..100), F1, F2, F3 (flag, flag2, flag3, 0 / 1), PAL (palette, 0..7), GLOBE (the
// globe's body, 0..7). GW and GH set the panel size (default 128 x 64).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdint>
#include "fx.h"
using namespace fx;
// fake music: 120 bpm kick, a wandering melody, some hiss
static void fakeAudio(AudioFrame& A, double t, uint32_t& seq) {
  A.ok = true; A.seq = ++seq;
  double bt = fmod(t, 0.5); float kick = expf(-bt / 0.08f);
  static uint32_t beats = 0; static double lastB = -1;
  if (floor(t / 0.5) != lastB) { lastB = floor(t / 0.5); beats++; }
  A.beat = kick > 0.6f ? kick : 0; A.beats = beats;
  static const int mel[] = {0, 4, 7, 12, 9, 7, 4, 2, 5, 9, 12, 7};
  int note = mel[(int)(t / 0.25) % 12];
  float f0 = 220.f * powf(2.f, note / 12.f);
  A.pitch = f0; A.pitchConf = 0.9f;
  float sw = 0.5f + 0.5f * sinf(t * 0.7f);
  for (int k = 0; k < 64; k++) {
    float fk = 40.f * powf(400.f, k / 63.f);
    float v = 0.35f * expf(-k / 40.f) * (0.7f + 0.3f * sinf(t * 3 + k * 0.4f));
    v += kick * 0.75f * expf(-k / 5.f);
    for (int h = 1; h <= 4; h++) { float d = log2f(fk / (f0 * h)); v += (0.6f / h) * expf(-d * d * 60.f); }
    v += 0.15f * sw * expf(-(k - 50) * (k - 50) / 60.f);
    v += 0.05f * (rand() / (float)RAND_MAX);
    A.bands[k] = fminf(1.f, v);
  }
  A.bass = 0.3f + 0.6f * kick; A.mid = 0.5f + 0.2f * sinf(t * 2); A.treble = 0.3f + 0.2f * sw;
  A.level = 0.45f + 0.35f * kick; A.levelL = A.level * (0.9f + 0.1f * sinf(t * 1.3f)); A.levelR = A.level * (0.9f + 0.1f * cosf(t * 1.1f));
  for (int i = 0; i < AudioFrame::NW; i++) {
    float ts = i / 16000.f;
    float s = 0.5f * sinf(2 * M_PI * f0 * ts) + 0.2f * sinf(2 * M_PI * f0 * 2 * ts + 1) + 0.25f * kick * sinf(2 * M_PI * 60 * ts);
    A.wave[i] = s;
    float tt = t + ts;
    A.xl[i] = 0.5f * sinf(2 * M_PI * f0 * tt) + 0.1f * sinf(2 * M_PI * 3.1 * f0 * tt);
    A.xr[i] = 0.5f * sinf(2 * M_PI * f0 * tt + 0.9f + 0.5f * sinf(t)) + 0.1f * sinf(2 * M_PI * 2.03 * f0 * tt);
  }
}
int main(int argc, char** argv) {
  const int W = getenv("GW") ? atoi(getenv("GW")) : 128, H = getenv("GH") ? atoi(getenv("GH")) : 64;  // panel size
  float warm = argc > 1 ? atof(argv[1]) : 8.f;   // seconds before recording
  int frames = argc > 2 ? atoi(argv[2]) : 25, every = argc > 3 ? atoi(argv[3]) : 4;
  const char* only = argc > 4 ? argv[4] : nullptr;
  // every registered effect, in browsing order
  const EffectInfo* list[256]; int NB = 0;
  for (Registered* r = Registered::head(); r && NB < 256; r = r->next) {
    int k = NB++;
    while (k > 0 && browsesBefore(r->info, *list[k - 1])) { list[k] = list[k - 1]; k--; }
    list[k] = &r->info;
  }
  RGB* o = (RGB*)calloc(W * H, sizeof(RGB));
  FILE* labels = fopen("labels.txt", "w");
  AudioFrame A; uint32_t seq = 0;
  for (int bi = 0; bi < NB; bi++) {
    const EffectInfo& inf = *list[bi];
    if (only && strcmp(only, inf.id) && !(only[0] >= '0' && only[0] <= '9' && atoi(only) == bi)) continue;
    const int g = groupIndex(inf.groupKey);
    fprintf(labels, "%s\t%s\n", inf.name, g < FX_NUM_GROUPS ? FX_GROUPS[g].title : "Other"); fflush(labels);
    void* mem = malloc(inf.size);
    Effect* e = inf.construct(mem);
    const bool dbl = drawsDouble(inf, W, H);  // small panels: drawn at twice the size and shrunk, as on the board
    RGB* big = dbl ? (RGB*)calloc(4 * W * H, sizeof(RGB)) : nullptr;
    e->reset(dbl ? 2 * W : W, dbl ? 2 * H : H);
    Params p;
    p.amount = inf.def.amount / 100.f; p.amount2 = inf.def.amount2 / 100.f; p.amount3 = inf.def.amount3 / 100.f; p.amount4 = inf.def.amount4 / 100.f;
    p.flag = inf.def.flag; p.flag2 = inf.def.flag2; p.flag3 = inf.def.flag3; p.palette = inf.def.palette; p.audio = &A; p.h24 = true;
    if (const char* v = getenv("A1")) p.amount = atof(v) / 100.f;
    if (const char* v = getenv("A2")) p.amount2 = atof(v) / 100.f;
    if (const char* v = getenv("A3")) p.amount3 = atof(v) / 100.f;
    if (const char* v = getenv("A4")) p.amount4 = atof(v) / 100.f;
    if (const char* v = getenv("F1")) p.flag = atoi(v);
    if (const char* v = getenv("F2")) p.flag2 = atoi(v);
    if (const char* v = getenv("F3")) p.flag3 = atoi(v);
    if (const char* v = getenv("PAL")) p.palette = (uint8_t)atoi(v);
    if (const char* v = getenv("GLOBE")) globeSet.body = (uint8_t)atoi(v);  // the globe's body (its own controls)
    float speed = inf.fixed ? 0.5f : 0.5f * powf(10.f, (inf.def.speed - 50) / 50.f);
    char fn[64]; snprintf(fn, sizeof fn, "f%02d.rgb", bi);
    FILE* F = fopen(fn, "wb");
    const double dt = 0.02;  // 50 frames a second
    int warmSteps = (int)(warm / dt), total = warmSteps + frames * every;
    double t = 0;
    for (int s = 0; s < total; s++, t += dt) {
      fakeAudio(A, t, seq);
      uint32_t ep = 1796460120u + (uint32_t)t;  // 2026-12-05 08:42 UTC (19:42 Sydney)
      p.epoch = ep; p.secFrac = fmod(t, 1.0); p.tzMin = 660;
      uint32_t loc = ep + 660 * 60; p.hour = loc / 3600 % 24; p.minute = loc / 60 % 60; p.second = loc % 60;
      p.month = 12; p.mday = 5; p.wday = 6;
      p.realDt = dt;
      e->step(dt * speed, p);
      if (s >= warmSteps && (s - warmSteps) % every == 0) {
        ditherReset();
        if (dbl) { e->draw(big, p); shrinkHalf(big, o, W, H); } else e->draw(o, p);
        fwrite(o, 3, W * H, F);
      }
    }
    fclose(F); e->release(); e->~Effect(); free(mem); free(big);
    fprintf(stderr, "%d ", bi);
  }
  fclose(labels);
}
