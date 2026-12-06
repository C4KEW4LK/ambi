#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Rain on a pond
// Looking down on a pond in the rain. The water surface is a wave simulation: each raindrop starts
// a ring that spreads, crosses the others and fades. Through the water a dim, uneven bottom shows, bent
// by the ripples; the sky glints off their slopes. Leaves float on top: they bob, drift on the
// breeze, get nudged by the waves and spin slowly, and a drop landing on one jolts it. Lily pads float
// on their stems: they ride and rock on the ripples, bob when a drop hits them (ringing out from the rim)
// and are lit by the slope they sit on.
// Amount = rain, amount2 = leaves, amount3 = breeze, flag = lily pads.
class Pond : public Effect {
  static const int MAXL = 12, MAXSPL = 24, PADS = 4;
  float *buf = nullptr, *u = nullptr, *v = nullptr, *bed = nullptr, *shal = nullptr, *patch = nullptr;
  // discoloured patches on the bottom (algae, silt): soft ovals that drift slowly and change shape
  struct Blob { float cx, cy, a, rx, ry, sign, str, vx, vy, va, turn; };
  static const int MAXBLOB = 8;
  Blob blob[MAXBLOB];
  int nblob = 0;
  float blobOx = 0, blobOy = 0, builtAt = -1;
  int pw = 0, ph = 0;  // the patch map is half resolution (soft shapes, so nothing is lost)  // height, previous height, pond bottom brightness, how shallow it looks
  struct Leaf { float x, y, vx, vy, a, va, len, wid; uint8_t kind; float shade; };
  struct Splash { float x, y, t, sz; };
  struct Rebound { float x, y, t, sz; };  // a droplet thrown up by a big drop, landing again a moment later
  Rebound reb[6] = {};
  struct Pad { float x, y, r, notch, ax, ay, vx, vy, va, bob, vb; };  // ax, ay: where the stem holds it; bob: up / down
  Leaf lf[MAXL];
  Splash spl[MAXSPL];
  Pad pad[PADS];
  int nLeaf = 0;
  float acc = 0, dropAcc = 0, gust = 0;
  struct Pal { Col deep, shallow, sky, glint, pebble; Col leaf[4]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{4, 16, 18}, {20, 52, 50}, {120, 140, 150}, {220, 230, 235}, {70, 64, 50},
         {{210, 90, 20}, {180, 40, 20}, {225, 170, 40}, {120, 70, 30}}},           // autumn
        {{2, 18, 8}, {24, 60, 26}, {120, 150, 120}, {210, 235, 210}, {60, 70, 40},
         {{70, 150, 40}, {110, 170, 50}, {40, 110, 40}, {150, 160, 60}}},          // summer green
        {{1, 3, 10}, {6, 14, 32}, {40, 50, 90}, {200, 210, 240}, {26, 28, 40},
         {{90, 60, 40}, {70, 40, 40}, {100, 90, 50}, {60, 50, 40}}},               // night
        {{6, 34, 50}, {40, 110, 120}, {150, 200, 230}, {240, 250, 255}, {150, 130, 95},
         {{230, 120, 30}, {220, 60, 40}, {240, 200, 60}, {150, 90, 40}}},          // clear water
        {{4, 20, 14}, {30, 70, 50}, {150, 170, 170}, {230, 240, 240}, {80, 75, 60},
         {{150, 200, 60}, {255, 190, 210}, {120, 180, 50}, {255, 240, 200}}},      // spring
        {{6, 4, 16}, {30, 24, 50}, {150, 90, 110}, {255, 200, 170}, {50, 40, 45},
         {{200, 80, 40}, {170, 60, 60}, {220, 150, 60}, {110, 60, 40}}},           // dusk
        {{0, 30, 30}, {20, 110, 90}, {150, 210, 220}, {240, 255, 250}, {140, 125, 90},
         {{40, 170, 60}, {255, 80, 120}, {70, 200, 80}, {255, 200, 40}}},          // tropical
        {{8, 16, 24}, {40, 60, 75}, {170, 180, 190}, {245, 250, 255}, {110, 110, 115},
         {{150, 90, 50}, {120, 70, 45}, {180, 140, 90}, {90, 60, 40}}},            // winter
    };
    return P[i % NUM_PALETTES];
  }
  void newLeaf(Leaf& l, bool edge, float wind) {
    l.len = 7.f + rng.f() * 5.f; l.wid = l.len * (0.45f + 0.15f * rng.f());
    l.kind = (uint8_t)(rng.next() & 3); l.shade = 0.8f + 0.3f * rng.f();
    l.a = rng.f() * 6.2832f; l.va = (rng.f() - 0.5f) * 0.4f;
    l.vx = l.vy = 0;
    if (edge) {  // drifting in from upwind
      if (wind >= 0) l.x = -l.len; else l.x = W + l.len;
      l.y = rng.f() * H;
    } else { l.x = rng.f() * W; l.y = rng.f() * H; }
  }
  bool onPad(float x, float y, float grow = 0) const {
    for (const auto& p : pad) {
      const float dx = x - p.x, dy = y - p.y;
      if (dx * dx + dy * dy < (p.r + grow) * (p.r + grow)) {
        // the notch: a thin wedge cut to the centre
        const float a = atan2f(dy, dx) - p.notch;
        const float w = fabsf(fmodf(a + 9.4248f, 6.2832f) - 3.1416f);
        if (w > 0.16f || dx * dx + dy * dy < 1.f) return true;
      }
    }
    return false;
  }
  int padAt(float x, float y) const {
    for (int k = 0; k < PADS; k++) {
      const Pad& q = pad[k];
      if ((x - q.x) * (x - q.x) + (y - q.y) * (y - q.y) < q.r * q.r && onPad(x, y)) return k;
    }
    return -1;
  }
  // a raindrop of size sz (0.5 drizzle .. ~2.2 a big drop) landing at (x, y): a dip whose width and
  // depth go with the size (placed between pixels too), and its splash
  void dropAt(float x, float y, float sz) {
    for (auto& s : spl) if (s.t >= 1) { s = {x, y, 0, sz}; break; }
    const float amp = (0.8f + 0.6f * rng.f()) * (0.55f + 0.8f * sz), k = 0.6f / (sz * sz);
    const int R = sz < 1.f ? 2 : (int)ceilf(2.f * sz) + 1;
    const int ix = (int)x, iy = (int)y;
    const float fx_ = x - ix - 0.5f, fy_ = y - iy - 0.5f;
    for (int b = -R; b <= R; b++)
      for (int a = -R; a <= R; a++) {
        const int xx = ix + a, yy = iy + b;
        const float dx = a - fx_, dy = b - fy_;
        if (xx > 0 && yy > 0 && xx < W - 1 && yy < H - 1) u[yy * W + xx] -= amp * expf(-(dx * dx + dy * dy) * k);
      }
  }
  void ringAt(float cx, float cy, float rad, float amp) {  // push the water down in a soft ring (a pad bobbing)
    const int r = (int)rad + 3;
    for (int y = (int)cy - r; y <= (int)cy + r; y++)
      for (int x = (int)cx - r; x <= (int)cx + r; x++) {
        if (x < 1 || y < 1 || x >= W - 1 || y >= H - 1) continue;
        const float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy)) - rad;
        if (d > -2.5f && d < 2.5f) u[y * W + x] -= amp * expf(-d * d * 0.7f);
      }
  }
 public:
  ~Pond() { release(); }
  void release() override { free(buf); buf = u = v = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; acc = 0; dropAcc = 0;
    if (!buf) {
      buf = (float*)calloc(5 * W * H, sizeof(float));
      if (!buf) return;
    }
    u = buf; v = buf + W * H; bed = v + W * H; shal = bed + W * H; patch = shal + W * H;
    memset(u, 0, sizeof(float) * 2 * W * H);
    for (int y = 0; y < H; y++)  // the bottom: soft, faint unevenness (no pattern to catch the eye)
      for (int x = 0; x < W; x++)
        bed[y * W + x] = clampf(0.65f * noise2(x * 0.045f + 3.1f, y * 0.06f) + 0.35f * noise2(x * 0.11f, y * 0.13f + 8.f), 0.f, 1.f),
        shal[y * W + x] = 0.25f + 0.2f * noise2(x * 0.04f + 7.f, y * 0.06f);
    // discoloured patches: two algae to one silt, somewhere new each time, each drifting its own way
    nblob = 4 + (int)(rng.f() * 4); builtAt = -1;
    blobOx = rng.f() * 50.f; blobOy = rng.f() * 50.f;
    for (int i = 0; i < nblob; i++) {
      Blob& B = blob[i];
      B.cx = rng.f() * W; B.cy = rng.f() * H; B.a = rng.f() * 3.1416f;
      B.rx = fmaxf(W, H) * (0.07f + 0.1f * rng.f()); B.ry = B.rx * (0.45f + 0.4f * rng.f());
      B.sign = i % 3 == 2 ? -1.f : 1.f; B.str = 0.6f + 0.4f * rng.f();
      const float d = rng.f() * 6.2832f, sp = fmaxf(W, H) * (0.004f + 0.006f * rng.f());  // ~0.5 - 1.3 px/s
      B.vx = cosf(d) * sp; B.vy = sinf(d) * sp; B.va = (rng.f() - 0.5f) * 0.06f; B.turn = (rng.f() - 0.5f) * 0.08f;
    }
    for (auto& s : spl) s.t = 1;
    for (auto& q : reb) q.t = 0;
    for (int i = 0; i < PADS; i++) {  // anywhere on the panel, not overlapping (the best of a few random tries)
      const float r = H * (0.1f + 0.05f * rng.f());
      float bx = 0, by = 0, best = -1e9f;
      for (int t = 0; t < 30; t++) {
        const float x = r + rng.f() * (W - 2 * r), y = r + rng.f() * (H - 2 * r);
        float gap = 1e9f;  // room to the nearest pad already placed
        for (int j = 0; j < i; j++) gap = fminf(gap, sqrtf((x - pad[j].x) * (x - pad[j].x) + (y - pad[j].y) * (y - pad[j].y)) - pad[j].r - r);
        if (gap > 3.f) { bx = x; by = y; best = gap; break; }
        if (gap > best) { best = gap; bx = x; by = y; }
      }
      pad[i] = {bx, by, r, rng.f() * 6.2832f, bx, by, 0, 0, 0, 0, 0};
    }
    nLeaf = -1;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!u) return;
    driftPatches(dt);
    const int want = (int)(clampf(p.amount2, 0.f, 1.f) * MAXL + 0.5f);
    const float wind = 0.1f + 0.9f * clampf(p.amount3, 0.f, 1.f);  // a breeze from the left: still .. strong
    if (nLeaf < 0) { nLeaf = want; for (int i = 0; i < nLeaf; i++) newLeaf(lf[i], false, wind); }
    while (nLeaf < want) newLeaf(lf[nLeaf++], true, wind);
    if (nLeaf > want) nLeaf = want;
    // raindrops: a few a second up to a downpour
    const float rate = 0.5f + 60.f * p.amount * p.amount;
    dropAcc += dt * rate;
    while (dropAcc >= 1.f) {
      dropAcc -= 1.f;
      const float x = 2 + rng.f() * (W - 4), y = 2 + rng.f() * (H - 4);
      bool hit = false;
      for (int i = 0; i < nLeaf; i++) {  // on a leaf: it jolts, no ring
        Leaf& l = lf[i];
        if ((x - l.x) * (x - l.x) + (y - l.y) * (y - l.y) < l.len * l.len * 0.3f) { l.va += (rng.f() - 0.5f) * 2.f; l.vx += (rng.f() - 0.5f) * 3.f; l.vy += (rng.f() - 0.5f) * 3.f; hit = true; break; }
      }
      if (!hit && p.flag) {
        const int k = padAt(x, y);
        if (k >= 0) {  // on a lily pad: it bobs and rocks, and rings out from its rim
          Pad& pd = pad[k];
          pd.vb -= 2.5f + 2.f * rng.f(); pd.va += (rng.f() - 0.5f) * 0.6f;
          ringAt(pd.x, pd.y, pd.r + 1.f, 0.35f + 0.3f * rng.f());
          hit = true;
        }
      }
      // sizes: mostly drizzle, some medium, now and then a big one
      const float r = rng.f(), sz = 0.5f + 1.7f * r * r * r;
      if (hit) { for (auto& s : spl) if (s.t >= 1) { s = {x, y, 0, sz}; break; } continue; }
      dropAt(x, y, sz);
      if (sz > 1.5f && rng.f() < 0.6f)  // a big drop throws up a droplet that falls back just inside
        for (auto& q : reb) if (q.t <= 0) { q = {x + (rng.f() - 0.5f) * 2.f, y + (rng.f() - 0.5f) * 2.f, 0.12f + 0.1f * rng.f(), 0.45f + 0.2f * rng.f()}; break; }
    }
    for (auto& q : reb)
      if (q.t > 0 && (q.t -= dt) <= 0) {
        q.t = 0;
        if (!(p.flag && padAt(q.x, q.y) >= 0)) dropAt(q.x, q.y, q.sz);
      }
    for (auto& s : spl) if (s.t < 1) s.t += dt * 5.f;
    // the water: leapfrog wave equation, lightly damped, softer at the banks; leaves and pads calm it
    acc += dt * 70.f;
    int n = 0;
    while (acc >= 1.f && n < 6) {
      acc -= 1.f; n++;
      for (int y = 1; y < H - 1; y++)
        for (int x = 1; x < W - 1; x++) {
          const int k = y * W + x;
          const float lap = u[k - 1] + u[k + 1] + u[k - W] + u[k + W] - 4.f * u[k];
          v[k] = (2.f * u[k] - v[k] + 0.22f * lap) * 0.984f;
        }
      if (p.flag)
        for (const auto& pd : pad)
          for (int y = (int)(pd.y - pd.r); y <= (int)(pd.y + pd.r); y++)
            for (int x = (int)(pd.x - pd.r); x <= (int)(pd.x + pd.r); x++)
              if (x > 0 && y > 0 && x < W - 1 && y < H - 1 && onPad(x + 0.5f, y + 0.5f)) v[y * W + x] *= 0.93f;  // waves mostly pass under
      for (int x = 0; x < W; x++) { v[x] *= 0.5f; v[(H - 1) * W + x] *= 0.5f; }
      for (int y = 0; y < H; y++) { v[y * W] *= 0.5f; v[y * W + W - 1] *= 0.5f; }
      float* t = u; u = v; v = t;
    }
    // lily pads: pushed downhill by the ripples (felt across the pad), held by the stem, rocked by the
    // difference across them, bobbing with the water under them
    if (p.flag)
      for (auto& pd : pad) {
        float gx = 0, gy = 0, h = 0, tq = 0;
        for (int k = 0; k < 8; k++) {
          const float a = k * 0.7854f, ca = cosf(a), sa = sinf(a);
          const int x = (int)(pd.x + ca * pd.r * 0.7f), y = (int)(pd.y + sa * pd.r * 0.7f);
          if (x < 1 || y < 1 || x >= W - 1 || y >= H - 1) continue;
          const float ex = u[y * W + x + 1] - u[y * W + x - 1], ey = u[(y + 1) * W + x] - u[(y - 1) * W + x];
          gx += ex; gy += ey; h += u[y * W + x];
          tq += -sa * ex + ca * ey;  // the slope along the rim turns it
        }
        gx *= 0.125f; gy *= 0.125f; h *= 0.125f;
        pd.vx += (-gx * 30.f - (pd.x - pd.ax) * 1.5f - pd.vx * 1.5f) * dt;
        pd.vy += (-gy * 30.f - (pd.y - pd.ay) * 1.5f - pd.vy * 1.5f) * dt;
        pd.va += (tq * 0.4f - pd.va * 1.2f) * dt;
        pd.vb += ((h - pd.bob) * 40.f - pd.vb * 6.f) * dt;
        pd.x += pd.vx * dt; pd.y += pd.vy * dt; pd.notch += pd.va * dt; pd.bob += pd.vb * dt;
      }
    // leaves: pushed downhill by the ripples, carried by the breeze (gusty), with drag
    gust += dt * 0.3f;
    const float g = 1.f + 0.6f * noise2(gust, 3.7f);
    for (int i = 0; i < nLeaf; i++) {
      Leaf& l = lf[i];
      const int x = (int)l.x, y = (int)l.y;
      float gx = 0, gy = 0;
      if (x > 0 && y > 0 && x < W - 1 && y < H - 1) { gx = u[y * W + x + 1] - u[y * W + x - 1]; gy = u[(y + 1) * W + x] - u[(y - 1) * W + x]; }
      l.vx += (-gx * 40.f + wind * 14.f * g - l.vx * 1.2f) * dt;
      l.vy += (-gy * 40.f + wind * 0.8f * noise2(gust * 2.f, i * 1.3f) - l.vy * 1.2f) * dt;
      l.va += ((gx * 3.f - gy * 2.f) - l.va * 0.8f) * dt;
      l.x += l.vx * dt; l.y += l.vy * dt; l.a += l.va * dt;
      if (p.flag) {  // slide round lily pads
        for (const auto& pd : pad) {
          float dx = l.x - pd.x, dy = l.y - pd.y, d = sqrtf(dx * dx + dy * dy) + 1e-4f, m = pd.r + l.wid * 0.6f;
          if (d < m) { l.x = pd.x + dx / d * m; l.y = pd.y + dy / d * m; const float vn = l.vx * dx / d + l.vy * dy / d; if (vn < 0) { l.vx -= vn * dx / d; l.vy -= vn * dy / d; } }
        }
      }
      if (l.y < -l.len) l.y += H + 2 * l.len; else if (l.y > H + l.len) l.y -= H + 2 * l.len;
      if (l.x < -l.len * 1.5f || l.x > W + l.len * 1.5f) newLeaf(l, true, wind);
    }
  }
  // the patches' slow drift: each turns gently as it goes and wraps round the panel's edges
  void driftPatches(float dt) {
    for (int i = 0; i < nblob; i++) {
      Blob& B = blob[i];
      const float c = cosf(B.turn * dt), s = sinf(B.turn * dt), vx = B.vx * c - B.vy * s;
      B.vy = B.vx * s + B.vy * c; B.vx = vx;
      B.cx += B.vx * dt; B.cy += B.vy * dt; B.a += B.va * dt;
      const float m = B.rx * 1.6f;
      if (B.cx < -m) B.cx += W + 2 * m; else if (B.cx > W + m) B.cx -= W + 2 * m;
      if (B.cy < -m) B.cy += H + 2 * m; else if (B.cy > H + m) B.cy -= H + 2 * m;
    }
  }
  // the patch map for this frame (> 0 algae, < 0 silt). The ragged outline is noise that travels with
  // each patch (and changes slowly), so the edges don't shimmer as it moves
  void buildPatches() {
    // they move about a pixel a second: a fresh map ~12 times a second is plenty
    if (builtAt >= 0 && T - builtAt < 0.08f && T >= builtAt) return;
    builtAt = T;
    pw = W / 2 + 1; ph = H / 2 + 1;
    memset(patch, 0, sizeof(float) * pw * ph);
    const float morph = T * 0.03f;
    for (int i = 0; i < nblob; i++) {
      const Blob& B = blob[i];
      const float ca = cosf(B.a), sa = sinf(B.a), irx = 1.f / B.rx, iry = 1.f / B.ry;
      const int x0 = (int)fmaxf(0.f, (B.cx - B.rx * 1.6f) * 0.5f), x1 = (int)fminf(pw - 1.f, (B.cx + B.rx * 1.6f) * 0.5f + 1.f);
      const int y0 = (int)fmaxf(0.f, (B.cy - B.rx * 1.6f) * 0.5f), y1 = (int)fminf(ph - 1.f, (B.cy + B.rx * 1.6f) * 0.5f + 1.f);
      for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
          const float dx = 2.f * x - B.cx, dy = 2.f * y - B.cy, uu = (dx * ca + dy * sa) * irx, vv = (-dx * sa + dy * ca) * iry;
          const float d2 = uu * uu + vv * vv;
          if (d2 > 3.4f) continue;
          const float d = sqrtf(d2) + 0.45f * (noise2(dx * 0.09f + blobOx + i * 7.f + morph, dy * 0.09f + blobOy - morph) - 0.5f);
          const float t = clampf((1.15f - d) * 2.f, 0.f, 1.f);
          if (t <= 0.f) continue;
          float& q = patch[y * pw + x];
          q = clampf(q + B.sign * B.str * t * t * (3.f - 2.f * t), -1.f, 1.f);
        }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    if (!u) { for (int i = 0; i < W * H; i++) out[i] = toRGB(P.deep); return; }
    buildPatches();
    // patch colours from the palette: algae a yellow-green take on the shallows, silt a muddy deep
    const Col algae = {P.shallow.r * 1.25f + 10.f, P.shallow.g * 1.45f + 10.f, P.shallow.b * 0.55f};
    const Col silt = mix(mix(P.deep, P.pebble, 0.55f), Col{0, 0, 0}, 0.25f);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int k = y * W + x;
        const float gx = (x > 0 && x < W - 1) ? u[k + 1] - u[k - 1] : 0.f, gy = (y > 0 && y < H - 1) ? u[k + W] - u[k - W] : 0.f;
        // the bottom, seen through the water and bent by the ripples
        int bx = x + (int)lroundf(gx * 3.f), by = y + (int)lroundf(gy * 3.f);
        bx = bx < 0 ? 0 : (bx >= W ? W - 1 : bx); by = by < 0 ? 0 : (by >= H ? H - 1 : by);
        Col c = mix(P.deep, P.pebble, bed[by * W + bx] * 0.3f);
        c = mix(c, P.shallow, shal[k]);
        // algae / silt on the bottom (bent by the ripples too), from the half-resolution map
        const int qx = bx >> 1, qy = by >> 1, qi = qy * pw + qx;
        const float fx_ = (bx & 1) * 0.5f, fy_ = (by & 1) * 0.5f;
        const float pt = (patch[qi] * (1.f - fx_) + patch[qi + 1] * fx_) * (1.f - fy_) + (patch[qi + pw] * (1.f - fx_) + patch[qi + pw + 1] * fx_) * fy_;
        if (pt > 0.f) c = mix(c, algae, 0.38f * pt);
        else if (pt < 0.f) c = mix(c, silt, -0.45f * pt);
        // sky reflected off the slopes, and a glint where they face the light
        const float tilt = -(gx * 0.8f + gy * 0.6f);
        c = mix(c, P.sky, clampf(0.12f + tilt * 0.4f, 0.f, 0.5f));
        c = add(c, mul(P.glint, 0.8f * clampf((tilt - 0.35f) * 1.2f, 0.f, 1.f)));
        out[k] = toRGB(c);
      }
    // lily pads: round with a notch, a little lighter towards the rim, with veins
    if (p.flag)
      for (const auto& pd : pad) {
        const Col dark = {22, 60, 24}, light = {64, 112, 44};
        // lit by the slope it sits on (as the leaves are), lighter as it rides up; a shadow on the water first
        const int cx = (int)pd.x, cy = (int)pd.y;
        float lit = 1.f;
        if (cx > 0 && cy > 0 && cx < W - 1 && cy < H - 1) lit = clampf(1.f - (u[cy * W + cx + 1] - u[cy * W + cx - 1] + u[(cy + 1) * W + cx] - u[(cy - 1) * W + cx]) * 0.5f - pd.bob * 0.12f, 0.75f, 1.3f);
        for (int y = (int)(pd.y - pd.r); y <= (int)(pd.y + pd.r + 2); y++)
          for (int x = (int)(pd.x - pd.r); x <= (int)(pd.x + pd.r + 2); x++)
            if (x >= 0 && y >= 0 && x < W && y < H && onPad(x + 0.5f - 1.f, y + 0.5f - 1.2f) && !onPad(x + 0.5f, y + 0.5f)) blendPx(out, W, H, x, y, {0, 0, 0}, 0.3f);
        for (int y = (int)(pd.y - pd.r - 1); y <= (int)(pd.y + pd.r + 1); y++)
          for (int x = (int)(pd.x - pd.r - 1); x <= (int)(pd.x + pd.r + 1); x++) {
            if (x < 0 || y < 0 || x >= W || y >= H) continue;
            const float fx = x + 0.5f, fy = y + 0.5f;
            if (!onPad(fx, fy)) continue;
            const float dx = fx - pd.x, dy = fy - pd.y, d = sqrtf(dx * dx + dy * dy) / pd.r;
            Col c = mix(dark, light, 0.3f + 0.5f * d);
            const float ang = atan2f(dy, dx) * 5.f;
            c = mul(c, (0.9f + 0.12f * fcos(ang * 1.6f)) * lit);
            if (p.palette == 2) c = mul(c, 0.35f);
            const float edge = clampf((1.f - d) * pd.r, 0.f, 1.f);
            blendPx(out, W, H, x, y, c, edge);
          }
      }
    // leaves: a pointed oval with a midrib, its shadow on the water, lit by the slope it sits on
    for (int i = 0; i < nLeaf; i++) {
      const Leaf& l = lf[i];
      const float ca = cosf(l.a), sa = sinf(l.a);
      const int r = (int)(l.len * 0.6f) + 2;
      const int lx = (int)l.x, ly = (int)l.y;
      float lit = 1.f;
      if (lx > 0 && ly > 0 && lx < W - 1 && ly < H - 1) lit = clampf(1.f - (u[ly * W + lx + 1] - u[ly * W + lx - 1] + u[(ly + 1) * W + lx] - u[(ly - 1) * W + lx]) * 0.6f, 0.7f, 1.3f);
      Col base = mul(P.leaf[l.kind], l.shade * lit);
      for (int pass = 0; pass < 2; pass++) {
        const float ox = pass == 0 ? 0.8f : 0.f, oy = pass == 0 ? 1.f : 0.f;  // shadow first
        for (int y = ly - r; y <= ly + r; y++)
          for (int x = lx - r; x <= lx + r; x++) {
            if (x < 0 || y < 0 || x >= W || y >= H) continue;
            const float dx = x + 0.5f - l.x - ox, dy = y + 0.5f - l.y - oy;
            const float a = (dx * ca + dy * sa) / (l.len * 0.5f), b = (-dx * sa + dy * ca);
            if (a <= -1.f || a >= 1.f) continue;
            const float t = (a + 1.f) * 0.5f;
            const float half = l.wid * 0.5f * powf(sinf(3.1416f * t), 0.75f) * (1.f - 0.25f * t);
            const float cov = clampf(half - fabsf(b) + 0.5f, 0.f, 1.f) * clampf((1.f - fabsf(a)) * l.len * 0.5f + 0.3f, 0.f, 1.f);
            if (cov <= 0) continue;
            if (pass == 0) { blendPx(out, W, H, x, y, {0, 0, 0}, cov * 0.35f); continue; }
            Col c = mul(base, 0.85f + 0.3f * (b / (l.wid + 0.01f)));
            if (fabsf(b) < 0.45f) c = mix(c, mul(base, 0.6f), 0.5f);                 // midrib
            if (a < -0.85f) c = mix(c, {60, 40, 20}, 0.6f);                           // stalk end
            blendPx(out, W, H, x, y, c, cov);
          }
      }
    }
    // the splash of each drop, for a moment
    for (const auto& s : spl)
      if (s.t < 1) {
        // a soft round spot (never a cross): bigger and brighter for bigger drops, shrinking as it fades
        const float a = (1.f - s.t), g = clampf(0.45f + 0.35f * s.sz, 0.f, 1.f);
        const float rr = (0.45f + 0.55f * s.sz) * (1.f - 0.5f * s.t);
        const int R = (int)ceilf(rr + 1.f);
        for (int yy = (int)s.y - R; yy <= (int)s.y + R; yy++)
          for (int xx = (int)s.x - R; xx <= (int)s.x + R; xx++) {
            const float dx = xx + 0.5f - s.x, dy = yy + 0.5f - s.y, d = sqrtf(dx * dx + dy * dy);
            const float cov = clampf(rr + 0.5f - d, 0.f, 1.f) * (1.f - 0.5f * clampf(d / (rr + 0.5f), 0.f, 1.f));
            if (cov > 0.f) blendPx(out, W, H, xx, yy, P.glint, 0.85f * g * a * cov);
          }
      }
  }
};

}  // namespace fx

FX_REGISTER(pond, fx::effect<fx::Pond>("pond", "Rain on a pond")
    .group("water", 70)
    .card(R"card(tog2:'Lily pads',cl:['Deep water','Shallows','Glints'],amt:'Rain',amt2:'Leaves',amt2Count:[0,12],amt3:'Breeze',pals:[['Autumn','#145034','#d25a14'],['Summer','#183c1a','#6e9628'],['Night','#060e20','#c8d2f0'],['Clear water','#286e78','#e67828'],['Spring','#1e4632','#96c83c'],['Dusk','#1e1832','#c85028'],['Tropical','#146e5a','#ff5078'],['Winter','#283c4b','#aab4be']])card"));
