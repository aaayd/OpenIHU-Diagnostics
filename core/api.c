/* api.c - the service's address for the screen: HTTP on 127.0.0.1, JSON answers, one request for each connection.
 *
 *   GET  /api/state                     the connection, the scan, recording, black box, export: asked every second
 *   GET  /api/signals[?ids=a,b]         without ids: everything about all values; with: only what changes, and these are kept fresh
 *   GET  /api/graph?ids=a,b&span=60     the last seconds of some values
 *   GET  /api/modules, /api/sessions, /api/session?id=, /api/item?id=&file=      (a scan, recording or event as it is stored)
 *   GET  /api/series?id=&file=&ids=&from=&to=&points=       a recording for drawing
 *   GET  /api/guide?code=P0299, /api/ihu, /api/sticks, /api/presets, /api/trends, /api/settings, /api/found, /api/log, /api/export/preview
 *   POST /api/connect?kind=elm|doip|sim&ip=&port=   /api/disconnect  /api/find?ip=  /api/parked
 *   POST /api/scan?kind=quick|full|module|find&module=N   /api/scan/stop
 *   POST /api/record?preset= or ids=    /api/record/pause|continue|stop    /api/record/mark?text=    /api/keep?text=
 *   POST /api/session/rename?id=&name=  /api/session/note?id=&text=        /api/session/delete?id=[&file=]
 *   POST /api/set?key=&value=           /api/export?...  /api/export/write  /api/export/stop  (report/report.h) */
#include "api.h"
#include "platform/platform.h"
#include "diag/diag.h"
#include "report/report.h"

/* the value of one parameter, decoded; 0 if it is not there */
static int query(const char *q, const char *key, char *out, u32 cap)
{
  u32 klen = st_len(key);
  out[0] = 0;
  while (q && *q) {
    if (st_starts(q, key) && q[klen] == '=') {
      u32 n = 0;
      for (q += klen + 1; *q && *q != '&' && n + 1 < cap; q++) {
        if (*q == '%' && st_hexval(q[1]) >= 0 && st_hexval(q[2]) >= 0) { out[n++] = (char)(st_hexval(q[1]) * 16 + st_hexval(q[2])); q += 2; }
        else out[n++] = *q == '+' ? ' ' : *q;
      }
      while (n && ((u8)out[n - 1] & 0xC0) == 0x80 && n + 1 >= cap) n--;      /* cut in the middle of a character */
      out[n] = 0;
      return 1;
    }
    while (*q && *q != '&') q++;
    if (*q) q++;
  }
  return 0;
}

static u32 number(const char *q, const char *key, u32 dflt) { char t[20]; u32 v; return query(q, key, t, sizeof t) && st_parse_u32(t, &v) ? v : dflt; }

static void result(st_buf *b, const char *error)
{
  if (!error) { sb_str(b, "{\"ok\":true}"); return; }
  sb_str(b, "{\"ok\":false,\"error\":"); sb_json(b, error); sb_str(b, "}");
}

static void state_json(st_buf *b)
{
  char t[40];
  pl_lock();
  sb_str(b, "{\"version\":\"" ST_VERSION "\",");
  st_time(t, sizeof t, pl_unix(), 1);
  sb_fmt(b, "\"clock\":\"%s\",\"session\":\"%s\",", t, ses_now());
  vehicle_state_json(b);
  sb_str(b, ",\"recording\":"); rec_state_json(b);
  sb_str(b, ",\"blackbox\":"); event_state_json(b);
  sb_str(b, ",\"export\":"); export_state_json(b);
  sb_str(b, ",\"settings\":"); settings_json(b);
  sb_str(b, "}");
  pl_unlock();
}

/* the last part of this app's own log */
static void log_json(st_buf *b)
{
  char p[300], *text;
  u32 n = 0, from;
  st_fmt(p, sizeof p, "%s\\diag.log", g_data);
  text = pl_read_all(p, &n, 1u << 20);
  from = n > 12000 ? n - 12000 : 0;
  while (text && from && from < n && text[from - 1] != '\n') from++;
  sb_str(b, "{\"text\":"); sb_json(b, text ? text + from : ""); sb_str(b, "}");
  pl_free(text);
}

/* 1: b holds the answer */
static int get(const char *path, const char *q, st_buf *b)
{
  static char ids[700];
  char id[60], file[60];
  if (st_eq(path, "/api/state")) state_json(b);
  else if (st_eq(path, "/api/signals")) { int some = query(q, "ids", ids, sizeof ids); pl_lock(); signals_json(b, some ? ids : 0); pl_unlock(); }
  else if (st_eq(path, "/api/graph")) {
    u32 span = number(q, "span", 60);
    query(q, "ids", ids, sizeof ids);
    pl_lock(); graph_json(b, ids, span < 10 ? 10 : span > 1800 ? 1800 : span); pl_unlock();
  }
  else if (st_eq(path, "/api/modules")) { pl_lock(); modules_json(b); pl_unlock(); }
  else if (st_eq(path, "/api/sessions")) ses_list_json(b);
  else if (st_eq(path, "/api/session")) { query(q, "id", id, sizeof id); if (!ses_valid(id)) return 0; ses_json(b, id); }
  else if (st_eq(path, "/api/item") || st_eq(path, "/api/series")) {
    query(q, "id", id, sizeof id); query(q, "file", file, sizeof file);
    if (!ses_valid(id) || !ses_file_valid(file)) return 0;
    if (st_eq(path, "/api/series")) { query(q, "ids", ids, sizeof ids); rec_read_json(b, id, file, ids, number(q, "from", 0), number(q, "to", 0), number(q, "points", 200)); }
    else {
      char p[400], *text;
      u32 n = 0;
      st_cat(file, sizeof file, ".json");
      ses_path(p, sizeof p, id, file);
      text = pl_read_all(p, &n, 8u << 20);
      if (!text) return 0;
      sb_add(b, text, n);
      pl_free(text);
    }
  }
  else if (st_eq(path, "/api/guide")) { query(q, "code", id, sizeof id); if (st_len(id) != 5) return 0; guide_json(b, id); }
  else if (st_eq(path, "/api/ihu")) ihu_json(b);
  else if (st_eq(path, "/api/sticks")) { sb_str(b, "{\"sticks\":"); sticks_json(b); sb_str(b, "}"); }
  else if (st_eq(path, "/api/presets")) presets_json(b);
  else if (st_eq(path, "/api/trends")) trends_json(b);
  else if (st_eq(path, "/api/settings")) { pl_lock(); settings_json(b); pl_unlock(); }
  else if (st_eq(path, "/api/found")) { pl_lock(); found_json(b); pl_unlock(); }
  else if (st_eq(path, "/api/check")) { pl_lock(); check_json(b); pl_unlock(); }
  else if (st_eq(path, "/api/log")) log_json(b);
  else if (st_eq(path, "/api/export/preview")) export_preview_json(b);
  else return 0;
  return 1;
}

static const char *session_of(const char *q, char *id, u32 cap) { query(q, "id", id, cap); return ses_valid(id) ? 0 : "There is no such session."; }

/* 0: done, or why not; *known 0: no such address */
static const char *post(const char *path, const char *q, int *known)
{
  static char text[1200];
  char a[60], b[80];
  const char *e;
  *known = 1;
  if (st_eq(path, "/api/connect")) {
    query(q, "kind", a, sizeof a); query(q, "ip", b, sizeof b);
    return vehicle_connect(st_eq(a, "elm") ? LINK_ELM : st_eq(a, "doip") ? LINK_DOIP : st_eq(a, "sim") ? LINK_SIM : 0, b, number(q, "port", 0));
  }
  if (st_eq(path, "/api/disconnect")) { vehicle_disconnect(); return 0; }
  if (st_eq(path, "/api/find")) { query(q, "ip", b, sizeof b); return vehicle_find(b); }
  if (st_eq(path, "/api/check")) return vehicle_check(0, 0);
  if (st_eq(path, "/api/check/save")) { query(q, "stick", a, sizeof a); return vehicle_check(a, (int)number(q, "files", 0)); }
  if (st_eq(path, "/api/parked")) { pl_lock(); V.parked = 1; pl_unlock(); return 0; }
  if (st_eq(path, "/api/scan")) {
    query(q, "kind", a, sizeof a);
    return vehicle_scan(st_eq(a, "full") ? SCAN_FULL : st_eq(a, "module") ? SCAN_ONE : st_eq(a, "find") ? SCAN_FIND : SCAN_QUICK, number(q, "module", 0xFFFF));
  }
  if (st_eq(path, "/api/scan/stop")) { vehicle_scan_stop(); return 0; }
  if (st_eq(path, "/api/record")) { query(q, "preset", a, sizeof a); query(q, "ids", text, sizeof text); return rec_start(a, text); }
  if (st_eq(path, "/api/record/pause")) return rec_pause(1);
  if (st_eq(path, "/api/record/continue")) return rec_pause(0);
  if (st_eq(path, "/api/record/stop")) return rec_stop("");
  if (st_eq(path, "/api/record/mark")) { query(q, "text", text, sizeof text); return rec_mark(text); }
  if (st_eq(path, "/api/keep")) {
    if (V.phase != V_ON) return "Connect to the vehicle first.";
    query(q, "text", text, 150);
    event_trigger("marker", text[0] ? text : "Kept by hand");
    return 0;
  }
  if (st_eq(path, "/api/session/rename")) { if ((e = session_of(q, a, sizeof a)) != 0) return e; query(q, "name", b, sizeof b); return ses_rename(a, b); }
  if (st_eq(path, "/api/session/note")) { if ((e = session_of(q, a, sizeof a)) != 0) return e; query(q, "text", text, sizeof text); return ses_note(a, text); }
  if (st_eq(path, "/api/session/delete")) {
    if ((e = session_of(q, a, sizeof a)) != 0) return e;
    if (query(q, "file", b, sizeof b) && !ses_file_valid(b)) return "There is no such file.";
    return ses_delete(a, b[0] ? b : 0);
  }
  if (st_eq(path, "/api/set")) { query(q, "key", a, sizeof a); query(q, "value", text, sizeof text); return settings_set(a, text); }
  if (st_eq(path, "/api/export")) return export_start(q, query);
  if (st_eq(path, "/api/export/write")) { query(q, "stick", a, sizeof a); return export_write_to(a); }
  if (st_eq(path, "/api/export/stop")) { export_stop(); return 0; }
  *known = 0;
  return "Unknown address.";
}

static void handle(int s)
{
  static char req[4096];
  char head[200], *path, *q, *end;
  u32 n = 0;
  st_buf out;
  int is_post, status = 200, known = 1;
  for (;;) {                                           /* up to the end of the headers; nothing here has a body */
    int r = pl_recv(s, req + n, (u32)(sizeof req - 1 - n), 5000);
    if (r <= 0) return;
    n += (u32)r;
    req[n] = 0;
    if (st_find(req, "\r\n\r\n")) break;
    if (n >= sizeof req - 1) return;
  }
  is_post = st_starts(req, "POST ");
  if (!is_post && !st_starts(req, "GET ")) return;
  path = req + (is_post ? 5 : 4);
  for (end = path; *end && *end != ' ' && *end != '\r' && *end != '\n'; end++) {}
  *end = 0;
  for (q = path; *q && *q != '?'; q++) {}
  if (*q) *q++ = 0;
  sb_init(&out);
  if (is_post) { const char *e = post(path, q, &known); result(&out, e); if (!known) status = 404; }
  else if (!get(path, q, &out)) { sb_free(&out); sb_init(&out); status = 404; result(&out, "There is nothing at that address."); }
  if (out.failed) { sb_free(&out); sb_init(&out); status = 500; result(&out, "Not enough memory."); }
  n = (u32)st_fmt(head, sizeof head, "HTTP/1.1 %d %s\r\nContent-Type: application/json; charset=utf-8\r\nContent-Length: %u\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", status, status == 200 ? "OK" : "Error", out.len);
  if (pl_send(s, head, n) == 0 && out.len) pl_send(s, out.p, out.len);
  sb_free(&out);
}

int api_serve(u16 port)
{
  int ls = pl_listen_loopback(port);
  if (ls < 0) { pl_log("cannot listen on 127.0.0.1:%u", (u32)port); return -1; }
  pl_log("listening on 127.0.0.1:%u", (u32)port);
  for (;;) {
    int s = pl_accept(ls, 1000);
    ihu_starts();
    if (s == -2) continue;
    if (s < 0) { pl_sleep(200); continue; }
    handle(s);
    pl_closesock(s);
  }
}
