#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Murmuration
// A flock of starlings at dusk: each bird follows its neighbours (keep apart, line up, stay
// together) and the flock folds and ripples across the sky. Near birds flap; far ones are specks.
// Amount = number of birds, amount2 = bird size, flag = a falcon that dives through the flock,
// flag2 = black background, flag3 = land and trees along the bottom (else just sky).
class Murmuration : public Effect {
  static const int MAXB = 320;
  struct Bd { float x, y, z, vx, vy, vz, ph; };
  Bd* b = nullptr;
  int16_t* nxt = nullptr;
  int16_t* head = nullptr;
  int n = 0, nsel = -1, gxn = 1, gyn = 1;
  float D = 64, cs = 8;
  bool ground = true;  // flag3: land and trees along the bottom (else sky all the way down)
  float kx = -20, ky = 10, kz = 30, kvx = 0, kvy = 0, kvz = 0, kT = 0, kph = 0;
  float tl[160];  // treeline height per column
  struct Pal { Col top, mid, hor, sun, ground, bird; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{20, 24, 70}, {120, 60, 110}, {255, 140, 60}, {255, 220, 150}, {6, 4, 8}, {8, 6, 12}},        // sunset
        {{8, 6, 26}, {60, 30, 80}, {200, 90, 120}, {255, 170, 170}, {4, 2, 8}, {5, 3, 10}},            // dusk
        {{60, 100, 170}, {160, 160, 200}, {255, 200, 150}, {255, 240, 210}, {20, 24, 30}, {20, 20, 28}}, // dawn
        {{70, 85, 105}, {130, 140, 150}, {200, 195, 185}, {235, 230, 220}, {25, 28, 30}, {25, 25, 30}},  // winter
        {{60, 80, 150}, {200, 150, 100}, {255, 190, 80}, {255, 245, 200}, {20, 14, 6}, {14, 10, 6}},     // golden
        {{40, 30, 90}, {200, 100, 160}, {255, 160, 170}, {255, 235, 230}, {10, 6, 12}, {12, 8, 16}},     // pink
        {{30, 34, 44}, {70, 76, 88}, {140, 140, 140}, {220, 220, 215}, {8, 8, 10}, {10, 10, 12}},        // storm
        {{40, 100, 200}, {110, 170, 235}, {190, 225, 250}, {255, 255, 240}, {30, 40, 20}, {20, 22, 28}}, // midday
    };
    return P[i % NUM_PALETTES];
  }
  float landY() const { return H * 0.86f; }
  float horizon() const { return ground ? landY() : (float)H; }
  Col sky(float y, const Pal& P) const {
    float t = clampf(y / horizon(), 0.f, 1.f);
    return t < 0.55f ? mix(P.top, P.mid, t / 0.55f) : mix(P.mid, P.hor, (t - 0.55f) / 0.45f);
  }
  void spawn() {
    float cx = W * 0.5f, cy = H * 0.4f, r = fminf(W, H) * 0.25f;
    for (int i = 0; i < MAXB; i++) {
      Bd& q = b[i];
      q.x = cx + (rng.f() - 0.5f) * r * 2.f; q.y = cy + (rng.f() - 0.5f) * r; q.z = D * (0.3f + 0.4f * rng.f());
      q.vx = (rng.f() - 0.5f) * 10.f + 12.f; q.vy = (rng.f() - 0.5f) * 6.f; q.vz = (rng.f() - 0.5f) * 6.f; q.ph = rng.f() * 6.28f;
    }
  }
 public:
  ~Murmuration() { free(b); }
  void release() override { free(b); b = nullptr; nxt = head = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0;
    D = fminf(w, h);
    cs = fmaxf(5.f, fminf(w, h) * 0.12f);
    gxn = (int)ceilf(w / cs) + 1; gyn = (int)ceilf(h / cs) + 1;
    free(b);
    b = (Bd*)malloc(sizeof(Bd) * MAXB + sizeof(int16_t) * (MAXB + gxn * gyn));
    if (!b) return;
    nxt = (int16_t*)(b + MAXB); head = nxt + MAXB;
    spawn();
    for (int x = 0; x < w && x < 160; x++)
      tl[x] = landY() - (1.5f + 4.f * powf(noise1(x * 0.11f), 2.f) + 3.f * fmaxf(0.f, noise1(x * 0.37f + 9.f) - 0.55f) * 4.f);
    kx = -20; ky = H * 0.3f; kz = D * 0.5f; kT = 0;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    ground = p.flag3;
    if (!b) return;
    n = 20 + (int)(clampf(p.amount, 0.f, 1.f) * (MAXB - 20) + 0.5f);  // 20..320 birds
    const float sp = fminf(W, H) * 0.7f, vmin = sp * 0.55f, vmax = sp;
    const float rn = cs, rs = cs * 0.55f;
    // a wandering "roost" the flock is drawn toward, so it sweeps around the sky
    const float ax = W * (0.5f + 0.3f * fsin(T * 0.13f) * fcos(T * 0.07f)), ay = H * (0.38f + 0.16f * fsin(T * 0.19f + 1.f)), az = D * 0.5f;
    for (int i = 0; i < gxn * gyn; i++) head[i] = -1;
    for (int i = 0; i < n; i++) {
      int gx = (int)clampf(b[i].x / cs, 0.f, gxn - 1.f), gy = (int)clampf(b[i].y / cs, 0.f, gyn - 1.f);
      nxt[i] = head[gy * gxn + gx]; head[gy * gxn + gx] = i;
    }
    const bool falcon = p.flag;
    if (falcon) {  // dives at the flock, overshoots, turns back
      kT += dt;
      float cx = 0, cy = 0, cz = 0;
      for (int i = 0; i < n; i += 7) { cx += b[i].x; cy += b[i].y; cz += b[i].z; }
      int m = (n + 6) / 7; cx /= m; cy /= m; cz /= m;
      float dx = cx - kx, dy = cy - ky, dz = cz - kz, d = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-3f;
      float k = 1.6f * sp;
      kvx += (dx / d * k - kvx) * fminf(1.f, dt * 0.9f); kvy += (dy / d * k - kvy) * fminf(1.f, dt * 0.9f); kvz += (dz / d * k - kvz) * fminf(1.f, dt * 0.9f);
      kx += kvx * dt; ky += kvy * dt; kz += kvz * dt;
      kph += dt * 7.f;
    } else { kx = -W; ky = H * 0.2f; kz = D * 0.5f; kvx = kvy = kvz = 0; }
    for (int i = 0; i < n; i++) {
      Bd& q = b[i];
      float sx = 0, sy = 0, sz = 0, axx = 0, ayy = 0, azz = 0, cx = 0, cy = 0, cz = 0;
      int cnt = 0;
      int gx = (int)clampf(q.x / cs, 0.f, gxn - 1.f), gy = (int)clampf(q.y / cs, 0.f, gyn - 1.f);
      for (int oy = -1; oy <= 1; oy++)
        for (int ox = -1; ox <= 1; ox++) {
          int X = gx + ox, Y = gy + oy;
          if (X < 0 || Y < 0 || X >= gxn || Y >= gyn) continue;
          for (int j = head[Y * gxn + X]; j >= 0 && cnt < 14; j = nxt[j]) {
            if (j == i) continue;
            const Bd& o = b[j];
            float dx = o.x - q.x, dy = o.y - q.y, dz = (o.z - q.z) * 0.6f, d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > rn * rn) continue;
            cnt++;
            cx += o.x; cy += o.y; cz += o.z; axx += o.vx; ayy += o.vy; azz += o.vz;
            if (d2 < rs * rs) { float k = 1.f / (d2 + 0.5f); sx -= dx * k; sy -= dy * k; sz -= dz * k; }
          }
        }
      float fx2 = 0, fy2 = 0, fz2 = 0;
      if (cnt) {
        float inv = 1.f / cnt;
        fx2 += (axx * inv - q.vx) * 1.6f + (cx * inv - q.x) * 1.1f;
        fy2 += (ayy * inv - q.vy) * 1.6f + (cy * inv - q.y) * 1.1f;
        fz2 += (azz * inv - q.vz) * 1.6f + (cz * inv - q.z) * 1.1f;
      }
      fx2 += sx * sp * 2.5f; fy2 += sy * sp * 2.5f; fz2 += sz * sp * 2.5f;
      // the roost pulls only birds that have strayed far from it, so the flock doesn't shrink to a point
      {
        float dx = ax - q.x, dy = ay - q.y, dz = az - q.z, d = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-3f, r0 = fminf(W, H) * 0.3f;
        if (d > r0) { float k = (d - r0) * 1.2f / d; fx2 += dx * k; fy2 += dy * k * 1.3f; fz2 += dz * k; }
      }
      // stay in the sky
      const float m = fminf(W, H) * 0.12f;
      if (q.x < m) fx2 += (m - q.x) * 20.f;
      if (q.x > W - m) fx2 -= (q.x - (W - m)) * 20.f;
      if (q.y < m * 0.6f) fy2 += (m * 0.6f - q.y) * 20.f;
      if (q.y > horizon() - m) fy2 -= (q.y - (horizon() - m)) * 24.f;
      if (q.z < 0) fz2 -= q.z * 8.f;
      if (q.z > D) fz2 -= (q.z - D) * 8.f;
      if (falcon) {
        float dx = q.x - kx, dy = q.y - ky, dz = q.z - kz, d2 = dx * dx + dy * dy + dz * dz, r = fminf(W, H) * 0.3f;
        if (d2 < r * r) { float k = sp * 4.f / (d2 + 9.f); fx2 += dx * k; fy2 += dy * k; fz2 += dz * k; }
      }
      q.vx += fx2 * dt; q.vy += fy2 * dt; q.vz += fz2 * dt;
      float v = sqrtf(q.vx * q.vx + q.vy * q.vy + q.vz * q.vz) + 1e-4f;
      float t = clampf(v, vmin, vmax) / v;
      q.vx *= t; q.vy *= t; q.vz *= t;
      q.x += q.vx * dt; q.y += q.vy * dt; q.z += q.vz * dt;
      // flap in bursts, glide in between
      float flap = noise1(T * 0.7f + i * 3.7f) > 0.45f ? 1.f : 0.f;
      q.ph += dt * (6.f + 16.f * flap);
      if (!flap) q.ph += (1.2f - fmodf(q.ph, 6.2832f)) * fminf(1.f, dt * 3.f);
    }
  }
  void drawBird(RGB* out, float x, float y, float vx, float vy, float span, float ph, Col c, float a) const {
    if (span < 1.5f) { dot(out, W, H, x, y, 0.55f, c, a, false); return; }
    float l = sqrtf(vx * vx + vy * vy) + 1e-4f, dx = vx / l, dy = vy / l, px = -dy, py = dx;
    float open = 0.55f + 0.45f * fcos(ph), lift = 0.45f * fsin(ph);
    for (int s = -1; s <= 1; s += 2) {
      float mx = x + px * s * span * 0.35f * open - dx * span * 0.12f, my = y + py * s * span * 0.35f * open - dy * span * 0.12f - lift * span * 0.25f;
      float tx = x + px * s * span * 0.62f * open - dx * span * 0.32f, ty = y + py * s * span * 0.62f * open - dy * span * 0.32f - lift * span * 0.55f;
      blendLine(out, W, H, x, y, mx, my, c, a);
      blendLine(out, W, H, mx, my, tx, ty, c, a * 0.9f);
    }
    blendLine(out, W, H, x - dx * span * 0.25f, y - dy * span * 0.25f, x + dx * span * 0.2f, y + dy * span * 0.2f, c, a);
  }
  void draw(RGB* out, const Params& p) override {
    const Pal& P = pal(p.palette);
    const bool bg = !p.flag2;  // flag2: black background (no sky, sun or trees)
    // bird colour (amount3): silhouette, or one of a few colours
    static const Col BC[6] = {{255, 255, 255}, {255, 200, 80}, {255, 140, 40}, {255, 50, 40}, {60, 220, 255}, {190, 110, 255}};
    const int bci = (int)(clampf(p.amount3, 0.f, 1.f) * 6.f + 0.5f);
    const Col birdC = bci > 0 ? BC[bci - 1] : (bg ? P.bird : Col{230, 230, 240});  // dark birds on black would vanish
    const float sx = W * 0.72f, sy = horizon() - 1.f, sr = fminf(W, H) * 0.5f;
    for (int y = 0; y < H && !bg; y++) for (int x = 0; x < W; x++) out[y * W + x] = {0, 0, 0};
    for (int y = 0; y < H && bg; y++) {
      Col c = sky(y + 0.5f, P);
      for (int x = 0; x < W; x++) {
        Col k = c;
        float dx = (x + 0.5f - sx) / sr, dy = (y + 0.5f - sy) / (sr * 0.6f), g = expf(-(dx * dx + dy * dy) * 2.f);
        k = add(k, mul(P.sun, 0.35f * g));
        if (ground && y + 0.5f > (x < 160 ? tl[x] : horizon())) k = P.ground;
        out[y * W + x] = toRGB(k);
      }
    }
    if (!b) return;
    const float size = 0.6f + 1.4f * p.amount2;
    for (int i = 0; i < n; i++) {
      const Bd& q = b[i];
      float depth = clampf(q.z / D, 0.f, 1.f);
      float span = size * (2.6f - 1.6f * depth);
      Col c = mix(birdC, bg ? sky(q.y, P) : Col{0, 0, 0}, 0.45f * depth);
      drawBird(out, q.x, q.y, q.vx, q.vy, span, q.ph, c, 0.95f - 0.3f * depth);
    }
    if (p.flag && kx > -W * 0.5f) drawBird(out, kx, ky, kvx, kvy, size * 5.f, kph, birdC, 1.f);
  }
};

}  // namespace fx

FX_REGISTER(murmuration, fx::effect<fx::Murmuration>("murmuration", "Murmuration")
    .group("nature", 60)
    .amount2(50)
    .amount3(0)
    .flag3(1)
    .card(R"card(tog2:'Falcon',tog3:'Black background',tog4:'Ground and trees',amt3:'Bird colour',amt3Opts:['Silhouette','White','Gold','Orange','Red','Cyan','Violet'],cl:['Dark sky and birds','Sky','Horizon and sun'],amt:'Birds',amtCount:[20,320],amt2:'Bird size',pals:[['Sunset','#783c6e','#ff8c3c'],['Dusk','#3c1e50','#c85a78'],['Dawn','#a0a0c8','#ffc896'],['Winter','#828c96','#c8c3b9'],['Golden','#c89664','#ffbe50'],['Pink','#c864a0','#ffa0aa'],['Storm','#464c58','#8c8c8c'],['Midday','#2864c8','#bee1fa']])card"));
