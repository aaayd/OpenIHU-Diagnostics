/* trends.c - how this vehicle does compared with how it did before.
 *
 * For each trip (engine on to engine off) a few figures are kept in data\trips.csv. The middle value of the last three
 * trips is compared with the middle value of the ones before. The step at which this app speaks up is its own choice and
 * says so; it is no limit of the maker, and what it says is an observation, not a diagnosis. Simulated trips are not
 * kept. The vehicle is in the file only as part of a hash of its VIN, so that two vehicles are not mixed. */
#include "diag/diag.h"
#include "platform/platform.h"

enum { F_START_V, F_CHARGE_V, F_WARM_S, F_REGEN_KM, F_COOLANT, F_OIL, FIGS };
static const struct { const char *id, *name, *unit; int dec; double step; int share, dir; const char *text; } FIG[FIGS] = {
  { "start_v", "Lowest voltage while starting", "V", 2, 0.4, 0, -1, "Seen only if this app was connected before the engine was started. It reads a few times a second, so the true low point is lower." },
  { "charge_v", "Voltage with the engine running", "V", 2, 0.4, 0, 0, "The average of the trip." },
  { "warm_s", "Time to warm up", "s", 0, 0.30, 1, 1, "From a coolant temperature below 40 \xC2\xB0""C to 75 \xC2\xB0""C. Cold weather and gentle driving make it longer too." },
  { "regen_km", "Average distance between regenerations", "km", 0, 0.30, 1, -1, "As the engine module reports it. Short trips make it shorter." },
  { "coolant_max", "Highest coolant temperature", "\xC2\xB0""C", 0, 6, 0, 1, "The highest of the trip." },
  { "oil_max", "Highest oil temperature", "\xC2\xB0""C", 0, 10, 0, 1, "The highest of the trip. Towing and hot weather raise it." } };
#define NEED_OLD 5u
#define NEED_NEW 3u
#define KEEP 400u

static struct { int on, had_off, warm_from; u32 t0, unix0, warm_t0; double fig[FIGS], v_sum; int have[FIGS]; u32 v_n; double low; } T;
static struct { u8 sig[8]; int ready; } G;

static void low(int f, double v) { if (!T.have[f] || v < T.fig[f]) T.fig[f] = v; T.have[f] = 1; }
static void high(int f, double v) { if (!T.have[f] || v > T.fig[f]) T.fig[f] = v; T.have[f] = 1; }

static void path_of(char *out, u32 cap) { st_fmt(out, cap, "%s\\trips.csv", g_data); }

static void tag_of(char out[9])
{
  sha256_ctx c;
  char hex[65];
  sha256_init(&c);
  sha256_add(&c, V.vin, st_len(V.vin));
  sha256_end(&c, hex);
  memcpy(out, hex, 8);
  out[8] = 0;
  if (!V.vin[0]) st_copy(out, 9, "unknown");
}

void trend_end(void)
{
  char line[200], num[40], p[300], tag[9];
  u32 i, secs;
  pl_file f;
  if (!T.on) return;
  T.on = 0;
  secs = (pl_ticks() - T.t0) / 1000u;
  if (T.v_n > 10) { T.fig[F_CHARGE_V] = T.v_sum / T.v_n; T.have[F_CHARGE_V] = 1; }
  if (secs < 60 || vehicle_simulated()) { memset(&T, 0, sizeof T); return; }
  tag_of(tag);
  st_fmt(line, sizeof line, "%u,%s,%u", T.unix0, tag, secs);
  for (i = 0; i < FIGS; i++) {
    st_cat(line, sizeof line, ",");
    if (T.have[i]) { st_real(num, sizeof num, T.fig[i], FIG[i].dec); st_cat(line, sizeof line, num); }
  }
  st_cat(line, sizeof line, "\n");
  path_of(p, sizeof p);
  f = pl_open(p, PL_APPEND);
  if (f) { pl_write(f, line, st_len(line)); pl_flush(f); pl_close(f); }
  pl_log("trip of %u s kept for the trends", secs);
  memset(&T, 0, sizeof T);
}

void trend_sample(u32 sig, double v)
{
  static const char *const IDS[] = { "rpm", "volts", "coolant", "oil_temp", "regen_dist" };
  u32 i, now = pl_ticks();
  if (!G.ready) { for (i = 0; i < 5; i++) G.sig[i] = (u8)sig_find(IDS[i]); G.ready = 1; }
  if (sig == G.sig[0]) {
    if (v > 400 && !T.on) {
      int off = T.had_off;
      double lowest = T.low;
      memset(&T, 0, sizeof T);
      T.on = 1; T.t0 = now; T.unix0 = pl_unix(); T.warm_from = -1;
      if (off && lowest > 0) low(F_START_V, lowest);
    } else if (v < 1) { if (T.on) trend_end(); if (!T.had_off) { T.had_off = 1; T.low = 0; } }
    return;
  }
  if (sig == G.sig[1]) {
    if (!T.on) { if (T.had_off && (T.low <= 0 || v < T.low)) T.low = v; return; }
    if (now - T.t0 < 5000u) { if (T.have[F_START_V]) low(F_START_V, v); }
    else { T.v_sum += v; T.v_n++; }
    return;
  }
  if (!T.on) return;
  if (sig == G.sig[2]) {
    high(F_COOLANT, v);
    if (T.warm_from < 0) { T.warm_from = v < 40; T.warm_t0 = now; }
    if (T.warm_from == 1 && v >= 75) { T.warm_from = 2; T.fig[F_WARM_S] = (now - T.warm_t0) / 1000u; T.have[F_WARM_S] = 1; }
  } else if (sig == G.sig[3]) high(F_OIL, v);
  else if (sig == G.sig[4] && v > 0) { T.fig[F_REGEN_KM] = v; T.have[F_REGEN_KM] = 1; }
}

static double middle(double *v, u32 n)
{
  u32 i, k;
  for (i = 1; i < n; i++) { double x = v[i]; for (k = i; k && v[k - 1] > x; k--) v[k] = v[k - 1]; v[k] = x; }
  return n & 1 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2;
}

void trends_json(st_buf *b)
{
  static double all[FIGS][KEEP], work[KEEP];
  u32 n[FIGS] = { 0 }, size = 0, trips = 0, f, i, at = 0;
  char p[300], tag[9], *text;
  tag_of(tag);
  path_of(p, sizeof p);
  text = pl_read_all(p, &size, 1u << 20);
  while (text && at < size) {
    const char *c = text + at;
    u32 e = at;
    while (e < size && text[e] != '\n') e++;
    if (e >= size) break;                              /* a line the power cut off */
    text[e] = 0;
    at = e + 1;
    while (*c && *c != ',') c++;
    if (!*c || (V.vin[0] && !st_starts(c + 1, tag))) continue;      /* another vehicle */
    trips++;
    for (i = 0; i < 2 && *c; i++) { c++; while (*c && *c != ',') c++; }
    for (f = 0; f < FIGS && *c == ','; f++) {
      c++;
      if (*c && *c != ',') {
        if (n[f] == KEEP) { for (i = 1; i < KEEP; i++) all[f][i - 1] = all[f][i]; n[f]--; }
        all[f][n[f]++] = st_atof(c);
      }
      while (*c && *c != ',') c++;
    }
  }
  pl_free(text);
  sb_fmt(b, "{\"trips\":%u,\"needed\":%u,\"figures\":[", trips, NEED_OLD + NEED_NEW);
  for (f = 0; f < FIGS; f++) {
    u32 k = n[f], from = k > 30 ? k - 30 : 0;
    char s[160], x[40];
    sb_fmt(b, "%s{\"id\":\"%s\",\"name\":", f ? "," : "", FIG[f].id); sb_json(b, FIG[f].name);
    sb_str(b, ",\"unit\":"); sb_json(b, FIG[f].unit); sb_str(b, ",\"text\":"); sb_json(b, FIG[f].text);
    sb_fmt(b, ",\"count\":%u,\"values\":[", k);
    for (i = from; i < k; i++) { if (i > from) sb_str(b, ","); sb_real(b, all[f][i], FIG[f].dec); }
    sb_str(b, "]");
    if (k >= NEED_OLD + NEED_NEW) {
      double usual, recent, off;
      int tell;
      for (i = 0; i < k - NEED_NEW; i++) work[i] = all[f][i];
      usual = middle(work, k - NEED_NEW);
      for (i = 0; i < NEED_NEW; i++) work[i] = all[f][k - NEED_NEW + i];
      recent = middle(work, NEED_NEW);
      off = FIG[f].share ? (usual > 0 ? recent / usual - 1 : 0) : recent - usual;
      tell = FIG[f].dir > 0 ? off >= FIG[f].step : FIG[f].dir < 0 ? -off >= FIG[f].step : off >= FIG[f].step || -off >= FIG[f].step;
      sb_str(b, ",\"usual\":"); sb_real(b, usual, FIG[f].dec); sb_str(b, ",\"recent\":"); sb_real(b, recent, FIG[f].dec);
      st_real(x, sizeof x, FIG[f].share ? FIG[f].step * 100 : FIG[f].step, FIG[f].share || FIG[f].step >= 1 ? 0 : 1);
      st_fmt(s, sizeof s, "Pointed out at a change of %s %s. This step is this app's own choice.", x, FIG[f].share ? "%" : FIG[f].unit);
      sb_fmt(b, ",\"changed\":%s,\"rule\":", tell ? "true" : "false"); sb_json(b, s);
    }
    sb_str(b, "}");
  }
  sb_str(b, "]}");
}
