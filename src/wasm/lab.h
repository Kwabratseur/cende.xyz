/* Just enough to do without a C library. */
#define API(name) __attribute__((export_name(#name))) name
static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float absf(float x) { return x < 0 ? -x : x; }
static inline float floorf_(float x) { return __builtin_floorf(x); }
static inline float sqrtf_(float x) { return __builtin_sqrtf(x); }
static inline float smooth(float a, float b, float x) { x = clampf((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
/* sin(2 pi x), good to about 0.001 */
static inline float turn(float x) {
  x -= floorf_(x + .5f);
  float y = 8 * x - 16 * x * absf(x);
  return .225f * (y * absf(y) - y) + y;
}
/* 2^x for x <= 0 */
static inline float decay(float x) {
  if (x < -30) return 0;
  float i = floorf_(x), f = x - i, r = 1 + f * (.6931f + f * (.2402f + f * .0558f));
  for (; i < 0; i++) r *= .5f;
  return r;
}
