/* diag.h - what the parts of the diagnostics share. All of it is read and written under pl_lock(). */
#pragma once
#include "util/util.h"
#include "diag/signals.h"
#include "link/link.h"

#define APP_NAME "OpenIHU Diagnostics"
#define SCHEMA 1u                                      /* of the files sessions and exports are made of */

/* ---- modules -------------------------------------------------------------------- */
enum { M_UNKNOWN, M_WAITING, M_BUSY, M_OK, M_SILENT, M_UNROUTED, M_UNREACHED, M_REFUSED, M_ERROR, M_SKIPPED };
typedef struct { const char *code, *name, *what; u16 address; const char *basis; int main; } mod_def;     /* basis: how the address is known; main: also in a quick scan */
extern const mod_def MOD[];
extern const u32 MODS;
#define MODS_MAX 48
#define IDENTS_MAX 16
typedef struct { char label[44], value[120]; u8 secret; } ident;      /* secret: may identify the vehicle; left out when redacting */
typedef struct {
  char code[12], name[52];
  const char *what, *basis;
  u32 address;
  int state;
  u32 rtt, dtcs, checked;                              /* round trip in ms; codes at the last scan; unix time of it, 0: not scanned */
  u8 pids[32];                                         /* bitmap of the live parameters it offers */
  ident id[IDENTS_MAX];
  u32 ids;
} module;

/* ---- the vehicle ---------------------------------------------------------------- */
enum { V_OFF, V_CONNECTING, V_ON, V_LOST, V_ASLEEP };
enum { SCAN_NONE, SCAN_QUICK, SCAN_FULL, SCAN_ONE, SCAN_FIND };
typedef struct {
  int phase, kind;
  char message[260];                                   /* why it is not connected, or what happened */
  u32 ip; u16 port;
  char vin[18];
  double odo;                                          /* km, below 0: not known */
  module mod[MODS_MAX];
  u32 mods;
  u32 obd;                                             /* the first so many answer the legislated OBD requests; the rest have an address of their own */
  u32 by_address_ok, by_address_silent;                /* how asking modules by their address goes on this vehicle */
  int engine;                                          /* index of the module that live values come from, -1 */
  reading now[SIGS_MAX];
  int scan, scan_stop;                                 /* SCAN_...: running */
  u32 scan_done, scan_total;
  char scan_at[64];
  u32 scan_ms;
  int scan_last;                                       /* 1: the last scan was finished, 2: stopped, 3: the link was lost */
  char last_scan[80];                                  /* "session/scan-01" */
  int last_kind; u32 last_faults, last_active, last_unix;      /* of the last quick or full scan: different codes */
  u32 idle_since;                                      /* ticks since when the engine is off or silent, 0: running */
  int parked;                                          /* the user said so */
} vehicle;
extern vehicle V;

void vehicle_start(void);                              /* starts the vehicle thread */
const char *vehicle_connect(int kind, const char *ip, u32 port);      /* 0, or why not */
const char *vehicle_find(const char *ip);              /* starts the search for a DoIP gateway; ip: asked as well, may be "" */
void vehicle_disconnect(void);
const char *vehicle_scan(int kind, u32 mod);
void vehicle_scan_stop(void);
void vehicle_want(u32 sig);                            /* the screen shows this value: read it for the next ten seconds */
int vehicle_simulated(void);
int by_address(const module *m);                       /* asked by its own address, with UDS */
int modules_reachable(void);                           /* 0: this link cannot do it, or none of them ever answered */
int vehicle_offers(u32 sig);                           /* 1 yes, 0 no, -1 not known (not connected) */
int sig_state(u32 sig);                                /* Q_... with the age taken into account */
int drive_lock(char *why, u32 cap);                    /* 1: the vehicle moves, or may */
void vehicle_state_json(st_buf *b);
void modules_json(st_buf *b);
void signals_json(st_buf *b, const char *only);        /* only: ids separated by commas, 0: all */
void graph_json(st_buf *b, const char *ids, u32 span_s);
void found_json(st_buf *b);
const char *vehicle_check(const char *stick, int files);      /* stick 0: starts the check; else writes its result there */
void check_run(void);                                  /* check.c, on the vehicle thread */
void check_save(const char *stick, int files);
void check_begin(void);
int check_done(void);
void check_json(st_buf *b);

/* for scan.c, on the vehicle thread */
int ask(u32 to, const u8 *req, u32 n, lk_answers *a);
int ask_live(module *m, u8 pid, u8 *out, u32 cap, u32 *len);      /* the data bytes of a live parameter */
void poll_once(void);                                  /* one live value, so that a recording goes on during a scan */
int read_ident(module *m);
int module_add(const char *code, const char *name, const char *what, const char *basis, u32 address);

/* ---- samples: the rolling memory behind graphs and the black box ------------------------- */
typedef struct { u32 ms; float v; u8 sig, q; } sample;
#define RING 16384u
extern sample g_ring[RING];
extern u32 g_ring_n;                                   /* how many were ever written; the newest is at (g_ring_n - 1) % RING */

/* ---- scans (scan.c) -------------------------------------------------------------------- */
void scan_run(int kind, u32 mod);                      /* on the vehicle thread */
void scan_find(void);                                  /* DoIP: which addresses the gateway knows */
int dtc_load(const char *path);                        /* content\dtc.tsv; how many */
const char *dtc_title(const char *code, char *out, u32 cap);      /* 0: not in the list */
int dtc_standard(const char *code);                    /* 1: a code whose meaning is the same for every make */
const char *ftb_text(u32 ftb);                         /* failure type byte; 0: reserved or up to the maker */
const char *dtc_dataset(void);

/* ---- sessions (sessions.c) ---------------------------------------------------------------- */
void ses_init(void);                                   /* also closes what a power cut left open */
const char *ses_now(void);                             /* id of the open session, "" */
int ses_open(void);                                    /* makes sure there is one */
void ses_close(void);
void ses_vehicle(void);                                /* the vehicle is known now */
void ses_path(char *out, u32 cap, const char *id, const char *file);
int ses_valid(const char *id);                         /* the id of a session that is there; nothing else gets into a path */
int ses_file_valid(const char *file);
u32 ses_next(const char *id, const char *kind);        /* the next free number of scan-NN, rec-NN, event-NN */
void ses_list_json(st_buf *b);
void ses_json(st_buf *b, const char *id);
const char *ses_rename(const char *id, const char *name);
const char *ses_note(const char *id, const char *text);
const char *ses_delete(const char *id, const char *file);      /* file 0: all of it */
double ses_used_mb(void);

/* ---- recordings, black box, trends (record.c, trends.c) ---------------------------------------- */
const char *rec_start(const char *preset, const char *ids);
const char *rec_pause(int on);
const char *rec_mark(const char *text);
const char *rec_stop(const char *why);
int rec_wants(u32 sig);
void rec_sample(u32 sig, double v, int q);
void rec_tick(void);                                   /* on the vehicle thread, now and then */
void rec_state_json(st_buf *b);
int rec_on(void);
void rec_read_json(st_buf *b, const char *session, const char *file, const char *ids, u32 from_ms, u32 to_ms, u32 points);
void presets_json(st_buf *b);
void event_trigger(const char *kind, const char *text);      /* keeps what was read before and after this moment */
void event_end(void);                                  /* writes what is pending now */
void event_state_json(st_buf *b);
/* every line of a recording: sig -1 with a text is a marker, "" a value that was not there. ms: since its start */
typedef void (*rec_fn)(void *ctx, u32 ms, int sig, int has, double v, const char *text);
int rec_each(const char *session, const char *file, rec_fn fn, void *ctx);      /* the signals are numbered as in SIG */
void trend_sample(u32 sig, double v);
void trend_end(void);
void trends_json(st_buf *b);

/* ---- settings (settings.c) -------------------------------------------------------------------- */
typedef struct {
  char theme[8], temp[4], pressure[4], distance[4];    /* auto light dark; C F; bar kPa psi; km mi */
  u32 text_scale;                                      /* percent */
  char ip[20]; u32 port, link;                         /* the last OBD adapter; the last way: LINK_ELM or LINK_DOIP */
  u32 worked;                                          /* the built-in way has worked: connect when the app is opened */
  u32 rate;                                            /* 0 gentle, 1 normal, 2 fast */
  u32 modules_moving;                                  /* 1: ask Volvo's own identifiers while driving too */
  u32 idle_min;                                        /* disconnect after so long with the engine off */
  u32 box_before, box_after;                           /* seconds the black box keeps */
  double box_volts;                                    /* below this it keeps them; 0: off */
  u32 max_mb;                                          /* for sessions */
  u32 keep_days;                                       /* 0: for ever */
  char favourites[600];
  u32 accepted;                                        /* the notice at the first start */
} settings;
extern settings S;
extern char g_data[260], g_app[260];
void settings_load(void);
void settings_json(st_buf *b);
const char *settings_set(const char *key, const char *value);

/* ---- the unit (ihu.c), advice (guide.c) ------------------------------------------------------------ */
void ihu_json(st_buf *b);
void ihu_starts(void);                                 /* now and then: keeps the list of the unit's starts */
void sticks_json(st_buf *b);
int stick_valid(const char *name);
void guide_load(const char *path);
void guide_json(st_buf *b, const char *code);
js_node *guide_find(const char *code);
const char *guide_version(void);
