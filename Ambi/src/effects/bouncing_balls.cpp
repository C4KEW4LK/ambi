#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Bouncing balls
// Balls bouncing under gravity inside a container (box, circle or polygon, some spinning), knocking
// into each other. Amount = container, amount2 = number of balls, flag = show the container.
class Balls : public Effect {
  static const int MAXB = 40;
  struct Ball { float x, y, vx, vy, r; uint8_t c; };
  Ball b[MAXB];
  int nb = 0, shape = -1, sides = 0;
  float ang = 0, spin = 0, ccx, ccy, R, kick = 0;
  struct Pal { Col bg0, bg1, wall; Col c[6]; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{4, 6, 16}, {14, 18, 36}, {120, 130, 170}, {{255, 70, 70}, {255, 190, 40}, {80, 220, 90}, {60, 170, 255}, {170, 90, 255}, {255, 120, 200}}},   // rainbow
        {{20, 12, 24}, {44, 28, 48}, {230, 200, 230}, {{255, 170, 190}, {255, 220, 160}, {180, 240, 200}, {170, 210, 255}, {220, 190, 255}, {255, 245, 200}}},  // candy
        {{0, 0, 0}, {4, 2, 10}, {0, 200, 255}, {{255, 40, 160}, {0, 255, 200}, {255, 230, 0}, {120, 80, 255}, {0, 160, 255}, {255, 90, 40}}},       // neon
        {{2, 40, 20}, {6, 70, 34}, {120, 70, 30}, {{230, 30, 30}, {250, 210, 30}, {30, 80, 220}, {245, 245, 235}, {20, 20, 20}, {240, 120, 20}}},     // billiards
        {{0, 8, 20}, {2, 20, 40}, {60, 120, 170}, {{40, 140, 255}, {30, 210, 220}, {120, 220, 255}, {20, 90, 200}, {170, 240, 255}, {60, 255, 200}}},    // ocean
        {{16, 4, 16}, {36, 10, 30}, {180, 90, 120}, {{255, 90, 60}, {255, 160, 50}, {255, 60, 120}, {255, 210, 90}, {200, 60, 180}, {255, 130, 90}}},  // sunset
        {{4, 10, 4}, {10, 24, 10}, {90, 120, 60}, {{80, 200, 60}, {200, 230, 80}, {40, 150, 90}, {240, 200, 60}, {140, 100, 50}, {170, 255, 140}}},     // forest
        {{4, 4, 6}, {14, 14, 18}, {120, 120, 130}, {{240, 240, 245}, {180, 185, 195}, {130, 135, 150}, {220, 220, 210}, {90, 95, 110}, {255, 255, 255}}}, // mono
    };
    return P[i % NUM_PALETTES];
  }
  // custom colours: background, container, balls from one colour to the other
  int customColours() const override { return 4; }
  static Pal use(const Params& p) {
    if (!p.direct) return pal(p.palette);
    const Col bg = directCol(p, 0), a = directCol(p, 2), b = directCol(p, 3);
    Pal P{bg, add(mul(bg, 1.6f), Col{6, 6, 12}), directCol(p, 1), {}};
    for (int k = 0; k < 6; k++) P.c[k] = mix(a, b, k / 5.f);
    return P;
  }
  void paletteColours(int i, uint8_t* rgb) const override {
    const Pal& P = pal(i);
    putCol(rgb, 0, P.bg0); putCol(rgb, 1, P.wall); putCol(rgb, 2, P.c[0]); putCol(rgb, 3, P.c[3]);
  }
  void vert(int k, float& x, float& y) const {
    float a = ang + 6.2832f * k / sides - 1.5708f + (sides == 4 ? 0.7854f : 0.f);
    x = ccx + R * cosf(a); y = ccy + R * sinf(a);
  }
  void place(Ball& o) {
    float a = rng.f() * 6.28f, d = rng.f() * R * 0.4f;
    if (sides < 0) { o.x = 4 + rng.f() * (W - 8); o.y = 4 + rng.f() * (H * 0.5f); }
    else { o.x = ccx + cosf(a) * d; o.y = ccy + sinf(a) * d - R * 0.2f; }
    o.vx = (rng.f() - 0.5f) * W * 0.8f; o.vy = (rng.f() - 0.5f) * H * 0.6f;
  }
  void setShape(int s) {
    shape = s;
    // 0 box, 1 circle, 2 triangle, 3 square, 4 hexagon, 5..7 spinning triangle / square / hexagon
    static const int SIDES[8] = {-1, 0, 3, 4, 6, 3, 4, 6};
    sides = SIDES[s];
    spin = s >= 5 ? 0.45f : 0.f;
    ang = 0;
    ccx = W * 0.5f; ccy = H * 0.5f;
    R = fminf(W, H) * 0.5f - 1.5f;
    if (sides == 3) { R = fminf(W, H) * 0.56f; ccy = H * 0.5f + R * 0.18f; if (R * 1.5f > H - 2) R = (H - 2) / 1.5f; }
    for (int i = 0; i < nb; i++) place(b[i]);
  }
  void wall(Ball& o, float nx, float ny, float d, float px, float py) {
    // d = distance from the wall (inside positive); wall point velocity from the spin
    if (d >= o.r) return;
    o.x += nx * (o.r - d); o.y += ny * (o.r - d);
    float wx = -spin * (py - ccy), wy = spin * (px - ccx);
    float rvx = o.vx - wx, rvy = o.vy - wy, vn = rvx * nx + rvy * ny;
    if (vn < 0) { rvx -= 1.93f * vn * nx; rvy -= 1.93f * vn * ny; o.vx = rvx + wx; o.vy = rvy + wy; }
  }
 public:
  void reset(int w, int h) override {
    W = w; H = h; T = 0; nb = 0; shape = -1;
  }
  void step(float dt, const Params& p) override {
    T += dt;
    int s = (int)(p.amount * 7.f + 0.5f);
    int want = 1 + (int)(p.amount2 * 29.f + 0.5f);
    const float rb = clampf(fminf(W, H) * 0.045f, 1.6f, 3.5f);
    while (nb < want) { Ball& o = b[nb]; o.r = rb * (0.8f + 0.45f * rng.f()); o.c = nb % 6; place(o); nb++; }
    nb = want;
    if (s != shape) setShape(s);
    const float g = H * 3.2f;
    const int sub = 4;
    const float h = dt / sub;
    for (int st = 0; st < sub; st++) {
      ang += spin * h;
      for (int i = 0; i < nb; i++) { b[i].vy += g * h; b[i].x += b[i].vx * h; b[i].y += b[i].vy * h; }
      for (int i = 0; i < nb; i++)
        for (int j = i + 1; j < nb; j++) {
          float dx = b[j].x - b[i].x, dy = b[j].y - b[i].y, d2 = dx * dx + dy * dy, rr = b[i].r + b[j].r;
          if (d2 >= rr * rr || d2 < 1e-6f) continue;
          float d = sqrtf(d2), nx = dx / d, ny = dy / d;
          float mi = b[i].r * b[i].r, mj = b[j].r * b[j].r, wi = mj / (mi + mj), wj = mi / (mi + mj);
          float o = rr - d;
          b[i].x -= nx * o * wi; b[i].y -= ny * o * wi; b[j].x += nx * o * wj; b[j].y += ny * o * wj;
          float vn = (b[j].vx - b[i].vx) * nx + (b[j].vy - b[i].vy) * ny;
          if (vn < 0) {
            float imp = -1.9f * vn;
            b[i].vx -= nx * imp * wi; b[i].vy -= ny * imp * wi; b[j].vx += nx * imp * wj; b[j].vy += ny * imp * wj;
          }
        }
      for (int i = 0; i < nb; i++) {
        Ball& o = b[i];
        if (sides < 0) {
          wall(o, 1, 0, o.x, 0, o.y); wall(o, -1, 0, W - o.x, W, o.y);
          wall(o, 0, 1, o.y, o.x, 0); wall(o, 0, -1, H - o.y, o.x, H);
        } else if (sides == 0) {
          float dx = o.x - ccx, dy = o.y - ccy, d = sqrtf(dx * dx + dy * dy);
          if (d > 1e-4f) wall(o, -dx / d, -dy / d, R - d, ccx + dx / d * R, ccy + dy / d * R);
        } else {
          for (int k = 0; k < sides; k++) {
            float ax, ay, bx, by;
            vert(k, ax, ay); vert((k + 1) % sides, bx, by);
            float ex = bx - ax, ey = by - ay, el = sqrtf(ex * ex + ey * ey);
            float nx = -ey / el, ny = ex / el;
            if ((ccx - ax) * nx + (ccy - ay) * ny < 0) { nx = -nx; ny = -ny; }
            float d = (o.x - ax) * nx + (o.y - ay) * ny;
            wall(o, nx, ny, d, o.x - nx * d, o.y - ny * d);
          }
        }
      }
    }
    // keep it lively: now and then a slow ball resting low gets a kick
    kick -= dt;
    if (kick <= 0) {
      kick = 0.6f;
      for (int i = 0; i < nb; i++) {
        Ball& o = b[i];
        if (o.vx * o.vx + o.vy * o.vy < (H * 0.6f) * (H * 0.6f) && o.y > ccy) {
          o.vy = -sqrtf(2.f * g * R * (0.8f + 0.6f * rng.f()));
          o.vx += (rng.f() - 0.5f) * W * 0.6f;
          break;
        }
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    const Pal P = use(p);
    for (int y = 0; y < H; y++) {
      Col c = mix(P.bg0, P.bg1, (float)y / H);
      for (int x = 0; x < W; x++) out[y * W + x] = toRGB(c);
    }
    if (p.flag && sides >= 0) {
      if (sides == 0) {
        int n = (int)(R * 6.f);
        for (int i = 0; i < n; i++) {
          float a0 = 6.2832f * i / n, a1 = 6.2832f * (i + 1) / n;
          blendLine(out, W, H, ccx + R * cosf(a0), ccy + R * sinf(a0), ccx + R * cosf(a1), ccy + R * sinf(a1), P.wall, 0.9f);
        }
      } else {
        for (int k = 0; k < sides; k++) {
          float ax, ay, bx, by;
          vert(k, ax, ay); vert((k + 1) % sides, bx, by);
          blendLine(out, W, H, ax, ay, bx, by, P.wall, 0.9f);
        }
      }
    } else if (p.flag) {
      for (int x = 0; x < W; x++) { blendPx(out, W, H, x, 0, P.wall, 0.6f); blendPx(out, W, H, x, H - 1, P.wall, 0.6f); }
      for (int y = 0; y < H; y++) { blendPx(out, W, H, 0, y, P.wall, 0.6f); blendPx(out, W, H, W - 1, y, P.wall, 0.6f); }
    }
    for (int i = 0; i < nb; i++) shadedBall(out, W, H, b[i].x, b[i].y, b[i].r, P.c[b[i].c]);
  }
};

}  // namespace fx

FX_REGISTER(balls, fx::effect<fx::Balls>("balls", "Bouncing balls")
    .smoothSmall()
    .group("physics", 90)
    .amount(100)
    .flag(1)
    .psram()
    .card(R"card(tog2:'Show container',cc:['Background','Container','Ball colour 1','Ball colour 2'],cl:['Background','Container','Balls'],amt:'Container',amtOpts:['Box','Circle','Triangle','Square','Hexagon','Spinning triangle','Spinning square','Spinning hexagon'],amt2:'Balls',amt2Count:[1,30],pals:[['Rainbow','#ff4646','#3caaff'],['Candy','#ffaabe','#aad2ff'],['Neon','#ff28a0','#00ffc8'],['Billiards','#064622','#fad21e'],['Ocean','#288cff','#1ed2dc'],['Sunset','#ff5a3c','#ffd25a'],['Forest','#50c83c','#c8e650'],['Mono','#82879a','#f0f0f5']])card"));
