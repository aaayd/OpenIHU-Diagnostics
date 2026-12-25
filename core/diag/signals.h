/* signals.h - the typed registry of everything this app can read as a live value, and how it is decoded. */
#pragma once
#include "util/util.h"

enum { K_NUM, K_SIGNED, K_BITS };                      /* a number; the same in two's complement; bits with a text for each value */
enum { Q_NONE, Q_OK, Q_STALE, Q_UNSUPPORTED, Q_SILENT, Q_INVALID };     /* never read, good, too old, the module does not offer it, no answer, the module says "no value" */
enum { EVERY_FAST = 0, EVERY_SLOW = 5, EVERY_RARE = 60 };     /* seconds */

typedef struct {
  const char *id, *name, *cat, *unit;                  /* units are metric; the screen converts them */
  u8 pid;                                              /* service 01 parameter, or F4xx by UDS; 0: see calc, did and sig_local() */
  u8 len;                                              /* bytes the layout used here has; any other length is not decoded (did: at least so many) */
  u8 sup;                                              /* 1 + the bit of byte A that says the value is there; 0: none */
  u8 at, size, kind, dec;                              /* where it is; K_BITS: at = byte, size = lowest bit * 8 + number of bits */
  double mul, add, lo, hi;                             /* lo, hi: the range of a gauge, no limits of the vehicle */
  u8 every;
  const char *labels;                                  /* K_BITS: "Off|On" */
  const char *text;                                    /* what it is, in a sentence */
  signed char plus, minus;                             /* calc: plus - minus, as indexes; -1: read */
  u16 to, did;                                         /* a value of Volvo's own: the module's address and the identifier (volvo_signals.inc) */
} sig_def;

typedef struct { double v; u32 ms, at; u8 q; } reading;     /* ms: ticks, at: unix time of the value */

extern const sig_def SIG[];
extern const u32 SIGS;
#define SIGS_MAX 96                                    /* room in the tables that have a place for each */
int sig_find(const char *id);                          /* index or -1 */
/* one value from the data bytes that follow the parameter number: Q_OK, Q_UNSUPPORTED or Q_INVALID */
int sig_decode(const sig_def *s, const u8 *d, u32 n, double *v);
void sig_label(const sig_def *s, double v, char *out, u32 cap);      /* the value as text without its unit */
#define SIG_VOLTS_ADAPTER 0                            /* read from the adapter itself */
int sig_local(u32 i);                                  /* 1: of this unit or the link, not of the vehicle */
