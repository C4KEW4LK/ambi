// body_flow.h - an object in a stream between two walls, shared by the vortex street and the wind tunnel.
// The object is made of polygons and / or a few circles (flow coordinates: x along the flow, y across,
// y = 0 at the top wall), in up to MAXPART separate pieces with air between them (a racing car's front
// wing, body and rear wing). build() finds the smooth (potential) flow round it once, when the object
// changes: the stream function is solved on the pixel grid (a coarse pass, then a fine one), so any shape
// works, lifting ones included (the Kutta condition puts each piece's rear stagnation point on its
// trailing edge, which also decides how much air passes between the pieces).
// An object that moves a little (a wing slowly changing its angle) calls reshape() instead: the fields
// are kept, and relax() brings them up to date over the next frames, a couple of sweeps at a time.
// The effects add their own shed vortices on top of this flow.
#pragma once
#include "../fx.h"

namespace fx {

struct FlowBody {
  static const int MAXPT = 112, MAXPOLY = 4, MAXC = 3, MAXPART = 3;
  // polygons: points (and 1 / edge length squared, edge i running from point i to the next), each
  // polygon a run of points belonging to one piece
  float px[MAXPT], py[MAXPT], ie2[MAXPT]; int npt = 0;
  int pStart[MAXPOLY], pLen[MAXPOLY], pPart[MAXPOLY]; int npoly = 0;
  float ccx[MAXC], ccy[MAXC], cr[MAXC]; int nc = 0;   // circles (piece 0)
  int nparts = 1;
  float kx[MAXPART] = {}, ky[MAXPART] = {};  // each piece's Kutta point, just behind its trailing edge
  int L = 0, S = 0, NX = 0, NY = 0;
  float* sd = nullptr;  // signed distance to the object at each grid node (px), negative inside
  float* uv = nullptr;  // the flow round it at each node (u, v interleaved)
  float U = 30;
  float bx0 = 0, by0 = 0, bx1 = 0, by1 = 0;  // bounding box
  // where the flow leaves the object at its top and bottom (separation), and its rear-most x
  float topX = 0, topY = 0, botX = 0, botY = 0, rearX = 0;
  float halfD() const { return 0.5f * (botY - topY); }
  float midY() const { return 0.5f * (botY + topY); }
  // the stream functions (see build), kept so a moving object can be followed; field 0 is a, field 1 + k
  // is piece k's b. solid: 0 = air, k + 1 = inside piece k
  float* fmem = nullptr; int fcap = 0;
  uint8_t* solid = nullptr;
  bool two = false;   // solving for the pieces' streamlines (Kutta), so the b fields are in use
  float aIn = 0;      // a's value on the object
  int relaxLeft = 0;  // sweeps still to do after reshape()
  int nf() const { return two ? 1 + nparts : 1; }
  float* field(int f) const { return fmem + (size_t)f * NX * NY; }

  ~FlowBody() { release(); }
  void release() { free(sd); free(uv); free(fmem); free(solid); sd = uv = fmem = nullptr; solid = nullptr; fcap = 0; }
  bool alloc(int l, int s) {
    release();
    L = l; S = s; NX = L + 1; NY = S + 1;
    uv = (float*)FX_FAST_CALLOC(NX * NY * 2, sizeof(float));
    sd = (float*)calloc(NX * NY, sizeof(float));
    solid = (uint8_t*)calloc(NX * NY, 1);
    return sd && uv && solid;
  }
  bool fields(int n) {  // room for n fields
    if (n <= fcap) return true;
    free(fmem); fmem = (float*)calloc((size_t)n * NX * NY, sizeof(float));
    fcap = fmem ? n : 0;
    return fmem != nullptr;
  }
  void clear() { npt = npoly = nc = 0; nparts = 1; }
  void addCircle(float x, float y, float r) { if (nc < MAXC) { ccx[nc] = x; ccy[nc] = y; cr[nc] = r; nc++; } }
  // a polygon given in its own coordinates (xy pairs), scaled, turned by ang (radians, positive turns
  // the +x end down) and placed with its origin at (ox, oy); part: which piece it belongs to
  void addPoly(const float* xy, int n, float ox, float oy, float sc, float ang, int part = 0) {
    if (npoly >= MAXPOLY || npt + n > MAXPT || part >= MAXPART) return;
    const float c = cosf(ang), s = sinf(ang);
    const int p0 = npt;
    for (int i = 0; i < n; i++) {
      const float x = xy[2 * i] * sc, y = xy[2 * i + 1] * sc;
      px[npt] = ox + x * c - y * s; py[npt] = oy + x * s + y * c; npt++;
    }
    for (int i = 0; i < n; i++) {
      const int a = p0 + i, b = p0 + (i + 1) % n;
      const float ex = px[b] - px[a], ey = py[b] - py[a];
      ie2[a] = 1.f / (ex * ex + ey * ey + 1e-9f);
    }
    pStart[npoly] = p0; pLen[npoly] = n; pPart[npoly] = part; npoly++;
    if (part + 1 > nparts) nparts = part + 1;
  }
  void setPoly(const float* xy, int n, float ox, float oy, float sc, float ang) { addPoly(xy, n, ox, oy, sc, ang, 0); }
  void setKutta(int part, float x, float y) { if (part < MAXPART) { kx[part] = x; ky[part] = y; } }
  // signed distance to polygon q
  float polyDist(int q, float x, float y) const {
    const int p0 = pStart[q], n = pLen[q];
    float d = (x - px[p0]) * (x - px[p0]) + (y - py[p0]) * (y - py[p0]), sg = 1.f;
    for (int ii = 0; ii < n; ii++) {
      const int i = p0 + ii, j = p0 + (ii + 1) % n;
      const float ex = px[j] - px[i], ey = py[j] - py[i], wx = x - px[i], wy = y - py[i];
      const float t = clampf((wx * ex + wy * ey) * ie2[i], 0.f, 1.f);
      const float bx = wx - ex * t, by = wy - ey * t, b2 = bx * bx + by * by;
      if (b2 < d) d = b2;
      const bool c0 = y >= py[i], c1 = y < py[j], c2 = ex * wy > ey * wx;
      if ((c0 && c1 && c2) || (!c0 && !c1 && !c2)) sg = -sg;
    }
    return sg * sqrtf(d);
  }
  // signed distance to the whole object, and which piece is nearest
  float sdfExact(float x, float y, int* part = nullptr) const {
    float best = 1e9f; int bp = 0;
    for (int q = 0; q < npoly; q++) { const float d = polyDist(q, x, y); if (d < best) { best = d; bp = pPart[q]; } }
    for (int k = 0; k < nc; k++) {
      const float dx = x - ccx[k], dy = y - ccy[k], d = sqrtf(dx * dx + dy * dy) - cr[k];
      if (d < best) { best = d; bp = 0; }
    }
    if (part) *part = bp;
    return best;
  }
  // the outline's extent and its top and bottom (ties: the rear-most point, where the flow leaves)
  void measure() {
    bx0 = by0 = 1e9f; bx1 = by1 = -1e9f; topY = 1e9f; botY = -1e9f;
    auto take = [&](float x, float y) {
      bx0 = fminf(bx0, x); bx1 = fmaxf(bx1, x); by0 = fminf(by0, y); by1 = fmaxf(by1, y);
      if (y < topY - 0.3f || (y < topY + 0.3f && x > topX)) { topX = x; topY = y < topY ? y : topY; }
      if (y > botY + 0.3f || (y > botY - 0.3f && x > botX)) { botX = x; botY = y > botY ? y : botY; }
    };
    for (int i = 0; i < npt; i++) take(px[i], py[i]);
    for (int k = 0; k < nc; k++) {
      take(ccx[k], ccy[k] - cr[k]); take(ccx[k], ccy[k] + cr[k]);
      take(ccx[k] - cr[k], ccy[k]); take(ccx[k] + cr[k], ccy[k]);
    }
    rearX = bx1;
  }
  // signed distance (exact near the object, distance to its box further out: only "far" matters there)
  // and which nodes are solid, and in which piece
  void distances() {
    for (int j = 0; j < NY; j++)
      for (int i = 0; i < NX; i++) {
        float d; int part = 0;
        if (i < bx0 - 3 || i > bx1 + 3 || j < by0 - 3 || j > by1 + 3) {
          const float dx = fmaxf(fmaxf(bx0 - i, i - bx1), 0.f), dy = fmaxf(fmaxf(by0 - j, j - by1), 0.f);
          d = sqrtf(dx * dx + dy * dy);
        } else d = sdfExact((float)i, (float)j, &part);
        const int k = j * NX + i;
        sd[k] = d; solid[k] = d < 0.f ? (uint8_t)(part + 1) : 0;
      }
  }
  // the fixed value of field f on a node of piece `piece` (a: aIn; b_k: 1 on piece k, 0 on the others)
  float onBody(int f, int piece) const { return f == 0 ? aIn : (f - 1 == piece ? 1.f : 0.f); }

  // Gauss-Seidel with over-relaxation on nf stream functions at once (see build). Fixed: solid nodes, the
  // inlet (i = 0) and the walls (j = 0, ny - 1); the outlet (i = nx - 1) copies its neighbour. Started
  // from the coarse answer, few sweeps are needed: 50 coarse + 30 fine come within ~2 % of the converged
  // flow (checked against 4000 of each).
  template <int NF> static void sorN(float* const* f, const uint8_t* sol, int nx, int ny, int iters, float w) {
    float* a[NF];
    for (int q = 0; q < NF; q++) a[q] = f[q];
    for (int it = 0; it < iters; it++)
      for (int j = 1; j < ny - 1; j++) {
        const int r = j * nx;
        for (int i = 1; i < nx - 1; i++) {
          const int k = r + i;
          if (sol[k]) continue;
          for (int q = 0; q < NF; q++) a[q][k] += w * (0.25f * (a[q][k - 1] + a[q][k + 1] + a[q][k - nx] + a[q][k + nx]) - a[q][k]);
        }
        for (int q = 0; q < NF; q++) a[q][r + nx - 1] = a[q][r + nx - 2];
      }
  }
  static void sor(float* const* f, int nf, const uint8_t* sol, int nx, int ny, int iters, float w) {
    switch (nf) {
      case 1: sorN<1>(f, sol, nx, ny, iters, w); break;
      case 2: sorN<2>(f, sol, nx, ny, iters, w); break;
      case 3: sorN<3>(f, sol, nx, ny, iters, w); break;
      default: sorN<4>(f, sol, nx, ny, iters, w); break;
    }
  }
  // Find the flow round the object, inflow speed u. The stream function's value on the object is either
  // given (cFix >= 0, one piece only: the flow carried between the object and the top wall, e.g.
  // u * centre y for a symmetric object; one field is solved, a, with the object at cFix), or found from
  // the Kutta condition: each piece's Kutta point (k0x, k0y for piece 0, setKutta for the others) must
  // lie on that piece's own streamline. Then the stream function is a + sum C_k b_k: a is 0 on the object
  // and u y at the inlet and walls, b_k is 1 on piece k and 0 on the other pieces, the inlet and the
  // walls, and the C_k follow from the fields' values at the Kutta points (a small linear system).
  // About 20-40 ms on the board per field, once per change of object.
  void build(float u, float cFix, float k0x, float k0y) {
    U = u; kx[0] = k0x; ky[0] = k0y; relaxLeft = 0;
    if (!sd || !uv) return;
    measure();
    distances();
    two = cFix < 0.f || nparts > 1;
    aIn = two ? 0.f : cFix;
    const int n = nf();
    const int cnx = L / 2 + 1, cny = S / 2 + 1, CN = cnx * cny;
    float* cmem = fields(n) ? (float*)malloc(sizeof(float) * n * CN) : nullptr;
    uint8_t* csolid = cmem ? (uint8_t*)malloc(CN) : nullptr;
    if (!csolid) { free(cmem); memset(uv, 0, sizeof(float) * 2 * NX * NY); return; }
    float* cf[1 + MAXPART]; float* ff[1 + MAXPART];
    for (int q = 0; q < n; q++) { cf[q] = cmem + q * CN; ff[q] = field(q); }
    // coarse pass (every other node), which settles the large scale quickly
    for (int j = 0; j < cny; j++)
      for (int i = 0; i < cnx; i++) {
        const int fi = i * 2 < L ? i * 2 : L, fj = j * 2 < S ? j * 2 : S, k = j * cnx + i;
        csolid[k] = solid[fj * NX + fi];
        for (int q = 0; q < n; q++) cf[q][k] = csolid[k] ? onBody(q, csolid[k] - 1) : (q == 0 ? U * fj : 0.f);
      }
    sor(cf, n, csolid, cnx, cny, 50, 1.9f);
    // fine pass, started from the coarse answer
    for (int j = 0; j < NY; j++)
      for (int i = 0; i < NX; i++) {
        const int k = j * NX + i;
        if (solid[k]) { for (int q = 0; q < n; q++) ff[q][k] = onBody(q, solid[k] - 1); continue; }
        if (i == 0 || j == 0 || j == S) { for (int q = 0; q < n; q++) ff[q][k] = q == 0 ? U * j : 0.f; continue; }
        const float gx = clampf(i * 0.5f, 0.f, cnx - 1.001f), gy = clampf(j * 0.5f, 0.f, cny - 1.001f);
        const int ix = (int)gx, iy = (int)gy, c = iy * cnx + ix;
        const float fx = gx - ix, fy = gy - iy;
        for (int q = 0; q < n; q++) {
          const float* a = cf[q];
          ff[q][k] = lerpf(lerpf(a[c], a[c + 1], fx), lerpf(a[c + cnx], a[c + cnx + 1], fx), fy);
        }
      }
    free(cmem); free(csolid);
    sor(ff, n, solid, NX, NY, 30, 1.85f);
    velocities();
  }
  // the object has moved a little (the same pieces, outlines set again with addPoly / addCircle, Kutta
  // points moved with it): keep the flow as a starting point and let relax() catch it up
  void reshape(float k0x, float k0y) {
    kx[0] = k0x; ky[0] = k0y;
    if (!sd || !fmem) return;
    measure();
    distances();
    const int n = nf();
    for (int k = 0; k < NX * NY; k++)
      if (solid[k]) for (int q = 0; q < n; q++) field(q)[k] = onBody(q, solid[k] - 1);
    relaxLeft = 30;
  }
  // a few more sweeps towards the flow round the object as it is now (after reshape)
  void relax(int sweeps) {
    if (relaxLeft <= 0 || !fmem) return;
    if (sweeps > relaxLeft) sweeps = relaxLeft;
    float* ff[1 + MAXPART];
    for (int q = 0; q < nf(); q++) ff[q] = field(q);
    sor(ff, nf(), solid, NX, NY, sweeps, 1.85f);
    relaxLeft -= sweeps;
    velocities();
  }
  // velocity from the stream function psi = a (+ sum C_k b_k): u = d(psi)/dy, v = -d(psi)/dx
  void velocities() {
    float C[MAXPART] = {};
    const int np = two ? nparts : 0;
    if (two) {
      // at each Kutta point j: a + sum_k C_k b_k = C_j  ->  sum_k (delta_jk - b_k) C_k = a
      float M[MAXPART][MAXPART + 1];
      for (int j = 0; j < np; j++) {
        for (int k = 0; k < np; k++) M[j][k] = (j == k ? 1.f : 0.f) - sample(field(1 + k), kx[j], ky[j]);
        M[j][np] = sample(field(0), kx[j], ky[j]);
      }
      for (int c = 0; c < np; c++) {  // Gaussian elimination with partial pivoting
        int pv = c;
        for (int r = c + 1; r < np; r++) if (fabsf(M[r][c]) > fabsf(M[pv][c])) pv = r;
        if (pv != c) for (int k = 0; k <= np; k++) { const float t = M[c][k]; M[c][k] = M[pv][k]; M[pv][k] = t; }
        const float d = fabsf(M[c][c]) > 0.05f ? M[c][c] : (M[c][c] < 0.f ? -0.05f : 0.05f);
        for (int k = c; k <= np; k++) M[c][k] /= d;
        for (int r = 0; r < np; r++) {
          if (r == c) continue;
          const float m = M[r][c];
          for (int k = c; k <= np; k++) M[r][k] -= m * M[c][k];
        }
      }
      for (int k = 0; k < np; k++) C[k] = clampf(M[k][np], 0.f, U * S);
    }
    const float* a = field(0);
    const float* b[MAXPART];
    for (int k = 0; k < np; k++) b[k] = field(1 + k);
    auto psi = [&](int k) { float v = a[k]; for (int q = 0; q < np; q++) v += C[q] * b[q][k]; return v; };
    for (int j = 0; j < NY; j++)
      for (int i = 0; i < NX; i++) {
        const int k = j * NX + i;
        if (solid[k]) { uv[2 * k] = uv[2 * k + 1] = 0.f; continue; }
        const int ju = j > 0 ? k - NX : k, jd = j < S ? k + NX : k, il = i > 0 ? k - 1 : k, ir = i < L ? k + 1 : k;
        uv[2 * k] = (psi(jd) - psi(ju)) * (j > 0 && j < S ? 0.5f : 1.f);
        uv[2 * k + 1] = -(psi(ir) - psi(il)) * (i > 0 && i < L ? 0.5f : 1.f);
      }
  }
  float sample(const float* f, float x, float y) const {
    x = clampf(x, 0.f, L - 0.001f); y = clampf(y, 0.f, S - 0.001f);
    const int ix = (int)x, iy = (int)y, k = iy * NX + ix;
    const float fx = x - ix, fy = y - iy;
    return lerpf(lerpf(f[k], f[k + 1], fx), lerpf(f[k + NX], f[k + NX + 1], fx), fy);
  }
  float sdAt(float x, float y) const { return sd ? sample(sd, x, y) : 1e9f; }
  // the smooth flow at (x, y)
  void baseAt(float x, float y, float& u, float& v) const {
    if (!uv) { u = U; v = 0; return; }
    x = clampf(x, 0.f, L - 0.001f); y = clampf(y, 0.f, S - 0.001f);
    const int ix = (int)x, iy = (int)y, k = 2 * (iy * NX + ix);
    const float fx = x - ix, fy = y - iy, gx = 1.f - fx;
    const float* q = uv + k; const float* r = q + 2 * NX;
    u = (q[0] * gx + q[2] * fx) * (1.f - fy) + (r[0] * gx + r[2] * fx) * fy;
    v = (q[1] * gx + q[3] * fx) * (1.f - fy) + (r[1] * gx + r[3] * fx) * fy;
  }
  bool near(float x, float y, float m) const { return x > bx0 - m && x < bx1 + m && y > by0 - m && y < by1 + m; }
  // keep a point at least `gap` outside the object
  void pushOut(float& x, float& y, float gap) const {
    if (!sd || !near(x, y, gap + 1.f)) return;
    const float d = sdAt(x, y);
    if (d >= gap) return;
    float gx = sdAt(x + 0.5f, y) - sdAt(x - 0.5f, y), gy = sdAt(x, y + 0.5f) - sdAt(x, y - 0.5f);
    const float g2 = gx * gx + gy * gy;
    if (g2 < 1e-8f) return;
    const float k = (gap - d) * fastRsqrt(g2);
    x += gx * k; y += gy * k;
  }
  // one shaded pixel of an object drawn over the frame: d = signed distance, (gx, gy) its gradient
  static void shadePx(RGB* out, int W, int H, bool tr, int x, int y, float d, float gx, float gy, Col c) {
    const float cov = clampf(0.5f - d, 0.f, 1.f);
    if (cov <= 0.f) return;
    const float g2 = gx * gx + gy * gy;
    float lit = 0.f;
    if (g2 > 1e-8f) { const float r = fastRsqrt(g2); lit = (-0.55f * gx - 0.83f * gy) * r; }
    const float edge = 1.f - clampf(-d * 0.4f, 0.f, 1.f);  // 1 at the outline, 0 well inside
    const float sh = 0.78f + 0.4f * edge * lit;
    const int sx = tr ? y : x, sy = tr ? x : y;
    if (sx < 0 || sy < 0 || sx >= W || sy >= H) return;
    RGB& o = out[sy * W + sx];
    o = toRGB(mix(Col{(float)o.r, (float)o.g, (float)o.b}, mul(c, sh), cov));
  }
  // draw the object (flow coordinates; tr: the screen is turned, flow x down the screen), lit from the top left
  void draw(RGB* out, int W, int H, bool tr, Col c) const {
    if (!sd) return;
    const int x0 = (int)fmaxf(bx0 - 2, 0.f), x1 = (int)fminf(bx1 + 2, L - 1.f), y0 = (int)fmaxf(by0 - 2, 0.f), y1 = (int)fminf(by1 + 2, S - 1.f);
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) {
        const float fx = x + 0.5f, fy = y + 0.5f, d = sdAt(fx, fy);
        if (d >= 0.5f) continue;
        shadePx(out, W, H, tr, x, y, d, sdAt(fx + 0.5f, fy) - sdAt(fx - 0.5f, fy), sdAt(fx, fy + 0.5f) - sdAt(fx, fy - 0.5f), c);
      }
  }
  // draw polygon q alone, from its exact outline (for small parts in their own colour: thin wings)
  void drawPoly(RGB* out, int W, int H, bool tr, int q, Col c) const {
    if (q >= npoly) return;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (int i = pStart[q]; i < pStart[q] + pLen[q]; i++) { x0 = fminf(x0, px[i]); x1 = fmaxf(x1, px[i]); y0 = fminf(y0, py[i]); y1 = fmaxf(y1, py[i]); }
    for (int y = (int)fmaxf(y0 - 1, 0.f); y <= (int)fminf(y1 + 1, S - 1.f); y++)
      for (int x = (int)fmaxf(x0 - 1, 0.f); x <= (int)fminf(x1 + 1, L - 1.f); x++) {
        const float fx = x + 0.5f, fy = y + 0.5f, d = polyDist(q, fx, fy);
        if (d >= 0.5f) continue;
        // coverage from the exact outline, shading from the grid (one exact distance a pixel, not five)
        shadePx(out, W, H, tr, x, y, d, sdAt(fx + 0.5f, fy) - sdAt(fx - 0.5f, fy), sdAt(fx, fy + 0.5f) - sdAt(fx, fy - 0.5f), c);
      }
  }
};

}  // namespace fx
