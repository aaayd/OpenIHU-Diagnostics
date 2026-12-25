/* link.h - the way to the vehicle.
 *
 * An adapter carries raw diagnostic requests (SAE J1979 or ISO 14229) and brings back raw answers; it knows nothing
 * about what they mean. There are three: a Wi-Fi OBD adapter (elm.c), diagnostics over IP (doip.c) and the simulator
 * (sim.c). Everything goes through link_request(), and that asks guard_allows() first: only requests that read
 * are let through, whoever asks. Only the vehicle thread (diag/vehicle.c) may call the functions here. */
#pragma once
#include "util/util.h"

enum { LK_OK = 0, LK_SILENT = -1, LK_LOST = -2, LK_BLOCKED = -3, LK_BAD = -4, LK_UNROUTED = -5, LK_UNREACHED = -6, LK_STOPPED = -7 };
enum { LINK_NONE, LINK_ELM, LINK_DOIP, LINK_SIM };
enum { SPEAKS_OBD, SPEAKS_UDS };                       /* legislated OBD to whoever answers, or UDS to one module at a time */

typedef struct { u32 from; u32 at, len; } lk_part;     /* from: CAN identifier (OBD) or logical address (DoIP) */
typedef struct { lk_part part[8]; u32 n, used; u8 buf[8192]; } lk_answers;

typedef struct {
  const char *id, *name;
  int kind, speaks;
  int modules;                                         /* 1: single modules can be asked too, by their address (to) */
  int (*open)(u32 ip, u16 port, char *why, u32 cap);   /* 0 ok */
  void (*close)(void);
  int (*request)(u32 to, const u8 *req, u32 n, lk_answers *out, u32 timeout_ms);     /* LK_... */
  int (*volts)(double *v);                             /* the adapter's own reading of the battery; 0 ok; may be missing */
} lk_adapter;
extern const lk_adapter adapter_elm, adapter_doip, adapter_sim;

int guard_allows(const u8 *req, u32 n);                /* 1: a request that only reads */

int link_open(int kind, u32 ip, u16 port, char *why, u32 cap);      /* DoIP with ip 0: the car's own network, whoever answers there */
u32 link_ip(void);                                     /* who it is open to, 0: nobody */
void link_close(void);
const lk_adapter *link_now(void);                      /* 0: not open */
const char *link_text(void);                           /* what the adapter said about itself */
void link_say(const char *fmt, ...);                   /* for adapters: sets that text */
/* to: 0 = everyone (OBD), else the address of a module. LK_OK: at least one answer. A negative answer (7F) is an answer too */
int link_request(u32 to, const u8 *req, u32 n, lk_answers *out, u32 timeout_ms);
int link_volts(double *v);
void link_stop(int on);                                /* another thread: what is waited for now is given up */
int link_stopped(void);
u32 link_count(int what);                              /* 0: requests sent, 1: without an answer, 2: refused by the guard, 3: last round trip in ms */

int lk_put(lk_answers *a, u32 from, const u8 *p, u32 n);     /* for adapters: adds a whole answer */
const u8 *lk_data(const lk_answers *a, u32 i, u32 *len);
const char *lk_why(int code);                          /* in words */

/* DoIP: gateways that answer a vehicle identification request (ISO 13400-2). also: an address to ask as well, or 0 */
typedef struct { u32 ip; u16 address; char vin[18]; } doip_found;
u32 doip_hosts(u32 *ip, u32 cap);                      /* the gateways of this unit's own networks */
int doip_search(u32 also, doip_found *f, u32 cap, char *why, u32 whycap);      /* how many, -1 with the reason */
