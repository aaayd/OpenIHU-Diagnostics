/* scan.c - reading the fault memory and the identification of modules, and writing what was found to the session.
 *
 * Over OBD: services 03, 07, 0A, the freeze frame (02) and the readiness of the monitors (01 01), from every module
 * that answers. Over UDS: 19 01, 19 02, 19 04 and 19 06 for each module by itself. A module that could not be asked is
 * in the result with the reason: a scan never passes over it in silence. */
#include "diag/diag.h"
#include "platform/platform.h"

#define CODES_MAX 48
enum { ST_ACTIVE = 1, ST_PENDING = 2, ST_STORED = 4, ST_PERMANENT = 8, ST_LAMP = 16, ST_SINCE = 32 };
typedef struct { char code[8]; u32 raw; int bits, flags, ftb; } code_t;      /* bits: the status byte of UDS, -1; ftb: -1 */
typedef struct { code_t c[CODES_MAX]; u32 n, more; } codes_t;

static lk_answers g_a;
static char g_seen[200][8];                            /* the different codes of this scan: the engine module shows its own both ways */
static u32 g_seen_n, g_seen_active;
static u32 g_answered[3];                             /* which modules answered 03, 07 and 0A: one bit each */

static void code_name(char out[8], u32 two)
{
  static const char K[] = "PCBU";
  st_fmt(out, 8, "%c%X%03X", K[two >> 14 & 3], two >> 12 & 3, two & 0xFFFu);
}

static code_t *code_add(codes_t *l, u32 two, int ftb)
{
  char name[8];
  u32 i;
  code_name(name, two);
  for (i = 0; i < l->n; i++) if (st_eq(l->c[i].code, name) && l->c[i].ftb == ftb) return &l->c[i];
  if (l->n >= CODES_MAX) { l->more++; return 0; }
  memset(&l->c[l->n], 0, sizeof l->c[0]);
  st_copy(l->c[l->n].code, 8, name);
  l->c[l->n].raw = ftb < 0 ? two : two << 8 | (u32)ftb;
  l->c[l->n].bits = -1; l->c[l->n].ftb = ftb;
  return &l->c[l->n++];
}

/* ---- identification ------------------------------------------------------------------------------- */

/* bytes as text if that is what they are, else in hexadecimal */
static void show(char *out, u32 cap, const u8 *d, u32 n)
{
  u32 i, o = 0, text = 1, any = 0;
  while (n && (d[n - 1] == 0 || d[n - 1] == ' ' || d[n - 1] == 0xFF)) n--;
  for (i = 0; i < n; i++) { if (d[i] && (d[i] < 32 || d[i] > 126)) text = 0; if (d[i] > 32) any = 1; }
  if (text && any) { for (i = 0; i < n && o + 1 < cap; i++) if (d[i]) out[o++] = (char)d[i]; else if (o && out[o - 1] != ' ') out[o++] = ' '; out[o] = 0; return; }
  if (n > (cap - 1) / 2) n = (cap - 1) / 2;
  st_hex(out, d, n);
}

/* a part number as Volvo's modules give it: four bytes of decimal digits, a space, two letters: "31665196 SB". Several may
 * follow each other, with their count in front. 0: it is not that */
static int show_parts(char *out, u32 cap, const u8 *d, u32 n)
{
  u32 i, k;
  char one[16];
  if (n % 7 == 1 && d[0] == n / 7) { d++; n--; }
  if (!n || n % 7) return 0;
  for (i = 0; i < n; i += 7) {
    for (k = 0; k < 4; k++) if (d[i + k] >> 4 > 9 || (d[i + k] & 15) > 9) return 0;
    if (d[i + 4] != ' ' || ((d[i + 5] < 'A' || d[i + 5] > 'Z') && d[i + 5] != ' ') || ((d[i + 6] < 'A' || d[i + 6] > 'Z') && d[i + 6] != ' ')) return 0;
  }
  out[0] = 0;
  for (i = 0; i < n; i += 7) {
    st_fmt(one, sizeof one, "%s%02x%02x%02x%02x %c%c", i ? ", " : "", (u32)d[i], (u32)d[i + 1], (u32)d[i + 2], (u32)d[i + 3], d[i + 5], d[i + 6]);
    if (st_len(out) + st_len(one) + 5 > cap) { st_cat(out, cap, " ..."); break; }
    st_cat(out, cap, one);
  }
  return 1;
}

static void ident_add(module *m, const char *label, const char *value, int secret)
{
  ident *id;
  if (!value[0] || m->ids >= IDENTS_MAX) return;
  pl_lock();
  id = &m->id[m->ids++];
  st_copy(id->label, sizeof id->label, label);
  st_copy(id->value, sizeof id->value, value);
  id->secret = (u8)secret;
  pl_unlock();
}

static void vin_take(const char *v)
{
  u32 i;
  for (i = 0; v[i]; i++) if (!st_isdigit(v[i]) && !(v[i] >= 'A' && v[i] <= 'Z')) return;
  if (i != 17) return;
  pl_lock(); if (!V.vin[0]) st_copy(V.vin, sizeof V.vin, v); pl_unlock();
}

int read_ident(module *m)
{
  static const struct { u8 info, item; const char *label; u8 secret; } OBD[] = {
    { 0x02, 17, "VIN", 1 }, { 0x0A, 20, "Module name", 0 }, { 0x04, 16, "Calibration ID", 0 }, { 0x06, 4, "Calibration check (CVN)", 0 } };
  static const struct { u16 did; const char *label; u8 secret; } UDS[] = {
    { 0xF190, "VIN", 1 }, { 0xF197, "System name", 0 }, { 0xF120, "Diagnostic part number (Volvo)", 0 }, { 0xF12A, "Hardware part number (Volvo)", 0 }, { 0xF12E, "Software part numbers (Volvo)", 0 }, { 0xF187, "Part number", 0 }, { 0xF191, "Hardware number", 0 }, { 0xF188, "Software number", 0 }, { 0xF189, "Software version", 0 },
    { 0xF18A, "Supplier", 0 }, { 0xF193, "Supplier hardware version", 0 }, { 0xF195, "Supplier software version", 0 }, { 0xF18C, "Serial number", 1 } };
  char t[120];
  u32 i, k, n, got = 0;
  int rc;
  pl_lock(); m->ids = 0; pl_unlock();
  if (by_address(m)) {
    int silent = 0;
    for (i = 0; i < sizeof UDS / sizeof *UDS; i++) {
      u8 q[3] = { 0x22, (u8)(UDS[i].did >> 8), (u8)UDS[i].did };
      const u8 *d;
      rc = ask(m->address, q, 3, &g_a);
      if (rc == LK_SILENT && ++silent >= 2 && !got) return rc;      /* it is not there: no need for eight more */
      if (rc == LK_LOST || rc == LK_STOPPED || rc == LK_UNROUTED || rc == LK_UNREACHED) return rc;
      if (rc) continue;
      d = lk_data(&g_a, 0, &n);
      got++;                                           /* a refusal is an answer: the module is there */
      if (d[0] != 0x62 || n <= 3) continue;
      if (!show_parts(t, sizeof t, d + 3, n - 3)) show(t, sizeof t, d + 3, n - 3);
      if (UDS[i].did == 0xF190) vin_take(t);
      ident_add(m, UDS[i].label, t, UDS[i].secret);
    }
    return got ? LK_OK : LK_SILENT;
  }
  for (i = 0; i < sizeof OBD / sizeof *OBD; i++) {
    u8 q[2] = { 0x09, OBD[i].info };
    rc = ask(0, q, 2, &g_a);
    if (rc == LK_LOST || rc == LK_STOPPED) return rc;
    if (rc) continue;
    for (k = 0; k < g_a.n; k++) {
      const u8 *d = lk_data(&g_a, k, &n);
      u32 at;
      if (g_a.part[k].from != m->address || n < 4 || d[0] != 0x49 || d[1] != OBD[i].info) continue;
      for (at = 3; at + OBD[i].item <= n; at += OBD[i].item) {      /* byte 2: how many there are */
        if (OBD[i].info == 0x06) st_hex(t, d + at, 4); else show(t, sizeof t, d + at, OBD[i].item);
        if (OBD[i].info == 0x02) vin_take(t);
        ident_add(m, OBD[i].label, t, OBD[i].secret);
      }
    }
  }
  return LK_OK;
}

/* ---- the JSON of a result ------------------------------------------------------------------------------ */

static void put_codes(st_buf *b, module *m, const codes_t *l, const char *freeze, u32 freeze_code, const st_buf *extra, const st_buf *snap)
{
  u32 i;
  char t[200];
  sb_str(b, ",\"dtcs\":[");
  for (i = 0; i < l->n; i++) {
    const code_t *c = &l->c[i];
    u32 k;
    for (k = 0; k < g_seen_n && !st_eq(g_seen[k], c->code); k++) {}
    if (k == g_seen_n && k < 200) { st_copy(g_seen[g_seen_n++], 8, c->code); g_seen_active += (c->flags & ST_ACTIVE) != 0; }
    const char *title = dtc_title(c->code, t, sizeof t);
    int n = 0;
    sb_fmt(b, "%s{\"code\":\"%s\",\"raw\":\"", i ? "," : "", c->code);
    if (c->ftb < 0) sb_fmt(b, "%04X", c->raw); else sb_fmt(b, "%06X", c->raw);
    sb_fmt(b, "\",\"standard\":%s,\"title\":", dtc_standard(c->code) ? "true" : "false");
    sb_json(b, title ? title : "");
    if (c->ftb >= 0) { sb_fmt(b, ",\"ftb\":\"%02X\",\"ftbText\":", (u32)c->ftb); sb_json(b, ftb_text((u32)c->ftb) ? ftb_text((u32)c->ftb) : ""); }
    sb_str(b, ",\"status\":[");
    if (c->flags & ST_ACTIVE) sb_fmt(b, "%s\"active\"", n++ ? "," : "");
    if (c->flags & ST_STORED) sb_fmt(b, "%s\"stored\"", n++ ? "," : "");
    if (c->flags & ST_PENDING) sb_fmt(b, "%s\"pending\"", n++ ? "," : "");
    if (c->flags & ST_PERMANENT) sb_fmt(b, "%s\"permanent\"", n++ ? "," : "");
    if ((c->flags & (ST_SINCE | ST_ACTIVE | ST_PENDING)) == ST_SINCE) sb_fmt(b, "%s\"intermittent\"", n++ ? "," : "");
    if (c->flags & ST_LAMP) sb_fmt(b, "%s\"lamp\"", n++ ? "," : "");
    sb_str(b, "]");
    if (c->bits >= 0) sb_fmt(b, ",\"statusByte\":\"%02X\"", (u32)c->bits);
    if (freeze && c->raw == freeze_code) { sb_str(b, ",\"freeze\":["); sb_str(b, freeze); sb_str(b, "]"); }
    if (snap && snap[i].len) { sb_str(b, ",\"freeze\":["); sb_str(b, snap[i].p); sb_str(b, "]"); }
    if (extra && extra[i].len) { sb_str(b, ",\"extra\":["); sb_str(b, extra[i].p); sb_str(b, "]"); }
    sb_str(b, "}");
  }
  sb_fmt(b, "],\"dtcsLeftOut\":%u", l->more);
  pl_lock(); m->dtcs = l->n; m->checked = pl_unix(); pl_unlock();
}

static void put_module(st_buf *b, const module *m, const char *state, const char *text)
{
  u32 k;
  sb_str(b, "{\"code\":"); sb_json(b, m->code);
  sb_str(b, ",\"name\":"); sb_json(b, m->name);
  sb_fmt(b, ",\"address\":\"0x%04X\",\"state\":\"%s\",\"stateText\":", m->address, state); sb_json(b, text);
  sb_fmt(b, ",\"rttMs\":%u,\"ident\":[", m->rtt);
  for (k = 0; k < m->ids; k++) {
    sb_str(b, k ? ",{\"label\":" : "{\"label\":"); sb_json(b, m->id[k].label);
    sb_str(b, ",\"value\":"); sb_json(b, m->id[k].value);
    sb_fmt(b, ",\"identifying\":%s}", m->id[k].secret ? "true" : "false");
  }
  sb_str(b, "]");
}

static void set_state(module *m, int state) { pl_lock(); m->state = state; m->rtt = link_count(3); pl_unlock(); }

static void step(const char *what) { pl_lock(); V.scan_done++; st_copy(V.scan_at, sizeof V.scan_at, what); pl_unlock(); }

/* ---- over OBD: all modules at once -------------------------------------------------------------------------- */

typedef struct { st_buf text; u32 code; } freeze_t;

/* the freeze frame: the values at the moment a code was set. Frame 0 is the one that every vehicle must keep */
static void read_freeze(module *m, freeze_t *f)
{
  u8 q[3] = { 0x02, 0x02, 0x00 }, offers[32];
  u32 n, i, k, base, last = 0;
  char t[60];
  memset(offers, 0, sizeof offers);
  f->code = 0;
  for (base = 0; base < 0x100; base += 0x20) {
    if (base && !(offers[(base - 1) >> 3] & 1)) break;
    q[1] = (u8)base;
    if (ask(0, q, 3, &g_a)) break;
    for (k = 0; k < g_a.n; k++) {
      const u8 *d = lk_data(&g_a, k, &n);
      if (g_a.part[k].from == m->address && n >= 7 && d[0] == 0x42 && d[1] == base) memcpy(offers + base / 8, d + 3, 4);
    }
  }
  q[1] = 0x02;
  if (ask(0, q, 3, &g_a)) return;
  for (k = 0; k < g_a.n; k++) {
    const u8 *d = lk_data(&g_a, k, &n);
    if (g_a.part[k].from == m->address && n >= 5 && d[0] == 0x42 && d[1] == 0x02) f->code = (u32)d[3] << 8 | d[4];
  }
  if (!f->code) return;
  for (i = 0; i < SIGS && !V.scan_stop; i++) {
    u8 pid = SIG[i].pid;
    if (!pid || pid == last || pid == 0x01 || !(offers[(pid - 1) >> 3] >> (7 - ((pid - 1) & 7)) & 1)) continue;
    last = pid;
    q[1] = pid;
    if (ask(0, q, 3, &g_a)) continue;
    for (k = 0; k < g_a.n; k++) {
      const u8 *d = lk_data(&g_a, k, &n);
      u32 j;
      if (g_a.part[k].from != m->address || n < 4 || d[0] != 0x42 || d[1] != pid) continue;
      for (j = 0; j < SIGS; j++) {
        double v;
        if (SIG[j].pid != pid || sig_decode(&SIG[j], d + 3, n - 3, &v) != Q_OK) continue;
        sig_label(&SIG[j], v, t, sizeof t);
        sb_fmt(&f->text, "%s{\"id\":\"%s\",\"name\":", f->text.len ? "," : "", SIG[j].id); sb_json(&f->text, SIG[j].name);
        sb_str(&f->text, ",\"value\":"); sb_json(&f->text, t); sb_str(&f->text, ",\"unit\":"); sb_json(&f->text, SIG[j].unit); sb_str(&f->text, "}");
      }
    }
  }
}

static int read_service(u8 service, int flag, codes_t *l)
{
  u32 k, i, n;
  int rc = ask(0, &service, 1, &g_a), m;
  if (rc) return rc;
  for (k = 0; k < g_a.n; k++) {
    const u8 *d = lk_data(&g_a, k, &n);
    if (n < 2 || d[0] != (u8)(service + 0x40)) continue;
    for (m = 0; m < (int)V.mods; m++) if (V.mod[m].address == g_a.part[k].from) break;
    if (m >= (int)V.obd || m >= 8) { pl_log("scan: %x answers now, and did not before; connect again to see it", g_a.part[k].from); continue; }
    for (i = 2; i + 1 < n; i += 2) {                   /* byte 1: how many codes */
      u32 two = (u32)d[i] << 8 | d[i + 1];
      code_t *c = two ? code_add(&l[m], two, -1) : 0;
      if (c) c->flags |= flag;
    }
    g_answered[flag == ST_STORED ? 0 : flag == ST_PENDING ? 1 : 2] |= 1u << m;
    pl_lock(); V.mod[m].state = M_OK; pl_unlock();
  }
  return LK_OK;
}

/* 01 01: which self-tests the engine module has and which are not finished */
static void put_monitors(st_buf *b, const u8 *d)
{
  static const char *const DIESEL[8] = { "NMHC catalyst", "NOx aftertreatment", 0, "Boost pressure system", 0, "Exhaust gas sensor", "Particulate filter", "EGR and variable valve timing" };
  static const char *const PETROL[8] = { "Catalyst", "Heated catalyst", "Evaporative system", "Secondary air system", 0, "Oxygen sensor", "Oxygen sensor heater", "EGR and variable valve timing" };
  static const char *const BOTH[3] = { "Misfire", "Fuel system", "Components" };
  int diesel = d[1] >> 3 & 1, i, n = 0;
  sb_fmt(b, ",\"mil\":%s,\"milCount\":%u,\"ignition\":\"%s\",\"monitors\":[", d[0] & 0x80 ? "true" : "false", (u32)(d[0] & 0x7F), diesel ? "compression" : "spark");
  for (i = 0; i < 3; i++) if (d[1] >> i & 1) sb_fmt(b, "%s{\"name\":\"%s\",\"complete\":%s}", n++ ? "," : "", BOTH[i], d[1] >> (i + 4) & 1 ? "false" : "true");
  for (i = 0; i < 8; i++) if ((d[2] >> i & 1) && (diesel ? DIESEL : PETROL)[i]) sb_fmt(b, "%s{\"name\":\"%s\",\"complete\":%s}", n++ ? "," : "", (diesel ? DIESEL : PETROL)[i], d[3] >> i & 1 ? "false" : "true");
  sb_str(b, "]");
}

static u32 scan_obd(st_buf *b, int full, u32 more)
{
  static codes_t l[8];
  static const struct { u8 service; int flag; const char *what; } S3[3] = { { 0x03, ST_STORED, "Stored codes" }, { 0x07, ST_PENDING, "Pending codes" }, { 0x0A, ST_PERMANENT, "Permanent codes" } };
  int rc[3], i;
  u32 m, wrote = 0;
  memset(l, 0, sizeof l);
  memset(g_answered, 0, sizeof g_answered);
  pl_lock(); V.scan_total = 3 + (full ? V.obd : 0) + more; pl_unlock();
  for (i = 0; i < 3; i++) { step(S3[i].what); rc[i] = V.scan_stop ? LK_STOPPED : read_service(S3[i].service, S3[i].flag, l); poll_once(); }
  for (m = 0; m < V.obd && m < 8; m++) {
    module *md = &V.mod[m];
    freeze_t f;
    int ok = g_answered[0] >> m & 1;
    sb_init(&f.text); f.code = 0;
    if (full) { step(md->name); if (!V.scan_stop) read_ident(md); if (!V.scan_stop && l[m].n) read_freeze(md, &f); }
    if (wrote++) sb_str(b, ",");
    if (!ok) set_state(md, rc[0] == LK_STOPPED ? M_SKIPPED : M_SILENT);
    put_module(b, md, ok ? "ok" : rc[0] == LK_STOPPED ? "skipped" : "silent", ok ? "Answered" : rc[0] == LK_STOPPED ? "The scan was stopped before its codes were read" : "No answer to the request for its codes");
    sb_fmt(b, ",\"read\":{\"stored\":%s,\"pending\":%s,\"permanent\":%s}", ok ? "true" : "false", g_answered[1] >> m & 1 ? "true" : "false", g_answered[2] >> m & 1 ? "true" : "false");
    put_codes(b, md, &l[m], f.text.len ? f.text.p : 0, f.code, 0, 0);
    sb_free(&f.text);
    sb_str(b, "}");
  }
  return wrote;
}

/* 19 04: record, number of identifiers, and each identifier with its data. The length of an identifier's data is only known
 * for the standardised ones (F4xx): those at the start are decoded, up to the first that is the maker's own */
static void decode_snapshot(st_buf *f, const u8 *d, u32 n)
{
  u32 at = 2, i, len, w = 0;
  char t[60];
  double v;
  while (at + 2 < n && d[at] == 0xF4) {
    u8 pid = d[at + 1];
    for (len = 0, i = 0; i < SIGS && !len; i++) if (SIG[i].pid == pid) len = SIG[i].len;
    if (!len || at + 2 + len > n) return;
    for (i = 0; i < SIGS; i++) {
      if (SIG[i].pid != pid || sig_decode(&SIG[i], d + at + 2, len, &v) != Q_OK) continue;
      sig_label(&SIG[i], v, t, sizeof t);
      sb_fmt(f, "%s{\"id\":\"%s\",\"name\":", w++ ? "," : "", SIG[i].id); sb_json(f, SIG[i].name);
      sb_str(f, ",\"value\":"); sb_json(f, t); sb_str(f, ",\"unit\":"); sb_json(f, SIG[i].unit); sb_str(f, "}");
    }
    at += 2 + len;
  }
}

/* ---- over UDS: one module after another ------------------------------------------------------------------------ */

static void put_extra(st_buf *x, const char *label, const u8 *d, u32 n)
{
  char *hex = pl_alloc(2 * n + 1);
  if (!hex) return;
  st_hex(hex, d, n);
  sb_str(x, x->len ? ",{\"label\":" : "{\"label\":"); sb_json(x, label);
  sb_str(x, ",\"hex\":\""); sb_str(x, hex); sb_str(x, "\"}");
  pl_free(hex);
}

static void scan_uds_one(st_buf *b, module *m, int full)
{
  static codes_t l;
  static st_buf extra[CODES_MAX], snap[CODES_MAX];
  static const u8 COUNT[3] = { 0x19, 0x01, 0xAF }, CODES[3] = { 0x19, 0x02, 0xAF };      /* AF: every status that says a test failed at some time, without those never finished */
  u8 q[6];
  const u8 *d;
  const char *state = "ok", *text = "Answered";
  u32 n, i, k;
  int rc = LK_OK, format = -1, read = 0;
  memset(&l, 0, sizeof l);
  for (i = 0; i < CODES_MAX; i++) { sb_init(&extra[i]); sb_init(&snap[i]); }
  if (!V.scan_stop && !modules_reachable()) rc = LK_BLOCKED; else set_state(m, M_BUSY);
  if (full && !rc) rc = read_ident(m);
  if (!rc && !V.scan_stop) {
    if (!ask(m->address, COUNT, 3, &g_a)) { d = lk_data(&g_a, 0, &n); if (n >= 4 && d[0] == 0x59) format = d[3]; }
    rc = ask(m->address, CODES, 3, &g_a);
  }
  if (rc == LK_BLOCKED) { set_state(m, M_SKIPPED); state = "skipped"; text = "Not asked: none of the modules before it answered at its address"; }
  else if (V.scan_stop || rc == LK_STOPPED) { set_state(m, M_SKIPPED); state = "skipped"; text = "The scan was stopped before this module"; }
  else if (rc == LK_UNROUTED) { set_state(m, M_UNROUTED); state = "unrouted"; text = "The gateway does not know this address: the module is not fitted, or has another address on this vehicle"; }
  else if (rc == LK_UNREACHED) { set_state(m, M_UNREACHED); state = "unreached"; text = "The gateway knows this module but could not reach it"; }
  else if (rc == LK_SILENT) { set_state(m, M_SILENT); state = "silent"; text = "No answer: the module is not fitted, asleep, or not working"; }
  else if (rc) { set_state(m, M_ERROR); state = "error"; text = lk_why(rc); }
  else {
    d = lk_data(&g_a, 0, &n);
    if (d[0] == 0x59 && n >= 3) {
      set_state(m, M_OK);
      read = 1;
      for (i = 3; i + 3 < n; i += 4) {
        code_t *c = code_add(&l, (u32)d[i] << 8 | d[i + 1], d[i + 2]);
        u32 s = d[i + 3];
        if (!c) continue;
        c->bits = (int)s;
        c->flags = (s & 0x01 ? ST_ACTIVE : 0) | (s & 0x04 ? ST_PENDING : 0) | (s & 0x08 ? ST_STORED : 0) | (s & 0x20 ? ST_SINCE : 0) | (s & 0x80 ? ST_LAMP : 0);
      }
      for (i = 0; full && i < l.n && !V.scan_stop; i++) {
        q[0] = 0x19; q[2] = (u8)(l.c[i].raw >> 16); q[3] = (u8)(l.c[i].raw >> 8); q[4] = (u8)l.c[i].raw; q[5] = 0xFF;      /* all records */
        for (k = 0; k < 2; k++) {
          q[1] = k ? 0x06 : 0x04;
          if (!ask(m->address, q, 6, &g_a)) { d = lk_data(&g_a, 0, &n); if (d[0] == 0x59 && n > 6) { if (!k) decode_snapshot(&snap[i], d + 6, n - 6); put_extra(&extra[i], k ? "Extended data (laid out by the maker)" : "Snapshot (laid out by the maker)", d + 6, n - 6); } }
        }
      }
    } else { set_state(m, M_REFUSED); state = "refused"; text = "The module answered, but does not let its fault codes be read this way"; }
  }
  put_module(b, m, state, text);
  sb_fmt(b, ",\"read\":{\"stored\":%s,\"pending\":%s,\"permanent\":false},\"format\":%d", read ? "true" : "false", read ? "true" : "false", format);
  if (read) put_codes(b, m, &l, 0, 0, extra, snap); else sb_str(b, ",\"dtcs\":[],\"dtcsLeftOut\":0");
  sb_str(b, "}");
  for (i = 0; i < CODES_MAX; i++) { sb_free(&extra[i]); sb_free(&snap[i]); }
}

/* ---- the whole ------------------------------------------------------------------------------------------------------- */

static int in_scan(int kind, u32 which, u32 i)         /* modules with an address of their own */
{
  u32 k;
  if (i < V.obd || kind == SCAN_ONE) return i >= V.obd && i == which;
  if (kind == SCAN_FULL) return 1;
  if (V.obd) return 0;                                 /* a quick scan over an adapter: the legislated part, which is done in seconds */
  for (k = 0; k < MODS; k++) if (MOD[k].address == V.mod[i].address) return MOD[k].main;
  return 1;
}

void scan_run(int kind, u32 which)
{
  const char *KIND = kind == SCAN_FULL ? "full" : kind == SCAN_QUICK ? "quick" : "module";
  u32 t0 = pl_unix(), i, more = 0, wrote = 0, number, n = 0;
  int last, obd = V.obd && (kind != SCAN_ONE || which < V.obd);
  char path[400], name[40], t[40];
  u8 d[8];
  st_buf b;
  ses_open();
  number = ses_next(ses_now(), "scan");
  st_fmt(name, sizeof name, "scan-%02u", number);
  g_seen_n = g_seen_active = 0;
  sb_init(&b);
  st_time(t, sizeof t, t0, 0);
  sb_fmt(&b, "{\"schema\":%u,\"type\":\"scan\",\"kind\":\"%s\",\"session\":\"%s\",\"file\":\"%s\",\"simulated\":%s,\"started\":\"%s\",\"startedUnix\":%u,\"app\":\"" APP_NAME " " ST_VERSION "\",\"link\":",
         SCHEMA, KIND, ses_now(), name, vehicle_simulated() ? "true" : "false", t, t0);
  sb_json(&b, link_now() ? link_now()->name : ""); sb_str(&b, ",\"linkText\":"); sb_json(&b, link_text());
  sb_str(&b, ",\"titles\":"); sb_json(&b, dtc_dataset());
  sb_str(&b, ",\"modules\":[");
  pl_lock();
  for (i = 0; i < V.mods; i++) if (in_scan(kind, which, i)) { V.mod[i].state = M_WAITING; more++; }
  V.scan_total = more;
  pl_unlock();
  if (obd) wrote = scan_obd(&b, kind != SCAN_QUICK, more);
  for (i = V.obd; i < V.mods; i++) {
    if (!in_scan(kind, which, i)) continue;
    step(V.mod[i].name);
    if (wrote++) sb_str(&b, ",");
    scan_uds_one(&b, &V.mod[i], kind != SCAN_QUICK);
    if (V.phase == V_LOST) link_stop(1);               /* the rest is noted as not asked */
    poll_once();
  }
  sb_str(&b, "]");
  last = V.phase == V_LOST ? 3 : V.scan_stop ? 2 : 1;
  link_stop(0);
  if (V.engine >= 0 && last == 1 && !ask_live(&V.mod[V.engine], 0x01, d, sizeof d, &n) && n == 4) put_monitors(&b, d);
  sb_str(&b, ",\"vin\":"); sb_json(&b, V.vin);
  sb_str(&b, ",\"odoKm\":"); if (V.odo >= 0) sb_real(&b, V.odo, 0); else sb_str(&b, "null");
  st_time(t, sizeof t, pl_unix(), 0);
  sb_fmt(&b, ",\"ended\":\"%s\",\"outcome\":\"%s\",\"faults\":%u,\"active\":%u,\"asked\":%u}", t, last == 1 ? "complete" : last == 2 ? "stopped" : "link lost", g_seen_n, g_seen_active, wrote);
  ses_vehicle();
  st_fmt(path, sizeof path, "%s.json", name);
  { char full[400]; ses_path(full, sizeof full, ses_now(), path); if (b.failed || pl_write_all(full, b.p, b.len)) { last = 3; pl_log("scan: could not be saved"); } }
  pl_log("scan %s: %s, %u module(s), %u code(s)", KIND, name, wrote, g_seen_n);
  pl_lock();
  V.scan_last = last;
  if (kind != SCAN_ONE && last == 1) { V.last_kind = kind; V.last_faults = g_seen_n; V.last_active = g_seen_active; V.last_unix = t0; }
  st_fmt(V.last_scan, sizeof V.last_scan, "%s/%s", ses_now(), name);
  V.scan = SCAN_NONE; V.scan_stop = 0; V.scan_at[0] = 0;
  pl_unlock();
  sb_free(&b);
}

/* Over IP a gateway says at once when it does not know an address. So the addresses of the modules can be found without
 * knowing the vehicle: each is asked for its part number, which is a read, and those that the gateway knows are kept */
void scan_find(void)
{
  static const u8 PART[3] = { 0x22, 0xF1, 0x87 };
  u32 a, found = 0, silent = 0;
  char code[12];
  int last = 1;
  pl_lock(); V.scan_total = 0x1000; V.scan_done = 0; pl_unlock();
  for (a = 0x1000; a < 0x2000; a++) {
    int rc = ask(a, PART, 3, &g_a), m;
    if (rc == LK_LOST) { last = 3; break; }
    if (V.scan_stop || rc == LK_STOPPED) { last = 2; break; }
    silent = rc == LK_SILENT ? silent + 1 : 0;
    if (silent >= 8) { last = 4; break; }              /* this gateway does not say no: it would take hours */
    if (rc == LK_OK || rc == LK_UNREACHED) {
      st_fmt(code, sizeof code, "%04X", a);
      pl_lock();
      m = module_add(code, "Module found by its address", "Which module this is, its identification may tell.", "Found on this vehicle by its address", a);
      if (m >= 0) { V.mod[m].state = rc == LK_OK ? M_OK : M_UNREACHED; found++; }
      pl_unlock();
    }
    if (!(a & 15)) { pl_lock(); V.scan_done = a - 0x1000; st_fmt(V.scan_at, sizeof V.scan_at, "Address 0x%04X, %u found", a, found); pl_unlock(); poll_once(); }
  }
  pl_log("address search: %u module(s), ended with %d", found, last);
  pl_lock();
  V.scan_last = last == 4 ? 1 : last;
  st_fmt(V.message, sizeof V.message, last == 4 ? "The search was ended: this gateway does not say which addresses it knows." : "%u modules were found by their address.", found);
  V.scan = SCAN_NONE; V.scan_stop = 0; V.scan_at[0] = 0;
  link_stop(0);
  pl_unlock();
}
