// =============================================================================
//  Night screen savers 2-4: ports of nightsavers/*.html (three.js) to plain C++
//
//  Each saver draws white lines or points into an 8-bit grey buffer
//  (0 = background, 255 = white, W x H, row by row). ui.cpp clears the buffer,
//  calls one saver and copies the result into the frame. Where shapes overlap,
//  the brighter one wins, so the drawing order does not matter.
//
//  The constants at the top of each saver are the same as in the HTML files,
//  so a change tried out in the browser can be copied straight across.
// =============================================================================
#pragma once
#include <stdint.h>
#include <math.h>

namespace saver {

const float PI_F = 3.14159265f;

// --------------------------------------------------------------- drawing -----

struct Gray {
  uint8_t* px;
  int w, h;

  // v: 0..255, brighter wins
  void plot(int x, int y, float v) {
    if ((unsigned)x >= (unsigned)w || (unsigned)y >= (unsigned)h || v < 1.0f) return;
    uint8_t& p = px[y * w + x];
    const int c = v >= 255.0f ? 255 : (int)v;
    if (c > p) p = (uint8_t)c;
  }
};

// Coordinates below are in pixel-centre space: pixel (i, j) is centred on (i, j).

// Anti-aliased line (Xiaolin Wu) whose brightness goes from v0 to v1
inline void line(Gray& g, float x0, float y0, float x1, float y1, float v0, float v1) {
  // off to one side of the buffer: nothing to draw
  if ((x0 < -1 && x1 < -1) || (y0 < -1 && y1 < -1) ||
      (x0 > g.w && x1 > g.w) || (y0 > g.h && y1 > g.h)) return;
  const bool steep = fabsf(y1 - y0) > fabsf(x1 - x0);
  float t;
  if (steep) { t = x0; x0 = y0; y0 = t; t = x1; x1 = y1; y1 = t; }
  if (x0 > x1) { t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; t = v0; v0 = v1; v1 = t; }
  const float dx = x1 - x0;
  const float gy = dx > 1e-4f ? (y1 - y0) / dx : 0.0f;
  const float gv = dx > 1e-4f ? (v1 - v0) / dx : 0.0f;
  int xa = (int)floorf(x0 + 0.5f), xb = (int)floorf(x1 + 0.5f);
  const int lim = steep ? g.h : g.w;
  if (xa < 0) xa = 0;
  if (xb > lim - 1) xb = lim - 1;
  for (int x = xa; x <= xb; x++) {
    const float y = y0 + gy * (x - x0);
    const float v = v0 + gv * (x - x0);
    const int yi = (int)floorf(y);
    const float f = y - yi;
    if (steep) { g.plot(yi, x, v * (1 - f)); g.plot(yi + 1, x, v * f); }
    else       { g.plot(x, yi, v * (1 - f)); g.plot(x, yi + 1, v * f); }
  }
}

// Anti-aliased square dot of side s pixels (s <= 2), centred on (x, y)
inline void dot(Gray& g, float x, float y, float s, float v) {
  const float l = x - s / 2, r = x + s / 2, t = y - s / 2, b = y + s / 2;
  const int i0 = (int)floorf(l + 0.5f), j0 = (int)floorf(t + 0.5f);
  for (int j = j0; j <= j0 + 2; j++) {
    const float wy = fminf(b, j + 0.5f) - fmaxf(t, j - 0.5f);
    if (wy <= 0) continue;
    for (int i = i0; i <= i0 + 2; i++) {
      const float wx = fminf(r, i + 0.5f) - fmaxf(l, i - 0.5f);
      if (wx > 0) g.plot(i, j, v * wx * wy);
    }
  }
}

// --------------------------------------------------------------- 3D bits -----

struct V3 { float x, y, z; };

inline V3 add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 mul(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dotp(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 norm(V3 a) { return mul(a, 1.0f / sqrtf(dotp(a, a))); }
inline V3 lerp(V3 a, V3 b, float t) { return add(a, mul(add(b, mul(a, -1)), t)); }

inline float smoothstep(float e0, float e1, float x) {
  float t = (x - e0) / (e1 - e0);
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  return t * t * (3 - 2 * t);
}

// Perspective camera like THREE.PerspectiveCamera, with THREE.Fog towards black.
// Points are in camera space: x right, y up, the camera looks along -z.
struct Cam {
  float s, cx, cy;          // projection scale and centre in pixels
  float nearZ, fogNear, fogFar;

  Cam(const Gray& g, float fovDeg, float nearZ_, float fogNear_, float fogFar_)
      : s((g.h / 2.0f) / tanf(fovDeg * PI_F / 360.0f)),
        cx(g.w / 2.0f - 0.5f), cy(g.h / 2.0f - 0.5f),
        nearZ(nearZ_), fogNear(fogNear_), fogFar(fogFar_) {}

  float shade(float z) const { return 255.0f * (1.0f - smoothstep(fogNear, fogFar, -z)); }

  // 3D line, cut off at the near plane, faded by distance
  void line3(Gray& g, V3 a, V3 b) const {
    const float zn = -nearZ;
    if (a.z > zn && b.z > zn) return;                       // behind the camera
    if (a.z > zn) a = lerp(a, b, (zn - a.z) / (b.z - a.z));
    else if (b.z > zn) b = lerp(b, a, (zn - b.z) / (a.z - b.z));
    const float va = shade(a.z), vb = shade(b.z);
    if (va < 1 && vb < 1) return;                           // lost in the fog
    line(g, cx + a.x / -a.z * s, cy - a.y / -a.z * s,
            cx + b.x / -b.z * s, cy - b.y / -b.z * s, va, vb);
  }
};

// Small fixed-seed random generator (xorshift32): same points every frame
struct Rng {
  uint32_t s;
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  float unit() { return (next() >> 8) * (1.0f / 16777216.0f); }   // 0 <= x < 1
};

// ------------------------------------------------------------- cube grid -----
// A grid of white wireframe cubes. The view rests on the centre cube, then
// glides up to the next one with an ease in and out, and repeats.

inline float easeInOut5(float x) {
  if (x < 0.5f) return 16 * x * x * x * x * x;
  const float y = 2 - 2 * x;
  return 1 - y * y * y * y * y / 2;
}

inline void cubeGrid(Gray& g, float sec) {
  const float SIZE = 1;          // cube size
  const float SPACING = 2.2f;    // distance between cube centres
  const float CYCLE = 3.5f;      // seconds per step (pause + move)
  const float PAUSE = 0.55f;     // part of each cycle spent only drifting
  const float DRIFT = 0.1f;      // share of each step covered by the slow constant drift
  const Cam cam(g, 75, 0.1f, 2, 9);

  const float t = fmodf(sec / CYCLE, 1.0f);
  const float move = t > PAUSE ? easeInOut5((t - PAUSE) / (1 - PAUSE)) : 0;
  const float camY = (DRIFT * t + (1 - DRIFT) * move) * SPACING;
  const float camZ = 1.1f;
  const float h = SIZE / 2;

  // a block of cubes: 9 wide, 10 high, 3 deep
  for (int z = -2; z <= 0; z++)
    for (int y = -4; y <= 5; y++)
      for (int x = -4; x <= 4; x++) {
        const V3 c = {x * SPACING, y * SPACING - camY, z * SPACING - camZ};
        // skip cubes that are clearly outside the view
        const float d = -c.z + h;
        if (fabsf(c.x) - h > d * (g.w / 2.0f) / cam.s + 0.01f ||
            fabsf(c.y) - h > d * (g.h / 2.0f) / cam.s + 0.01f) continue;
        V3 p[8];
        for (int k = 0; k < 8; k++)
          p[k] = {c.x + (k & 1 ? h : -h), c.y + (k & 2 ? h : -h), c.z + (k & 4 ? h : -h)};
        for (int k = 0; k < 8; k++)                       // the 12 edges
          for (int bit = 1; bit < 8; bit <<= 1)
            if (!(k & bit)) cam.line3(g, p[k], p[k | bit]);
      }
}

// --------------------------------------------------------- square tunnel -----
// Flying through a square tunnel that bends to the right, drawn as square
// outlines that each turn a few degrees further, so they spiral inward.

inline void squareTunnel(Gray& g, float sec) {
  const int COUNT = 20;                       // number of squares
  const float GAP = 0.55f;                    // distance between squares
  const float RADIUS = 11;                    // radius of the right-hand bend
  const float SPEED = 2.15f;                  // squares passed per second
  const float TWIST = 6 * PI_F / 180;  // each square turns 6 deg more than the previous one
  const Cam cam(g, 70, 0.01f, 5, 11);

  // a point on the path, distance d ahead of the camera, on a circle bending right
  auto pathPoint = [&](float d) -> V3 {
    const float a = d / RADIUS;
    return {RADIUS - RADIUS * cosf(a), 0, -RADIUS * sinf(a)};
  };

  // camera at the origin looking at pathPoint(2.4) (Matrix4.lookAt)
  const V3 up = {0, 1, 0};
  const V3 cz = norm(mul(pathPoint(2.4f), -1));
  const V3 cx = norm(cross(up, cz));
  const V3 cy = cross(cz, cx);

  // Each square slides into the place (and angle) of the one in front of it
  const float t = fmodf(sec * SPEED, 1.0f);
  for (int i = 0; i < COUNT; i++) {
    const float n = i - t - 1;
    const float a = n * GAP / RADIUS;
    const V3 pos = pathPoint(n * GAP);
    // square faces along the path: its x axis is cross(up, tangent), y is up
    const V3 ax = {-cosf(a), 0, -sinf(a)};
    const float r = -n * TWIST, cr = cosf(r), sr = sinf(r);
    static const float SQ[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    V3 q[4];
    for (int k = 0; k < 4; k++) {
      const float lx = SQ[k][0] * cr - SQ[k][1] * sr;
      const float ly = SQ[k][0] * sr + SQ[k][1] * cr;
      const V3 w = add(add(pos, mul(ax, lx)), mul(up, ly));
      q[k] = {dotp(w, cx), dotp(w, cy), dotp(w, cz)};
    }
    for (int k = 0; k < 4; k++) cam.line3(g, q[k], q[(k + 1) & 3]);
  }
}

// --------------------------------------------------------- infinite zoom -----
// Nested triangles drawn as scattered sparkling points, each turned a few
// degrees more than the last, growing outward from the centre forever.
// seed picks the scatter pattern (new one each time the animation starts).

inline void infiniteZoom(Gray& g, float sec, uint32_t seed) {
  const int COUNT = 40;                       // number of triangles
  const int POINTS = 60;                      // points scattered on each triangle's outline
  const float GROWTH = 1.2f;                  // each shape is 20% bigger than the one inside it
  const float SPEED = 1.2f;                   // shapes passing per second
  const float TWIST = 6 * PI_F / 180;  // each shape turns 6 deg more than the one inside it
  const int SIDES = 3;                        // 3 = triangle, 4 = square, 6 = hexagon ...
  const float DIM = 0.55f, BRIGHT = 1.0f;     // resting and sparkling brightness
  const float DOT_PX = 1.5f;                  // point size in display pixels

  // orthographic camera: height of the frame = 2 units
  const float s = g.h / 2.0f, ox = g.w / 2.0f - 0.5f, oy = g.h / 2.0f - 0.5f;
  const float reach = sqrtf((float)(g.w * g.w + g.h * g.h)) / 2 / s;   // centre to corner, in units

  float cxs[SIDES + 1], cys[SIDES + 1];       // the corners of the outline
  for (int c = 0; c <= SIDES; c++) {
    const float a = (float)c / SIDES * 2 * PI_F + PI_F / 2;
    cxs[c] = cosf(a);
    cys[c] = sinf(a);
  }
  const float inner = cosf(PI_F / SIDES);   // inradius of the outline

  Rng rng = {seed ? seed : 1};
  const float zoom = fmodf(sec * SPEED, (float)COUNT);
  for (int i = 0; i < COUNT; i++) {
    // grows forever; once too big it wraps around to the tiny centre again
    const float n = fmodf(i + zoom, (float)COUNT) - 30;
    const float size = powf(GROWTH, n);
    const float rot = n * TWIST, cr = cosf(rot), sr = sinf(rot);
    const bool visible = size * inner < reach;   // else the whole outline is off screen
    for (int p = 0; p < POINTS; p++) {
      // drawn the same way every frame: the random numbers are always taken
      const int side = (int)(rng.next() % SIDES);
      const float u = rng.unit();
      const float phase = rng.unit() * 100;
      const float rate = 1 + rng.unit() * 3;
      if (!visible) continue;
      const float lx = cxs[side] + (cxs[side + 1] - cxs[side]) * u;
      const float ly = cys[side] + (cys[side + 1] - cys[side]) * u;
      const float x = (lx * cr - ly * sr) * size, y = (lx * sr + ly * cr) * size;
      // sparkle: a short flash now and then
      float w = sinf(sec * rate + phase);
      if (w < 0) w = 0;
      const float w2 = w * w, w4 = w2 * w2, w12 = w4 * w4 * w4;
      const float b = DIM + (BRIGHT - DIM) * w12;
      dot(g, ox + x * s, oy - y * s, DOT_PX, 255.0f * b);
    }
  }
}

}  // namespace saver
