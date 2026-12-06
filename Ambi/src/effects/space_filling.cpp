#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Space-filling curves
// A curve that visits every cell of the panel without crossing itself, drawn slowly until the
// screen is full: Hilbert (generalised to any rectangle), Moore (the closed-loop Hilbert) or
// Z-order (Morton, which jumps). Amount = curve, amount2 = spacing: 1 px (every pixel, a complete
// fill), 2, 4 or 8 px.
class SpaceFill : public Effect {
  static const int MAXP = 128 * 64;
  uint16_t* pts = nullptr;  // cell index along the curve
  int np = 0, cw = 0, chh = 0, pitch = 1, curve = 0, choice = -1, spacing = -1, phase = 0;
  float prog = 0, pt = 0;
  struct Pal { Col bg; Col a, b, c; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{2, 2, 6}, {255, 60, 60}, {60, 200, 255}, {255, 220, 60}, true},    // rainbow
        {{2, 4, 10}, {0, 60, 160}, {40, 200, 255}, {220, 250, 255}, false},  // ice
        {{6, 2, 2}, {120, 10, 0}, {255, 120, 20}, {255, 230, 140}, false},   // ember
        {{0, 6, 2}, {0, 90, 40}, {40, 230, 120}, {210, 255, 200}, false},    // phosphor
        {{3, 0, 8}, {70, 0, 150}, {200, 60, 255}, {255, 200, 255}, false},   // violet
        {{6, 0, 3}, {120, 0, 40}, {255, 80, 140}, {255, 220, 230}, false},   // rose
        {{4, 2, 0}, {110, 60, 0}, {240, 170, 30}, {255, 245, 190}, false},   // gold
        {{0, 3, 6}, {0, 70, 90}, {20, 200, 200}, {200, 255, 245}, false},    // ocean
    };
    return P[i % NUM_PALETTES];
  }
  static int fdiv2(int v) { return v >= 0 ? v / 2 : -((-v + 1) / 2); }  // floor division by 2
  static int sgn(int v) { return (v > 0) - (v < 0); }
  void put(int x, int y) { if (np < MAXP && x >= 0 && y >= 0 && x < cw && y < chh) pts[np++] = (uint16_t)(y * cw + x); }
  // generalised Hilbert curve over the rectangle with corner (x, y), major axis (ax, ay) and minor
  // axis (bx, by): runs from (x, y) to the far end of the major axis (after J. Cervený's "gilbert")
  void gilbert(int x, int y, int ax, int ay, int bx, int by) {
    int w = abs(ax + ay), h = abs(bx + by);
    int dax = sgn(ax), day = sgn(ay), dbx = sgn(bx), dby = sgn(by);
    if (h == 1) { for (int i = 0; i < w; i++) { put(x, y); x += dax; y += day; } return; }
    if (w == 1) { for (int i = 0; i < h; i++) { put(x, y); x += dbx; y += dby; } return; }
    int ax2 = fdiv2(ax), ay2 = fdiv2(ay), bx2 = fdiv2(bx), by2 = fdiv2(by);
    int w2 = abs(ax2 + ay2), h2 = abs(bx2 + by2);
    if (2 * w > 3 * h) {
      if ((w2 & 1) && w > 2) { ax2 += dax; ay2 += day; }
      gilbert(x, y, ax2, ay2, bx, by);
      gilbert(x + ax2, y + ay2, ax - ax2, ay - ay2, bx, by);
    } else {
      if ((h2 & 1) && h > 2) { bx2 += dbx; by2 += dby; }
      gilbert(x, y, bx2, by2, ax2, ay2);
      gilbert(x + bx2, y + by2, ax, ay, bx - bx2, by - by2);
      gilbert(x + (ax - dax) + (bx2 - dbx), y + (ay - day) + (by2 - dby), -bx2, -by2, -(ax - ax2), -(ay - ay2));
    }
  }
  void generate() {
    static const int PITCH[4] = {1, 2, 4, 8};
    pitch = PITCH[spacing & 3];
    cw = W / pitch; chh = H / pitch; np = 0;
    if (curve == 1 && !(cw & 1) && !(chh & 1)) {  // Moore: four Hilbert quarters joined in a loop
      if (cw >= chh) {
        int w = cw / 2, h = chh;
        // left half bottom to top, right half top to bottom, each split in two along its long side
        gilbert(w - 1, h - 1, 0, -h / 2, -w, 0);
        gilbert(w - 1, h / 2 - 1, 0, -h / 2, -w, 0);
        gilbert(w, 0, 0, h / 2, w, 0);
        gilbert(w, h / 2, 0, h - h / 2, w, 0);
      } else {
        int w = cw, h = chh / 2;
        gilbert(0, h - 1, w / 2, 0, 0, -h);
        gilbert(w / 2, h - 1, w - w / 2, 0, 0, -h);
        gilbert(w - 1, h, -(w - w / 2), 0, 0, h);
        gilbert(w - w / 2 - 1, h, -(w / 2), 0, 0, h);
      }
      if (np != cw * chh) { np = 0; curve = 0; }
    } else if (curve == 2) {  // Z-order
      int n = 1;
      while (n < cw || n < chh) n <<= 1;
      for (int i = 0; i < n * n; i++) {
        int x = 0, y = 0;
        for (int b = 0; b < 16; b++) { x |= ((i >> (2 * b)) & 1) << b; y |= ((i >> (2 * b + 1)) & 1) << b; }
        put(x, y);
      }
    }
    if (np == 0) {
      curve = curve == 1 ? 1 : 0;
      if (cw >= chh) gilbert(0, 0, cw, 0, 0, chh); else gilbert(0, 0, 0, chh, cw, 0);
    }
    prog = 0; phase = 0; pt = 0;
  }
  void cellPx(int c, float& x, float& y) const { x = (c % cw) * pitch + (pitch - 1) * 0.5f; y = (c / cw) * pitch + (pitch - 1) * 0.5f; }
 public:
  ~SpaceFill() { free(pts); }
  void release() override { free(pts); pts = nullptr; choice = -1; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    free(pts);
    pts = (uint16_t*)malloc(sizeof(uint16_t) * MAXP);
    choice = -1; spacing = -1;
  }
  bool atBreak() const override { return phase >= 1; }  // the curve is complete
  int customBase() const override { return 1; }  // custom colours recolour the Ice palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    int c = optIndex(p.amount, 3), sp = (int)(p.amount2 * 3.f + 0.5f);
    if (c != choice || sp != spacing) { choice = c; spacing = sp; curve = choice; generate(); }
    pt += dt;
    if (phase == 0) {
      // prog counts pixels along the curve: with wider spacing the line still grows one pixel at a time
      const float total = (float)(np - 1) * pitch;
      prog += dt * total / 90.f;  // the whole screen in about 90 s at 1x
      if (prog >= total) { prog = total; phase = 1; pt = 0; }
    } else if (phase == 1 && pt > 6.f) { phase = 2; pt = 0; }
    else if (phase == 2 && pt > 2.f) generate();
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int i = 0; i < W * H; i++) out[i] = toRGB(P.bg);
    if (!pts || np < 2) return;
    const float fade = phase == 2 ? 1.f - clampf(pt / 2.f, 0.f, 1.f) : 1.f;
    const int n = (int)(prog / pitch);                    // the last cell reached
    const int part = (int)(prog - (float)n * pitch);      // whole pixels drawn towards the next one
    const float lw = pitch <= 2 ? 1.f : pitch * 0.5f;
    for (int k = 1; k <= n && k < np; k++) {
      float t = (float)k / np;
      Col c = P.rainbow ? hueCol(t * 0.9f) : (t < 0.5f ? mix(P.a, P.b, t * 2.f) : mix(P.b, P.c, t * 2.f - 1.f));
      float age = (n - k) / fmaxf(1.f, np * 0.01f);  // the newest stretch glows white
      if (age < 1.f) c = mix({255, 255, 255}, c, age);
      float x0, y0, x1, y1;
      cellPx(pts[k - 1], x0, y0); cellPx(pts[k], x1, y1);
      bool jump = fabsf(x1 - x0) + fabsf(y1 - y0) > pitch * 1.01f;
      if (jump || pitch == 1) {
        if (jump) blendLine(out, W, H, x0 + 0.5f, y0 + 0.5f, x1 + 0.5f, y1 + 0.5f, c, 0.45f * fade);
        else { blendPx(out, W, H, (int)x0, (int)y0, c, fade); blendPx(out, W, H, (int)x1, (int)y1, c, fade); }
        continue;
      }
      // axis-aligned step: a bar lw wide from one cell centre to the next
      float ax = fminf(x0, x1) - (lw - 1) * 0.5f, bx = fmaxf(x0, x1) + (lw - 1) * 0.5f;
      float ay = fminf(y0, y1) - (lw - 1) * 0.5f, by = fmaxf(y0, y1) + (lw - 1) * 0.5f;
      for (int y = (int)ax * 0 + (int)floorf(ay + 0.5f); y <= (int)floorf(by + 0.5f); y++)
        for (int x = (int)floorf(ax + 0.5f); x <= (int)floorf(bx + 0.5f); x++) blendPx(out, W, H, x, y, c, fade);
    }
    if (phase == 0 && n < np) {
      float x, y; cellPx(pts[n], x, y);
      if (part > 0 && n + 1 < np) {  // the stretch being drawn now, a pixel at a time
        float x1, y1; cellPx(pts[n + 1], x1, y1);
        const bool jump = fabsf(x1 - x) + fabsf(y1 - y) > pitch * 1.01f;
        const float t = (float)part / pitch, hx = x + (x1 - x) * t, hy = y + (y1 - y) * t;
        if (jump) blendLine(out, W, H, x + 0.5f, y + 0.5f, hx + 0.5f, hy + 0.5f, {255, 255, 255}, 0.45f * fade);
        else {
          float ax = fminf(x, hx) - (lw - 1) * 0.5f, bx = fmaxf(x, hx) + (lw - 1) * 0.5f;
          float ay = fminf(y, hy) - (lw - 1) * 0.5f, by = fmaxf(y, hy) + (lw - 1) * 0.5f;
          for (int yy = (int)floorf(ay + 0.5f); yy <= (int)floorf(by + 0.5f); yy++)
            for (int xx = (int)floorf(ax + 0.5f); xx <= (int)floorf(bx + 0.5f); xx++) blendPx(out, W, H, xx, yy, {255, 255, 255}, fade);
        }
        x = hx; y = hy;
      }
      dot(out, W, H, x + 0.5f, y + 0.5f, fmaxf(1.f, pitch * 0.6f), {255, 255, 255}, 0.5f, true);
    }
  }
};

}  // namespace fx

FX_REGISTER(spacefill, fx::effect<fx::SpaceFill>("spacefill", "Space-filling curves")
    .group("maths", 50)
    .amount(0)
    .amount2(0)
    .card(R"card(cl:['Background','Early part','Late part'],amt:'Curve',amtOpts:['Hilbert','Moore','Z-order'],amt2:'Spacing',amt2Opts:['1 px (complete fill)','2 px','4 px','8 px'],pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ice','#003ca0','#dcfaff'],['Ember','#780a00','#ffe68c'],['Phosphor','#005a28','#d2ffc8'],['Violet','#460096','#ffc8ff'],['Rose','#780028','#ffdce6'],['Gold','#6e3c00','#fff5be'],['Ocean','#00465a','#c8fff5']])card"));
