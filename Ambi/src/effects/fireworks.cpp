#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Fireworks
// Rockets rise from behind a city skyline and burst: peonies, chrysanthemums, drooping willows,
// rings, crossettes that split, glitter and palms, each lighting up the sky for a moment, with a
// quick finale now and then. Amount = how often, amount2 = burst size, flag = reflections in water,
// amount3 = extra brightness (off, or a 2 x 2 white flash at each burst's centre that the panel lights far
// brighter for a moment).
class Fireworks : public Effect {
  static const int MAXP = 1600;
  enum { ROCKET = 0, SPARK, EMBER, SPLIT, GLITTER, COMET };
  struct Pt { float x, y, vx, vy, age, life; Col c; uint8_t kind, drag; };
  Pt* pt = nullptr;
  float* cv = nullptr;  // glowing trails (r, g, b planes)
  int np = 0;
  float launchAcc = 0, finaleT = 0, finaleLeft = 0, flash = 0, flX = 0, flY = 0;
  Col flC = {0, 0, 0};
  int boostLeft = 0;  // extra brightness: frames left of the newest burst shown on its own (its first instant)
  float sky[160];       // skyline height per column
  struct Pal { Col top, hor, c[5]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{1, 2, 10}, {14, 12, 30}, {{255, 60, 60}, {60, 255, 120}, {80, 140, 255}, {255, 200, 60}, {230, 80, 255}}},   // festival
        {{2, 1, 4}, {20, 12, 10}, {{255, 200, 90}, {255, 230, 160}, {255, 160, 50}, {255, 250, 230}, {255, 120, 40}}}, // gold
        {{1, 1, 8}, {10, 12, 30}, {{255, 40, 50}, {255, 255, 255}, {60, 100, 255}, {255, 90, 90}, {150, 180, 255}}},   // red, white and blue
        {{3, 0, 8}, {22, 6, 30}, {{255, 40, 200}, {40, 230, 255}, {170, 80, 255}, {255, 120, 220}, {120, 255, 230}}},  // neon
        {{1, 1, 4}, {12, 12, 20}, {{230, 235, 255}, {200, 210, 240}, {255, 255, 255}, {170, 190, 230}, {240, 240, 250}}},  // silver
        {{3, 0, 4}, {20, 6, 14}, {{255, 90, 150}, {255, 170, 200}, {220, 60, 120}, {255, 220, 230}, {255, 120, 90}}},     // rose
        {{0, 1, 6}, {4, 12, 26}, {{40, 160, 255}, {60, 240, 220}, {150, 220, 255}, {20, 100, 255}, {200, 250, 255}}},     // ocean
        {{1, 2, 4}, {8, 16, 14}, {{60, 255, 100}, {255, 210, 80}, {160, 255, 120}, {255, 240, 170}, {40, 200, 80}}},      // green and gold
    };
    return P[i % NUM_PALETTES];
  }
  // custom colours: the night sky and three colours for the shells
  int customColours() const override { return 4; }
  static Pal use(const Params& p) {
    if (!p.direct) return pal(p.palette);
    const Col s = directCol(p, 0), a = directCol(p, 1), b = directCol(p, 2), c = directCol(p, 3);
    return {s, add(s, mul(mix(a, c, 0.5f), 0.06f)), {a, b, c, mix(a, b, 0.5f), mix(b, c, 0.5f)}};
  }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, P.top); for (int k = 0; k < 3; k++) putCol(rgb, k + 1, P.c[k]);
  }
  float waterY(bool water) const { return water ? H * 0.74f : (float)H; }
  Pt* newPt() { return np < MAXP ? &pt[np++] : nullptr; }
  void launch(bool water) {
    Pt* r = newPt();
    if (!r) return;
    const float base = waterY(water), g = H * 0.5f;
    float top = base * (0.12f + 0.3f * rng.f());
    r->x = W * (0.12f + 0.76f * rng.f()); r->y = base - 2.f;
    r->vy = -sqrtf(2.f * g * (r->y - top)); r->vx = (rng.f() - 0.5f) * W * 0.06f;
    r->age = 0; r->life = 10.f; r->kind = ROCKET; r->drag = 0; r->c = {255, 200, 140};
  }
  void burst(float x, float y, const Params& p) {
    const Pal P = use(p);
    const float R = fminf(W, H) * (0.16f + 0.16f * p.amount2) * (0.75f + 0.5f * rng.f());
    Col c1 = P.c[rng.next() % 5], c2 = (rng.next() & 1) ? c1 : P.c[rng.next() % 5];
    int type = rng.next() % 7;
    flash = 1.f; flX = x; flY = y; flC = c1; boostLeft = 1;
    int n = 40 + (int)(70.f * p.amount2);
    const float k = 2.4f;  // drag: sparks coast out to about R
    for (int i = 0; i < n; i++) {
      Pt* q = newPt();
      if (!q) break;
      float a = rng.f() * 6.2832f, sp;
      if (type == 3) sp = 1.f;                                  // ring
      else { float z = rng.f() * 2.f - 1.f; sp = sqrtf(1.f - z * z); }  // sphere seen from the side
      if (type == 6 && i >= 10) { np--; break; }                // palm: a few big comets
      q->x = x; q->y = y; q->vx = cosf(a) * sp * R * k; q->vy = sinf(a) * sp * R * k * (type == 3 ? 0.55f : 1.f);
      q->age = 0; q->c = (i & 1) ? c1 : c2; q->drag = 1;
      switch (type) {
        case 2: q->kind = EMBER; q->c = mix(P.c[3], Col{255, 190, 90}, 0.6f); q->life = 2.6f + rng.f(); q->vx *= 0.75f; q->vy *= 0.75f; break;  // willow
        case 4: q->kind = SPLIT; q->life = 0.55f + 0.1f * rng.f(); break;  // crossette
        case 5: q->kind = GLITTER; q->life = 1.4f + 0.5f * rng.f(); break;
        case 6: q->kind = COMET; q->life = 1.6f + 0.4f * rng.f(); q->c = mix(c1, Col{255, 220, 150}, 0.5f); break;
        default: q->kind = SPARK; q->life = (type == 1 ? 1.5f : 1.1f) + 0.4f * rng.f(); break;  // peony / chrysanthemum
      }
    }
  }
  void deposit(float x, float y, Col c, float a) {
    int x0 = (int)floorf(x - 0.5f), y0 = (int)floorf(y - 0.5f);
    float fx = x - 0.5f - x0, fy = y - 0.5f - y0;
    const int WH = W * H;
    for (int k = 0; k < 4; k++) {
      int X = x0 + (k & 1), Y = y0 + (k >> 1);
      if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
      float w = a * ((k & 1) ? fx : 1.f - fx) * ((k >> 1) ? fy : 1.f - fy);
      int o = Y * W + X;
      cv[o] += c.r * w; cv[WH + o] += c.g * w; cv[2 * WH + o] += c.b * w;
    }
  }
 public:
  ~Fireworks() { free(pt); free(cv); }
  void release() override { free(pt); free(cv); pt = nullptr; cv = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; np = 0; launchAcc = 0.8f; finaleT = 0; finaleLeft = 0; flash = 0; boostLeft = 0;
    free(pt); free(cv);
    pt = (Pt*)malloc(sizeof(Pt) * MAXP);
    cv = (float*)calloc(3 * w * h, sizeof(float));
    // a city skyline: blocks of buildings, a few towers
    float x = 0;
    while (x < w && x < 160) {
      float bw = 3.f + rng.f() * 7.f, bh = 2.f + rng.f() * (h * 0.07f) + (rng.f() < 0.15f ? h * 0.08f : 0.f);
      for (int i = (int)x; i < (int)(x + bw) && i < 160; i++) sky[i] = bh;
      x += bw;
    }
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (boostLeft > 0) boostLeft--;
    if (!pt || !cv) return;
    const bool water = p.flag;
    // launches: a steady show, and a quick finale about once a minute
    launchAcc += dt * (0.25f + 1.6f * p.amount);
    finaleT += dt;
    if (finaleT > 30.f) { finaleT = 0; finaleLeft = 5 + (int)(rng.f() * 4); }
    if (finaleLeft > 0) launchAcc += dt * 4.f;
    while (launchAcc >= 1.f) { launchAcc -= 1.f; launch(water); if (finaleLeft > 0) finaleLeft--; }
    const int WH = W * H;
    const float keep = expf(-dt / 0.09f);
    for (int i = 0; i < 3 * WH; i++) cv[i] *= keep;
    flash *= expf(-dt / 0.12f);
    const float g = H * 0.5f;
    const float dragEmber = expf(-1.6f * dt), dragSpark = expf(-2.4f * dt);
    int k = 0;
    const int n0 = np;
    for (int i = 0; i < n0; i++) {
      Pt q = pt[i];
      q.age += dt;
      float t = q.age / q.life;
      bool alive = t < 1.f;
      if (q.kind == ROCKET) {
        q.vy += g * dt; q.x += q.vx * dt; q.y += q.vy * dt;
        deposit(q.x + (rng.f() - 0.5f) * 0.6f, q.y, {255, 170, 90}, 2.2f * dt / 0.0083f * 0.06f);
        if (q.vy > -H * 0.08f) { burst(q.x, q.y, p); alive = false; }
      } else {
        float gg = q.kind == EMBER ? g * 0.55f : g * 0.35f;
        float e = q.kind == EMBER ? dragEmber : dragSpark;
        q.vx *= e; q.vy = q.vy * e + gg * dt;
        q.x += q.vx * dt; q.y += q.vy * dt;
        // brightness: hot white flash at first, fading out; glitter twinkles
        float b = (1.f - smoothstepf(0.55f, 1.f, t));
        Col c = mix(Col{255, 245, 230}, q.c, smoothstepf(0.f, 0.15f, t));
        if (q.kind == EMBER) c = mix(c, Col{200, 60, 10}, smoothstepf(0.4f, 1.f, t));
        if (q.kind == GLITTER && t > 0.4f) b *= (hash1((int)(T * 40.f) * 977 + i) > 0.55f) ? 1.6f : 0.15f;
        float w = (q.kind == COMET ? 3.f : 1.2f) * b * dt / 0.0083f * 0.12f;
        deposit(q.x, q.y, c, w);
        // willows and palms shed sparks that hang behind them
        if ((q.kind == EMBER || q.kind == COMET) && np < MAXP && (rng.next() & 3) == 0) {
          Pt& s = pt[np++];
          s = {q.x, q.y, 0.f, 0.f, 0.f, 0.5f + 0.5f * rng.f(), mul(c, 0.55f), SPARK, 0};
        }
        if (q.kind == SPLIT && !alive) {  // crossette: splits into four
          for (int m = 0; m < 4 && np < MAXP; m++) {
            Pt& s = pt[np++];
            float a = m * 1.5708f + 0.785f, v = fminf(W, H) * 0.32f;
            s = {q.x, q.y, cosf(a) * v + q.vx, sinf(a) * v + q.vy, 0.f, 0.6f, q.c, SPARK, 1};
          }
        }
      }
      if (q.y > H + 2 || q.x < -4 || q.x > W + 4) alive = false;
      if (alive) pt[k++] = q;
    }
    // sparks added during the loop sit after n0: keep them
    for (int i = n0; i < np; i++) pt[k++] = pt[i];
    np = k;
  }
  // extra brightness: as a shell bursts, a 2 x 2 white flash at its centre on top of the scene, which the
  // panel makes far brighter for a moment (boostKeepsPicture)
  static const int FLASH = 2;  // the flash's size in pixels
  void flashBox(int& x0, int& y0) const { x0 = (int)floorf(flX) - 1; y0 = (int)floorf(flY) - 1; }
  bool boostMask(const Params& p, uint8_t* cols, uint8_t* rows) const override {
    if (!flashOn(clampf(p.amount3, 0.f, 1.f)) || boostLeft <= 0) return false;
    int x0, y0;
    flashBox(x0, y0);
    bool any = false;
    for (int k = 0; k < FLASH; k++) {
      if (x0 + k >= 0 && x0 + k < W) { cols[x0 + k] = 1; any = true; }
      if (y0 + k >= 0 && y0 + k < H) rows[y0 + k] = 1;
    }
    return any;
  }
  bool boostKeepsPicture() const override { return true; }
  // extra brightness (amount3, a dropdown): off, or how and how long
  bool boostOnTop(const Params& p) const override { return flashOnTop(clampf(p.amount3, 0.f, 1.f)); }
  int boostFrames(const Params& p) const override { return flashFrames(clampf(p.amount3, 0.f, 1.f)); }
  bool boostFlash(const Params& p, RGB* out) const override {
    if (!flashOn(clampf(p.amount3, 0.f, 1.f)) || boostLeft <= 0) return false;
    int x0, y0;
    flashBox(x0, y0);
    for (int y = y0; y < y0 + FLASH; y++)
      for (int x = x0; x < x0 + FLASH; x++)
        if (x >= 0 && y >= 0 && x < W && y < H) out[y * W + x] = {255, 255, 255};
    return true;
  }
  // the trails' glow, 255 (1 - exp(-v / 160)), from a table (v in steps of 1, interpolated)
  static const int TONE_N = 1024;
  static const float* toneLut() {
    static float t[TONE_N + 1];
    static bool init = false;
    if (!init) { for (int i = 0; i <= TONE_N; i++) t[i] = 255.f * (1.f - expf(-i / 160.f)); init = true; }
    return t;
  }
  static inline float tone(const float* t, float v) {
    if (v <= 0.f) return 0.f;
    if (v >= TONE_N) return t[TONE_N];
    const int i = (int)v;
    return t[i] + (t[i + 1] - t[i]) * (v - i);
  }
  void draw(RGB* out, const Params& p) override {
    drawScene(out, p);
    if (flashOn(clampf(p.amount3, 0.f, 1.f)) && boostLeft > 0) {  // extra brightness: the burst's first instant, a white flash on top
      int x0, y0;
      flashBox(x0, y0);
      for (int y = y0; y < y0 + FLASH; y++)
        for (int x = x0; x < x0 + FLASH; x++)
          if (x >= 0 && y >= 0 && x < W && y < H) out[y * W + x] = {255, 255, 255};
    }
  }
  void drawScene(RGB* out, const Params& p) {
    const Pal P = use(p);
    const bool water = p.flag;
    const float wy = waterY(water);
    const int WH = W * H;
    const float fr = fminf(W, H) * 0.9f;
    // the glow round a burst, exp(-(dx² + dy²) * 3), split into a column and a row factor
    const bool glow = flash > 0.01f;
    float gx[256], gy[256];
    if (glow) {
      for (int x = 0; x < W && x < 256; x++) { float d = (x - flX) / fr; gx[x] = expf(-d * d * 3.f); }
      for (int y = 0; y < H && y < 256; y++) { float d = (y - flY) / fr; gy[y] = 0.18f * flash * expf(-d * d * 3.f); }
    }
    const float* tl = toneLut();
    for (int y = 0; y < H; y++) {
      if (y >= (int)wy) break;
      Col bg = mix(P.top, P.hor, clampf(y / wy, 0.f, 1.f));
      for (int x = 0; x < W; x++) {
        int o = y * W + x;
        Col c = bg;
        if (glow && x < 256 && y < 256) c = add(c, mul(flC, gx[x] * gy[y]));  // the sky lights up round a burst
        if (cv) { c.r += tone(tl, cv[o]); c.g += tone(tl, cv[WH + o]); c.b += tone(tl, cv[2 * WH + o]); }
        // skyline in front, with a few lit windows
        float bh = x < 160 && !p.flag2 ? sky[x] : 0.f;  // flag2: no city
        if (y >= wy - bh) {
          c = mix(Col{3, 3, 6}, mul(flC, 0.05f * flash), 0.5f);
          if (((x + 1) % 3 == 0) && (y % 3 == 1) && hash2(x, y) > 0.78f && y < wy - 1) c = {120, 90, 40};
        }
        out[o] = toRGB(c);
      }
    }
    // water: the scene above, mirrored, dimmed and rippling
    for (int y = (int)wy; y < H; y++) {
      float d = y - wy;
      for (int x = 0; x < W; x++) {
        int sx = (int)(x + (noise2(x * 0.15f, y * 0.9f + T * 1.5f) - 0.5f) * (1.f + d * 0.35f));
        int sy = (int)(wy - 1.f - d * 1.2f);
        sx = sx < 0 ? 0 : (sx >= W ? W - 1 : sx);
        sy = sy < 0 ? 0 : sy;
        RGB s = out[sy * W + sx];
        float k = 0.5f * (1.f - 0.4f * d / (H - wy + 1.f));
        out[y * W + x] = toRGB({s.r * k + 2.f, s.g * k + 3.f, s.b * k + 8.f});
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(fireworks, fx::effect<fx::Fireworks>("fireworks", "Fireworks")
    .group("sky", 100)
    .amount2(50)
    .amount3(0)  // extra brightness off
    .card(R"card(tog2:'Reflections in water',tog3:'Hide the city',amt3:'Extra brightness (a bright white flash as each burst opens)',amt3Opts:['Off','On top of the picture, 1 frame (8 ms)','On top of the picture, 2 frames (17 ms)','On top of the picture, 3 frames (25 ms)','On top of the picture, 4 frames (33 ms)','On top of the picture, 6 frames (50 ms)','On top of the picture, 8 frames (67 ms)','On its own, 1 frame (8 ms)','On its own, 2 frames (17 ms)','On its own, 3 frames (25 ms)','On its own, 4 frames (33 ms)','On its own, 6 frames (50 ms)','On its own, 8 frames (67 ms)'],cc:['Night sky','Shell colour 1','Shell colour 2','Shell colour 3'],cl:['Night sky','Sparks','Bright sparks'],amt:'How often',amt2:'Burst size',pals:[['Festival','#ff3c3c','#50a0ff'],['Gold','#ffa032','#fff0c8'],['Red, white and blue','#ff2832','#3c64ff'],['Neon','#ff28c8','#28e6ff'],['Silver','#aabee6','#ffffff'],['Rose','#ff5a96','#ffaac8'],['Ocean','#28a0ff','#3cf0dc'],['Green and gold','#3cff64','#ffd250']])card"));
