/* firewall_ihu.c - permission to reach the vehicle adapter (Windows Filtering Platform), on the IHU only.
 * The way it is done was found for SPAppstore, whose rules work on a car. */
#include "util/util.h"
#include "platform/platform.h"
#include "platform/win.h"

#ifdef ST_IHU
/* 32-bit layouts of the structures in fwpmtypes.h, only the fields used here have names */
typedef struct { u32 a; u16 b, c; u8 d[8]; } fw_guid;
typedef struct { u32 type; union { u32 u; const void *p; } v; } fw_value;               /* 1 uint8, 2 uint16, 3 uint32, 4 pointer to uint64 */
typedef struct { fw_guid field; u32 match; fw_value value; } fw_cond;                   /* match 0: equal */
typedef struct {
  fw_guid key; const wchar_t *name, *text; u32 flags; const void *provider; u32 blob[2];
  fw_guid layer, sublayer; fw_value weight; u32 nconds; fw_cond *conds; u32 action; fw_guid callout;
  u32 pad; u32 context[4]; void *reserved; u32 pad2; u32 id[2]; fw_value effective;
} fw_filter;
typedef struct { fw_guid key; const wchar_t *name, *text; u32 flags; const void *provider; u32 blob[2]; u16 weight, pad; } fw_sublayer;
typedef struct { fw_guid key; const wchar_t *name, *text; u32 flags, wait, pid; const void *sid; const wchar_t *user; BOOL kernel; } fw_session;
_Static_assert(sizeof(fw_cond) == 28 && sizeof(fw_filter) == 152 && sizeof(fw_sublayer) == 44 && sizeof(fw_session) == 48, "fwpmtypes.h layout");
_Static_assert(offsetof(fw_filter, weight) == 72 && offsetof(fw_filter, action) == 88 && offsetof(fw_filter, id) == 136, "fwpmtypes.h layout");

static const fw_guid LAYER_CONNECT_V4 = { 0xc38d57d1, 0x05a7, 0x4c33, { 0x90, 0x4f, 0x7f, 0xbc, 0xee, 0xe6, 0x0e, 0x82 } };
static const fw_guid COND_PROTOCOL = { 0x3971ef2b, 0x623e, 0x4f9a, { 0x8c, 0xb1, 0x6e, 0x79, 0xb8, 0x06, 0xb9, 0xa7 } };
static const fw_guid COND_REMOTE_PORT = { 0xc35a604d, 0xd22b, 0x4e1a, { 0x91, 0xb4, 0x68, 0xf6, 0x74, 0xee, 0x67, 0x4b } };
static const fw_guid COND_REMOTE_ADDRESS = { 0xb235ae9a, 0x1d64, 0x49b8, { 0xa4, 0x4c, 0x5f, 0xf3, 0xd9, 0x09, 0x50, 0x45 } };
static const fw_guid LAYER_ACCEPT_V4 = { 0xe1cd9fe7, 0xf4b5, 0x4273, { 0x96, 0xc0, 0x59, 0x2e, 0x48, 0x7b, 0x86, 0x50 } };
static const fw_guid OUR_SUBLAYER = { 0x5a7c21e0, 0x91d4, 0x4b0e, { 0xa6, 0x1f, 0x4f, 0x49, 0x44, 0x47, 0x00, 0xd1 } };

typedef DWORD (*openfn)(const wchar_t *, u32, void *, const void *, HANDLE *);
typedef DWORD (*h1fn)(HANDLE);
typedef DWORD (*subfn)(HANDLE, const fw_sublayer *, void *);
typedef DWORD (*addfn)(HANDLE, const fw_filter *, void *, void *);
static HANDLE g_eng;                                  /* open: the rules are in force */
static h1fn g_close;

static DWORD add_rule(addfn fadd, const fw_guid *layer, u8 proto, u32 ip, u16 port)
{
  static const u32 HIGH[2] = { 0xffffffffu, 0xffffffffu };
  const u8 *b = (const u8 *)&ip;
  fw_filter f;
  fw_cond c[3];
  u32 id[2] = { 0, 0 };
  DWORD r;
  memset(&f, 0, sizeof f);
  memset(c, 0, sizeof c);
  c[0].field = COND_PROTOCOL; c[0].value.type = 1; c[0].value.v.u = proto;
  c[1].field = COND_REMOTE_PORT; c[1].value.type = 2; c[1].value.v.u = port;
  c[2].field = COND_REMOTE_ADDRESS; c[2].value.type = 3; c[2].value.v.u = (u32)b[0] << 24 | (u32)b[1] << 16 | (u32)b[2] << 8 | b[3];
  f.name = f.text = L"OpenIHU Diagnostics: vehicle adapter";
  f.flags = 8;                                        /* a hard permit: SPAppstore docs/internet.md */
  f.layer = *layer; f.sublayer = OUR_SUBLAYER;
  f.weight.type = 4; f.weight.v.p = HIGH;
  f.nconds = ip ? 3 : 2; f.conds = c;
  f.action = 0x1002;                                  /* FWP_ACTION_PERMIT */
  r = fadd(g_eng, &f, 0, id);
  pl_log("firewall: permit protocol %u, port %u, one address %u: %x", (u32)proto, (u32)port, (u32)(ip != 0), (u32)r);
  return r;
}

/* Rules for one address and one port. They are hard permits in a dynamic session: they last as long as it is open,
 * which is as long as the link is. A search by broadcast (ip 0) covers the port only, for as long as the search. */
int pl_allow_out(u32 ip, u16 port, int udp)
{
  HANDLE m = LoadLibraryW(L"fwpuclnt.dll");
  openfn fopen_ = m ? (openfn)GetProcAddressW(m, L"FwpmEngineOpen0") : 0;
  subfn fsub = m ? (subfn)GetProcAddressW(m, L"FwpmSubLayerAdd0") : 0;
  addfn fadd = m ? (addfn)GetProcAddressW(m, L"FwpmFilterAdd0") : 0;
  fw_session ses;
  fw_sublayer s;
  DWORD r;
  g_close = m ? (h1fn)GetProcAddressW(m, L"FwpmEngineClose0") : 0;
  if (!fopen_ || !g_close || !fsub || !fadd) { pl_log("firewall: fwpuclnt.dll is not usable"); return -1; }
  pl_allow_end();
  memset(&ses, 0, sizeof ses);
  ses.name = ses.text = L"OpenIHU Diagnostics"; ses.flags = 1;      /* FWPM_SESSION_FLAG_DYNAMIC */
  r = fopen_(0, 10, 0, &ses, &g_eng);                 /* 10: RPC_C_AUTHN_WINNT */
  if (r) { g_eng = 0; pl_log("firewall: open %x", (u32)r); return (int)r; }
  memset(&s, 0, sizeof s);
  s.key = OUR_SUBLAYER; s.name = s.text = L"OpenIHU Diagnostics"; s.weight = 0xffff;
  r = fsub(g_eng, &s, 0);
  if (r == 0x80320009u) r = 0;                        /* already there */
  if (!r) r = add_rule(fadd, &LAYER_CONNECT_V4, udp ? 17 : 6, ip, port);
  if (!r && udp) r = add_rule(fadd, &LAYER_ACCEPT_V4, 17, ip, port);      /* the answers to a broadcast */
  if (r) pl_allow_end();
  return (int)r;
}

void pl_allow_end(void)
{
  if (g_eng && g_close) g_close(g_eng);
  g_eng = 0;
}
#endif
