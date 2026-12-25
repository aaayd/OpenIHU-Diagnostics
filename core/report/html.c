/* html.c - the report as one HTML file: no scripts, nothing from outside, light and dark, printable. */
#include "report/report.h"

static void esc(st_buf *b, const char *s)
{
  for (; *s; s++) {
    if (*s == '&') sb_str(b, "&amp;"); else if (*s == '<') sb_str(b, "&lt;"); else if (*s == '>') sb_str(b, "&gt;"); else if (*s == '"') sb_str(b, "&quot;");
    else if ((u8)*s >= 32 || *s == '\n') sb_add(b, s, 1);
  }
}

static void h_begin(doc *d, const char *title, const char *sub, int sim)
{
  sb_str(&d->b, "<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>");
  if (sim) sb_str(&d->b, "SIMULATED - ");
  esc(&d->b, title);
  sb_str(&d->b, "</title><style>:root{color-scheme:light dark;--bg:#fff;--ink:#1b1c1f;--dim:#5b5f66;--line:#dcdee3;--soft:#f4f5f7;--data:#257de0;--warn:#7a4a00;--warnbg:#fff3dc}"
    "@media(prefers-color-scheme:dark){:root{--bg:#191919;--ink:#ececec;--dim:#a9acb2;--line:#3a3b3f;--soft:#232427;--data:#338ced;--warn:#ffd48a;--warnbg:#3a2c12}}"
    "body{font:15px/1.5 system-ui,Segoe UI,Roboto,Arial,sans-serif;background:var(--bg);color:var(--ink);max-width:860px;margin:0 auto;padding:24px 16px}"
    "h1{font-size:28px;line-height:1.2;margin:0 0 4px}h2{font-size:21px;margin:36px 0 8px;padding-top:12px;border-top:1px solid var(--line)}h3{font-size:17px;margin:24px 0 6px}h4{font-size:15px;margin:20px 0 4px}"
    "p{margin:6px 0;overflow-wrap:anywhere}.s{color:var(--dim);font-size:13px}.w{background:var(--warnbg);color:var(--warn);padding:10px 12px;border-radius:8px;font-weight:600}"
    ".t{overflow-x:auto;margin:10px 0}table{border-collapse:collapse;width:100%;font-size:14px}td,th{text-align:left;vertical-align:top;padding:6px 10px 6px 0;border-bottom:1px solid var(--line);overflow-wrap:anywhere;font-variant-numeric:tabular-nums}th{color:var(--dim);font-weight:600}"
    "figure{margin:16px 0;break-inside:avoid}figcaption{font-size:14px;font-weight:600}figcaption span{color:var(--dim);font-weight:400}svg{display:block;width:100%;height:auto}svg text{fill:var(--dim);font-size:11px;font-family:inherit}"
    ".g{stroke:var(--line);stroke-width:1}.l{fill:none;stroke:var(--data);stroke-width:2;stroke-linejoin:round;stroke-linecap:round}.m{stroke:var(--dim);stroke-width:1;stroke-dasharray:3 3}"
    "@media print{body{padding:0}h2,h3,h4{break-after:avoid}}</style></head><body>\n<h1>");
  esc(&d->b, title); sb_str(&d->b, "</h1><p class=\"s\">"); esc(&d->b, sub); sb_str(&d->b, "</p>\n");
}

static void h_head(doc *d, int level, const char *t) { sb_fmt(&d->b, "<h%d>", level + 1); esc(&d->b, t); sb_fmt(&d->b, "</h%d>\n", level + 1); }
static void h_para(doc *d, int style, const char *t) { sb_str(&d->b, style == P_WARN ? "<p class=\"w\">" : style == P_SMALL ? "<p class=\"s\">" : "<p>"); esc(&d->b, t); sb_str(&d->b, "</p>\n"); }

static void h_row(doc *d, const char *const *c, const u8 *w, u32 n, int header)
{
  u32 i;
  if (!d->own) { sb_str(&d->b, "<div class=\"t\"><table>"); d->own = d; }
  sb_str(&d->b, "<tr>");
  for (i = 0; i < n; i++) {
    sb_fmt(&d->b, header ? "<th style=\"width:%u%%\">" : "<td style=\"width:%u%%\">", (u32)w[i]);
    esc(&d->b, c[i]);
    sb_str(&d->b, header ? "</th>" : "</td>");
  }
  sb_str(&d->b, "</tr>\n");
}
static void h_endtable(doc *d) { if (d->own) sb_str(&d->b, "</table></div>\n"); d->own = 0; }

static void h_chart(doc *d, const char *name, const char *unit, js_node *pts, js_node *marks, u32 len)
{
  js_node *k;
  double lo = 0, hi = 0, v, span;
  int first = 1, i;
  char t[40];
  if (!len) len = 1;
  for (k = pts ? pts->child : 0; k; k = k->next) { if (!k->child || !k->child->next) continue; v = st_atof(k->child->next->str); if (first || v < lo) lo = v; if (first || v > hi) hi = v; first = 0; }
  span = hi - lo;
  if (span < 0.001) { span = 1; lo -= 0.5; hi += 0.5; }
  sb_str(&d->b, "<figure><figcaption>"); esc(&d->b, name); sb_str(&d->b, " <span>"); esc(&d->b, unit); sb_str(&d->b, "</span></figcaption><svg viewBox=\"0 0 720 150\" role=\"img\" aria-label=\"");
  esc(&d->b, name); sb_str(&d->b, " over time\">");
  for (i = 0; i <= 2; i++) {
    double y = 10 + i * 57.5;
    sb_str(&d->b, "<line class=\"g\" x1=\"56\" x2=\"712\" y1=\""); sb_real(&d->b, y, 1); sb_str(&d->b, "\" y2=\""); sb_real(&d->b, y, 1); sb_str(&d->b, "\"/><text text-anchor=\"end\" x=\"50\" y=\""); sb_real(&d->b, y + 4, 1); sb_str(&d->b, "\">");
    st_real(t, sizeof t, hi - span * i / 2, span < 5 ? 2 : span < 50 ? 1 : 0); sb_str(&d->b, t); sb_str(&d->b, "</text>");
  }
  for (k = marks ? marks->child : 0; k; k = k->next) if (k->child && k->child->next) {
    double x = 56 + 656.0 * k->child->num / len;
    sb_str(&d->b, "<line class=\"m\" y1=\"10\" y2=\"125\" x1=\""); sb_real(&d->b, x, 1); sb_str(&d->b, "\" x2=\""); sb_real(&d->b, x, 1); sb_str(&d->b, "\"><title>"); esc(&d->b, k->child->next->str); sb_str(&d->b, "</title></line>");
  }
  sb_str(&d->b, "<path class=\"l\" d=\"");
  for (first = 1, k = pts ? pts->child : 0; k; k = k->next) if (k->child && k->child->next) {
    sb_str(&d->b, first ? "M" : "L"); first = 0;
    sb_real(&d->b, 56 + 656.0 * k->child->num / len, 1); sb_str(&d->b, " "); sb_real(&d->b, 125 - 115 * (st_atof(k->child->next->str) - lo) / span, 1);
  }
  sb_str(&d->b, "\"/>");
  for (i = 0; i <= 4; i++) { sb_fmt(&d->b, "<text text-anchor=\"%s\" y=\"143\" x=\"%u\">", i == 0 ? "start" : i == 4 ? "end" : "middle", 56u + 164u * (u32)i); sb_real(&d->b, len / 4000.0 * i, len < 40000 ? 1 : 0); sb_str(&d->b, " s</text>"); }
  sb_str(&d->b, "</svg></figure>\n");
}

static void h_end(doc *d) { sb_str(&d->b, "</body></html>\n"); }
void html_doc(doc *d) { memset(d, 0, sizeof *d); sb_init(&d->b); d->begin = h_begin; d->head = h_head; d->para = h_para; d->row = h_row; d->endtable = h_endtable; d->chart = h_chart; d->end = h_end; }

/* ---- plain text ------------------------------------------------------------------------------------- */

#define WIDTH 100u
static void wrap(st_buf *b, const char *t)
{
  u32 col = 0;
  while (*t) {
    u32 n = 0;
    while (t[n] && t[n] != ' ' && t[n] != '\n') n++;
    if (col && col + 1 + n > WIDTH) { sb_str(b, "\r\n"); col = 0; }
    if (col) { sb_str(b, " "); col++; }
    sb_add(b, t, n); col += n; t += n;
    if (*t == '\n') { sb_str(b, "\r\n"); col = 0; }
    if (*t) t++;
  }
  sb_str(b, "\r\n");
}
static void x_begin(doc *d, const char *title, const char *sub, int sim) { (void)sim; wrap(&d->b, title); wrap(&d->b, sub); sb_str(&d->b, "\r\n"); }
static void x_head(doc *d, int level, const char *t)
{
  u32 i, n = 0;
  const char *c;
  for (c = t; *c; c++) n += ((u8)*c & 0xC0) != 0x80;
  sb_str(&d->b, "\r\n"); sb_str(&d->b, t); sb_str(&d->b, "\r\n");
  for (i = 0; i < n && i < WIDTH && level < 3; i++) sb_str(&d->b, level == 1 ? "=" : "-");
  if (level < 3) sb_str(&d->b, "\r\n");
}
static void x_para(doc *d, int style, const char *t) { if (style == P_WARN) sb_str(&d->b, "!! "); wrap(&d->b, t); }
static void x_row(doc *d, const char *const *c, const u8 *w, u32 n, int header)
{
  const char *p[8];
  u32 i, left = 1;
  (void)header;
  for (i = 0; i < n && i < 8; i++) p[i] = c[i];
  while (left) {                                       /* cells run over several lines */
    left = 0;
    for (i = 0; i < n && i < 8; i++) {
      u32 room = w[i] * WIDTH / 100u - 1, bytes = 0, chars = 0, cut = 0, k;
      while (p[i][bytes] && p[i][bytes] != '\n' && chars < room) { if (p[i][bytes] == ' ') cut = bytes; bytes++; while (((u8)p[i][bytes] & 0xC0) == 0x80) bytes++; chars++; }
      if (p[i][bytes] && p[i][bytes] != ' ' && cut) { for (k = cut, chars = 0; k; k--) chars += ((u8)p[i][k - 1] & 0xC0) != 0x80; bytes = cut; }
      sb_add(&d->b, p[i], bytes);
      p[i] += bytes;
      while (*p[i] == ' ' || *p[i] == '\n') p[i]++;
      if (*p[i]) left = 1;
      if (i + 1 < n) for (; chars < room + 1; chars++) sb_str(&d->b, " ");
    }
    sb_str(&d->b, "\r\n");
  }
}
static void x_endtable(doc *d) { sb_str(&d->b, "\r\n"); }
static void x_chart(doc *d, const char *name, const char *unit, js_node *s, js_node *m, u32 len) { (void)d; (void)name; (void)unit; (void)s; (void)m; (void)len; }      /* the table above has the figures */
static void x_end(doc *d) { sb_str(&d->b, "\r\n"); }
void text_doc(doc *d) { memset(d, 0, sizeof *d); sb_init(&d->b); d->begin = x_begin; d->head = x_head; d->para = x_para; d->row = x_row; d->endtable = x_endtable; d->chart = x_chart; d->end = x_end; }
