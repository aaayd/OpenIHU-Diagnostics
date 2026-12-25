/* guard.c - what may be sent to the vehicle: requests that read, and nothing else.
 *
 * This is a list of what is allowed. Whatever is not on it is refused: clearing fault codes (04, 14), changing the
 * session (10), resets (11), security access (27), writing (2E, 2F, 3D), routines (31), programming (34-37),
 * switching off fault memory or communication (85, 28). There is no switch that turns this off. */
#include "link/link.h"
#include "diag/signals.h"

int guard_allows(const u8 *r, u32 n)
{
  u32 did, i;
  if (!n) return 0;
  switch (r[0]) {
  case 0x01: return n == 2;                            /* current data */
  case 0x02: return n == 3;                            /* freeze frame */
  case 0x03: case 0x07: case 0x0A: return n == 1;      /* stored, pending and permanent codes */
  case 0x09: return n == 2;                            /* vehicle information */
  case 0x19:                                           /* read DTC information */
    if (n < 2) return 0;
    if (r[1] == 0x01 || r[1] == 0x02) return n == 3;   /* number of codes, codes: by status mask */
    if (r[1] == 0x03 || r[1] == 0x0A) return n == 2;   /* snapshot list, supported codes */
    if (r[1] == 0x04 || r[1] == 0x06) return n == 6;   /* snapshot record, extended data: of one code */
    return 0;
  case 0x22:                                           /* read data by identifier: one, from the ranges that are standardised */
    if (n != 3) return 0;
    did = (u32)r[1] << 8 | r[2];
    for (i = 0; i < SIGS; i++) if (SIG[i].did && SIG[i].did == did) return 1;      /* those of Volvo's own that the app shows (diag/volvo_signals.inc) */
    return (did >= 0xF100 && did <= 0xF1FF)            /* identification */
        || (did >= 0xF400 && did <= 0xF4FF)            /* the OBD parameters */
        || (did >= 0xF800 && did <= 0xF8FF);           /* the OBD vehicle information */
  default: return 0;
  }
}
