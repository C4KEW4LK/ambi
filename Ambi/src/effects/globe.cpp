#include "../fx.h"
#include "planets.h"

namespace fx {

// ---------------------------------------------------------------- Globe
// A slowly turning planet (or the Sun). Amount picks the body, amount2 the rotation speed, the
// colours set the lighting (lit, half lit, crescent, night), flag = stars behind.
//   Earth / Moon / Mars use real surface maps (planets.h); Jupiter, Saturn (with rings) and Neptune
//   are generated cloud bands; the Sun has granulation, sunspots, prominences and the odd eruption.
class Globe : public Effect {
 public:
  enum Body { EARTH, MOON, MARS, JUPITER, SATURN, NEPTUNE, SUN, BLACKHOLE, NBODY };
 private:
  int body = -1;
  float R = 1, cx = 0, cy = 0, rot = 0;
  struct Px { uint16_t i; float lon0, lat, nx, ny, nz, cov; };
  Px* px = nullptr; int npx = 0;
  float* ringA = nullptr;   // Saturn's rings per screen pixel: coverage, ring radius, depth
  float* ringR = nullptr;
  float* ringZ = nullptr;
  struct Spot { float lon, lat, r; };
  Spot spots[6];
  float cmeT = -1, cmeA = 0, nextCme = 6.f;
  float cycleClock = 0, fade = 1.f;
  // Black hole: each pixel's light ray is traced once (a few rows per frame) through the bent
  // space round a Schwarzschild black hole (units of its radius): where it meets the accretion
  // disc (radius, angle, Doppler / redshift brightness), falls in (the shadow) or escapes (stars,
  // lensed). The disc's texture then turns each frame, inner parts faster (Kepler shear).
  struct BhPx { uint16_t r, phi; uint8_t kind, beam, ring, star; };  // kind 0 sky, 1 shadow, 2 disc
  BhPx* bh = nullptr;
  int bhRow = 0, bhTilt = -1, bhSize = -1;
  float bhK = 1, bhOut = 9;
  static constexpr float BH_IN = 2.2f;
  void bhTrace(int y) {
    const float el = 0.04f + 0.5f * globeSet.a[BLACKHOLE] / 100.f, D = 34.f;
    const float ce = cosf(el), se = sinf(el);
    // camera on the -z side, a little above the disc plane (y = 0); up = (0, ce, se)
    const float Cx = 0, Cy = D * se, Cz = -D * ce;
    for (int x = 0; x < W; x++) {
      BhPx& o = bh[y * W + x];
      o = {0, 0, 0, 0, 0, 0};
      float sx = (x + 0.5f - cx) / bhK, sy = -(y + 0.5f - cy) / bhK;
      // aim at the point (sx, sy) of the plane through the hole facing the camera
      float px = sx, py = sy * ce, pz = sy * se;
      float vx = px - Cx, vy = py - Cy, vz = pz - Cz, vl = 1.f / sqrtf(vx * vx + vy * vy + vz * vz);
      vx *= vl; vy *= vl; vz *= vl;
      float qx = Cx, qy = Cy, qz = Cz;
      float hx = qy * vz - qz * vy, hy = qz * vx - qx * vz, hz = qx * vy - qy * vx, h2 = hx * hx + hy * hy + hz * hz;
      float minr = 1e9f;
      for (int it = 0; it < 500; it++) {
        float r2 = qx * qx + qy * qy + qz * qz, r = sqrtf(r2);
        if (r < minr) minr = r;
        if (r < 1.f) { o.kind = 1; break; }
        if (r > D * 1.3f && qx * vx + qy * vy + qz * vz > 0) {  // escaped: lensed star field by final direction
          // a star sits at a random spot in some cells of a fine sky grid: point-like, except
          // where the lens stretches them
          float u = atan2f(vx, vz) * 90.f, v = asinf(clampf(vy, -1.f, 1.f)) * 90.f;
          int ix = (int)floorf(u), iy = (int)floorf(v);
          if (hash2(ix, iy) > 0.93f) {
            float du = u - ix - (0.2f + 0.6f * hash2(iy, ix)), dv = v - iy - (0.2f + 0.6f * hash2(ix + 7, iy));
            float d2 = du * du + dv * dv;
            if (d2 < 0.09f) o.star = (uint8_t)((1.f - d2 / 0.09f) * (90 + 165 * hash2(iy + 3, ix)));
          }
          break;
        }
        float ds = clampf(0.06f * r, 0.02f, 1.2f);
        // null geodesic in Schwarzschild space as a Newtonian path: a = -1.5 h^2 x / r^5
        float k = -1.5f * h2 / (r2 * r2 * r);
        float nvx = vx + k * qx * ds, nvy = vy + k * qy * ds, nvz = vz + k * qz * ds;
        float nx = qx + nvx * ds, ny = qy + nvy * ds, nz = qz + nvz * ds;
        if ((qy > 0) != (ny > 0)) {  // crossed the disc plane
          float t = qy / (qy - ny), ix = qx + (nx - qx) * t, iz = qz + (nz - qz) * t, rr = sqrtf(ix * ix + iz * iz);
          if (rr > BH_IN && rr < bhOut) {
            o.kind = 2;
            float phi = atan2f(iz, ix);
            o.r = (uint16_t)(rr * 1000.f); o.phi = (uint16_t)((phi + 3.1416f) * 10000.f);
            // Doppler: the disc turns anticlockwise seen from above; light leaves towards -v
            float vk = sqrtf(0.5f / rr), dvx = -sinf(phi) * vk, dvz = cosf(phi) * vk;
            float bn = -(dvx * nvx + dvz * nvz), gam = 1.f / sqrtf(1.f - vk * vk);
            float dop = 1.f / (gam * (1.f - bn));
            float g = sqrtf(fmaxf(0.f, 1.f - 1.f / rr));  // gravitational redshift
            o.beam = (uint8_t)clampf(powf(dop, 2.4f) * g * 64.f, 0.f, 255.f);
            break;
          }
        }
        qx = nx; qy = ny; qz = nz; vx = nvx; vy = nvy; vz = nvz;
      }
      if (o.kind != 1) o.ring = (uint8_t)(clampf((1.75f - minr) / 0.25f, 0.f, 1.f) * 255.f);  // photon ring
    }
  }
  void drawBlackHole(RGB* out) {
    static const Col BC[4][3] = {{{120, 10, 0}, {255, 100, 10}, {255, 220, 150}},    // Interstellar orange
                                 {{90, 40, 20}, {255, 200, 150}, {255, 255, 245}},   // white-hot
                                 {{10, 20, 120}, {60, 150, 255}, {220, 240, 255}},   // blue
                                 {{80, 0, 10}, {220, 30, 20}, {255, 140, 90}}};      // red
    const Col* C = BC[globeSet.light[BLACKHOLE] % 4];
    const bool beaming = globeSet.flag[BLACKHOLE];
    for (int k = 0; k < W * H; k++) {
      int y = k / W;
      if (y >= bhRow) break;
      const BhPx& o = bh[k];
      Col c = {0, 0, 0};
      if (o.kind == 2) {
        float r = o.r / 1000.f, phi = o.phi / 10000.f - 3.1416f;
        float ph = phi - rot * 6.f * powf(r, -1.5f) * 2.5f;  // inner disc turns faster
        float n = noise2(r * 4.5f + 2.f * cosf(ph), 2.f * sinf(ph)) * 0.6f + 0.4f * noise2(r * 11.f + cosf(ph) * 0.8f, sinf(ph) * 0.8f);
        float prof = smoothstepf(BH_IN, BH_IN + 0.6f, r) * powf(BH_IN / r, 1.6f) * (1.f - smoothstepf(bhOut * 0.7f, bhOut, r));
        float b = prof * (0.35f + 0.9f * n) * (beaming ? o.beam / 64.f : 1.f) * 1.2f;
        c = b < 0.5f ? mix({0, 0, 0}, C[0], b * 2.f) : (b < 1.f ? mix(C[0], C[1], b * 2.f - 1.f) : mix(C[1], C[2], clampf(b - 1.f, 0.f, 1.f)));
      } else if (o.kind == 0 && globeSet.stars && o.star) {
        c = mul({200, 210, 235}, o.star / 255.f * 0.6f);
      }
      if (o.ring) c = add(c, mul(C[1], 0.5f * o.ring / 255.f));
      out[k] = toRGB(c);
    }
  }
  int lastTiltSet = -1, lastEarthTilt = -1;
  static float tilt(int b) {
    static const float t[NBODY] = {0.41f, 0.03f, 0.44f, 0.05f, 0.47f, 0.49f, 0.12f, 0.f};
    if (b == SATURN) return 0.05f + 0.50f * globeSet.a[SATURN] / 100.f;  // ring tilt: nearly edge-on .. wide open
    return t[b];
  }
  static Col rgb565(uint16_t v) { return {(float)(((v >> 11) & 31) * 255 / 31), (float)(((v >> 5) & 63) * 255 / 63), (float)((v & 31) * 255 / 31)}; }
  Col mapSample(const uint16_t* m, float u, float v) const {  // bilinear
    float x = u * MAP_W - 0.5f, y = clampf(v * MAP_H - 0.5f, 0.f, MAP_H - 1.001f);
    int x0 = (int)floorf(x), y0 = (int)y; float fx = x - x0, fy = y - y0;
    int xa = ((x0 % MAP_W) + MAP_W) % MAP_W, xb = (xa + 1) % MAP_W, y1 = y0 + 1 < MAP_H ? y0 + 1 : y0;
    return mix(mix(rgb565(m[y0 * MAP_W + xa]), rgb565(m[y0 * MAP_W + xb]), fx), mix(rgb565(m[y1 * MAP_W + xa]), rgb565(m[y1 * MAP_W + xb]), fx), fy);
  }
  float lightsSample(float u, float v) const {  // Earth's city lights 0..1, bilinear
    float x = u * MAP_W - 0.5f, y = clampf(v * MAP_H - 0.5f, 0.f, MAP_H - 1.001f);
    int x0 = (int)floorf(x), y0 = (int)y; float fx = x - x0, fy = y - y0;
    int xa = ((x0 % MAP_W) + MAP_W) % MAP_W, xb = (xa + 1) % MAP_W, y1 = y0 + 1 < MAP_H ? y0 + 1 : y0;
    float a = lerpf(MAP_LIGHTS[y0 * MAP_W + xa], MAP_LIGHTS[y0 * MAP_W + xb], fx), b = lerpf(MAP_LIGHTS[y1 * MAP_W + xa], MAP_LIGHTS[y1 * MAP_W + xb], fx);
    return lerpf(a, b, fy) * (1.f / 255.f);
  }
  float moonSample(float u, float v) const {
    float x = u * MAP_W - 0.5f, y = clampf(v * MAP_H - 0.5f, 0.f, MAP_H - 1.001f);
    int x0 = (int)floorf(x), y0 = (int)y; float fx = x - x0, fy = y - y0;
    int xa = ((x0 % MAP_W) + MAP_W) % MAP_W, xb = (xa + 1) % MAP_W, y1 = y0 + 1 < MAP_H ? y0 + 1 : y0;
    float a = lerpf(MAP_MOON[y0 * MAP_W + xa], MAP_MOON[y0 * MAP_W + xb], fx), b = lerpf(MAP_MOON[y1 * MAP_W + xa], MAP_MOON[y1 * MAP_W + xb], fx);
    return lerpf(a, b, fy);
  }
  // surface colour at longitude (radians, any) and latitude (-pi/2..pi/2)
  Col surface(float lon, float lat) const {
    float u = lon * 0.15915494f + 0.5f; u -= floorf(u);
    float v = 0.5f - lat * 0.31830989f;
    switch (body) {
      case EARTH: return mapSample(MAP_EARTH, u, v);
      case MARS: return mapSample(MAP_MARS, u, v);
      case MOON: { float g = moonSample(u, v); return {g * 1.02f, g, g * 0.95f}; }
      case JUPITER: {
        float tw = lat + 0.035f * (noise2(lon * 3.f + T * 0.02f, lat * 18.f) - 0.5f);
        float b = 0.5f + 0.5f * fsin(tw * 17.f) * fsin(tw * 5.f + 1.f);
        Col c = mix({235, 220, 195}, {175, 120, 80}, b);
        c = mix(c, {205, 160, 110}, 0.35f * noise2(lon * 6.f, lat * 40.f));
        // the Great Red Spot, drifting slowly
        float dl = lon - (1.2f + T * 0.01f); dl -= 6.2832f * floorf(dl / 6.2832f + 0.5f);
        float e = (dl / 0.22f) * (dl / 0.22f) + ((lat + 0.39f) / 0.085f) * ((lat + 0.39f) / 0.085f);
        if (e < 1.f && globeSet.flag[JUPITER]) c = mix(c, {200, 105, 75}, (1.f - e) * 0.9f);
        return c;
      }
      case SATURN: {
        float tw = lat + 0.02f * (noise2(lon * 2.f, lat * 12.f) - 0.5f);
        float b = 0.5f + 0.5f * fsin(tw * 13.f);
        return mix({235, 215, 165}, {200, 165, 115}, b * 0.7f);
      }
      case NEPTUNE: {
        float b = 0.5f + 0.5f * fsin(lat * 9.f + 0.6f * noise2(lon * 2.f, lat * 6.f));
        Col c = mix({45, 90, 210}, {70, 130, 235}, b);
        float dl = lon - (2.0f + T * 0.03f); dl -= 6.2832f * floorf(dl / 6.2832f + 0.5f);
        float e = (dl / 0.3f) * (dl / 0.3f) + ((lat + 0.35f) / 0.12f) * ((lat + 0.35f) / 0.12f);
        if (e < 1.f) c = mix(c, {20, 40, 120}, (1.f - e) * 0.8f);   // dark spot
        float w = noise2(lon * 5.f + T * 0.05f, lat * 25.f);
        if (w > 0.8f && globeSet.flag[NEPTUNE]) c = mix(c, {230, 240, 255}, (w - 0.8f) * 2.f);  // a few bright streak clouds
        return c;
      }
      default: return {255, 255, 255};
    }
  }
  void setup(int b) {
    body = b; globeShown = b;
    free(px); free(ringA); free(ringR); free(ringZ); px = nullptr; ringA = ringR = ringZ = nullptr;
    free(bh); bh = nullptr;
    if (b == BLACKHOLE) {
      cx = W * 0.5f; cy = H * 0.5f;
      bhOut = 5.f + 7.f * globeSet.b[BLACKHOLE] / 100.f;
      bhK = fminf((W * 0.5f - 1.f) / bhOut, H * 0.5f / 4.2f);  // disc across, shadow and arcs fit vertically
      bh = (BhPx*)malloc(sizeof(BhPx) * W * H);
      bhRow = 0; bhTilt = globeSet.a[BLACKHOLE]; bhSize = globeSet.b[BLACKHOLE];
      npx = 0;
      return;
    }
    float m = (float)(W < H ? W : H);
    R = b == SATURN ? fminf(m * 0.5f - 2.f, W / 4.8f) : (b == SUN ? m * 0.36f : m * 0.5f - 2.f);
    if (b == SATURN && H > W) R = fminf(m * 0.5f - 2.f, H / 4.8f) * 0.6f;
    cx = W * 0.5f; cy = H * 0.5f;
    static const float ROLL[NBODY] = {0.35f, 0.1f, 0.3f, 0.05f, 0.3f, 0.25f, 0.f, 0.f};
    float g = ROLL[b];
    float be = tilt(b);  // roll in the picture, tilt towards us
    // Earth: the setting tips a pole towards us, 0..100 = -90 (south pole on) .. 0 (equator on) .. +90
    // (north pole on), so it picks how much of each hemisphere shows; the axis stays upright in the picture
    if (b == EARTH) { be = -(globeSet.a[EARTH] - 50) * 1.8f * 0.0174533f; g = 0.f; }
    const float cg = cosf(g), sg = sinf(g), cb = cosf(be), sb = sinf(be);
    int cap = (int)((2 * R + 3) * (2 * R + 3)) + 4;
    px = (Px*)malloc(sizeof(Px) * cap); npx = 0;
    for (int y = (int)(cy - R - 1); y <= (int)(cy + R + 1); y++)
      for (int x = (int)(cx - R - 1); x <= (int)(cx + R + 1); x++) {
        if (x < 0 || y < 0 || x >= W || y >= H || npx >= cap) continue;
        float nx = (x + 0.5f - cx) / R, ny = (y + 0.5f - cy) / R, d = sqrtf(nx * nx + ny * ny);
        float cov = clampf((1.f - d) * R + 0.5f, 0.f, 1.f);
        if (cov <= 0.f) continue;
        if (d > 1.f) { nx /= d; ny /= d; d = 1.f; }
        float nz = sqrtf(fmaxf(0.f, 1.f - d * d));
        float x1 = nx * cg + ny * sg, y1 = -nx * sg + ny * cg;  // roll
        float y2 = y1 * cb + nz * sb, z2 = -y1 * sb + nz * cb;   // tilt
        Px& q = px[npx++];
        q.i = (uint16_t)(y * W + x); q.lat = asinf(clampf(-y2, -1.f, 1.f)); q.lon0 = atan2f(x1, z2);
        q.nx = nx; q.ny = ny; q.nz = nz; q.cov = cov;
      }
    if (b == SATURN) {  // ring plane: body equator. For each pixel find where its view ray meets it
      ringA = (float*)calloc(W * H, sizeof(float)); ringR = (float*)calloc(W * H, sizeof(float)); ringZ = (float*)calloc(W * H, sizeof(float));
      // where a view ray meets the ring plane: ring radius and depth
      auto hit = [&](float px_, float py_, float& r, float& z) {
        float nx = (px_ - cx) / R, ny = (py_ - cy) / R;
        float x1 = nx * cg + ny * sg, y1 = -nx * sg + ny * cg;
        z = -y1 * cb / sb;
        float z2 = -y1 * sb + z * cb;
        r = sqrtf(x1 * x1 + z2 * z2);
      };
      // ring opacity by radius, every edge eased over a short distance rather than cut
      auto ringAt = [](float r) {
        const float e = 0.025f;
        float a = smoothstepf(1.24f - e, 1.24f + e, r) * (1.f - smoothstepf(2.27f - e, 2.27f + e, r));
        if (a <= 0.f) return 0.f;
        float body = lerpf(0.35f, 0.75f, smoothstepf(1.53f - e, 1.53f + e, r));        // faint inner C ring, then B and A
        const float cas = smoothstepf(1.95f - e, 1.95f + e, r) * (1.f - smoothstepf(2.03f - e, 2.03f + e, r));
        body = lerpf(body, 0.08f, cas);                                                // Cassini division
        return a * body * (0.8f + 0.2f * fsin(r * 60.f));                              // ringlets
      };
      if (fabsf(sb) >= 1e-3f)
        for (int y = 0; y < H; y++)
          for (int x = 0; x < W; x++) {
            float r, z;
            hit(x + 0.5f, y + 0.5f, r, z);
            if (r < 1.1f || r > 2.45f) continue;
            float a = 0;  // 4 x 4 samples across the pixel: smooth edges, even where the rings are seen nearly edge-on
            for (int sy = 0; sy < 4; sy++)
              for (int sx = 0; sx < 4; sx++) { float rr, zz; hit(x + (sx + 0.5f) / 4.f, y + (sy + 0.5f) / 4.f, rr, zz); a += ringAt(rr); }
            a /= 16.f;
            if (a <= 0.002f) continue;
            int k = y * W + x; ringA[k] = a; ringR[k] = r; ringZ[k] = z;
          }
    }
    if (b == SUN) for (auto& sp : spots) { sp.lon = rng.f() * 6.28f; sp.lat = (rng.f() - 0.5f) * 0.9f; sp.r = 0.03f + rng.f() * 0.04f; }
  }
 public:
  ~Globe() { free(px); free(ringA); free(ringR); free(ringZ); free(bh); }
  void release() override { free(px); free(ringA); free(ringR); free(ringZ); free(bh); px = nullptr; ringA = ringR = ringZ = nullptr; bh = nullptr; body = -1; globeShown = -1; }
  void reset(int w, int h) override { W = w; H = h; T = 0; body = -1; globeShown = -1; }
  int shownBody() const { return body; }
  void step(float dt, const Params& p) override {
    T += dt;
    const GlobeSettings& g = globeSet;
    int b = g.body;
    fade = 1.f;
    if (b >= NBODY) {  // cycle: each body for the chosen time, fading through black between them
      static const float ON[5] = {30, 60, 120, 300, 600};
      float on = ON[g.cycleIdx % 5];
      cycleClock += dt;
      int k = (int)(cycleClock / on);
      float t = cycleClock - k * on;
      b = k % NBODY;
      fade = fminf(clampf(t / 1.f, 0.f, 1.f), clampf((on - t) / 1.f, 0.f, 1.f));
    }
    if (b != body || (b == SATURN && g.a[SATURN] != lastTiltSet) || (b == EARTH && g.a[EARTH] != lastEarthTilt) ||
        (b == BLACKHOLE && (g.a[BLACKHOLE] != bhTilt || g.b[BLACKHOLE] != bhSize))) { setup(b); lastTiltSet = g.a[SATURN]; lastEarthTilt = g.a[EARTH]; }
    if (body == BLACKHOLE && bh) for (int k = 0; k < 4 && bhRow < H; k++) bhTrace(bhRow++);  // spread over frames
    float rs = g.rot[b] / 100.f;
    rot += dt * (0.02f + 0.6f * rs * rs);
    if (body == SUN) {
      cmeT = cmeT >= 0 ? cmeT + dt : cmeT;
      if (cmeT > 7.f) cmeT = -1;
      nextCme -= dt;
      if (nextCme < 0 && cmeT < 0) {
        cmeT = 0; cmeA = rng.f() * 6.2832f;
        float er = g.b[SUN] / 100.f;  // eruptions: none .. every few seconds
        nextCme = er < 0.02f ? 1e9f : (4.f + rng.f() * 8.f) / (0.15f + 1.85f * er);
      }
    }
  }
  void draw(RGB* out, const Params& p) override {
    for (int i = 0; i < W * H; i++) out[i] = {0, 0, 2};
    if (globeSet.stars)
      for (int i = 0; i < W * H / 40; i++) {
        int sx = (int)(hash1(i * 3 + 1) * W), sy = (int)(hash1(i * 3 + 2) * H);
        addPx(out, W, H, sx, sy, {200, 210, 235}, (0.15f + 0.45f * hash1(i)) * (0.8f + 0.2f * fsin(T * 2.f + i)));
      }
    if (body < 0) return;
    if (body == BLACKHOLE) { if (bh) drawBlackHole(out); applyFade(out); return; }
    if (body == SUN) { drawSun(out, p); applyFade(out); return; }
    // lighting: lit, half lit, crescent, night side; the Moon uses its phase instead
    static const float L[4][3] = {{0.25f, -0.2f, 0.95f}, {0.95f, -0.1f, 0.3f}, {0.85f, -0.1f, -0.52f}, {-0.3f, 0.f, -0.95f}};
    int li = globeSet.light[body] % 4;
    float lm[3];
    const float* l = L[li];
    if (body == MOON) {
      float ph = globeSet.flag[MOON] && globeSet.moonToday >= 0 ? globeSet.moonToday : globeSet.a[MOON] / 100.f;
      float a = ph * 6.2832f;  // 0 new (lit from behind), 0.5 full (lit from the front), waxing lit from the right
      lm[0] = sinf(a); lm[1] = 0.f; lm[2] = -cosf(a);
      l = lm; li = 0;
    }
    const float amb = li == 3 ? 0.10f : (body == MOON ? 0.03f : 0.05f);
    // Saturn: rings behind the planet first
    if (ringA) for (int k = 0; k < W * H; k++) if (ringA[k] > 0 && ringZ[k] < 0) blendPx(out, W, H, k % W, k / W, ringCol(k, l), ringA[k]);
    for (int i = 0; i < npx; i++) {
      const Px& q = px[i];
      Col c = surface(q.lon0 + rot, q.lat);
      float lam = q.nx * l[0] + q.ny * l[1] + q.nz * l[2];
      float lit = amb + fmaxf(0.f, lam) * (1.f - amb);
      lit *= 0.75f + 0.25f * q.nz;            // gentle limb darkening
      c = mul(c, lit);
      if (body == EARTH && globeSet.flag[EARTH]) c = add(c, mul({60, 110, 255}, 0.35f * powf(1.f - q.nz, 3.f) * fmaxf(0.f, lam + 0.3f)));  // atmosphere at the edge
      if (body == EARTH && globeSet.cityLights) {  // city lights fade in past the terminator
        float night = 1.f - smoothstepf(-0.2f, 0.08f, lam);
        if (night > 0.f) {
          float u = (q.lon0 + rot) * 0.15915494f + 0.5f; u -= floorf(u);
          float cl = lightsSample(u, 0.5f - q.lat * 0.31830989f);
          if (cl > 0.f) c = add(c, mul({255, 185, 100}, cl * night * (0.55f + 0.45f * q.nz)));
        }
      }
      blendPx(out, W, H, q.i % W, q.i / W, c, q.cov);
    }
    // rings in front of the planet
    if (ringA) for (int k = 0; k < W * H; k++) if (ringA[k] > 0 && ringZ[k] >= 0) blendPx(out, W, H, k % W, k / W, ringCol(k, l), ringA[k]);
    if ((body == EARTH && globeSet.flag[EARTH]) || body == NEPTUNE)  // thin glowing atmosphere just outside the disc
      for (int y = (int)(cy - R - 3); y <= (int)(cy + R + 3); y++)
        for (int x = (int)(cx - R - 3); x <= (int)(cx + R + 3); x++) {
          float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy) - R;
          if (d < 0 || d > 3) continue;
          float lam = (dx * l[0] + dy * l[1]) / (R + d);
          addPx(out, W, H, x, y, body == EARTH ? Col{70, 130, 255} : Col{80, 140, 255}, 0.45f * expf(-d * 1.2f) * clampf(lam + 0.5f, 0.f, 1.f));
        }
    applyFade(out);
  }
  void applyFade(RGB* out) {  // cycle mode: fade through black between bodies
    if (fade >= 0.999f) return;
    int k = (int)(fade * 256.f);
    for (int i = 0; i < W * H; i++) { out[i].r = out[i].r * k >> 8; out[i].g = out[i].g * k >> 8; out[i].b = out[i].b * k >> 8; }
  }
  Col ringCol(int k, const float* l) const {
    float r = ringR[k];
    Col c = mix({200, 180, 140}, {235, 220, 185}, 0.5f + 0.5f * fsin(r * 23.f));
    return mul(c, 0.35f + 0.65f * fmaxf(0.f, l[2] * 0.6f + 0.4f));
  }
  void drawSun(RGB* out, const Params& p) {
    static const Col SC[4][2] = {{{255, 150, 30}, {255, 240, 190}}, {{255, 225, 190}, {255, 255, 250}}, {{240, 90, 10}, {255, 190, 90}}, {{200, 40, 10}, {255, 120, 60}}};
    const int sc = globeSet.light[SUN] % 4;
    const Col edge = SC[sc][0], core = SC[sc][1];
    const float act = globeSet.a[SUN] / 100.f;               // activity: spots and prominences
    const int nSpots = (int)(act * 4.f + 0.5f);
    // corona and prominences: flame-like tongues around the edge, plus an eruption now and then
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy, r = sqrtf(dx * dx + dy * dy) / R;
        if (r < 0.98f || r > 2.6f) continue;
        float a = atan2f(dy, dx);
        float glow = 0.22f * expf(-(r - 1.f) * 6.f);
        float h = 0.15f + 0.22f * noise2(a * 3.f, T * 0.15f);  // prominence height
        float f = noise2(a * 9.f + T * 0.05f, r * 6.f - T * 0.6f);
        float prom = smoothstepf(1.f + h * (0.3f + 0.7f * act), 1.f, r) * smoothstepf(0.78f - 0.25f * act, 0.98f - 0.2f * act, f);
        float cme = 0;
        if (cmeT >= 0) {
          float rc = 1.f + cmeT * 0.25f, da = a - cmeA; da -= 6.2832f * floorf(da / 6.2832f + 0.5f);
          float shell = expf(-((r - rc) * (r - rc)) / 0.02f) * expf(-(da * da) / 0.12f);
          cme = shell * (1.f - cmeT / 7.f) * (0.6f + 0.4f * noise2(a * 12.f, r * 5.f));
        }
        addPx(out, W, H, x, y, edge, glow + prom * 0.45f + cme * 0.6f);
      }
    // the disc: limb darkening, granulation, sunspots (turning with the surface)
    for (int i = 0; i < npx; i++) {
      const Px& q = px[i];
      float lon = q.lon0 + rot * 0.6f;
      float mu = q.nz;
      Col c = mix(edge, core, powf(mu, 0.6f));
      c = mul(c, 0.55f + 0.45f * mu);
      float gr = noise2(lon * 22.f, q.lat * 22.f + T * 0.3f);
      c = mul(c, 0.9f + 0.18f * gr);
      for (int si = 0; si < nSpots; si++) {
        const Spot& sp = spots[si];
        float dl = lon - sp.lon; dl -= 6.2832f * floorf(dl / 6.2832f + 0.5f);
        float d = sqrtf(dl * dl * cosf(q.lat) * cosf(q.lat) + (q.lat - sp.lat) * (q.lat - sp.lat)) / sp.r;
        if (d < 1.f) c = mul(c, d < 0.4f ? 0.5f : 0.5f + 0.5f * smoothstepf(0.4f, 1.f, d));  // soft umbra and penumbra
      }
      blendPx(out, W, H, q.i % W, q.i / W, c, q.cov);
    }
  }
};

}  // namespace fx

FX_REGISTER(globe, fx::effect<fx::Globe>("globe", "Planets")
    .group("sky", 70)
    .card(R"card(globe:1,noSpeed:1,hideAmt:1,cl:['','',''],pals:[['','#000','#000'],['','#000','#000'],['','#000','#000'],['','#000','#000'],['','#000','#000'],['','#000','#000'],['','#000','#000'],['','#000','#000']])card"));
