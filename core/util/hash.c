/* hash.c - SHA-256 (FIPS 180-4) and CRC-32 (as in zip files). */
#include "util/util.h"
#include "platform/platform.h"

static const u32 K[64] = {
  0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3,
  0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
  0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13,
  0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
  0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
  0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };

#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void block(sha256_ctx *c, const u8 *p)
{
  u32 w[64], v[8], i;
  for (i = 0; i < 16; i++) w[i] = (u32)p[4 * i] << 24 | (u32)p[4 * i + 1] << 16 | (u32)p[4 * i + 2] << 8 | p[4 * i + 3];
  for (; i < 64; i++) {
    u32 a = w[i - 15], b = w[i - 2];
    w[i] = w[i - 16] + (ROR(a, 7) ^ ROR(a, 18) ^ (a >> 3)) + w[i - 7] + (ROR(b, 17) ^ ROR(b, 19) ^ (b >> 10));
  }
  for (i = 0; i < 8; i++) v[i] = c->h[i];
  for (i = 0; i < 64; i++) {
    u32 t1 = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
    u32 t2 = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
    v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + t1; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = t1 + t2;
  }
  for (i = 0; i < 8; i++) c->h[i] += v[i];
}

void sha256_init(sha256_ctx *c)
{
  static const u32 H[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
  memset(c, 0, sizeof *c);
  memcpy(c->h, H, sizeof H);
}

void sha256_add(sha256_ctx *c, const void *data, u32 n)
{
  const u8 *p = data;
  u32 lo = c->lo + (n << 3);
  c->hi += (n >> 29) + (lo < c->lo);
  c->lo = lo;
  while (n) {
    u32 k = 64 - c->n;
    if (k > n) k = n;
    memcpy(c->buf + c->n, p, k);
    c->n += k; p += k; n -= k;
    if (c->n == 64) { block(c, c->buf); c->n = 0; }
  }
}

void sha256_end(sha256_ctx *c, char hex[65])
{
  u8 out[32], len[8];
  static const u8 pad[64] = { 0x80 };
  u32 i;
  for (i = 0; i < 4; i++) { len[i] = (u8)(c->hi >> (24 - 8 * i)); len[4 + i] = (u8)(c->lo >> (24 - 8 * i)); }
  sha256_add(c, pad, c->n < 56 ? 56 - c->n : 120 - c->n);
  sha256_add(c, len, 8);
  for (i = 0; i < 32; i++) out[i] = (u8)(c->h[i >> 2] >> (24 - 8 * (i & 3)));
  st_hex(hex, out, 32);
}

u32 crc32_add(u32 crc, const void *data, u32 n)
{
  static const u32 T[16] = { 0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
                             0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C };
  const u8 *p = data;
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    crc = (crc >> 4) ^ T[crc & 15];
    crc = (crc >> 4) ^ T[crc & 15];
  }
  return ~crc;
}

int sha256_file(const char *path, char hex[65], u32 *size, u32 *crc)
{
  sha256_ctx c;
  pl_file f = pl_open(path, 0);
  u8 *buf = f ? pl_alloc(16384) : 0;
  u32 total = 0, k = 0;
  int n = -1;
  if (hex) hex[0] = 0;
  sha256_init(&c);
  while (buf && (n = pl_read(f, buf, 16384)) > 0) { if (hex) sha256_add(&c, buf, (u32)n); if (crc) k = crc32_add(k, buf, (u32)n); total += (u32)n; }
  pl_free(buf);
  pl_close(f);
  if (n < 0) return -1;
  if (hex) sha256_end(&c, hex);
  if (size) *size = total;
  if (crc) *crc = k;
  return 0;
}
