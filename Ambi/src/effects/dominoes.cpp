#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Dominoes
// Seen from above: a pattern of dominoes is set out one by one, then the first is tipped and the
// fall runs along the pattern (splitting where it branches). Then they're cleared for the next one.
// Amount = pattern (spiral, snake, branches, waves, double spiral, rings, pinwheel).
class Dominoes : public Effect {
  static const int MAXD = 1100;
  struct D { float x, y, ux, uy, t0, ct; int16_t parent; uint8_t leaf; };
  D* d = nullptr;
  int nd = 0, pat = 0, choice = -1, phase = 0;
  float clock = 0, endT = 0, pt = 0;
  static constexpr float SP = 3.2f, TH = 1.1f, WD = 3.6f, HT = 4.4f, FALL = 0.26f, DELAY = 0.075f;
  struct Pal { Col floor0, floor1; Col a, b, c; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{10, 10, 14}, {22, 22, 30}, {255, 60, 60}, {60, 200, 255}, {255, 220, 60}, true},       // rainbow
        {{40, 22, 10}, {70, 42, 20}, {245, 238, 220}, {235, 225, 200}, {250, 245, 235}, false},   // classic ivory on wood
        {{0, 0, 0}, {6, 4, 12}, {255, 0, 160}, {0, 220, 255}, {160, 60, 255}, false},             // neon
        {{20, 8, 20}, {36, 16, 30}, {255, 90, 40}, {255, 190, 60}, {200, 40, 120}, false},        // sunset
        {{0, 6, 14}, {2, 14, 28}, {40, 140, 255}, {30, 220, 210}, {150, 220, 255}, false},      // ocean
        {{6, 10, 4}, {14, 22, 8}, {70, 170, 60}, {200, 220, 80}, {40, 120, 70}, false},         // forest
        {{60, 62, 70}, {80, 82, 90}, {250, 250, 250}, {20, 20, 24}, {220, 220, 225}, false},    // black and white
        {{30, 26, 34}, {44, 38, 50}, {255, 180, 200}, {180, 220, 255}, {255, 235, 170}, false}, // pastel
    };
    return P[i % NUM_PALETTES];
  }
  int add(float x, float y, float ux, float uy, int parent) {
    if (nd >= MAXD || x < 1.5f || y < 1.5f || x > W - 1.5f || y > H - 1.5f) return parent;
    D& o = d[nd];
    o.x = x; o.y = y; o.ux = ux; o.uy = uy; o.parent = (int16_t)parent; o.leaf = 1; o.t0 = 0; o.ct = 0;
    if (parent >= 0) d[parent].leaf = 0;
    return nd++;
  }
  // lay dominoes along a curve f(t), t 0..1, every SP pixels; returns the last one placed
  // (acc0 = 0: the first domino goes SP along, not at the start: for a path that leaves an existing one)
  template <class F> int path(F f, int parent, int steps = 600, float acc0 = SP) {
    float px, py, acc = acc0;
    f(0.f, px, py);
    for (int i = 1; i <= steps; i++) {
      float x, y;
      f((float)i / steps, x, y);
      float dx = x - px, dy = y - py, l = sqrtf(dx * dx + dy * dy);
      acc += l;
      if (acc >= SP && l > 1e-5f) { parent = add(x, y, dx / l, dy / l, parent); acc = 0; }
      px = x; py = y;
    }
    return parent;
  }
  int line(float x0, float y0, float x1, float y1, int parent) {
    return path([&](float t, float& x, float& y) { x = lerpf(x0, x1, t); y = lerpf(y0, y1, t); }, parent, (int)(fabsf(x1 - x0) + fabsf(y1 - y0)) * 2 + 2);
  }
  // dominoes from (x0, y0) to (x1, y1) evenly, the last one on the end point, none on the start
  int seg(float x0, float y0, float x1, float y1, int parent) {
    const float dx = x1 - x0, dy = y1 - y0, L = sqrtf(dx * dx + dy * dy);
    if (L < 0.5f) return parent;
    const int m = (int)fmaxf(1.f, floorf(L / SP + 0.5f));
    for (int k = 1; k <= m; k++) parent = add(x0 + dx * k / m, y0 + dy * k / m, dx / L, dy / L, parent);
    return parent;
  }
  // branches: a random tree over a grid of points covering the whole panel, grown from one point
  // (mostly from the newest tip, so it makes long winding limbs that fork as they go)
  void tree() {
    const float g = 6.f;
    const int nx = (int)((W - 4.f) / g) + 1, ny = (int)((H - 4.f) / g) + 1, nc = nx * ny;
    float* gx = (float*)malloc(sizeof(float) * 2 * nc);
    int16_t* dom = (int16_t*)malloc(sizeof(int16_t) * 3 * nc);
    if (!gx || !dom || nx < 2 || ny < 2) { free(gx); free(dom); return; }
    float* gy = gx + nc;
    int16_t *act = dom + nc, *from = act + nc;  // from: the direction it was reached in (-1: not yet)
    const float ox = (W - (nx - 1) * g) * 0.5f, oy = (H - (ny - 1) * g) * 0.5f;
    for (int j = 0; j < ny; j++)
      for (int i = 0; i < nx; i++) {
        const int c = j * nx + i;
        gx[c] = ox + i * g + (i > 0 && i < nx - 1 ? (rng.f() - 0.5f) * 1.8f : 0.f);
        gy[c] = oy + j * g + (j > 0 && j < ny - 1 ? (rng.f() - 0.5f) * 1.8f : 0.f);
        from[c] = -1; dom[c] = -1;
      }
    const bool land = W >= H;
    int root;
    const float r = rng.f();
    if (r < 0.45f) root = (ny / 2) * nx + nx / 2;                       // the middle
    else if (r < 0.8f) root = land ? (ny / 2) * nx : nx / 2;            // the middle of one edge
    else root = (rng.next() & 1) ? 0 : nc - 1;                          // a corner
    dom[root] = (int16_t)add(gx[root], gy[root], land ? 1.f : 0.f, land ? 0.f : 1.f, -1);
    from[root] = 4;
    int na = 0;
    act[na++] = (int16_t)root;
    static const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
    while (na > 0) {
      const int ai = rng.f() < 0.7f ? na - 1 : (int)(rng.next() % na), c = act[ai], ci = c % nx, cj = c / nx;
      int opts[4], no = 0;
      for (int k = 0; k < 4; k++) {
        const int i = ci + DX[k], j = cj + DY[k];
        if (i >= 0 && j >= 0 && i < nx && j < ny && from[j * nx + i] < 0) opts[no++] = k;
      }
      if (!no) { act[ai] = act[--na]; continue; }
      int k = opts[rng.next() % no];
      for (int q = 0; q < no; q++) if (opts[q] == from[c] && rng.f() < 0.45f) k = from[c];  // often carry straight on
      const int nb = (cj + DY[k]) * nx + ci + DX[k];
      from[nb] = (int16_t)k;
      dom[nb] = (int16_t)seg(gx[c], gy[c], gx[nb], gy[nb], dom[c]);
      act[na++] = (int16_t)nb;
    }
    free(gx); free(dom);
  }
  void branch(float x, float y, float a, float len, int depth, int parent) {
    float x1 = x + cosf(a) * len, y1 = y + sinf(a) * len;
    int last = line(x, y, x1, y1, parent);
    if (depth <= 0 || last < 0) return;
    float spread = 0.32f + 0.07f * depth;
    branch(x1, y1, a - spread, len * 0.78f, depth - 1, last);
    branch(x1, y1, a + spread, len * 0.78f, depth - 1, last);
  }
  void generate(int which) {
    nd = 0;
    const bool land = W >= H;
    const float cx = W * 0.5f, cy = H * 0.5f;
    if (which == 0) {  // spiral, from the outside in
      const float Rm = fminf(W, H) * 0.5f - 3.f, e = fabsf(W - H) * 0.5f, gap = 5.f, turns = (Rm - 4.f) / gap;
      path([&](float t, float& x, float& y) {
        float r = Rm - t * (Rm - 4.f), a = t * turns * 6.2832f, ex = e * r / Rm;
        x = cx + (r + (land ? ex : 0)) * cosf(a); y = cy + (r + (land ? 0 : ex)) * sinf(a);
      }, -1, 4000);
    } else if (which == 1) {  // snake: rows joined by U-turns
      const float gap = 6.f;
      const float M = land ? W : H, m = land ? H : W;
      int rows = (int)((m - 6.f) / gap) + 1;
      int last = -1;
      for (int r = 0; r < rows; r++) {
        float v = 3.f + r * gap, a0 = r & 1 ? M - 4.f : 4.f, a1 = r & 1 ? 4.f : M - 4.f;
        if (land) last = line(a0, v, a1, v, last); else last = line(v, a0, v, a1, last);
        if (r + 1 < rows) {
          float c = a1, sgn = r & 1 ? -1.f : 1.f;
          last = path([&](float t, float& x, float& y) {
            float an = -1.5708f + t * 3.1416f, u = c + sgn * (gap * 0.5f) * cosf(an), w = v + gap * 0.5f + (gap * 0.5f) * sinf(an);
            if (land) { x = u; y = w; } else { x = w; y = u; }
          }, last, 60);
        }
      }
    } else if (which == 2) {  // branches: a tree reaching every part of the panel
      tree();
    } else if (which == 4) {  // double spiral: two arms winding out from the middle
      const float Rm = fminf(W, H) * 0.5f - 3.f, e = fabsf(W - H) * 0.5f, gap = 5.5f, r0 = 3.f, turns = (Rm - r0) / (2.f * gap);
      const int root = add(cx, cy, 1.f, 0.f, -1);
      for (int arm = 0; arm < 2; arm++)
        path([&](float t, float& x, float& y) {
          float r = r0 + t * (Rm - r0), a = arm * 3.1416f + t * turns * 6.2832f, ex = e * r / Rm;
          x = cx + (r + (land ? ex : 0)) * cosf(a); y = cy + (r + (land ? 0 : ex)) * sinf(a);
        }, root, 4000);
    } else if (which == 5) {  // rings: each ring falls both ways round from where it's hit, then a bridge to the next
      const float gap = 6.f;
      float rx = W * 0.5f - 3.f, ry = H * 0.5f - 3.f, th = 3.1416f;
      int entry = add(cx + rx * cosf(th), cy + ry * sinf(th), 0.f, land ? 1.f : -1.f, -1);
      while (entry >= 0 && rx > 3.f && ry > 3.f) {
        int lastHalf = entry;
        for (int sgn = -1; sgn <= 1; sgn += 2) {
          const float RX = rx, RY = ry, T0 = th;
          const int e = path([&](float t, float& x, float& y) {
            const float a = T0 + sgn * t * 3.1416f * 0.985f;
            x = cx + RX * cosf(a); y = cy + RY * sinf(a);
          }, entry, (int)(rx + ry) * 4 + 40, 0.f);
          if (sgn > 0) lastHalf = e;
        }
        th += 3.1416f;
        const float nrx = rx - gap, nry = ry - gap;
        if (nrx <= 3.f || nry <= 3.f) break;
        entry = seg(cx + rx * cosf(th), cy + ry * sinf(th), cx + nrx * cosf(th), cy + nry * sinf(th), lastHalf);
        rx = nrx; ry = nry;
      }
    } else if (which == 6) {  // pinwheel: curling arms from the middle, each forking in two
      const float rx = W * 0.5f - 3.f, ry = H * 0.5f - 3.f, a0 = rng.f() * 6.2832f;
      const int root = add(cx, cy, 1.f, 0.f, -1), arms = 6;
      for (int k = 0; k < arms; k++) {
        const float ak = a0 + k * 6.2832f / arms;
        auto at = [&](float sv, float da, float& x, float& y) { const float a = ak + 1.3f * sv + da; x = cx + rx * sv * cosf(a); y = cy + ry * sv * sinf(a); };
        const int mid = path([&](float t, float& x, float& y) { at(0.1f + 0.4f * t, 0.f, x, y); }, root, 400);
        for (int f = -1; f <= 1; f += 2)
          path([&](float t, float& x, float& y) { at(0.5f + 0.5f * t, f * 0.45f * t, x, y); }, mid, 400, 0.f);
      }
    } else {  // waves: a starter line runs down one side and sets off a wavy row at each step
      const float gap = 6.f;
      const float M = land ? W : H, m = land ? H : W;
      int prev = -1;
      for (float v = 3.f; v <= m - 3.f; v += gap) {
        int st;
        if (prev < 0) st = land ? add(3.f, v, 0.f, 1.f, -1) : add(v, 3.f, 1.f, 0.f, -1);
        else st = land ? line(3.f, v - gap + SP, 3.f, v, prev) : line(v - gap + SP, 3.f, v, 3.f, prev);
        if (st < 0) break;
        prev = st;
        const float ph = v * 0.3f;
        path([&](float t, float& x, float& y) {
          float u = 6.f + t * (M - 10.f), w = v + 1.8f * sinf(u * 0.18f + ph);
          if (land) { x = u; y = w; } else { x = w; y = u; }
        }, st, 800);
      }
    }
    // fall times along the tree, colour position along it
    endT = 0;
    for (int i = 0; i < nd; i++) {
      d[i].t0 = d[i].parent >= 0 ? d[d[i].parent].t0 + DELAY : 0.f;
      if (d[i].t0 > endT) endT = d[i].t0;
    }
    for (int i = 0; i < nd; i++) d[i].ct = endT > 0 ? d[i].t0 / endT : 0;
    endT += FALL;
  }
  int nextPattern() const { return choice; }
 public:
  bool atBreak() const override { return phase == 2; }  // all fallen
  ~Dominoes() { free(d); }
  void release() override { free(d); d = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    free(d);
    d = (D*)malloc(sizeof(D) * MAXD);
    choice = -1; nd = 0; phase = 0; pt = 0; clock = 0;
  }
  int customBase() const override { return 1; }  // custom colours recolour the Ivory palette (dark to bright)
  void step(float dt, const Params& p) override {
    T += dt;
    int c = optIndex(p.amount, 7);
    if (c != choice) { choice = c; pat = nextPattern(); generate(pat); phase = 0; pt = 0; clock = 0; }
    pt += dt;
    const float placeT = fminf(3.f, nd * 0.006f + 0.5f);
    if (phase == 0 && pt > placeT + 0.8f) { phase = 1; pt = 0; clock = 0; }
    else if (phase == 1) { clock += dt; if (clock > endT + 2.5f) { phase = 2; pt = 0; } }
    else if (phase == 2 && pt > 1.2f) { pat = nextPattern(); generate(pat); phase = 0; pt = 0; clock = 0; }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float g = noise2(x * 0.5f, y * 0.06f) * 0.6f + 0.4f * (float)y / H;  // a little wood grain
        out[y * W + x] = toRGB(mix(P.floor0, P.floor1, g));
      }
    if (!d) return;
    const float placeT = fminf(3.f, nd * 0.006f + 0.5f);
    const float fadeAll = phase == 2 ? 1.f - clampf(pt / 1.2f, 0.f, 1.f) : 1.f;
    // children first: a falling domino leans over the one in front of it
    for (int i = nd - 1; i >= 0; i--) {
      const D& o = d[i];
      float a = fadeAll;
      if (phase == 0) a *= clampf((pt - placeT * i / fmaxf(1, nd)) / 0.15f, 0.f, 1.f);
      if (a <= 0.f) continue;
      float th = 0;
      if (phase >= 1) {
        float s = clampf((clock - o.t0) / FALL, 0.f, 1.f);
        th = (o.leaf ? 1.5708f : 1.25f) * s * s;
      } else if (phase == 2) th = o.leaf ? 1.5708f : 1.25f;
      if (phase == 2) th = o.leaf ? 1.5708f : 1.25f;
      const float st = sinf(th), ct = cosf(th);
      const float len = TH * ct + HT * st;
      const float vx = -o.uy, vy = o.ux;  // across the domino
      const float b0 = -TH * 0.5f, b1 = b0 + len;
      float qx[4] = {o.x + o.ux * b0 + vx * WD * 0.5f, o.x + o.ux * b1 + vx * WD * 0.5f, o.x + o.ux * b1 - vx * WD * 0.5f, o.x + o.ux * b0 - vx * WD * 0.5f};
      float qy[4] = {o.y + o.uy * b0 + vy * WD * 0.5f, o.y + o.uy * b1 + vy * WD * 0.5f, o.y + o.uy * b1 - vy * WD * 0.5f, o.y + o.uy * b0 - vy * WD * 0.5f};
      // shadow: long while standing, gone once flat
      float sh = 1.3f * ct + 0.4f;
      float sx[4], sy[4];
      for (int k = 0; k < 4; k++) { sx[k] = qx[k] + sh; sy[k] = qy[k] + sh; }
      fillConvex(out, W, H, sx, sy, 4, {0, 0, 0}, 0.45f * a);
      Col c = P.rainbow ? hueCol(o.ct * 0.85f) : (o.ct < 0.5f ? mix(P.a, P.b, o.ct * 2.f) : mix(P.b, P.c, o.ct * 2.f - 1.f));
      c = mul(c, 0.4f + 0.6f * st);  // standing: only the dark top edge shows; fallen: the bright face
      fillConvex(out, W, H, qx, qy, 4, c, a);
      if (st > 0.85f && HT >= 4.f) {  // the face's centre line
        float mx = o.x + o.ux * (b0 + len * 0.5f), my = o.y + o.uy * (b0 + len * 0.5f);
        blendLine(out, W, H, mx + vx * WD * 0.35f, my + vy * WD * 0.35f, mx - vx * WD * 0.35f, my - vy * WD * 0.35f, mul(c, 0.55f), 0.5f * a);
      }
    }
  }
};

}  // namespace fx

FX_REGISTER(dominoes, fx::effect<fx::Dominoes>("dominoes", "Dominoes")
    .group("physics", 110)
    .amount(0)
    .cycleChoices(30)
    .card(R"card(cl:['Floor','Standing','Fallen'],amt:'Pattern',amtOpts:['Spiral','Snake','Branches','Waves','Double spiral','Rings','Pinwheel'],pals:[['Rainbow','#ff3c3c','#3cc8ff'],['Ivory','#46280e','#f5eedc'],['Neon','#ff00a0','#00dcff'],['Sunset','#ff5a28','#ffbe3c'],['Ocean','#288cff','#1edcd2'],['Forest','#46aa3c','#c8dc50'],['Black and white','#3c3e46','#fafafa'],['Pastel','#ffb4c8','#b4dcff']])card"));
