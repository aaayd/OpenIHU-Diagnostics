/* pdf.c - the report as a PDF: A4, the reader's own Helvetica, text that can be selected, charts as lines. */
#include "report/report.h"
#include "platform/platform.h"

#define PW 595.0
#define PH 842.0
#define LEFT 48.0
#define RIGHT 547.0
#define TOP 792.0
#define BOTTOM 56.0
typedef struct { st_buf page; u32 obj[400], pages; double y; int in_table; char foot[160]; u32 kid[300]; int sim; } pdf;      /* obj: where each object starts */

static const u16 W[95] = { 278,278,355,556,556,889,667,191,333,333,389,584,278,333,278,278,556,556,556,556,556,556,556,556,556,556,278,278,584,584,584,556,
  1015,667,667,722,722,667,611,778,722,278,500,667,556,833,722,778,667,778,722,667,611,722,667,944,667,667,611,278,278,278,469,556,
  333,556,556,500,556,556,278,556,556,222,222,500,222,833,556,556,556,556,333,500,278,556,500,722,500,500,500,334,260,334,584 };

/* one character as the PDF's Latin encoding has it; *s moves on */
static u8 next(const char **s)
{
  u32 c = (u8)**s, n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  (*s)++;
  if (!n) return (u8)(c < 32 ? ' ' : c < 127 ? c : '?');
  c &= 0x3Fu >> n;
  while (n-- && ((u8)**s & 0xC0) == 0x80) c = c << 6 | ((u8)*(*s)++ & 0x3F);
  if (c == 0x2019 || c == 0x2018) return '\'';
  if (c == 0x2013 || c == 0x2014) return '-';
  return (u8)(c >= 0xA0 && c < 0x100 ? c : '?');
}

static double width(const char *s, u32 bytes, double size, int bold)
{
  const char *e = s + bytes;
  double w = 0;
  while (s < e && *s) { u8 c = next(&s); w += c >= 32 && c < 127 ? W[c - 32] : 556; }
  return w * size / 1000 * (bold ? 1.08 : 1);
}

static void at(st_buf *b, double x, double y) { sb_real(b, x, 1); sb_str(b, " "); sb_real(b, y, 1); }

static void put(pdf *p, double x, double y, double size, int bold, const char *ink, const char *s, u32 bytes)
{
  const char *e = s + bytes;
  sb_fmt(&p->page, "BT %s rg /F%d ", ink, bold ? 2 : 1); sb_real(&p->page, size, 1); sb_str(&p->page, " Tf "); at(&p->page, x, y); sb_str(&p->page, " Td (");
  while (s < e && *s) { u8 c = next(&s); if (c == '(' || c == ')' || c == '\\') sb_str(&p->page, "\\"); sb_add(&p->page, &c, 1); }
  sb_str(&p->page, ") Tj ET\n");
}

#define INK "0.1 0.1 0.12"
#define DIM "0.36 0.37 0.4"

/* how many bytes of s fit on a line; at a space if there is one */
static u32 fit(const char *s, double room, double size, int bold)
{
  u32 n = 0, cut = 0;
  double w = 0;
  while (s[n] && s[n] != '\n') {
    const char *q = s + n;
    u8 c = next(&q);
    w += (c >= 32 && c < 127 ? W[c - 32] : 556) * size / 1000 * (bold ? 1.08 : 1);
    if (w > room) return cut ? cut : n ? n : (u32)(q - s);
    if (s[n] == ' ') cut = n;
    n = (u32)(q - s);
  }
  return n;
}

static u32 object(doc *d, pdf *p, u32 n) { p->obj[n] = d->b.len; sb_fmt(&d->b, "%u 0 obj\n", n); return n; }

static void flush_page(doc *d)
{
  pdf *p = d->own;
  u32 n = 5 + p->pages * 2;
  char t[200];
  if (n + 1 >= 400) { d->b.failed = 1; return; }
  st_fmt(t, sizeof t, "%s%s", p->sim ? "SIMULATED DATA - " : "", p->foot);
  put(p, LEFT, 32, 8, p->sim, DIM, t, st_len(t));
  st_fmt(t, sizeof t, "Page %u", p->pages + 1);
  put(p, RIGHT - 34, 32, 8, 0, DIM, t, st_len(t));
  object(d, p, n);
  sb_fmt(&d->b, "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /F1 3 0 R /F2 4 0 R >> >> /Contents %u 0 R >>\nendobj\n", n + 1);
  object(d, p, n + 1);
  sb_fmt(&d->b, "<< /Length %u >>\nstream\n", p->page.len);
  sb_add(&d->b, p->page.p, p->page.len);
  sb_str(&d->b, "\nendstream\nendobj\n");
  if (p->page.failed) d->b.failed = 1;
  p->page.len = 0;
  p->pages++;
  p->y = TOP;
}

static void need(doc *d, double h) { pdf *p = d->own; if (p->y - h < BOTTOM && p->y < TOP) flush_page(d); }

static void lines(doc *d, const char *t, double size, int bold, const char *ink)
{
  pdf *p = d->own;
  while (*t) {
    u32 n = fit(t, RIGHT - LEFT, size, bold);
    need(d, size * 1.35);
    p->y -= size * 1.35;
    put(p, LEFT, p->y, size, bold, ink, t, n);
    t += n;
    while (*t == ' ' || *t == '\n') t++;
  }
}

static void p_begin(doc *d, const char *title, const char *sub, int sim)
{
  pdf *p = pl_alloc(sizeof *p);
  d->own = p;
  if (!p) { d->b.failed = 1; return; }
  sb_init(&p->page);
  p->y = TOP; p->sim = sim;
  st_copy(p->foot, sizeof p->foot, title);
  sb_str(&d->b, "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
  lines(d, title, 20, 1, INK);
  p->y -= 2;
  lines(d, sub, 9, 0, DIM);
  p->y -= 8;
}

static void p_head(doc *d, int level, const char *t)
{
  pdf *p = d->own;
  if (!p) return;
  need(d, level == 1 ? 80 : 60);                       /* never alone at the bottom */
  if (p->y < TOP) p->y -= level == 1 ? 16 : 9;
  lines(d, t, level == 1 ? 14 : level == 2 ? 11.5 : 10.5, 1, INK);
  p->y -= 3;
}

static void p_para(doc *d, int style, const char *t) { pdf *p = d->own; if (!p) return; lines(d, t, style == P_SMALL ? 8.5 : 9.5, style == P_WARN, style == P_SMALL ? DIM : style == P_WARN ? "0.6 0.2 0" : INK); p->y -= 3; }

static void p_row(doc *d, const char *const *c, const u8 *w, u32 n, int header)
{
  pdf *p = d->own;
  double size = 8.5, x, y;
  u32 i, most = 1;
  if (!p) return;
  for (i = 0; i < n; i++) {
    const char *t = c[i];
    u32 k = 0;
    while (*t && k < 60) { u32 m = fit(t, w[i] * (RIGHT - LEFT) / 100 - 6, size, header); t += m; while (*t == ' ' || *t == '\n') t++; k++; }
    if (k > most) most = k;
  }
  need(d, most * 11.5 + 4);
  for (i = 0, x = LEFT; i < n; x += w[i] * (RIGHT - LEFT) / 100, i++) {
    const char *t = c[i];
    u32 k = 0;
    for (y = p->y - 10; *t && k < 60; y -= 11.5, k++) { u32 m = fit(t, w[i] * (RIGHT - LEFT) / 100 - 6, size, header); put(p, x, y, size, header, header || (!i && n == 2) ? DIM : INK, t, m); t += m; while (*t == ' ' || *t == '\n') t++; }
  }
  p->y -= most * 11.5 + 4;
  sb_str(&p->page, "0.86 0.87 0.89 RG 0.5 w "); at(&p->page, LEFT, p->y); sb_str(&p->page, " m "); at(&p->page, RIGHT, p->y); sb_str(&p->page, " l S\n");
}
static void p_endtable(doc *d) { pdf *p = d->own; if (p) p->y -= 6; }

static void p_chart(doc *d, const char *name, const char *unit, js_node *pts, js_node *marks, u32 len)
{
  pdf *p = d->own;
  js_node *k;
  double lo = 0, hi = 0, v, span, y0, x0 = LEFT + 44, wide = RIGHT - LEFT - 44, high = 80;
  int first = 1, i;
  char t[160];
  if (!p) return;
  if (!len) len = 1;
  for (k = pts ? pts->child : 0; k; k = k->next) { if (!k->child || !k->child->next) continue; v = st_atof(k->child->next->str); if (first || v < lo) lo = v; if (first || v > hi) hi = v; first = 0; }
  span = hi - lo;
  if (span < 0.001) { span = 1; lo -= 0.5; hi += 0.5; }
  need(d, high + 40);
  st_fmt(t, sizeof t, "%s%s%s", name, unit[0] ? ", " : "", unit);
  p->y -= 12;
  put(p, LEFT, p->y, 9, 1, INK, t, st_len(t));
  y0 = p->y - 8 - high;
  for (i = 0; i <= 2; i++) {
    double y = y0 + high * i / 2;
    sb_str(&p->page, "0.86 0.87 0.89 RG 0.5 w "); at(&p->page, x0, y); sb_str(&p->page, " m "); at(&p->page, x0 + wide, y); sb_str(&p->page, " l S\n");
    st_real(t, sizeof t, lo + span * i / 2, span < 5 ? 2 : span < 50 ? 1 : 0);
    put(p, x0 - 5 - width(t, st_len(t), 7.5, 0), y - 2.5, 7.5, 0, DIM, t, st_len(t));
  }
  for (k = marks ? marks->child : 0; k; k = k->next) if (k->child && k->child->next) {
    double x = x0 + wide * k->child->num / len;
    sb_str(&p->page, "0.5 0.5 0.55 RG 0.5 w [2 2] 0 d "); at(&p->page, x, y0); sb_str(&p->page, " m "); at(&p->page, x, y0 + high); sb_str(&p->page, " l S [] 0 d\n");
  }
  sb_str(&p->page, "0.145 0.49 0.878 RG 1.4 w 1 j 1 J ");
  for (first = 1, k = pts ? pts->child : 0; k; k = k->next) if (k->child && k->child->next) {
    at(&p->page, x0 + wide * k->child->num / len, y0 + high * (st_atof(k->child->next->str) - lo) / span);
    sb_str(&p->page, first ? " m " : " l "); first = 0;
  }
  sb_str(&p->page, "S\n");
  for (i = 0; i <= 2; i++) {
    double x = x0 + wide * i / 2, tw;
    st_real(t, sizeof t, len / 2000.0 * i, len < 40000 ? 1 : 0); st_cat(t, sizeof t, " s");
    tw = width(t, st_len(t), 7.5, 0);
    put(p, x - tw * i / 2, y0 - 10, 7.5, 0, DIM, t, st_len(t));
  }
  p->y = y0 - 16;
}

static void p_end(doc *d)
{
  pdf *p = d->own;
  u32 i, n, xref;
  if (!p) return;
  flush_page(d);
  object(d, p, 1); sb_str(&d->b, "<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
  object(d, p, 2); sb_fmt(&d->b, "<< /Type /Pages /Count %u /Kids [", p->pages);
  for (i = 0; i < p->pages; i++) sb_fmt(&d->b, "%u 0 R ", 5 + i * 2);
  sb_str(&d->b, "] >>\nendobj\n");
  object(d, p, 3); sb_str(&d->b, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>\nendobj\n");
  object(d, p, 4); sb_str(&d->b, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>\nendobj\n");
  n = 5 + p->pages * 2;
  xref = d->b.len;
  sb_fmt(&d->b, "xref\n0 %u\n0000000000 65535 f \n", n);
  for (i = 1; i < n; i++) sb_fmt(&d->b, "%010u 00000 n \n", p->obj[i]);
  sb_fmt(&d->b, "trailer\n<< /Size %u /Root 1 0 R >>\nstartxref\n%u\n%%%%EOF\n", n, xref);
  sb_free(&p->page);
  pl_free(p);
  d->own = 0;
}

void pdf_doc(doc *d) { memset(d, 0, sizeof *d); sb_init(&d->b); d->begin = p_begin; d->head = p_head; d->para = p_para; d->row = p_row; d->endtable = p_endtable; d->chart = p_chart; d->end = p_end; }
