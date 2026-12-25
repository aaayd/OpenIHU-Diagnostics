/* zip.c - a ZIP file whose members are stored as they are: a report is small, and this cannot go wrong in new ways. */
#include "report/report.h"
#include "platform/platform.h"

static void le(u8 *p, u32 v, int n) { while (n--) { *p++ = (u8)v; v >>= 8; } }
static void out(zip_out *z, const void *p, u32 n) { if (!z->bad && pl_write(z->f, p, n)) z->bad = 1; z->at += n; }

int zip_begin(zip_out *z, const char *path)
{
  memset(z, 0, sizeof *z);
  sb_init(&z->dir);
  z->f = pl_open(path, 1);
  z->bad = !z->f;
  return z->bad ? -1 : 0;
}

void zip_add(zip_out *z, const char *name, const char *path)
{
  static u8 buf[16384];                                /* only the export thread gets here */
  u8 h[46];
  u32 size = 0, crc = 0, at = z->at, len = st_len(name), sum = 0, got = 0;
  pl_file f;
  int r;
  if (z->bad || sha256_file(path, 0, &size, &crc) || !(f = pl_open(path, 0))) { z->bad = 1; return; }
  memset(h, 0, sizeof h);
  le(h, 0x04034B50u, 4); le(h + 4, 10, 2); le(h + 6, 0x800, 2); le(h + 12, 0x21, 2);      /* names in UTF-8; 1 January 1980: the times are in the files */
  le(h + 14, crc, 4); le(h + 18, size, 4); le(h + 22, size, 4); le(h + 26, len, 2);
  out(z, h, 30); out(z, name, len);
  while ((r = pl_read(f, buf, sizeof buf)) > 0) { out(z, buf, (u32)r); sum = crc32_add(sum, buf, (u32)r); got += (u32)r; }
  pl_close(f);
  if (r < 0 || sum != crc || got != size) z->bad = 1;
  memset(h, 0, sizeof h);
  le(h, 0x02014B50u, 4); le(h + 4, 20, 2); le(h + 6, 10, 2); le(h + 8, 0x800, 2); le(h + 14, 0x21, 2);
  le(h + 16, crc, 4); le(h + 20, size, 4); le(h + 24, size, 4); le(h + 28, len, 2); le(h + 42, at, 4);
  sb_add(&z->dir, h, 46); sb_add(&z->dir, name, len);
  z->n++;
}

int zip_finish(zip_out *z)
{
  u8 e[22];
  u32 at = z->at, len = z->dir.len;
  if (z->dir.failed) z->bad = 1;
  if (len) out(z, z->dir.p, len);
  memset(e, 0, sizeof e);
  le(e, 0x06054B50u, 4); le(e + 8, z->n, 2); le(e + 10, z->n, 2); le(e + 12, len, 4); le(e + 16, at, 4);
  out(z, e, 22);
  if (z->f) { if (pl_flush(z->f)) z->bad = 1; pl_close(z->f); }
  sb_free(&z->dir);
  return z->bad ? -1 : 0;
}
