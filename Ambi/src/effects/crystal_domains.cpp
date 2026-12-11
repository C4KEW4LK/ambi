#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Crystal domains
// Crystals nucleate one by one and grow across the screen until they meet. Two kinds (amount):
//   Crystal domains: hexagonal grains, each with its lattice turned its own way (fine stripes) and its own
//     colour, as a polished metal or a rock section looks under polarised light; dark grain boundaries.
//   Ice freezing: frost creeping in from the edges of a pond and from a few points on it, in six-armed,
//     ragged dendrites, white spines down each arm; when it has frozen over it thaws again.
// Each pixel's arrival time (when the nearest-growing crystal reaches it) is worked out at the start of a
// round, a few rows a frame; then the growth is just a clock running past those times.
// Amount = kind, amount2 = how many crystals.
class CrystalDomains : public Effect {
  static const int MAXS = 64;
  struct Seed { float x, y, th, t0, v; Col c; float nx[3], ny[3]; };  // nx, ny: side normals (domains), nx[0], ny[0]: arm direction (ice)
  Seed sd[MAXS];
  int ns = 0;
  uint8_t* own = nullptr;   // which crystal each pixel belongs to
  float* arr = nullptr;     // when it gets there
  uint8_t* tex = nullptr;   // lattice stripes (domains) or spines (ice), 0..255
  int kind = 0, rowsDone = 0, phase = 0;  // phase: 0 working out, 1 growing, 2 holding, 3 melting / fading
  float clock = 0, tmax = 1, ph = 0;

  struct Pal { Col dark, bright; bool hue; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{10, 12, 24}, {255, 255, 255}, true},      // polarised light
        {{20, 10, 30}, {255, 200, 120}, true},      // bismuth (softer hues)
        {{8, 30, 48}, {215, 235, 250}, false},      // ice
        {{30, 8, 50}, {220, 150, 255}, false},      // amethyst
        {{4, 30, 18}, {120, 255, 170}, false},      // emerald
        {{40, 14, 6}, {255, 150, 90}, false},       // copper
        {{30, 20, 4}, {255, 220, 110}, false},      // gold
        {{10, 10, 12}, {235, 235, 240}, false},     // mono
    };
    return P[i % NUM_PALETTES];
  }
  void newRound(const Params& p) {
    kind = optIndex(p.amount, 2);
    const Pal& P = pal(p.palette);
    const float area = W * H / 8192.f;
    ns = 0;
    if (kind == 0) {
      const int n = (int)fminf(MAXS, (10 + 40 * p.amount2) * area);
      for (int k = 0; k < n; k++) {
        Seed& s = sd[ns++];
        s = {rng.f() * W, rng.f() * H, rng.f() * 1.0471976f, k * 1.6f + rng.f() * 2.f, 0.8f + 0.4f * rng.f(), {}, {}, {}};
        if (P.hue) {
          const Col h = hueCol(s.th / 1.0471976f + k * 0.13f);
          s.c = mul(mix(h, P.bright, palIndex == 1 ? 0.45f : 0.15f), 0.85f);
        } else {
          s.c = mul(mix(mix(P.dark, P.bright, 0.25f), P.bright, rng.f()), 0.8f + 0.25f * rng.f());
        }
      }
    } else {
      const int edge = (int)fminf(MAXS - 8, (8 + 12 * p.amount2) * sqrtf(area));
      for (int k = 0; k < edge; k++) {
        Seed& s = sd[ns++];
        const int side = k % 4;
        s.x = side == 2 ? -1.f : side == 3 ? (float)W : rng.f() * W;
        s.y = side == 0 ? -1.f : side == 1 ? (float)H : rng.f() * H;
        s.th = rng.f() * 1.0471976f; s.t0 = rng.f() * 8.f; s.v = 0.9f + 0.4f * rng.f(); s.c = {};
      }
      const int inner = 2 + (int)(4 * p.amount2 * area);
      for (int k = 0; k < inner && ns < MAXS; k++)
        sd[ns++] = {W * (0.15f + 0.7f * rng.f()), H * (0.15f + 0.7f * rng.f()), rng.f() * 1.0471976f, 10.f + 20.f * rng.f(), 1.f, {}, {}, {}};
    }
    for (int k = 0; k < ns; k++)
      for (int j = 0; j < 3; j++) { sd[k].nx[j] = cosf(sd[k].th + j * 1.0471976f); sd[k].ny[j] = sinf(sd[k].th + j * 1.0471976f); }
    rowsDone = 0; phase = 0; clock = 0; tmax = 1; ph = 0;
  }
  int palIndex = 0;
  void workRows(int n) {
    const float off = (float)(rng.s & 255);
    for (; n > 0 && rowsDone < H; n--, rowsDone++) {
      const int y = rowsDone;
      for (int x = 0; x < W; x++) {
        float bt = 1e9f; int best = 0; float bc3 = 0;
        const float noise = kind == 1 ? 0.7f + 0.6f * fbm2(x / 6.f + off, y / 6.f, 2) : 1.f;
        for (int k = 0; k < ns; k++) {
          const Seed& s = sd[k];
          const float dx = x + 0.5f - s.x, dy = y + 0.5f - s.y;
          float t;
          if (kind == 0) {  // a hexagon: the largest projection on its three side normals
            const float m = fmaxf(fabsf(dx * s.nx[0] + dy * s.ny[0]), fmaxf(fabsf(dx * s.nx[1] + dy * s.ny[1]), fabsf(dx * s.nx[2] + dy * s.ny[2])));
            t = s.t0 + m / s.v;
            if (t < bt) { bt = t; best = k; }
          } else {  // six arms: faster along them, ragged
            const float d2 = dx * dx + dy * dy, id = d2 > 1e-6f ? fastRsqrt(d2) : 0.f, d = d2 * id;
            const float c = (dx * s.nx[0] + dy * s.ny[0]) * id;
            const float c3 = fabsf(4 * c * c * c - 3 * c), a2 = c3 * c3, arm = a2 * a2 * a2;
            t = s.t0 + d / (s.v * (0.45f + 0.8f * arm) * noise * 1.6f);
            if (t < bt) { bt = t; best = k; bc3 = c3; }
          }
        }
        const int i = y * W + x;
        own[i] = (uint8_t)best; arr[i] = bt;
        if (kind == 0) {
          const Seed& s = sd[best];
          const float pr = (x * s.nx[0] + y * s.ny[0]) / 3.2f;
          tex[i] = (uint8_t)(127.5f + 127.5f * fcos(pr * 6.2831853f));
        } else {
          float sp = bc3 * bc3; sp *= sp; sp *= sp; sp = sp * sp * sp;  // |cos 3a| ^ 24
          tex[i] = (uint8_t)(255.f * clampf(sp, 0.f, 1.f));
        }
      }
    }
    if (rowsDone >= H) {  // all worked out: grow until 99.5 % has frozen / crystallised
      float mx = 0, sum = 0;
      for (int i = 0; i < W * H; i++) { mx = fmaxf(mx, arr[i]); sum += arr[i]; }
      tmax = fminf(mx, sum / (W * H) * 2.2f);
      phase = 1; clock = 0;
    }
  }

 public:
  ~CrystalDomains() { release(); }
  void release() override { free(own); free(arr); free(tex); own = nullptr; arr = nullptr; tex = nullptr; }
  bool atBreak() const override { return phase == 2; }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
    own = (uint8_t*)malloc(W * H); arr = (float*)malloc(sizeof(float) * W * H); tex = (uint8_t*)malloc(W * H);
    phase = -1;
  }
  void step(float dt, const Params& p) override {
    if (!own || !arr || !tex) return;
    T += dt;
    palIndex = p.palette % NUM_PALETTES;
    if (phase < 0 || optIndex(p.amount, 2) != kind) { newRound(p); return; }
    if (phase == 0) { workRows(fmaxf(4, H / 8)); return; }
    const float grow = tmax / 22.f;  // a round's growth takes about 22 s at 1x
    if (phase == 1) { clock += dt * grow; if (clock >= tmax * 1.05f) { phase = 2; ph = 0; } }
    else if (phase == 2) { ph += dt; if (ph > 12.f) { phase = 3; ph = 0; } }
    else if (phase == 3) {
      ph += dt;
      if (kind == 1) clock -= dt * grow * 3.f;  // thaw: the reverse, quicker
      if ((kind == 0 && ph > 2.5f) || (kind == 1 && clock < 0)) newRound(p);
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (!own || !arr || !tex) return;
    const Pal& P = pal(p.palette);
    const float fade = phase == 3 && kind == 0 ? fmaxf(0.f, 1.f - ph / 2.5f) : 1.f;
    const float now = phase == 0 ? -1.f : clock, front = tmax * 0.012f;
    const bool hueIce = P.hue;  // the hue palettes have no ice colour of their own: use the plain ice look
    const Col water = hueIce ? Col{8, 30, 48} : mix(P.dark, {8, 30, 48}, 0.5f);
    const Col iceLo = hueIce ? Col{70, 120, 160} : mix(P.dark, P.bright, 0.35f), iceHi = hueIce ? Col{215, 235, 250} : P.bright;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int i = y * W + x;
        const bool done = phase > 0 && rowsDone >= H && arr[i] <= now;
        Col c;
        if (kind == 0) {
          if (!done) {
            const float n = noise2(x / 10.f + T * 0.05f, y / 10.f);
            c = mix(mul(P.dark, 0.9f), mul(P.dark, 1.6f), n);
          } else {
            const Seed& s = sd[own[i]];
            c = mul(s.c, 0.82f + 0.18f * tex[i] * (1.f / 255.f));
            const bool edge = (x + 1 < W && own[i + 1] != own[i]) || (y + 1 < H && own[i + W] != own[i]);
            if (edge) c = mul(c, 0.25f);
            const float age = now - arr[i];
            if (age < front) c = mix(c, {255, 255, 255}, 0.7f * (1.f - age / front));
          }
          c = mix(mul(P.dark, 0.9f), c, fade);
        } else {
          if (!done) {
            const float n = noise2(x / 8.f + T * 0.1f, y / 5.f);
            c = mul(water, 0.75f + 0.6f * n);
          } else {
            const float age = fminf(1.f, (now - arr[i]) / (tmax * 0.15f));
            const float n = hash2f(x, y, own[i]) * 0.5f + noise2(x / 3.f + own[i] * 7, y / 3.f) * 0.5f;
            const float b = 0.55f + 0.25f * n + 0.3f * tex[i] * (1.f / 255.f);
            c = mix(iceLo, iceHi, clampf(b * (0.6f + 0.4f * age), 0.f, 1.f));
            const bool edge = (x + 1 < W && own[i + 1] != own[i]) || (y + 1 < H && own[i + W] != own[i]);
            if (edge) c = mix(c, {255, 255, 255}, 0.35f);
            const float fa = now - arr[i];
            if (fa < front * 1.3f) c = mix(c, {255, 255, 255}, 0.6f * (1.f - fa / (front * 1.3f)));
          }
        }
        out[i] = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(domains, fx::effect<fx::CrystalDomains>("domains", "Crystal domains")
    .group("science", 65)
    .amount(0)
    .amount2(50)
    .cycleChoices(120)
    .card(R"card(cl:['Dark','Middle','Bright'],amt:'Kind',amtOpts:['Crystal domains','Ice freezing'],amt2:'Crystals',pals:[['Polarised light','#ff3c3c','#3cc8ff'],['Bismuth','#ff9ad2','#ffd278'],['Ice','#081e30','#d7ebfa'],['Amethyst','#1e0832','#dc96ff'],['Emerald','#041e12','#78ffaa'],['Copper','#280e06','#ff965a'],['Gold','#1e1404','#ffdc6e'],['Mono','#0a0a0c','#ebebf0']])card"));
