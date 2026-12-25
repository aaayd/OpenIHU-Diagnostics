/* ihu.c - the page about the unit itself: what it lets a program read, and by name what it does not. */
#include "diag/diag.h"
#include "platform/platform.h"

typedef struct { st_buf *b; u32 n; } list;

static void proc_one(void *ctx, const char *name, u32 id, u32 threads)
{
  list *l = ctx;
  sb_str(l->b, l->n++ ? ",{\"name\":" : "{\"name\":"); sb_json(l->b, name);
  sb_fmt(l->b, ",\"id\":\"%08X\",\"threads\":%u}", id, threads);
}

static void net_one(void *ctx, const char *name, const char *what, u32 type, const char *ip, const char *mask, const char *gateway)
{
  list *l = ctx;
  (void)mask;
  sb_str(l->b, l->n++ ? ",{\"name\":" : "{\"name\":"); sb_json(l->b, name);
  sb_str(l->b, ",\"what\":"); sb_json(l->b, what);
  sb_fmt(l->b, ",\"type\":%u,\"ip\":", type); sb_json(l->b, ip);
  sb_str(l->b, ",\"gateway\":"); sb_json(l->b, gateway); sb_str(l->b, "}");
}

static void drv_one(void *ctx, const char *name, const char *key)
{
  list *l = ctx;
  sb_str(l->b, l->n++ ? ",{\"name\":" : "{\"name\":"); sb_json(l->b, name);
  sb_str(l->b, ",\"key\":"); sb_json(l->b, key); sb_str(l->b, "}");
}

/* a value of a ManifestFile.ini, which is UTF-16 or plain text; only ASCII matters here, the rest becomes '?' */
static void ini(const u8 *raw, u32 n, const char *key, char *out, u32 cap)
{
  int wide = n >= 2 && raw[0] == 0xFF && raw[1] == 0xFE;
  u32 step = wide ? 2 : 1, i, k = 0, klen = st_len(key), start = 1;
  out[0] = 0;
  for (i = wide ? 2 : 0; i + step <= n; i += step) {
    if (start) {
      for (k = 0; k < klen && i + (k + 1) * step <= n && st_lower((char)raw[i + k * step]) == st_lower(key[k]); k++) {}
      if (k == klen) {
        u32 at = i + k * step, o = 0;
        while (at + step <= n && (raw[at] == ' ' || raw[at] == '\t')) at += step;
        if (at + step <= n && raw[at] == '=') {
          for (at += step; at + step <= n && raw[at] != '\r' && raw[at] != '\n' && raw[at] != ';' && o + 1 < cap; at += step) {
            char c = wide && raw[at + 1] ? '?' : (char)raw[at];
            if ((c == ' ' || c == '"' || c == '\t') && !o) continue;
            if (c != '"') out[o++] = c;
          }
          while (o && out[o - 1] == ' ') o--;
          out[o] = 0;
          return;
        }
      }
    }
    start = raw[i] == '\n';
  }
}

static void app_one(void *ctx, const char *name, int isdir)
{
  list *l = ctx;
  char p[200], t[80];
  u8 *raw;
  u32 n = 0;
  if (!isdir || !st_istarts(name, "0x") || l->n >= 80) return;
  st_fmt(p, sizeof p, "\\HDD3\\Qt\\%s\\app\\ManifestFile.ini", name);
  raw = pl_read_all(p, &n, 262144);
  sb_str(l->b, l->n++ ? ",{\"id\":" : "{\"id\":"); sb_json(l->b, name);
  if (raw) {
    ini(raw, n, "ApplicationName", t, sizeof t); sb_str(l->b, ",\"name\":"); sb_json(l->b, t);
    ini(raw, n, "ApplicationVersion", t, sizeof t); sb_str(l->b, ",\"version\":"); sb_json(l->b, t);
    pl_free(raw);
  } else sb_str(l->b, ",\"name\":\"\",\"version\":\"\"");
  sb_str(l->b, "}");
}

typedef struct { st_buf *b; u32 n; const char *dir, *ending; } filelist;

static void file_one(void *ctx, const char *name, int isdir)
{
  filelist *l = ctx;
  char p[400];
  pl_file f;
  u32 len = st_len(name), e = st_len(l->ending);
  if (isdir || l->n >= 40 || len < e || !st_ieq(name + len - e, l->ending)) return;
  st_fmt(p, sizeof p, "%s\\%s", l->dir, name);
  f = pl_open(p, 0);
  sb_str(l->b, l->n++ ? ",{\"path\":" : "{\"path\":"); sb_json(l->b, p);
  sb_fmt(l->b, ",\"kb\":%u}", f ? (pl_size(f) + 1023u) / 1024u : 0);
  if (f) pl_close(f);
}

static void files_of(st_buf *b, const char *dir, const char *ending)
{
  filelist l = { b, 0, dir, ending };
  if (pl_isdir(dir)) pl_list(dir, file_one, &l);
}

/* ---- starts of the unit ------------------------------------------------------------------------------
 * data\starts.csv: one line "<unix time of the start>,<unix time last seen running>" for each start; the last line is
 * written again every five minutes. */

static u32 g_boot, g_next;
static char *g_starts;                                 /* the lines before this start */

void ihu_starts(void)
{
  char p[300], line[60];
  u32 n = 0, i, now = pl_unix(), nl = 0;
  st_buf b;
  if (g_boot && (int)(pl_ticks() - g_next) < 0) return;
  g_next = pl_ticks() + 300000u;
  st_fmt(p, sizeof p, "%s\\starts.csv", g_data);
  if (!g_boot) {
    g_boot = now - pl_ticks() / 1000u;
    g_starts = pl_read_all(p, &n, 65536);
    /* this service was only restarted: its line is the last one already */
    for (i = n; i > 1 && g_starts[i - 2] != '\n'; i--) {}
    if (n) {
      u32 was = 0, k;
      for (k = i ? i - 1 : 0; st_isdigit(g_starts[k]); k++) was = was * 10 + (u32)(g_starts[k] - '0');
      if (was + 90u > g_boot && was < g_boot + 90u) g_starts[i ? i - 1 : 0] = 0;
    }
    if (!g_starts) g_starts = pl_alloc(1);
    for (i = st_len(g_starts); i; i--) if (g_starts[i - 1] == '\n' && ++nl == 60) { memcpy(g_starts, g_starts + i, st_len(g_starts + i) + 1); break; }
  }
  sb_init(&b);
  sb_str(&b, g_starts);
  st_fmt(line, sizeof line, "%u,%u\n", g_boot, now);
  sb_str(&b, line);
  if (!b.failed) pl_write_all(p, b.p, b.len);
  sb_free(&b);
}

static void put_starts(st_buf *b)
{
  const char *c = g_starts ? g_starts : "";
  u32 w = 0;
  char t[40];
  sb_str(b, "\"starts\":[");
  while (*c) {
    u32 v[2] = { 0, 0 }, k;
    for (k = 0; k < 2; k++) { while (st_isdigit(*c)) v[k] = v[k] * 10 + (u32)(*c++ - '0'); if (*c == ',') c++; }
    while (*c && *c != '\n') c++;
    if (*c) c++;
    if (!v[0]) continue;
    st_time(t, sizeof t, v[0], 1);
    sb_fmt(b, "%s{\"at\":\"%s\",\"minutes\":%u}", w++ ? "," : "", t, v[1] > v[0] ? (v[1] - v[0]) / 60u : 0);
  }
  st_time(t, sizeof t, g_boot, 1);
  sb_fmt(b, "%s{\"at\":\"%s\",\"minutes\":%u,\"now\":true}]", w ? "," : "", t, pl_ticks() / 60000u);
}

/* ---- the page ------------------------------------------------------------------------------------------- */

static const char *const NOT_HERE[][2] = {
  { "Processor temperature", "No interface for it is known on this unit." },
  { "Boot time", "The system keeps no record of how long its start took. This app is started by the unit about a minute after power on and can only note when that was." },
  { "Bluetooth", "The unit's Bluetooth is run by Volvo's own programs, which offer no documented way to ask for its state." },
  { "GPS", "Positioning belongs to the navigation and the telematics module. This app does not read where the vehicle is." },
  { "Wi-Fi signal", "Only whether there is an address is shown. Reading the signal strength needs a driver call that has not been tried on this unit." },
  { "Display and touch", "They cannot be asked. The touch test on this page shows whether touches arrive, and where." },
  { "Audio faults", "They are kept by the audio module. A fault scan reads them if the vehicle lets it be asked." },
  { "Unexpected restarts", "The list of starts is there, but it cannot tell a crash from the unit being switched off as usual." } };

void ihu_json(st_buf *b)
{
  static const char *const ROOTS[][2] = { { "\\HDD3", "Apps" }, { "\\HDD", "Disk" }, { "\\SD", "Internal card" }, { "\\SD2", "Internal card 2" }, { "\\SD3", "Internal card 3" }, { "\\HDD2", "Disk 2" }, { "\\HDD4", "Disk 4" }, { "\\HDD5", "Disk 5" }, { "\\Temp", "Temporary (in memory)" }, { "\\ramdisk", "RAM disk" } };
  static const char *const DUMPS[] = { "\\Windows\\DumpFiles", "\\Temp\\DumpFiles" };
  pl_unit u;
  list l;
  u32 i, n = 0, s;
  double free_mb, total_mb;
  char t[40];
  pl_unit_read(&u);
  st_time(t, sizeof t, pl_unix(), 1);
  sb_fmt(b, "{\"clock\":\"%s\",\"uptimeS\":%u", t, pl_ticks() / 1000u);
  s = (u32)sig_find("ihu_cpu");
  vehicle_want(s); vehicle_want((u32)sig_find("ihu_mem"));
  sb_str(b, ",\"cpu\":"); if (sig_state(s) == Q_OK) sb_real(b, V.now[s].v, 0); else sb_str(b, "null");
  sb_str(b, ",\"cpus\":"); if (u.cpus != PL_NONE) sb_fmt(b, "%u", u.cpus); else sb_str(b, "null");
  sb_str(b, ",\"cpuReadable\":"); sb_str(b, u.idle_ms != PL_NONE ? "true" : "false");
  sb_str(b, ",\"memTotalMb\":"); if (u.mem_total_kb != PL_NONE) sb_fmt(b, "%u", u.mem_total_kb / 1024u); else sb_str(b, "null");
  sb_str(b, ",\"memFreeMb\":"); if (u.mem_free_kb != PL_NONE) sb_fmt(b, "%u", u.mem_free_kb / 1024u); else sb_str(b, "null");
  if (u.os_major != PL_NONE) sb_fmt(b, ",\"os\":\"Windows CE %u.%u, build %u\"", u.os_major, u.os_minor, u.os_build); else sb_str(b, ",\"os\":\"\"");
  if (u.screen_w != PL_NONE) sb_fmt(b, ",\"screen\":\"%u x %u\"", u.screen_w, u.screen_h); else sb_str(b, ",\"screen\":\"\"");
  if (u.board_rev != PL_NONE) sb_fmt(b, ",\"board\":\"revision %u, structure 0x%08X\"", u.board_rev, u.board_struct); else sb_str(b, ",\"board\":\"\"");
  sb_str(b, ",\"volumes\":[");
  for (i = 0; i < sizeof ROOTS / sizeof *ROOTS; i++) {
    if (!pl_isdir(ROOTS[i][0]) || pl_space(ROOTS[i][0], &free_mb, &total_mb) || total_mb <= 0) continue;
    sb_str(b, n++ ? ",{\"path\":" : "{\"path\":"); sb_json(b, ROOTS[i][0]); sb_str(b, ",\"name\":"); sb_json(b, ROOTS[i][1]);
    sb_str(b, ",\"freeMb\":"); sb_real(b, free_mb, 0); sb_str(b, ",\"totalMb\":"); sb_real(b, total_mb, 0); sb_str(b, "}");
  }
  sb_str(b, "],\"sticks\":"); sticks_json(b);
  l.b = b; l.n = 0;
  sb_str(b, ",\"processes\":["); i = (u32)pl_processes(proc_one, &l); sb_fmt(b, "],\"processesReadable\":%s", i ? "false" : "true");
  l.n = 0;
  sb_str(b, ",\"network\":["); i = (u32)pl_adapters(net_one, &l); sb_fmt(b, "],\"networkReadable\":%s", i ? "false" : "true");
  l.n = 0;
  sb_str(b, ",\"drivers\":["); i = (u32)pl_drivers(drv_one, &l); sb_fmt(b, "],\"driversReadable\":%s", i ? "false" : "true");
  l.n = 0;
  sb_str(b, ",\"packages\":["); if (pl_isdir("\\HDD3\\Qt")) pl_list("\\HDD3\\Qt", app_one, &l);
  sb_str(b, "],\"dumps\":[");
  for (i = n = 0; i < sizeof DUMPS / sizeof *DUMPS; i++) {
    filelist f = { b, n, DUMPS[i], ".kdmp" };
    if (!pl_isdir(DUMPS[i])) continue;
    pl_list(DUMPS[i], file_one, &f); f.ending = ".dmp"; pl_list(DUMPS[i], file_one, &f);
    n = f.n;
  }
  sb_str(b, "],\"logs\":["); files_of(b, g_data, ".log");
  sb_str(b, "],\"systemLogs\":["); files_of(b, "\\Temp", ".log");
  sb_str(b, "],"); put_starts(b);
  sb_str(b, ",\"notReadable\":[");
  for (i = 0; i < sizeof NOT_HERE / sizeof *NOT_HERE; i++) { sb_str(b, i ? ",{\"what\":" : "{\"what\":"); sb_json(b, NOT_HERE[i][0]); sb_str(b, ",\"why\":"); sb_json(b, NOT_HERE[i][1]); sb_str(b, "}"); }
  sb_str(b, "]}");
}

/* ---- USB sticks: the unit shows each as a folder \UH<number> -------------------------------------------------- */

int stick_valid(const char *name)                      /* "UH10": nothing else is ever written to */
{
  char p[40];
  u32 i;
  if (!st_istarts(name, "UH") || !name[2]) return 0;
  for (i = 2; name[i]; i++) if (!st_isdigit(name[i]) || i > 5) return 0;
  st_fmt(p, sizeof p, "\\%s", name);
  return pl_isdir(p);
}

static void stick_one(void *ctx, const char *name, int isdir)
{
  list *l = ctx;
  char p[60];
  double free_mb = 0, total_mb = 0;
  int bad;
  if (!isdir || !stick_valid(name)) return;
  st_fmt(p, sizeof p, "\\%s", name);
  bad = pl_space(p, &free_mb, &total_mb) || total_mb <= 0;
  sb_str(l->b, l->n++ ? ",{\"id\":" : "{\"id\":"); sb_json(l->b, name);
  sb_fmt(l->b, ",\"readable\":%s,\"freeMb\":", bad ? "false" : "true"); sb_real(l->b, free_mb, 0);
  sb_str(l->b, ",\"totalMb\":"); sb_real(l->b, total_mb, 0); sb_str(l->b, "}");
}

void sticks_json(st_buf *b)
{
  list l = { b, 0 };
  sb_str(b, "[");
  pl_list("\\", stick_one, &l);
  sb_str(b, "]");
}
