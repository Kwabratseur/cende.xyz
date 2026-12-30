/* One heat field for the whole picture: night air, ground, a house with six
 * rooms, and a name. Solved while you look at it.
 *
 *   dT/dt = div(k grad T) + sources
 *
 * Explicit finite differences, with the harmonic mean of k on every cell face,
 * so a wall insulates and a hole in it leaks. The wind carries heat away
 * outside, air mixes inside, and every room has a radiator with a thermostat. */
#include "lab.h"
#define GW 360
#define GH 260
#define N (GW * GH)
#define SCALE 3
#define ROOMS 6
#define ZONES 64
#define COLDEST -30.f
#define HOTTEST 90.f

enum { OUT, WALL = 7, SOIL = 8 };              /* 1..6: rooms */

static float T[N], T2[N], K[N];
static unsigned char kind[N], rad[N], glow[N], goal[N], added[N];
static unsigned short zone[N];                 /* closed spaces, 0 is open air */
static int queue[N], zones, size[ZONES];
static float zmean[ZONES];
static int sensor[ROOMS + 1];                   /* the closed space around each radiator */
static unsigned pixels[N * SCALE * SCALE];
/* added: 1 a hole in a wall, 2 a wall, 3 insulation */
static int w = 240, h = 160, chosen = 5, cells[ROOMS + 1], radcells[ROOMS + 1];
static float mean[ROOMS + 1], power[ROOMS + 1], hour = 19, text_x = GW, calm;

unsigned char *API(kind_ptr)(void) { return kind; }   /* what every cell is made of */
unsigned char *API(rad_ptr)(void) { return rad; }     /* 1 where a radiator hangs */
unsigned char *API(glow_ptr)(void) { return glow; }   /* how much of a cell is letter */
unsigned char *API(goal_ptr)(void) { return goal; }   /* the temperature of that letter */
unsigned *API(pixel_ptr)(void) { return pixels; }
int API(scale)(void) { return SCALE; }
int API(max_w)(void) { return GW; }
int API(max_h)(void) { return GH; }

float API(outside)(void) { return 4.5f + 3 * turn((hour - 9) / 24); }
float API(sunshine)(void) { float s = turn((hour - 6.5f) / 22); return hour > 6.5f && hour < 17.5f && s > 0 ? s : 0; }
float API(get_hour)(void) { return hour; }
void API(set_hour)(float x) { hour = x; }
/* a room, or anything else for none of them */
void API(choose)(int r) { chosen = r; }
/* there is text to read right of x: fade the faint isotherms there, amount 0..1 */
void API(quiet)(float x, float amount) { text_x = x; calm = amount; }
float API(room)(int r) { return mean[r + 1]; }
float API(radiator)(int r) { return power[r + 1]; }

void API(resize)(int nw, int nh) {
  w = nw < 8 ? 8 : nw > GW ? GW : nw;
  h = nh < 8 ? 8 : nh > GH ? GH : nh;
}

static int is_air(int i) { return kind[i] < WALL && K[i] > .1f; }

/* Finds the closed spaces, so that a wall you build really divides a room. A
 * hole keeps its two sides apart here; the heat finds its own way through. */
static void find_zones(void) {
  for (int i = 0; i < w * h; i++) zone[i] = 0;
  zones = 1;
  for (int s = 0; s < w * h; s++) {
    if (zone[s] || !is_air(s) || zones >= ZONES) continue;
    int a = 0, b = 0, id = zones, open = 0;
    float sum = 0;
    queue[b++] = s; zone[s] = ZONES;
    while (a < b) {
      int i = queue[a++], x = i % w, y = i / w, n[4] = {i - 1, i + 1, i - w, i + w}, ok[4] = {x > 0, x < w - 1, y > 0, y < h - 1};
      sum += T[i];
      for (int j = 0; j < 4; j++) {
        if (!ok[j]) open = 1;
        else if (!zone[n[j]] && is_air(n[j])) zone[n[j]] = ZONES, queue[b++] = n[j];
      }
    }
    /* open air is marked with a value of its own, or it would be searched again */
    for (int j = 0; j < b; j++) zone[queue[j]] = open ? ZONES + 1 : id;
    if (!open) zmean[id] = sum / b, zones++;
  }
  for (int r = 0; r <= ROOMS; r++) sensor[r] = 0;
  for (int i = 0; i < w * h; i++) if (rad[i] && kind[i] <= ROOMS && zone[i] < ZONES) sensor[kind[i]] = zone[i];
}

/* call after filling kind and rad */
void API(build)(void) {
  float o = outside();
  for (int r = 0; r <= ROOMS; r++) cells[r] = radcells[r] = 0, mean[r] = r == 1 ? 10 : 16.5f;
  for (int i = 0; i < w * h; i++) {
    int k = kind[i];
    K[i] = k == WALL ? .02f : k == SOIL ? .25f : 1;
    T[i] = k >= 1 && k <= ROOMS ? mean[k] : k == WALL ? 10 : o;
    glow[i] = added[i] = 0;
    if (k >= 1 && k <= ROOMS) { cells[k]++; if (rad[i]) radcells[k]++; }
  }
  find_zones();
}

static inline float face(float a, float b) { return 2 * a * b / (a + b); }

void API(step)(int n) {
  while (n--) {
    float o = outside(), s = sunshine(), sum[ROOMS + 1] = {0}, zsum[ZONES] = {0};
    for (int z = 0; z < zones; z++) size[z] = 0;
    for (int r = 1; r <= ROOMS; r++) {
      float set = r - 1 == chosen ? 21.5f : r == 1 ? 6 : 16.5f;
      power[r] = clampf((set - (sensor[r] ? zmean[sensor[r]] : mean[r])) * .6f, 0, 1);
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      int i = y * w + x, k = kind[i];
      float t = T[i], c = K[i], q = 0;
      int z = zone[i] < ZONES ? zone[i] : 0;
      if (x)         q += face(c, K[i - 1]) * (T[i - 1] - t);
      if (x < w - 1) q += face(c, K[i + 1]) * (T[i + 1] - t);
      if (y)         q += face(c, K[i - w]) * (T[i - w] - t);
      if (y < h - 1) q += face(c, K[i + w]) * (T[i + w] - t);
      float d = .22f * q;
      if (z) zsum[z] += t, size[z]++, d += .006f * (zmean[z] - t);
      if (k == OUT) d += (z ? .0002f : .0026f) * (o - t);
      else if (k == SOIL) d += .004f * (o + 1 - t);
      else if (k <= ROOMS) {
        d += .00035f * s;
        if (rad[i] && radcells[k]) d += .011f * power[k] * cells[k] / radcells[k];
        sum[k] += t;
      }
      if (glow[i]) d += (goal[i] - t) * .2f * glow[i] / 255;
      T2[i] = t + d;
    }
    for (int i = 0; i < w * h; i++) T[i] = T2[i];
    for (int r = 1; r <= ROOMS; r++) if (cells[r]) mean[r] = sum[r] / cells[r];
    for (int z = 1; z < zones; z++) if (size[z]) zmean[z] = zsum[z] / size[z];
  }
}

/* 0 heats and 1 cools the air; 2 builds a wall, 3 opens one, 4 insulates */
void API(brush)(float cx, float cy, float r, int tool) {
  int built = 0;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    float dx = x - cx, dy = y - cy, d = sqrtf_(dx * dx + dy * dy);
    if (d > r) continue;
    int i = y * w + x, wall = kind[i] == WALL, in = kind[i] != OUT;
    if (tool < 2) {
      float to = (tool ? in ? 2.f : -9.f : in ? 24.f : 32.f) - T[i];
      if (tool ? to < 0 : to > 0) T[i] += to * (in ? .04f : .1f) * (1 - d / r);
      continue;
    }
    if (kind[i] == SOIL) continue;
    built = 1;
    if (tool == 2) K[i] = .02f, added[i] = wall ? 0 : 2;
    if (tool == 3) K[i] = 1, added[i] = wall;
    if (tool == 4) K[i] = .0015f, added[i] = 3;
  }
  if (built) find_zones();
}

/* one click: a burst of so many degrees, which stays inside the space it is given to */
void API(burst)(float cx, float cy, float r, float degrees) {
  int here = zone[(int)clampf(cy, 0, h - 1) * w + (int)clampf(cx, 0, w - 1)];
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    float dx = x - cx, dy = y - cy, u = 1 - (dx * dx + dy * dy) / (r * r);
    int i = y * w + x;
    if (u <= 0 || (here ? zone[i] != here : kind[i] == WALL)) continue;
    T[i] = clampf(T[i] + degrees * u * u, COLDEST, HOTTEST);
  }
}

static float sample(const float *f, float x, float y) {
  x = clampf(x, 0, w - 1.001f);
  y = clampf(y, 0, h - 1.001f);
  int xi = (int)x, yi = (int)y, i = yi * w + xi;
  float a = x - xi, b = y - yi;
  return (f[i] * (1 - a) + f[i + 1] * a) * (1 - b) + (f[i + w] * (1 - a) + f[i + w + 1] * a) * b;
}
float API(temperature)(float x, float y) { return sample(T, x, y); }

/* night air to radiator: night, petrol, plum, coral, sun, cream */
static const float ramp[][4] = {
  {COLDEST, 226, 246, 255}, {-16, 92, 172, 208}, {-4, 14, 50, 78}, {2, 11, 34, 42},
  {4, 12, 37, 42}, {8, 20, 54, 58}, {12.5f, 66, 70, 80},
  {16.5f, 122, 80, 78}, {21, 236, 124, 84}, {26, 255, 200, 116}, {34, 255, 244, 220},
  {60, 255, 250, 238}, {HOTTEST, 255, 255, 255},
};

#define RAMP ((int)(sizeof ramp / sizeof *ramp))
#define COLOURS 2400                           /* 0.05 degree each */
static float colour[COLOURS][3];
static void mix_colours(void) {
  for (int i = 0, j = 1; i < COLOURS; i++) {
    float t = ramp[0][0] + i * .05f;
    while (j < RAMP - 1 && t > ramp[j][0]) j++;
    float u = (t - ramp[j - 1][0]) / (ramp[j][0] - ramp[j - 1][0]);
    for (int n = 0; n < 3; n++) colour[i][n] = ramp[j - 1][n + 1] * (1 - u) + ramp[j][n + 1] * u;
  }
}

void API(draw)(void) {
  int W = w * SCALE, H = h * SCALE;
  float s = sunshine(), cold = outside();
  if (!colour[0][2]) mix_colours();
  for (int y = 0; y < H; y++) {
    float gy = clampf((y + .5f) / SCALE - .5f, 0, h - 1.001f), day = s * (1 - .5f * y / H);
    int yi = (int)gy;
    float b = gy - yi;
    for (int x = 0; x < W; x++) {
      float gx = clampf((x + .5f) / SCALE - .5f, 0, w - 1.001f);
      int xi = (int)gx, p = yi * w + xi, i = (y / SCALE) * w + x / SCALE, k = kind[i];
      /* temperature and its slope, from the four cells around this pixel */
      float a = gx - xi, l = T[p] * (1 - b) + T[p + w] * b, r = T[p + 1] * (1 - b) + T[p + w + 1] * b;
      float t = l * (1 - a) + r * a, tx = r - l;
      float ty = (T[p + w] - T[p]) * (1 - a) + (T[p + w + 1] - T[p + 1]) * a;
      const float *from = colour[(int)clampf((t - ramp[0][0]) * 20, 0, COLOURS - 1)];
      float c[3] = {from[0], from[1], from[2]};
      if (k == OUT) c[0] += 10 * day, c[1] += 26 * day, c[2] += 32 * day;
      if (k == SOIL) c[0] *= .62f, c[1] *= .62f, c[2] *= .62f;
      /* isotherms every 1.5 degrees, one pixel wide whatever the gradient */
      float g2 = tx * tx + ty * ty;
      if (g2 > .000144f && k != WALL) {
        float g = sqrtf_(g2) / SCALE, q = t / 1.5f, d = absf(q - floorf_(q + .5f)) * 1.5f;
        if (d < 1.25f * g) {
          float line = (1 - smooth(.35f, 1.25f, d / g)) * .26f * smooth(.004f, .03f, g) * (1 - smooth(.4f, .8f, g));
          line *= 1 - calm * smooth(text_x - 34, text_x, gx) * (1 - smooth(cold + 4, cold + 7, t));
          for (int n = 0; n < 3; n++) c[n] += (255 - c[n]) * line;
        }
      }
      if (added[i] == 2) c[0] = 233, c[1] = 220, c[2] = 198;
      if (added[i] == 3) { float wool = (x + y) / 2 % 4 < 2 ? 1 : .8f; c[0] = 240 * wool; c[1] = 186 * wool; c[2] = 96 * wool; }
      pixels[y * W + x] = 255u << 24 | (unsigned)c[2] << 16 | (unsigned)c[1] << 8 | (unsigned)c[0];
    }
  }
}
/* 1 where a wall has been opened, so the drawing can leave a gap */
int API(is_open)(int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && added[y * w + x] == 1; }
