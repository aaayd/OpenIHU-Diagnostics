/* report.h - what leaves the unit: the report and the files of an export. */
#pragma once
#include "util/util.h"

/* A report is written once (content.c) and drawn by three writers: HTML, PDF and plain text. So they always say the same. */
enum { P_TEXT, P_SMALL, P_WARN };
typedef struct doc doc;
struct doc {
  void (*begin)(doc *d, const char *title, const char *sub, int simulated);
  void (*head)(doc *d, int level, const char *text);
  void (*para)(doc *d, int style, const char *text);
  void (*row)(doc *d, const char *const *cell, const u8 *width, u32 n, int header);      /* width: percent, together 100 */
  void (*endtable)(doc *d);
  void (*chart)(doc *d, const char *name, const char *unit, js_node *series, js_node *marks, u32 length_ms);
  void (*end)(doc *d);
  st_buf b;
  void *own;
};
void html_doc(doc *d);
void text_doc(doc *d);
void pdf_doc(doc *d);

typedef struct {
  char session[40], scan[24], before_session[40], before_scan[24];
  int recordings, events, notes, ihu, logs;            /* what goes in */
  int html, pdf, txt, csv, json, zip;                  /* as what */
  int hide_vin, hide_serial, hide_odo;                 /* what is taken out */
} export_what;

typedef struct { js_node *info, *notes, *items, *scan, *before, *ihu; const export_what *w; const char *created; } report_src;
void report_write(doc *d, const report_src *s);
const char *ident_shown(const report_src *s, js_node *ident);      /* an identification as it may be shown */

/* ---- the export: a thread of its own (export.c) -------------------------------------------------- */
void export_init(void);
const char *export_start(const char *q, int (*query)(const char *q, const char *key, char *out, u32 cap));
const char *export_write_to(const char *stick);
void export_stop(void);
void export_state_json(st_buf *b);
void export_preview_json(st_buf *b);

/* zip.c: files stored without compression */
typedef struct { void *f; st_buf dir; u32 at, n; int bad; } zip_out;
int zip_begin(zip_out *z, const char *path);
void zip_add(zip_out *z, const char *name, const char *path);
int zip_finish(zip_out *z);
