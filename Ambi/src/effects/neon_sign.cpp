#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Neon sign
// The scrolling message's text (typed on the web page) as a neon sign: letters bent from glowing tubes on
// a dark brick wall, buzzing and flickering now and then, a letter sometimes going dark for a while.
// Amount = flicker, amount2 = colours (one, each word, each line, each letter), flag = brick wall,
// flag2 = unlit tubes show (dim glass), flag3 = never lose a letter.
// The text is wrapped onto up to three lines at the largest size that fits. Each letter of the 5 x 7
// font becomes tubes joining its neighbouring dots (across, down, and diagonally where nothing else
// joins them). The distance from every pixel to the nearest tube, and which letter that is, are worked
// out once when the text or layout changes; a frame then lights each pixel by that distance (tube core
// and glow) times its letter's brightness.
class NeonSign : public Effect {
  static const int MAXL = 160;
  float* dist = nullptr;    // per pixel: distance to the nearest tube
  uint8_t* nearL = nullptr;  // per pixel: which letter (255: none near)
  uint8_t group[MAXL];      // colour of each letter: 0..2
  float bright[MAXL];       // each letter's brightness now
  float buzz[MAXL];         // seconds left buzzing
  float dark[MAXL];         // seconds left dark
  float onAt[MAXL];         // switching on at the start: when each letter lights
  int nLetters = 0, scale = 1;
  uint32_t key = 0;         // what the layout was built for
  float glowR = 4, tubeR = 1;
  static const Col* pal(int i) {
    static const Col P[NUM_PALETTES][3] = {
        {{255, 40, 30}, {40, 120, 255}, {255, 190, 30}},     // classic: red, blue, yellow
        {{255, 40, 160}, {200, 60, 255}, {255, 110, 210}},   // pink
        {{40, 140, 255}, {0, 220, 255}, {120, 90, 255}},     // blue
        {{255, 30, 20}, {255, 70, 40}, {255, 20, 60}},       // red
        {{60, 255, 80}, {170, 255, 40}, {0, 255, 170}},      // green
        {{255, 110, 0}, {255, 170, 20}, {255, 70, 10}},      // orange
        {{170, 60, 255}, {255, 40, 200}, {90, 80, 255}},     // purple
        {{255, 220, 170}, {255, 200, 140}, {255, 235, 200}}, // warm white
    };
    return P[i % NUM_PALETTES];
  }
  // lay the text out and work out the distance field
  void build(int mode) {
    const char* msg = fxMessage;
    const int n = (int)strlen(msg);
    for (int i = 0; i < W * H; i++) { dist[i] = 1e9f; nearL[i] = 255; }
    nLetters = 0;
    if (!n) return;
    // words: [start, end) in msg, and widths in dots (letters a dot apart, words three apart)
    int ws[80], we[80], ww[80], nw = 0;
    for (int i = 0; i < n && nw < 80;) {
      while (i < n && msg[i] == ' ') i++;
      if (i >= n) break;
      ws[nw] = i; ww[nw] = 0;
      while (i < n && msg[i] != ' ') { int f, w; font5x7Span(msg[i], f, w); ww[nw] += w + 1; i++; }
      we[nw] = i; ww[nw] -= 1; nw++;
    }
    if (!nw) return;
    // the largest dot spacing at which the words wrap onto three lines or fewer
    int lineOf[80], lines = 1, lw[3] = {0, 0, 0};
    for (scale = 8; scale >= 1; scale--) {
      const int maxW = (W - 2 * scale) / scale;  // dots across, with a margin
      lines = 1; int cur = 0; bool ok = true;
      for (int k = 0; k < nw && ok; k++) {
        const int add = (cur ? cur + 3 : 0) + ww[k];
        if (ww[k] > maxW) ok = false;
        else if (add <= maxW) cur = add;
        else { lines++; cur = ww[k]; }
      }
      if (ok && lines <= 3 && lines * 7 * scale + (lines - 1) * 3 * scale <= H - scale) break;
    }
    if (scale < 1) scale = 1;
    {  // place the words on lines at that size
      const int maxW = (W - 2 * scale) / scale;
      int l = 0, cur = 0;
      lw[0] = lw[1] = lw[2] = 0;
      for (int k = 0; k < nw; k++) {
        const int add = (cur ? cur + 3 : 0) + ww[k];
        if (cur && add > maxW && l < 2) { l++; cur = ww[k]; }
        else cur = add;
        lineOf[k] = l; lw[l] = cur;
      }
      lines = l + 1;
    }
    const float s = (float)scale;
    tubeR = 0.3f * s + 0.45f;
    glowR = 1.6f * s + 2.f;
    const int textH = lines * 7 * scale + (lines - 1) * 3 * scale;
    const float y0 = (H - textH) * 0.5f;
    int cx = 0, lastLine = -1;
    for (int k = 0; k < nw; k++) {
      const int l = lineOf[k];
      if (l != lastLine) { cx = 0; lastLine = l; }
      const float lx = (W - lw[l] * s) * 0.5f, ly = y0 + l * 10 * s;
      for (int i = ws[k]; i < we[k] && nLetters < MAXL; i++) {
        int f, w;
        font5x7Span(msg[i], f, w);
        const uint8_t* g = font5x7(msg[i]);
        const int id = nLetters++;
        group[id] = (uint8_t)(mode == 1 ? k % 3 : mode == 2 ? l % 3 : mode == 3 ? id % 3 : 0);
        auto lit = [&](int c, int r) { return c >= 0 && c < w && r >= 0 && r < 7 && (g[f + c] >> r & 1); };
        auto px = [&](int c) { return lx + (cx + c + 0.5f) * s; };
        auto py = [&](int r) { return ly + (r + 0.5f) * s; };
        for (int c = 0; c < w; c++)
          for (int r = 0; r < 7; r++) {
            if (!lit(c, r)) continue;
            bool joined = false;
            if (lit(c + 1, r)) { tube(px(c), py(r), px(c + 1), py(r), id); joined = true; }
            if (lit(c, r + 1)) { tube(px(c), py(r), px(c), py(r + 1), id); joined = true; }
            if (lit(c + 1, r + 1) && !lit(c + 1, r) && !lit(c, r + 1)) { tube(px(c), py(r), px(c + 1), py(r + 1), id); joined = true; }
            if (lit(c - 1, r + 1) && !lit(c - 1, r) && !lit(c, r + 1)) { tube(px(c), py(r), px(c - 1), py(r + 1), id); joined = true; }
            if (!joined && !lit(c - 1, r) && !lit(c, r - 1) && !lit(c - 1, r - 1) && !lit(c + 1, r - 1)) tube(px(c), py(r), px(c), py(r), id);
          }
        cx += w + 1;
      }
      cx += 2;  // a word space: three dots with the letter gap
    }
  }
  // lay out again if the text or colour mode changed; the letters then switch on one by one
  void layout(const Params& p) {
    const int mode = optIndex(p.amount2, 4);
    uint32_t h = 2166136261u;
    for (const char* c = fxMessage; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    h = (h ^ (uint32_t)mode) * 16777619u;
    if (h == key) return;
    key = h;
    build(mode);
    for (int i = 0; i < MAXL; i++) { bright[i] = 0; buzz[i] = 0; dark[i] = 0; onAt[i] = T + 0.3f + 0.12f * i + 0.3f * rng.f(); }
  }
  // a straight tube from (x0, y0) to (x1, y1): fold its distance into the field
  void tube(float x0, float y0, float x1, float y1, int id) {
    const float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, il = l2 > 0 ? 1.f / l2 : 0.f;
    const int xa = (int)floorf(fminf(x0, x1) - glowR), xb = (int)ceilf(fmaxf(x0, x1) + glowR);
    const int ya = (int)floorf(fminf(y0, y1) - glowR), yb = (int)ceilf(fmaxf(y0, y1) + glowR);
    for (int y = ya < 0 ? 0 : ya; y <= yb && y < H; y++)
      for (int x = xa < 0 ? 0 : xa; x <= xb && x < W; x++) {
        const float qx = x + 0.5f - x0, qy = y + 0.5f - y0;
        const float t = clampf((qx * dx + qy * dy) * il, 0.f, 1.f);
        const float ex = qx - t * dx, ey = qy - t * dy, d = sqrtf(ex * ex + ey * ey);
        const int i = y * W + x;
        if (d < dist[i]) { dist[i] = d; nearL[i] = (uint8_t)id; }
      }
  }

 public:
  ~NeonSign() { release(); }
  void release() override { free(dist); free(nearL); dist = nullptr; nearL = nullptr; }
  int customColours() const override { return 3; }
  void paletteColours(int i, uint8_t* rgb) const override { const Col* P = pal(i); for (int k = 0; k < 3; k++) putCol(rgb, k, P[k]); putCol(rgb, 3, {0, 0, 0}); }
  void reset(int w, int h) override {
    release();
    W = w; H = h; T = 0; key = 0; nLetters = 0;
    dist = (float*)malloc(sizeof(float) * W * H);
    nearL = (uint8_t*)malloc(W * H);
    if (!dist || !nearL) release();
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!dist) return;
    layout(p);
    const float fl = p.amount;
    bool anyDark = false;
    for (int i = 0; i < nLetters; i++) anyDark |= dark[i] > 0;
    for (int i = 0; i < nLetters; i++) {
      float target = 1.f;
      if (T < onAt[i]) target = 0.f;  // switching on, letter by letter, with a stutter
      else if (T < onAt[i] + 0.35f) target = rng.f() < 0.5f ? 1.f : 0.15f;
      else {
        if (buzz[i] <= 0 && dark[i] <= 0 && rng.f() < dt * fl * 0.08f) buzz[i] = 0.2f + 0.8f * rng.f();
        if (!p.flag3 && !anyDark && dark[i] <= 0 && rng.f() < dt * fl * 0.004f) { dark[i] = 2.f + 6.f * rng.f(); anyDark = true; }
        if (dark[i] > 0) {
          dark[i] -= dt;
          target = dark[i] < 0.5f ? (rng.f() < 0.5f ? 1.f : 0.f) : 0.f;  // stuttering back on
        } else if (buzz[i] > 0) {
          buzz[i] -= dt;
          target = rng.f() < 0.55f ? 1.f : 0.25f + 0.3f * rng.f();
        } else target = 1.f - 0.04f * fl * rng.f();  // the faint shimmer of a gas tube
      }
      bright[i] = target;
    }
  }
  void draw(RGB* out, const Params& p) override {
    if (!dist) { memset(out, 0, sizeof(RGB) * W * H); return; }
    if (!p.secondary) layout(p);
    Col C[3];
    for (int k = 0; k < 3; k++) C[k] = p.direct ? directCol(p, k) : pal(p.palette)[k];
    Col core[3];
    for (int k = 0; k < 3; k++) core[k] = mix(C[k], {255, 255, 255}, 0.45f);
    // glow falling off with distance
    float glut[33];
    for (int i = 0; i <= 32; i++) {
      const float d = i / 32.f;  // as a fraction of the glow radius
      glut[i] = (1.f - d) * (1.f - d) * (1.f - d);
    }
    const float ig = 32.f / glowR;
    const bool wall = p.flag, glass = p.flag2;
    const int bh = 4, bw = 9;  // bricks, pixels
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int i = y * W + x;
        Col bg = {0, 0, 0};
        if (wall) {
          const int row = y / bh, xx = x + (row & 1) * (bw / 2);
          const bool mortar = y % bh == 0 || xx % bw == 0;
          const float v = mortar ? 0.45f : 0.8f + 0.4f * hash2(xx / bw, row);
          bg = mul({30, 13, 10}, v);
        }
        Col c = bg;
        const int id = nearL[i];
        if (id != 255) {
          const float d = dist[i], b = bright[id];
          const int k = group[id];
          const float gi = d * ig;
          if (gi < 32.f) {
            const float g = glut[(int)gi] * b;
            c = add(c, mul(C[k], g * (wall ? 0.45f : 0.35f)));
            if (wall) c = add(c, mul(bg, g * 3.f));  // the bricks lit by the tube
          }
          const float cv = clampf(tubeR + 0.5f - d, 0.f, 1.f);
          if (cv > 0) {
            Col t = mul(core[k], b);
            if (glass) t = add(t, mul({40, 40, 46}, 1.f - b));
            c = mix(c, t, cv);
          }
        }
        out[i] = toRGB(c);
      }
  }
};

}  // namespace fx

FX_REGISTER(neon_sign, fx::effect<fx::NeonSign>("neonsign", "Neon sign")
    .group("glow", 100)
    .amount(40)
    .amount2(33)
    .flag(1)
    .flag2(1)
    .card(R"card(text:'Message',tog2:'Brick wall',tog3:'Unlit tubes show',tog4:'Never lose a letter',cc:['Colour 1','Colour 2','Colour 3'],cl:['Colour 1','Colour 2','Colour 3'],amt:'Flicker',amt2:'Colours',amt2Opts:['One colour','Each word its own','Each line its own','Each letter its own'],pals:[['Classic','#ff281e','#2878ff'],['Pink','#c83cff','#ff28a0'],['Blue','#7860ff','#00dcff'],['Red','#ff1e14','#ff4628'],['Green','#3cff50','#00ffaa'],['Orange','#ff6e00','#ffaa14'],['Purple','#aa3cff','#ff28c8'],['Warm white','#ffc88c','#ffebc8']])card"));
