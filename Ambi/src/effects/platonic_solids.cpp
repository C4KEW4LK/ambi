#include "../fx.h"

namespace fx {

// ---------------------------------------------------------------- Platonic solids
// The five Platonic solids as glowing wireframes, tumbling in 3D and slowly zooming in and out
// (the near edges brighter). Amount = which solid (or all five nested), amount2 =
// how far the zoom goes, flag = motion trails, amount3 = how many at once (they drift and bounce),
// flag2 = mixed (each a different solid).
class Solids : public Effect {
  static const int MAXV = 20, MAXE = 30;
  struct Shape { float v[MAXV][3]; uint8_t e[MAXE][2]; int nv, ne; };
  Shape sh[5];
  float* cv = nullptr;
  int sel = -1, cur = 0;
  float ax = 0, ay = 0, az = 0, vis = 1;  // vis: fading out of one solid and into the next
  struct Pal { Col nearC, farC; bool rainbow; };
  static const Pal& pal(int i) {
    static const Pal P[NUM_PALETTES] = {
        {{60, 240, 255}, {200, 40, 255}, false},   // neon
        {{0, 0, 0}, {0, 0, 0}, true},              // rainbow
        {{255, 190, 60}, {200, 60, 0}, false},     // amber vector screen
        {{140, 255, 140}, {0, 120, 40}, false},    // green vector screen
        {{220, 245, 255}, {30, 80, 200}, false},   // ice
        {{255, 160, 200}, {160, 0, 80}, false},    // rose
        {{255, 255, 255}, {70, 70, 90}, false},    // white
        {{255, 220, 90}, {200, 30, 100}, false},   // sunset
    };
    return P[i % NUM_PALETTES];
  }
  static const char* name(int i) { static const char* N[5] = {"TETRAHEDRON", "CUBE", "OCTAHEDRON", "DODECAHEDRON", "ICOSAHEDRON"}; return N[i]; }
  void build(Shape& s, const float (*v)[3], int nv) {
    s.nv = nv; s.ne = 0;
    float r = sqrtf(v[0][0] * v[0][0] + v[0][1] * v[0][1] + v[0][2] * v[0][2]);
    for (int i = 0; i < nv; i++) for (int k = 0; k < 3; k++) s.v[i][k] = v[i][k] / r;
    // edges join the nearest pairs of corners
    float best = 1e9f;
    for (int i = 0; i < nv; i++)
      for (int j = i + 1; j < nv; j++) {
        float d = 0; for (int k = 0; k < 3; k++) d += (s.v[i][k] - s.v[j][k]) * (s.v[i][k] - s.v[j][k]);
        if (d < best) best = d;
      }
    for (int i = 0; i < nv; i++)
      for (int j = i + 1; j < nv; j++) {
        float d = 0; for (int k = 0; k < 3; k++) d += (s.v[i][k] - s.v[j][k]) * (s.v[i][k] - s.v[j][k]);
        if (d < best * 1.01f && s.ne < MAXE) { s.e[s.ne][0] = i; s.e[s.ne][1] = j; s.ne++; }
      }
  }
  void line(float x0, float y0, float x1, float y1, Col c, float a) {  // additive, into the canvas
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    int n = (int)(len * 1.5f) + 1;
    const int WH = W * H;
    for (int i = 0; i <= n; i++) {
      float t = (float)i / n, x = x0 + dx * t - 0.5f, y = y0 + dy * t - 0.5f;
      int xi = (int)floorf(x), yi = (int)floorf(y);
      float fx = x - xi, fy = y - yi, w = a / 1.5f;
      for (int k = 0; k < 4; k++) {
        int X = xi + (k & 1), Y = yi + (k >> 1);
        if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
        float ww = w * ((k & 1) ? fx : 1.f - fx) * ((k >> 1) ? fy : 1.f - fy);
        int o = Y * W + X;
        cv[o] += c.r * ww; cv[WH + o] += c.g * ww; cv[2 * WH + o] += c.b * ww;
      }
    }
  }
  // several at once: each drifts round the panel on its own, bouncing off the edges and each other
  static const int MAXB = 6;
  struct Body { float x, y, vx, vy, ax, ay, az, sa, sb, sc; int shape; };
  Body bd[MAXB];
  int nb = 0, nbSel = -1, mixSel = -1;
  float bodyR = 0;  // a body's radius on screen, px
  void layout(int count, bool mixed, int solid) {
    nb = count; nbSel = count; mixSel = mixed;
    bodyR = fminf(W, H) * (count <= 1 ? 0.5f : count == 2 ? 0.36f : count <= 4 ? 0.3f : 0.25f);
    for (int i = 0; i < nb; i++) {
      Body& b = bd[i];
      for (int tries = 0; tries < 40; tries++) {  // somewhere free
        b.x = bodyR + rng.f() * (W - 2.f * bodyR); b.y = bodyR + rng.f() * (H - 2.f * bodyR);
        bool ok = true;
        for (int j = 0; j < i; j++) { float dx = bd[j].x - b.x, dy = bd[j].y - b.y; if (dx * dx + dy * dy < 4.f * bodyR * bodyR) ok = false; }
        if (ok) break;
      }
      const float a = rng.f() * 6.2832f, sp = fminf(W, H) * (0.12f + 0.12f * rng.f());
      b.vx = cosf(a) * sp; b.vy = sinf(a) * sp;
      b.ax = rng.f() * 6.28f; b.ay = rng.f() * 6.28f; b.az = rng.f() * 6.28f;
      b.sa = 0.3f + 0.5f * rng.f(); b.sb = 0.2f + 0.4f * rng.f(); b.sc = (rng.f() - 0.5f) * 0.3f;
      b.shape = mixed ? (solid == 5 ? i % 5 : (solid + i) % 5) : solid;
    }
  }
  void moveBodies(float dt) {
    for (int i = 0; i < nb; i++) {
      Body& b = bd[i];
      b.x += b.vx * dt; b.y += b.vy * dt;
      b.ax += b.sa * dt; b.ay += b.sb * dt; b.az += b.sc * dt;
      const float r = bodyR * 0.8f;
      if (b.x < r) { b.x = r; b.vx = fabsf(b.vx); }
      if (b.x > W - r) { b.x = W - r; b.vx = -fabsf(b.vx); }
      if (b.y < r) { b.y = r; b.vy = fabsf(b.vy); }
      if (b.y > H - r) { b.y = H - r; b.vy = -fabsf(b.vy); }
    }
    for (int i = 0; i < nb; i++)  // bump into each other: equal masses swap their speeds along the line between them
      for (int j = i + 1; j < nb; j++) {
        Body &a = bd[i], &c = bd[j];
        float dx = c.x - a.x, dy = c.y - a.y, d2 = dx * dx + dy * dy, md = bodyR * 1.5f;
        if (d2 >= md * md || d2 < 1e-6f) continue;
        float d = sqrtf(d2), nx = dx / d, ny = dy / d, push = (md - d) * 0.5f;
        a.x -= nx * push; a.y -= ny * push; c.x += nx * push; c.y += ny * push;
        float rel = (c.vx - a.vx) * nx + (c.vy - a.vy) * ny;
        if (rel < 0) { a.vx += rel * nx; a.vy += rel * ny; c.vx -= rel * nx; c.vy -= rel * ny; }
      }
  }
  // where to draw: the centre and size on screen, and the body's own turn (cx < 0: one in the middle)
  float ocx = -1, ocy = 0, osz = 1, oax = 0, oay = 0, oaz = 0;
  void render(const Shape& s, float scale, float spin, float alpha, const Pal& P, int si) {
    // rotation (three angles, plus a per-shape offset when nested), then perspective
    float a1 = ax + oax + spin, a2 = ay + oay - spin * 0.7f, a3 = az + oaz;
    float c1 = cosf(a1), s1 = sinf(a1), c2 = cosf(a2), s2 = sinf(a2), c3 = cosf(a3), s3 = sinf(a3);
    // the camera drifts in and out: from a little way off to right up close (the near corners
    // then reach past the edges of the screen)
    const float camD = 3.6f - 1.9f * zoomAmt * (0.5f - 0.5f * fcos(T * 0.21f));
    const float f = fminf(W, H) * 0.45f * 3.f * osz;
    const float cx = ocx < 0 ? W * 0.5f : ocx, cy = ocx < 0 ? H * 0.5f : ocy;
    float px[MAXV], py[MAXV], pz[MAXV];
    for (int i = 0; i < s.nv; i++) {
      float x = s.v[i][0] * scale, y = s.v[i][1] * scale, z = s.v[i][2] * scale;
      float y1 = y * c1 - z * s1, z1 = y * s1 + z * c1;
      float x2 = x * c2 + z1 * s2, z2 = -x * s2 + z1 * c2;
      float x3 = x2 * c3 - y1 * s3, y3 = x2 * s3 + y1 * c3;
      float k = f / (camD + z2);
      px[i] = cx + x3 * k; py[i] = cy + y3 * k; pz[i] = z2;
    }
    for (int e = 0; e < s.ne; e++) {
      int i = s.e[e][0], j = s.e[e][1];
      float d = clampf(0.5f - 0.5f * (pz[i] + pz[j]) * 0.5f / fmaxf(scale, 0.3f), 0.f, 1.f);  // 1 = near
      Col c = P.rainbow ? hueCol(e / (float)s.ne * 0.8f + si * 0.2f + T * 0.02f) : mix(P.farC, P.nearC, d);
      line(px[i], py[i], px[j], py[j], c, alpha * (0.3f + 0.7f * d));
    }
    for (int i = 0; i < s.nv; i++) {
      float d = clampf(0.5f - 0.5f * pz[i] / fmaxf(scale, 0.3f), 0.f, 1.f);
      line(px[i] - 0.3f, py[i], px[i] + 0.3f, py[i], {255, 255, 255}, alpha * 0.6f * d);
    }
  }
  float zoomAmt = 0.5f;
 public:
  Solids() {
    const float ph = 1.618034f, ip = 1.f / ph;
    const float tet[4][3] = {{1, 1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, -1, 1}};
    float cub[8][3]; for (int i = 0; i < 8; i++) { cub[i][0] = (i & 1) ? 1 : -1; cub[i][1] = (i & 2) ? 1 : -1; cub[i][2] = (i & 4) ? 1 : -1; }
    const float oct[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    float dod[20][3]; int k = 0;
    for (int i = 0; i < 8; i++) { dod[k][0] = cub[i][0]; dod[k][1] = cub[i][1]; dod[k][2] = cub[i][2]; k++; }
    for (int i = 0; i < 4; i++) {
      float a = (i & 1) ? ip : -ip, b = (i & 2) ? ph : -ph;
      dod[k][0] = 0; dod[k][1] = a; dod[k][2] = b; k++;
      dod[k][0] = a; dod[k][1] = b; dod[k][2] = 0; k++;
      dod[k][0] = b; dod[k][1] = 0; dod[k][2] = a; k++;
    }
    float ico[12][3]; k = 0;
    for (int i = 0; i < 4; i++) {
      float a = (i & 1) ? 1 : -1, b = (i & 2) ? ph : -ph;
      ico[k][0] = 0; ico[k][1] = a; ico[k][2] = b; k++;
      ico[k][0] = a; ico[k][1] = b; ico[k][2] = 0; k++;
      ico[k][0] = b; ico[k][1] = 0; ico[k][2] = a; k++;
    }
    build(sh[0], tet, 4); build(sh[1], cub, 8); build(sh[2], oct, 6); build(sh[3], dod, 20); build(sh[4], ico, 12);
  }
  ~Solids() { free(cv); }
  void release() override { free(cv); cv = nullptr; }
  void reset(int w, int h) override {
    W = w; H = h; T = 0; sel = -1; nbSel = -1;
    free(cv);
    cv = (float*)calloc(3 * w * h, sizeof(float));
  }
  void step(float dt, const Params& p) override {
    T += dt;
    if (!cv) return;
    const int s = optIndex(p.amount, 6);  // 0..4 one solid, 5 all five nested
    const int want = 1 + optIndex(p.amount3, MAXB);  // how many at once
    if (sel < 0) { cur = s; vis = 1; }
    if (want != nbSel || (int)p.flag2 != mixSel) layout(want, p.flag2, s);
    sel = s;
    zoomAmt = p.amount2 * (nb > 1 ? 0.35f : 1.f);  // several: keep them about their size
    // tumbling: the spin rates wander slowly
    ax += dt * (0.5f + 0.4f * (noise1(T * 0.05f) - 0.5f));
    ay += dt * (0.33f + 0.4f * (noise1(T * 0.05f + 20.f) - 0.5f));
    az += dt * (0.12f * (noise1(T * 0.04f + 40.f) - 0.5f));
    if (cur != sel) {  // a new choice: fade out, swap, fade in
      vis -= dt / 0.8f;
      if (vis <= 0) { vis = 0; cur = sel; if (nb > 1) layout(nb, mixSel, cur); }
    } else vis = fminf(1.f, vis + dt / 0.8f);
    const float alpha = smoothstepf(0.f, 1.f, vis);
    const int WH = W * H;
    const float keep = p.flag ? expf(-dt / 0.2f) : 0.f;
    for (int i = 0; i < 3 * WH; i++) cv[i] *= keep;
    const Pal& P = pal(p.palette);
    const float gain = p.flag ? fminf(1.f, dt / 0.03f) : 1.f;
    static const float SC[5] = {0.42f, 0.55f, 0.68f, 0.84f, 1.f};
    static const int ORD[5] = {0, 2, 1, 4, 3};
    if (nb > 1) {  // several, drifting about
      moveBodies(dt);
      osz = bodyR / (fminf(W, H) * 0.5f);
      for (int i = 0; i < nb; i++) {
        const Body& b = bd[i];
        ocx = b.x; ocy = b.y; oax = b.ax; oay = b.ay; oaz = b.az;
        if (cur == 5 && !mixSel) for (int k = 0; k < 5; k++) render(sh[ORD[k]], SC[k], k * 0.6f, 0.45f * alpha * gain, P, k + i);
        else render(sh[b.shape], 1.f, 0.f, alpha * gain, P, b.shape + i);
      }
      ocx = -1; osz = 1; oax = oay = oaz = 0;
    } else if (cur == 5) {  // all five, one inside the next
      for (int k = 0; k < 5; k++) render(sh[ORD[k]], SC[k], k * 0.6f, 0.45f * alpha * gain, P, k);
    } else render(sh[cur], 1.f, 0.f, alpha * gain, P, cur);
  }
  void draw(RGB* out, const Params& p) override {
    const int WH = W * H;
    const Col bg = {1, 1, 4};
    for (int i = 0; i < WH; i++) {
      Col c = bg;
      if (cv) {
        c.r += 255.f * (1.f - expf(-cv[i] / 150.f));
        c.g += 255.f * (1.f - expf(-cv[WH + i] / 150.f));
        c.b += 255.f * (1.f - expf(-cv[2 * WH + i] / 150.f));
      }
      out[i] = toRGB(c);
    }
    (void)p;
  }
};

}  // namespace fx

FX_REGISTER(solids, fx::effect<fx::Solids>("solids", "Platonic solids")
    .smoothSmall()
    .group("maths", 40)
    .amount(0)
    .amount2(50)
    .cycleChoices(30)
    .psram()
    .card(R"card(tog2:'Motion trails',tog3:'Mixed solids (each one different)',amt3:'How many',amt3Opts:['1','2','3','4','5','6'],cl:['Background','Far edges','Near edges'],amt:'Solid',amtOpts:['Tetrahedron','Cube','Octahedron','Dodecahedron','Icosahedron','All five nested'],amt2:'Zoom',pals:[['Neon','#c828ff','#3cf0ff'],['Rainbow','#ff3c3c','#3cc8ff'],['Amber','#c83c00','#ffbe3c'],['Green','#00782a','#8cff8c'],['Ice','#1e50c8','#dcf5ff'],['Rose','#a00050','#ffa0c8'],['White','#46465a','#ffffff'],['Sunset','#c81e64','#ffdc5a']])card"));
