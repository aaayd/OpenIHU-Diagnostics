/* unit.c - the parts that everything else rests on, tested alone: the guard, decoding, JSON, numbers, hashes, codes */
#include "diag/diag.h"
#include "link/link.h"
#include "platform/platform.h"
#include <stdio.h>
#include <string.h>

static int bad, count;
static void check(const char *what, int ok) { count++; if (!ok) bad++; printf("%s  %s\n", ok ? "ok  " : "FAIL", what); }

static void guard(void)
{
  u8 r[8];
  u32 a, b, c, n, wrong = 0, reads = 0;
  int allowed_sid[256];
  memset(allowed_sid, 0, sizeof allowed_sid);
  memset(r, 0, sizeof r);
  /* every service with every second byte in every length, and every identifier */
  for (a = 0; a < 256; a++) for (b = 0; b < 256; b++) for (n = 0; n <= 8; n++) { r[0] = (u8)a; r[1] = (u8)b; if (guard_allows(r, n)) allowed_sid[a] = 1; }
  for (a = 0; a < 256; a++) if (allowed_sid[a] && !strchr("\x01\x02\x03\x07\x09\x0A\x19\x22", (int)a)) wrong++;
  check("guard: only services that read, of all 256", !wrong && !allowed_sid[0]);
  for (b = 0; b < 256; b++) { r[0] = 0x19; r[1] = (u8)b; for (n = 0; n <= 8; n++) if (guard_allows(r, n) && !(b == 1 || b == 2 || b == 3 || b == 4 || b == 6 || b == 10)) wrong++; }
  check("guard: only the listed ways of reading codes", !wrong);
  for (b = 0; b < 256; b++) for (c = 0; c < 256; c++) {
    u32 did = b << 8 | c, i;
    int fine = b == 0xF1 || b == 0xF4 || b == 0xF8;
    r[0] = 0x22; r[1] = (u8)b; r[2] = (u8)c;
    for (i = 0; i < SIGS; i++) if (SIG[i].did == did && did) fine = 1;
    if (guard_allows(r, 3) != fine) wrong++;
    reads += (u32)guard_allows(r, 3);
    for (n = 0; n <= 8; n++) if (n != 3 && guard_allows(r, n)) wrong++;
  }
  check("guard: identifiers, all 65536, one at a time", !wrong && reads > 768 && reads < 800);
}

static double value(const char *id, const char *hex, int *q)
{
  u8 d[32];
  u32 n = 0, x;
  double v = -9999;
  while (sscanf(hex + n * 2, "%2x", &x) == 1) d[n++] = (u8)x;
  *q = sig_decode(&SIG[sig_find(id)], d, n, &v);
  return v;
}

static void decode(void)
{
  static const struct { const char *id, *hex; double want; } T[] = {
    { "rpm", "1AF8", 1726 }, { "speed", "7B", 123 }, { "coolant", "7B", 83 }, { "coolant", "00", -40 }, { "volts", "3714", 14.1 }, { "maf", "0320", 8 }, { "load", "FF", 100 },
    { "timing", "6B00", 4 }, { "odo", "000CD974", 84210 }, { "rail_want", "070C800C7D580000000000", 32000 }, { "boost_is", "070CA00C9A0000000002", 100.8 }, { "dpf_dp", "01FFF600000000", -0.1 },
    { "egt1", "0F1194106811300F3C", 410 }, { "regen_due", "73025000F0019C", 31.37 }, { "bat_v", "0181", 14.62 }, { "bat_soc", "02F8", 76 }, { "bat_a", "2060", 6 }, { "odo_dim", "0148F2", 84210 } };
  u32 i, wrong = 0, k;
  int q;
  char name[80];
  for (i = 0; i < sizeof T / sizeof *T; i++) {
    double v = value(T[i].id, T[i].hex, &q), d = v - T[i].want;
    sprintf(name, "decode %s of %s", T[i].id, T[i].hex);
    if (q != Q_OK || d > 0.06 || d < -0.06) printf("      %f\n", v);
    check(name, q == Q_OK && d < 0.06 && d > -0.06);
  }
  value("rail_want", "060C800C7D580000000000", &q); check("a value whose support bit is off is not shown", q != Q_OK);
  value("nox1", "03FFFF00C800000000", &q); check("a value the sensor calls invalid is not shown", q != Q_OK);
  for (i = 0; i < SIGS; i++) if (SIG[i].pid || SIG[i].did) for (k = 0; k < SIG[i].len; k++) {
    u8 d[32] = { 0 };
    double v;
    if (sig_decode(&SIG[i], d, k, &v) == Q_OK) { wrong++; printf("      %s with %u bytes\n", SIG[i].id, k); }
  }
  check("an answer that is too short is never a value", !wrong);
  for (i = wrong = 0; i < SIGS; i++) if (SIG[i].lo >= SIG[i].hi || !SIG[i].name[0] || !SIG[i].text[0] || sig_find(SIG[i].id) != (int)i) wrong++;
  check("the list of values is in order", !wrong);
}

static void texts(void)
{
  static const char *const JUNK[] = { "", "{", "[1,", "{\"a\"}", "{\"a\":}", "\"abc", "{\"a\":\"\\u12", "[1 2]", "tru", "{\"a\":1}}", "[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[" };
  char t[200], hex[65];
  js_arena a;
  js_node *n;
  sha256_ctx s;
  st_buf b;
  u32 i, wrong = 0;
  strcpy(t, "{\"a\":[1,-2.5,\"x\\n\\u00e9\\ud83d\\ude00\"],\"b\":true,\"c\":null}");
  n = js_parse(t, (u32)strlen(t), &a);
  check("json: reads", n && js_get(n, "a")->child->num == 1 && st_atof(js_get(n, "a")->child->next->str) == -2.5 && !strcmp(js_get(n, "a")->child->next->next->str, "x\n\xC3\xA9\xF0\x9F\x98\x80") && js_bool(n, "b", 0));
  if (n) js_free(&a);
  for (i = 0; i < sizeof JUNK / sizeof *JUNK; i++) { strcpy(t, JUNK[i]); n = js_parse(t, (u32)strlen(t), &a); if (n) { wrong++; printf("      took %s\n", JUNK[i]); js_free(&a); } }
  check("json: refuses what is broken", !wrong);
  sb_init(&b); sb_json(&b, "a\"\\\n\x01" "\xC3\xA9<"); check("json: writes", b.p && !strcmp(b.p, "\"a\\\"\\\\\\n \xC3\xA9<\"")); sb_free(&b);
  sha256_init(&s); sha256_add(&s, "abc", 3); sha256_end(&s, hex); check("sha-256 of abc", !strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
  check("crc-32", crc32_add(0, "123456789", 9) == 0xCBF43926u);
  st_real(t, sizeof t, -0.05, 1); check("numbers: -0.05", !strcmp(t, "-0.1") || !strcmp(t, "0.0") || !strcmp(t, "-0.0"));
  st_real(t, sizeof t, 1234.996, 2); check("numbers: carries", !strcmp(t, "1235.00"));
  st_time(t, sizeof t, 1798164000u, 0); check("time", strstr(t, "2026-12-25") == t);
}

int main(void)
{
  guard(); decode(); texts();
  printf("%d checks, %d failed\n", count, bad);
  return bad != 0;
}
