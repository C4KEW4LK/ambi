#pragma GCC optimize("O2")
#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Voxel landscape
// A slow flight over an endless (wrapping) landscape, drawn column by column from a height map, front
// to back, the way early flight games did. Its biomes come from temperature (cooler higher up) and
// moisture maps: sea and beaches, grassland, forest, swamp, savanna, desert dunes, red banded mesas,
// tundra, taiga, bare rock and snowy peaks, with plains and mountain ranges between. The flight looks
// ahead: it steers round high ground and climbs early, so it never flies into a hill.
// Amount = how high the mountains, amount2 = flying height, amount3 = the world (earthlike, or one of
// seven others that colour the same biomes their own way: lava seas, ice, sulphur, crystal...).
// The palette is the time of day.
class VoxelLandscape : public Effect {
  static const int N = 256, MASK = N - 1;
  uint32_t* map = nullptr;  // per texel: height (top 8 bits), liquid (bit 16), glows (bit 17), colour RGB565 (low 16)
  uint8_t* tmp = nullptr;   // heights while building
  // the map averaged down to 128, 64 and 32 across (same packing): far off, where one pixel spans several
  // texels, sampling one of them at random flickers as we fly; these give the average instead
  static const int NMIP = 3;
  uint32_t* mip[NMIP] = {nullptr, nullptr, nullptr};
  bool mipsOK = false;
  int built = 0;            // rows of heights, then rows of colours, done (2 N = ready)
  float px = 0, py = 0, phi = 0, camh = 200, turn = 0, wander = 0;
  int* ybuf = nullptr;
  static const int WL = 86;  // sea level (0..255)

  // value noise that tiles every `per` cells
  static float tn(float x, float y, int per) {
    const float fx = floorf(x), fy = floorf(y);
    int ix = (int)fx, iy = (int)fy;
    float u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    const int x0 = ((ix % per) + per) % per, y0 = ((iy % per) + per) % per, x1 = (x0 + 1) % per, y1 = (y0 + 1) % per;
    return lerpf(lerpf(hash2(x0, y0), hash2(x1, y0), u), lerpf(hash2(x0, y1), hash2(x1, y1), u), v);
  }
  static float tfbm(float x, float y, int per, int oct) {
    float s = 0, a = 0.5f, t = 0;
    for (int i = 0; i < oct; i++) { s += a * tn(x, y, per); t += a; x *= 2; y *= 2; per *= 2; a *= 0.5f; }
    return s / t;
  }
  float o1 = 0, o2 = 0, o3 = 0, o4 = 0;  // offsets (a different world each time)
  // both stretched out from the middle, so every biome turns up
  float temp(int x, int y) const { return 0.5f + (tfbm(x / 128.f + o1, y / 128.f, 2, 2) - 0.5f) * 2.0f; }
  float moist(int x, int y) const { return 0.5f + (tfbm(x / 96.f, y / 96.f + o2, 3, 2) * 0.85f + 0.15f * tn(x / 16.f, y / 16.f + o2, 16) - 0.5f) * 2.2f; }
  float heightAt(int x, int y, float mtn) const {
    const float ridge = tfbm(x / 64.f + o3, y / 64.f, 4, 2);                  // where the mountain ranges are
    const float m = clampf((ridge - 0.56f) * 4.f, 0.f, 1.f);
    const float detail = tfbm(x / 32.f, y / 32.f + o4, 8, 5);
    const float plains = 0.27f + 0.18f * detail;
    const float mountains = powf(detail, 1.3f) * (0.7f + 0.6f * mtn) + 0.12f;
    return clampf(lerpf(plains, mountains, m), 0.f, 1.f);
  }
  static uint16_t rgb565(Col c) {
    const int r = (int)clampf(c.r, 0, 255), g = (int)clampf(c.g, 0, 255), b = (int)clampf(c.b, 0, 255);
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
  }
  static Col from565(uint32_t v) { return {(float)((v >> 11) & 31) * 8.226f, (float)((v >> 5) & 63) * 4.048f, (float)(v & 31) * 8.226f}; }
  // biomes; each world gives every one a pair of colours (texture or depth mixes between them)
  enum { SEA, ICESEA, BEACH, SHINGLE, SNOW, ROCK, MESA, DUNE, SAVANNA, TAIGA, TUNDRA, SWAMP, POOL, FOREST, TREE, GRASS, NB };
  static const int NWORLD = 8;
  struct World { uint8_t sea; Col c[NB][2]; };  // sea: 0 water (glints), 1 glowing liquid, 2 solid (salt flats)
  static const World& world(int i) {
    static const World Wd[NWORLD] = {
      {0, {{{60,150,180},{20,60,140}}, {{200,225,240},{150,190,220}}, {{215,200,140},{215,200,140}}, {{150,150,145},{150,150,145}},  // earthlike
           {{230,235,245},{255,255,255}}, {{110,100,90},{140,130,118}}, {{170,80,45},{220,140,90}}, {{205,170,105},{235,205,140}},
           {{160,160,70},{185,175,90}}, {{25,65,45},{40,85,55}}, {{130,130,100},{150,148,115}}, {{55,75,35},{75,90,45}},
           {{50,80,70},{50,80,70}}, {{30,95,35},{45,115,45}}, {{20,70,25},{20,70,25}}, {{80,150,55},{105,170,65}}}},
      {0, {{{150,60,170},{60,20,110}}, {{220,190,240},{180,150,220}}, {{230,150,90},{230,150,90}}, {{120,100,140},{120,100,140}},  // alien
           {{200,240,235},{235,255,250}}, {{70,60,100},{95,85,130}}, {{60,160,170},{120,210,200}}, {{220,120,80},{245,160,110}},
           {{200,90,40},{225,120,60}}, {{40,30,90},{60,45,120}}, {{150,120,160},{170,140,180}}, {{120,40,90},{150,60,110}},
           {{220,220,60},{220,220,60}}, {{170,40,130},{200,60,160}}, {{110,20,90},{110,20,90}}, {{40,170,150},{70,200,170}}}},
      {1, {{{230,70,10},{255,180,50}}, {{110,35,15},{150,50,20}}, {{40,35,35},{40,35,35}}, {{60,50,45},{60,50,45}},  // lava world
           {{150,145,140},{175,170,165}}, {{45,40,40},{70,62,58}}, {{90,30,20},{140,55,30}}, {{80,75,72},{110,104,100}},
           {{60,45,40},{80,60,50}}, {{30,25,25},{45,35,32}}, {{85,80,78},{100,95,92}}, {{50,30,25},{70,40,30}},
           {{255,110,20},{255,110,20}}, {{35,30,30},{55,45,40}}, {{150,40,15},{150,40,15}}, {{55,50,50},{75,68,65}}}},
      {0, {{{80,140,170},{30,70,120}}, {{210,230,245},{170,205,230}}, {{190,205,215},{190,205,215}}, {{120,130,140},{120,130,140}},  // ice world
           {{235,240,250},{255,255,255}}, {{70,80,95},{100,110,125}}, {{150,190,225},{200,225,245}}, {{215,228,240},{240,246,252}},
           {{180,200,215},{200,215,228}}, {{40,60,75},{60,80,95}}, {{160,175,185},{180,192,200}}, {{120,170,200},{150,195,220}},
           {{60,110,160},{60,110,160}}, {{200,215,230},{225,235,245}}, {{90,130,170},{90,130,170}}, {{220,232,244},{240,246,252}}}},
      {2, {{{235,225,205},{215,200,175}}, {{240,235,225},{240,235,225}}, {{200,120,70},{200,120,70}}, {{140,80,55},{140,80,55}},  // desert planet
           {{225,190,150},{240,210,170}}, {{120,60,40},{150,80,55}}, {{170,70,35},{215,120,70}}, {{210,130,70},{235,165,95}},
           {{190,110,60},{205,130,75}}, {{130,70,45},{150,85,55}}, {{175,120,85},{190,135,95}}, {{160,95,60},{180,110,70}},
           {{90,50,35},{90,50,35}}, {{180,100,55},{200,120,70}}, {{100,55,35},{100,55,35}}, {{195,115,65},{215,140,80}}}},
      {1, {{{170,230,40},{80,160,20}}, {{130,150,60},{100,120,50}}, {{120,110,70},{120,110,70}}, {{80,80,70},{80,80,70}},  // toxic
           {{190,200,150},{210,215,170}}, {{60,58,50},{85,80,70}}, {{150,140,40},{190,175,60}}, {{170,160,80},{195,185,100}},
           {{110,100,50},{130,120,60}}, {{40,45,35},{55,60,45}}, {{100,98,80},{115,112,92}}, {{70,80,30},{90,100,40}},
           {{190,255,50},{190,255,50}}, {{80,90,40},{100,110,50}}, {{50,40,60},{50,40,60}}, {{120,130,60},{140,150,70}}}},
      {0, {{{80,200,220},{60,60,180}}, {{230,220,250},{200,190,240}}, {{245,215,150},{245,215,150}}, {{200,180,210},{200,180,210}},  // fantasy
           {{250,240,255},{255,255,255}}, {{140,120,170},{170,150,200}}, {{230,120,150},{250,170,190}}, {{245,210,140},{255,230,170}},
           {{230,190,90},{245,210,110}}, {{50,60,120},{70,85,150}}, {{190,200,170},{210,215,190}}, {{60,130,110},{80,150,125}},
           {{250,120,200},{250,120,200}}, {{220,110,170},{245,140,195}}, {{150,60,120},{150,60,120}}, {{90,200,120},{120,225,140}}}},
      {1, {{{170,90,255},{90,40,200}}, {{220,200,255},{190,170,250}}, {{200,220,240},{200,220,240}}, {{150,160,190},{150,160,190}},  // crystal
           {{240,250,255},{255,255,255}}, {{60,70,110},{90,100,150}}, {{120,220,240},{200,250,255}}, {{190,170,240},{220,205,255}},
           {{100,200,220},{140,225,240}}, {{40,50,110},{60,75,150}}, {{150,160,200},{175,185,220}}, {{80,120,190},{100,145,215}},
           {{255,140,240},{255,140,240}}, {{80,160,230},{120,190,250}}, {{50,110,200},{50,110,200}}, {{110,140,220},{140,170,240}}}},
    };
    return Wd[i % NWORLD];
  }
  bool ready = false;  // the map has been made once
  int wid = 0;  // the world the colours were made for
  // which biome a texel is, and where between its two colours (k, 0..1)
  int biome(int x, int y, int h, float& k) const {
    const float hf = h / 255.f;
    const float jit = (hash2(x, y) - 0.5f) * 0.05f;  // ragged edges between biomes
    const float t = temp(x, y) - fmaxf(0.f, hf - 0.35f) * 0.6f + jit, m = moist(x, y) + jit;
    k = 0.3f + 0.4f * hash2(x * 3 + 1, y * 5 + 2);  // gentle texture: strong speckle shimmers in flight
    if (h <= WL) { k = clampf((WL - h) / 40.f, 0.f, 1.f); return t < -0.12f ? ICESEA : SEA; }  // lighter in the shallows
    if (h < WL + 4) return t < 0.12f ? SHINGLE : BEACH;
    if (hf > 0.8f || t < -0.08f) return SNOW;
    if (hf > 0.66f) return ROCK;
    if (t > 0.62f && m < 0.38f) {
      if (hf > 0.42f) { k = 0.5f + 0.5f * fsin(hf * 90.f); return MESA; }  // bands by height
      k = 0.5f + 0.5f * fsin(x * 0.35f + fsin(y * 0.1f) * 3.f);
      return DUNE;
    }
    if (t > 0.55f && m < 0.55f) return SAVANNA;
    if (t < 0.22f) return m > 0.45f ? TAIGA : TUNDRA;
    if (m > 0.78f && hf < 0.36f) return hash2(x * 5, y) > 0.8f ? POOL : SWAMP;
    if (m > 0.58f) return hash2(x * 7, y * 3) > 0.75f ? TREE : FOREST;
    return GRASS;
  }
  void build(int rows, float mtn) {
    for (; rows > 0 && built < 2 * N; rows--, built++) {
      if (built < N) {  // heights
        const int y = built;
        for (int x = 0; x < N; x++) tmp[y * N + x] = (uint8_t)(heightAt(x, y, mtn) * 255.f);
      } else {  // colours, lit by the slope (from the upper left), and the forests a little raised
        const int y = built - N;
        for (int x = 0; x < N; x++) {
          int h = tmp[y * N + x];
          const bool sea = h <= WL;
          float k;
          const World& Wd = world(wid);
          const int b = biome(x, y, h, k);
          Col c = mix(Wd.c[b][0], Wd.c[b][1], k);
          if (!sea) {
            const int hl = tmp[y * N + ((x - 1) & MASK)], hr = tmp[y * N + ((x + 1) & MASK)];
            const int hu = tmp[((y - 1) & MASK) * N + x], hd = tmp[((y + 1) & MASK) * N + x];
            const float sl = ((hl - hr) * 0.9f + (hu - hd) * 0.5f) * 0.045f;
            c = mul(c, clampf(1.f + sl, 0.45f, 1.5f));
          } else h = WL;
          const uint32_t kind = !sea || Wd.sea == 2 ? 0u : Wd.sea == 1 ? 3u << 16 : 1u << 16;
          map[y * N + x] = ((uint32_t)h << 24) | kind | rgb565(c);
        }
      }
    }
  }
  void buildMips() {
    const uint32_t* src = map;
    int n = N;
    for (int l = 0; l < NMIP; l++, n >>= 1) {
      const int m = n >> 1;
      uint32_t* dst = mip[l];
      for (int y = 0; y < m; y++)
        for (int x = 0; x < m; x++) {
          const uint32_t q[4] = {src[(2 * y) * n + 2 * x], src[(2 * y) * n + 2 * x + 1], src[(2 * y + 1) * n + 2 * x], src[(2 * y + 1) * n + 2 * x + 1]};
          int h = 0, r = 0, g = 0, b = 0, liq = 0, glow = 0;
          for (int j = 0; j < 4; j++) {
            h += q[j] >> 24; r += (q[j] >> 11) & 31; g += (q[j] >> 5) & 63; b += q[j] & 31;
            liq += (q[j] >> 16) & 1; glow += (q[j] >> 17) & 1;
          }
          dst[y * m + x] = ((uint32_t)((h + 2) >> 2) << 24) | (liq >= 2 ? 1u << 16 : 0u) | (glow >= 2 ? 1u << 17 : 0u) |
                           ((uint32_t)((r + 2) >> 2) << 11) | ((uint32_t)((g + 2) >> 2) << 5) | (uint32_t)((b + 2) >> 2);
        }
      src = dst;
    }
    mipsOK = true;
  }
  int hAt(float x, float y) const { return map[(((int)floorf(y)) & MASK) * N + (((int)floorf(x)) & MASK)] >> 24; }
  struct Pal { Col top, hor, light; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{70, 130, 225}, {195, 218, 240}, {1, 1, 1}},           // day
        {{110, 150, 210}, {250, 215, 180}, {1.05f, 0.95f, 0.85f}},  // morning
        {{60, 40, 110}, {255, 140, 80}, {1.1f, 0.75f, 0.6f}},   // sunset
        {{130, 135, 145}, {185, 188, 192}, {0.8f, 0.82f, 0.85f}},  // overcast
        {{5, 8, 25}, {30, 40, 70}, {0.3f, 0.35f, 0.5f}},        // moonlit night
        {{140, 175, 220}, {230, 238, 248}, {1.05f, 1.08f, 1.15f}},  // winter light
        {{180, 170, 140}, {225, 210, 175}, {1.f, 0.95f, 0.85f}},  // haze
        {{40, 10, 60}, {200, 90, 160}, {0.9f, 0.6f, 1.1f}},     // alien
    };
    return P[i % NUM_PALETTES];
  }

 public:
  ~VoxelLandscape() { release(); }
  void release() override {
    free(map); free(tmp); free(ybuf); map = nullptr; tmp = nullptr; ybuf = nullptr;
    free(big); free(ybig); big = nullptr; ybig = nullptr; bigN = 0;
    for (int l = 0; l < NMIP; l++) { free(mip[l]); mip[l] = nullptr; }
    mipsOK = false;
  }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0;
    map = (uint32_t*)malloc(sizeof(uint32_t) * N * N); tmp = (uint8_t*)malloc(N * N); ybuf = (int*)malloc(sizeof(int) * W);
    for (int l = 0; l < NMIP; l++) mip[l] = (uint32_t*)malloc(sizeof(uint32_t) * (N >> (l + 1)) * (N >> (l + 1)));
    mipsOK = false;
    built = 0; wid = 0; ready = false;
    o1 = rng.f() * 10; o2 = rng.f() * 10; o3 = rng.f() * 10; o4 = rng.f() * 10;
    px = rng.f() * N; py = rng.f() * N; phi = rng.f() * 6.28f; camh = 270; turn = 0;  // start high
    wander = rng.f() * 10;
  }
  void step(float dt, const Params& p) override {
    if (!map || !tmp || !ybuf) return;
    T += dt;
    const int w = optIndex(p.amount3, NWORLD);
    if (w != wid && built >= N) { wid = w; built = N; }  // new colours; the same land
    if (built < 2 * N) {  // a change of world recolours the map while we fly on
      build(24, p.amount);
      if (built >= 2 * N && mip[NMIP - 1]) buildMips();
    }
    if (built < 2 * N && !ready) return;
    ready = true;
    const float HS = 0.6f;                  // height of a map unit, in texels
    const float speed = 14.f;               // texels a second
    // look ahead along three headings: steer towards the lowest ground
    float best = 1e9f, bestA = 0;
    for (int k = -2; k <= 2; k++) {
      const float a = phi + k * 0.3f;
      float worst = 0;
      for (float d = 15; d <= 90; d += 15) worst = fmaxf(worst, (float)hAt(px + cosf(a) * d, py + sinf(a) * d) * (1.f - d / 300.f));
      const float cost = worst + fabsf(k) * 6.f;
      if (cost < best) { best = cost; bestA = k * 0.3f; }
    }
    wander += dt * 0.15f;
    const float want = bestA * 0.8f + 0.25f * (noise1(wander) - 0.5f);
    turn += (want - turn) * fminf(1.f, dt * 1.5f);
    phi += turn * dt * 0.6f;
    px += cosf(phi) * speed * dt; py += sinf(phi) * speed * dt;
    px -= floorf(px / N) * N; py -= floorf(py / N) * N;
    // height: clear everything ahead that the view could run into, climbing early, sinking slowly
    float ahead = 0;
    for (float d = 0; d <= 70; d += 5) {
      const float spread = 6.f + d * 0.4f;
      for (int s = -1; s <= 1; s++)  // ground further off may stand a little above us: we climb as we near it
        ahead = fmaxf(ahead, hAt(px + cosf(phi) * d - sinf(phi) * s * spread, py + sinf(phi) * d + cosf(phi) * s * spread) * HS - d * 0.2f);
    }
    const float target = ahead + 8.f + 34.f * p.amount2;
    camh += (target - camh) * fminf(1.f, dt * (target > camh ? 2.5f : 0.4f));
    if (camh < hAt(px, py) * HS + 6.f) camh = hAt(px, py) * HS + 6.f;
  }
  RGB* big = nullptr;
  int bigN = 0;
  int* ybig = nullptr;
  void draw(RGB* out, const Params& p) override {
    if (!map || !ybuf) return;
    // drawn at twice the panel's resolution both ways, then averaged down: against a 4 x 4 supersampled
    // picture the error is about 60% less and its flicker frame to frame 40% less (1 x 2 or 2 x 1 do
    // about half as well). It takes about 45 ms a frame on the board at 128 x 64, against 19.
    const int sx = 2, sy = 2;
    if (sx == 1 && sy == 1) { view(out, W, H, ybuf, p); return; }
    const int w = W * sx, h = H * sy;
    if (bigN != w * h) {
      free(big); free(ybig);
      big = (RGB*)malloc(sizeof(RGB) * w * h); ybig = (int*)malloc(sizeof(int) * w);
      bigN = big && ybig ? w * h : 0;
    }
    if (!bigN) { view(out, W, H, ybuf, p); return; }
    view(big, w, h, ybig, p);
    const int n = sx * sy, half = n / 2;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        int r = 0, g = 0, b = 0;
        for (int j = 0; j < sy; j++) {
          const RGB* q = big + (y * sy + j) * w + x * sx;
          for (int i = 0; i < sx; i++) { r += q[i].r; g += q[i].g; b += q[i].b; }
        }
        out[y * W + x] = {(uint8_t)((r + half) / n), (uint8_t)((g + half) / n), (uint8_t)((b + half) / n)};
      }
  }
  // the view drawn into w x h pixels (the panel's, or finer)
  void view(RGB* out, int w, int h, int* yb, const Params& p) {
    const Pal& P = pal(p.palette);
    const float hz = h * 0.32f;  // horizon row
    for (int y = 0; y < h; y++) {
      const Col c = mix(P.top, P.hor, clampf(y / hz, 0.f, 1.f));
      for (int x = 0; x < w; x++) out[y * w + x] = toRGB(c);
    }
    if (!ready) return;
    // a camera with square pixels: about 85 degrees across the panel's longer side, so a wide panel sees
    // wide and a tall one sees tall (about 49 degrees the other way on a 2:1 panel)
    const float HS = 0.6f, scl = (W > H ? W : H) * 0.55f, D = 240.f;
    const float scx = scl * w / W, sc = scl * h / H;  // pixels per unit at distance 1, across and up
    const float hw = W * 0.5f / scl;  // half the view's width, per unit of distance
    const float fpp = 1.f / scx;      // texels a pixel spans across, per unit of distance
    const float sp = sinf(phi), cp = cosf(phi);
    const Col fogC = mix(P.hor, P.top, 0.3f);
    for (int i = 0; i < w; i++) yb[i] = h;
    float z = 1.f, dz = 0.3f;
    // turned so that the view looks along phi (x forward)
    while (z < D) {
      const float wz = z * hw;
      const float lx = px + cp * z + sp * wz, ly = py + sp * z - cp * wz;  // left end of the line at this distance
      const float rx = px + cp * z - sp * wz, ry = py + sp * z + cp * wz;
      const float ddx = (rx - lx) / w, ddy = (ry - ly) / w;
      float mx = lx, my = ly;
      const float fz = z / D, fog = fz * fz * 0.9f, iz = sc / z;
      // the finest map that still has a texel at least as big as a pixel (and the step to the next line)
      const float span = fmaxf(z * fpp, dz);
      const int lv = !mipsOK || span < 1.5f ? 0 : span < 3.f ? 1 : span < 6.f ? 2 : 3;
      const uint32_t* src = lv ? mip[lv - 1] : map;
      const int msk = (N >> lv) - 1, sh = lv, row = N >> lv;
      int lastI = -1;
      uint32_t v = 0;
      for (int i = 0; i < w; i++, mx += ddx, my += ddy) {
        // neighbouring columns close by often land on the same texel: read it (from slow PSRAM) once
        const int idx = ((((int)my) >> sh) & msk) * row + ((((int)mx) >> sh) & msk);
        if (idx != lastI) { v = src[idx]; lastI = idx; }
        const float top = (camh - (v >> 24) * HS) * iz + hz;
        const int ti = (int)top;
        if (ti >= yb[i] || yb[i] == 0) continue;
        Col c = from565(v);
        float f = fog;
        if (v & (1u << 17)) {  // glowing lava (or ooze): slow lumpy shimmer, its own light, and it shows through fog
          c = mul(c, 0.8f + 0.3f * fsin(T * 1.1f + mx * 0.45f + fsin(my * 0.3f + T * 0.7f) * 2.f));
          c = {c.r * (0.85f + 0.15f * P.light.r), c.g * (0.85f + 0.15f * P.light.g), c.b * (0.85f + 0.15f * P.light.b)};
          f *= 0.5f;
        } else {
          if (v & (1u << 16)) c = mul(c, 0.9f + 0.15f * fsin(T * 2.f + mx * 0.7f + my * 0.4f));  // water glints
          c = {c.r * P.light.r, c.g * P.light.g, c.b * P.light.b};
        }
        c = mix(c, fogC, f);
        const RGB rc = toRGB(c);
        for (int y = ti < 0 ? 0 : ti + 1; y < yb[i]; y++) out[y * w + i] = rc;
        if (ti >= 0) {  // the top pixel partly covered: a softer skyline
          const RGB o = out[ti * w + i];
          const float a = 1.f - (top - ti);
          out[ti * w + i] = toRGB(mix({(float)o.r, (float)o.g, (float)o.b}, c, a));
        }
        yb[i] = ti < 0 ? 0 : ti + 1;  // the part-covered pixel stays open: ground further off fills it (else sky shows through)
      }
      z += dz; dz *= 1.018f;
    }
  }
};

}  // namespace fx

FX_REGISTER(voxel, fx::effect<fx::VoxelLandscape>("voxel", "Voxel landscape")
    .group("nature", 90)
    .amount(50)
    .amount2(40)
    .amount3(0)
    .card(R"card(amt3:'World',amt3Opts:['Earthlike','Alien','Lava world','Ice world','Desert planet','Toxic','Fantasy','Crystal'],cl:['Dark','Middle','Bright'],amt:'Mountains',amt2:'Flying height',pals:[['Day','#4682e1','#c3daf0'],['Morning','#6e96d2','#fad7b4'],['Sunset','#3c286e','#ff8c50'],['Overcast','#828791','#b9bcc0'],['Moonlit night','#050819','#1e2846'],['Winter light','#8cafdc','#e6eef8'],['Haze','#b4aa8c','#e1d2af'],['Alien','#280a3c','#c85aa0']])card"));
