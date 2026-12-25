/* dtc.c - fault codes: which are standardised, their titles, and the failure type byte.
 *
 * Titles come from content\dtc.tsv (tools/make-dtc.py). A code that the standard leaves to the maker has none here
 * and is shown as it is: nothing is guessed. */
#include "diag/diag.h"
#include "platform/platform.h"

static char *g_text;                                   /* the file, lines in the order of the codes */
static u32 g_len;
static char g_set[160];

int dtc_load(const char *path)
{
  u32 i, n = 0;
  g_text = pl_read_all(path, &g_len, 2u << 20);
  if (!g_text) return 0;
  if (g_text[0] == '#') {
    for (i = 0; g_text[i] && g_text[i] != '\n'; i++) if (i >= 2 && i - 2 < sizeof g_set - 1) g_set[i - 2] = g_text[i];
  }
  for (i = 0; i < g_len; i++) n += g_text[i] == '\n';
  return (int)n;
}

const char *dtc_dataset(void) { return g_set[0] ? g_set : "no list of fault code titles was found"; }

int dtc_standard(const char *c)
{
  if (c[0] == 'P') return c[1] == '0' || c[1] == '2' || (c[1] == '3' && !(c[2] >= '0' && c[2] <= '3'));
  return c[1] == '0' || (c[0] == 'U' && c[1] == '3');
}

static int cmp5(const char *a, const char *b) { int i; for (i = 0; i < 5; i++) if (a[i] != b[i]) return (u8)a[i] - (u8)b[i]; return 0; }

const char *dtc_title(const char *code, char *out, u32 cap)
{
  u32 lo = 0, hi = g_len, n = 0;
  if (!g_text || !dtc_standard(code)) return 0;
  while (lo < hi) {
    u32 mid = lo + (hi - lo) / 2, at = mid;
    int c;
    while (at > lo && g_text[at - 1] != '\n') at--;
    c = g_text[at] == '#' ? 1 : cmp5(code, g_text + at);
    if (!c) {
      for (at += 6; g_text[at] && g_text[at] != '\n' && n + 1 < cap; at++) out[n++] = g_text[at];
      out[n] = 0;
      return out;
    }
    while (mid < hi && g_text[mid] != '\n') mid++;
    if (c > 0) lo = mid < hi ? mid + 1 : hi; else hi = at;
  }
  return 0;
}

/* the values that two public lists of the SAE J2012 failure types agree on (docs/sources.md) */
const char *ftb_text(u32 v)
{
  static const struct { u8 v; const char *t; } F[] = {
    { 0x00, "No subtype information" }, { 0x01, "General electrical failure" }, { 0x02, "General signal failure" }, { 0x03, "FM/PWM failure" }, { 0x04, "System internal failure" },
    { 0x05, "System programming failure" }, { 0x06, "Algorithm based failure" }, { 0x07, "Mechanical failure" }, { 0x08, "Bus signal or message failure" }, { 0x09, "Component failure" },
    { 0x11, "Circuit short to ground" }, { 0x12, "Circuit short to battery" }, { 0x13, "Circuit open" }, { 0x14, "Circuit short to ground or open" }, { 0x15, "Circuit short to battery or open" },
    { 0x16, "Circuit voltage below threshold" }, { 0x17, "Circuit voltage above threshold" }, { 0x18, "Circuit current below threshold" }, { 0x19, "Circuit current above threshold" },
    { 0x1A, "Circuit resistance below threshold" }, { 0x1B, "Circuit resistance above threshold" }, { 0x1C, "Circuit voltage out of range" }, { 0x1D, "Circuit current out of range" },
    { 0x1E, "Circuit resistance out of range" }, { 0x1F, "Circuit intermittent" }, { 0x21, "Signal amplitude below minimum" }, { 0x22, "Signal amplitude above maximum" }, { 0x23, "Signal stuck low" },
    { 0x24, "Signal stuck high" }, { 0x25, "Signal shape or waveform failure" }, { 0x26, "Signal rate of change below threshold" }, { 0x27, "Signal rate of change above threshold" },
    { 0x28, "Signal bias level out of range" }, { 0x29, "Signal invalid" }, { 0x2A, "Signal stuck in range" }, { 0x2B, "Signal cross coupled" }, { 0x2F, "Signal erratic" }, { 0x31, "No signal" },
    { 0x32, "Signal low time below minimum" }, { 0x33, "Signal low time above maximum" }, { 0x34, "Signal high time below minimum" }, { 0x35, "Signal high time above maximum" },
    { 0x36, "Signal frequency too low" }, { 0x37, "Signal frequency too high" }, { 0x38, "Signal frequency incorrect" }, { 0x39, "Too few pulses" }, { 0x3A, "Too many pulses" },
    { 0x41, "General checksum failure" }, { 0x42, "General memory failure" }, { 0x43, "Special memory failure" }, { 0x44, "Data memory failure" }, { 0x45, "Program memory failure" },
    { 0x46, "Calibration or parameter memory failure" }, { 0x47, "Watchdog or safety processor failure" }, { 0x48, "Supervision software failure" }, { 0x49, "Internal electronic failure" },
    { 0x4A, "Incorrect component installed" }, { 0x4B, "Over temperature" }, { 0x51, "Not programmed" }, { 0x52, "Not activated" }, { 0x53, "Deactivated" }, { 0x54, "Missing calibration" },
    { 0x55, "Not configured" }, { 0x56, "Invalid or incompatible configuration" }, { 0x57, "Invalid or incompatible software" }, { 0x61, "Signal calculation failure" }, { 0x62, "Signal compare failure" },
    { 0x63, "Circuit or component protection time-out" }, { 0x64, "Signal plausibility failure" }, { 0x65, "Too few transitions or events" }, { 0x66, "Too many transitions or events" },
    { 0x67, "Signal incorrect after event" }, { 0x68, "Event information" }, { 0x71, "Actuator stuck" }, { 0x72, "Actuator stuck open" }, { 0x73, "Actuator stuck closed" }, { 0x74, "Actuator slipping" },
    { 0x75, "Emergency position not reachable" }, { 0x76, "Wrong mounting position" }, { 0x77, "Commanded position not reachable" }, { 0x78, "Alignment or adjustment incorrect" },
    { 0x79, "Mechanical linkage failure" }, { 0x7A, "Fluid leak or seal failure" }, { 0x7B, "Low fluid level" }, { 0x81, "Invalid serial data received" }, { 0x82, "Alive or sequence counter incorrect" },
    { 0x83, "Value of signal protection calculation incorrect" }, { 0x84, "Signal below allowable range" }, { 0x85, "Signal above allowable range" }, { 0x86, "Signal invalid" }, { 0x87, "Missing message" },
    { 0x88, "Bus off" }, { 0x8F, "Erratic" }, { 0x91, "Parametric failure" }, { 0x92, "Performance or incorrect operation" }, { 0x93, "No operation" }, { 0x94, "Unexpected operation" },
    { 0x95, "Incorrect assembly" }, { 0x96, "Component internal failure" }, { 0x97, "Operation obstructed or blocked" }, { 0x98, "Component or system over temperature" }, { 0x9A, "Component or system operating conditions" } };
  u32 i;
  for (i = 0; i < sizeof F / sizeof *F; i++) if (F[i].v == v) return F[i].t;
  return 0;
}
