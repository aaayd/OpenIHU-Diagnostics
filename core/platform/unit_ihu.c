/* unit_ihu.c - the head unit's own state: memory, processors, processes, network adapters, drivers.
 *
 * All of it is read, nothing is set. Every function here is a documented one of Windows CE 7, but not one that
 * SPAppstore has shown to be on a unit, so each is looked up while running; what is missing stays PL_NONE. */
#include "util/util.h"
#include "platform/platform.h"
#include "platform/win.h"

#ifdef ST_IHU
static void *core_proc(const wchar_t *name)
{
  static HANDLE m;
  if (!m) m = LoadLibraryW(L"coredll.dll");
  return m ? GetProcAddressW(m, name) : 0;
}

void *ws_proc(const char *name)
{
  static HANDLE m;
  wchar_t w[40];
  int i;
  if (!m) m = LoadLibraryW(L"ws2.dll");
  for (i = 0; name[i] && i < 39; i++) w[i] = (wchar_t)name[i];
  w[i] = 0;
  return m ? GetProcAddressW(m, w) : 0;
}

static void narrow(char *out, u32 cap, const wchar_t *w)
{
  if (WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)cap, 0, 0) <= 0) out[0] = 0;
  out[cap - 1] = 0;
}

/* SYS1: is asked as SPAppstore does (its core/platform/unit_ihu.c), which was read on a car */
static void board(pl_unit *u)
{
  typedef BOOL (*devfn)(HANDLE h, DWORD code, void *in, DWORD inlen, void *out, DWORD outlen, DWORD *got, void *ov);
  devfn dev = (devfn)core_proc(L"DeviceIoControl");
  u32 info[60];
  DWORD got = 0;
  HANDLE h;
  if (!dev) return;
  h = CreateFileW(L"SYS1:", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
  if (h == INVALID_HANDLE_VALUE) return;
  memset(info, 0, sizeof info);
  if (dev(h, 0xF6000011u, 0, 0, info, sizeof info, &got, 0) && got == sizeof info) { u->board_rev = info[58]; u->board_struct = info[59]; }
  CloseHandle(h);
}

void pl_unit_read(pl_unit *u)
{
  void (*memory)(u32 *) = (void (*)(u32 *))core_proc(L"GlobalMemoryStatus");
  u32 (*cpus)(void) = (u32 (*)(void))core_proc(L"CeGetTotalProcessors");
  BOOL (*idle_of)(u32, u32 *) = (BOOL (*)(u32, u32 *))core_proc(L"CeGetIdleTimeEx");
  u32 (*idle)(void) = (u32 (*)(void))core_proc(L"GetIdleTime");
  BOOL (*version)(u32 *) = (BOOL (*)(u32 *))core_proc(L"GetVersionExW");
  static u32 b_rev = PL_NONE, b_struct = PL_NONE, b_asked;
  u32 m[8], v[5 + 64], i, t, sum = 0;
  memset(u, 0xff, sizeof *u);
  if (memory) {                                       /* MEMORYSTATUS: size, load, total, free, ... in bytes */
    memset(m, 0, sizeof m);
    m[0] = sizeof m;
    memory(m);
    if (m[2]) { u->mem_total_kb = m[2] / 1024u; u->mem_free_kb = m[3] / 1024u; }
  }
  u->cpus = cpus ? cpus() : 1;
  if (!u->cpus || u->cpus > 16) u->cpus = 1;
  if (idle_of) {
    for (i = 1; i <= u->cpus; i++) { t = 0; if (!idle_of(i, &t)) break; sum += t; }      /* processors count from 1 */
    if (i > u->cpus) u->idle_ms = sum;
  }
  if (u->idle_ms == PL_NONE && idle && u->cpus == 1) u->idle_ms = idle();
  if (version) {                                      /* OSVERSIONINFOW: size, major, minor, build, platform, text[128] */
    memset(v, 0, sizeof v);
    v[0] = sizeof v;
    if (version(v)) { u->os_major = v[1]; u->os_minor = v[2]; u->os_build = v[3] & 0xffffu; }
  }
  u->screen_w = (u32)GetSystemMetrics(SM_CXSCREEN);
  u->screen_h = (u32)GetSystemMetrics(SM_CYSCREEN);
  if (!b_asked) { b_asked = 1; board(u); b_rev = u->board_rev; b_struct = u->board_struct; }
  u->board_rev = b_rev; u->board_struct = b_struct;
}

/* PROCESSENTRY32 of Windows CE's tlhelp32.h: 36 bytes, the name, 8 bytes */
typedef struct { u32 size, usage, id, heap, module, threads, parent; long prio; u32 flags; wchar_t name[260]; u32 base, key; } ce_proc;
_Static_assert(sizeof(ce_proc) == 564, "tlhelp32.h layout");

int pl_processes(pl_proc_fn fn, void *ctx)
{
  static HANDLE m;
  HANDLE (*snap)(u32, u32), h;
  BOOL (*first)(HANDLE, ce_proc *), (*next)(HANDLE, ce_proc *), (*end)(HANDLE);
  ce_proc *p;
  char name[260];
  int n = 0;
  if (!m) m = LoadLibraryW(L"toolhelp.dll");
  if (!m) return -1;
  snap = (HANDLE (*)(u32, u32))GetProcAddressW(m, L"CreateToolhelp32Snapshot");
  first = (BOOL (*)(HANDLE, ce_proc *))GetProcAddressW(m, L"Process32First");
  next = (BOOL (*)(HANDLE, ce_proc *))GetProcAddressW(m, L"Process32Next");
  end = (BOOL (*)(HANDLE))GetProcAddressW(m, L"CloseToolhelp32Snapshot");
  if (!snap || !first || !next || !end) return -1;
  h = snap(0x40000002u, 0);                           /* processes, without their heaps */
  if (h == INVALID_HANDLE_VALUE) return -1;
  p = pl_alloc(sizeof *p);
  if (p) {
    p->size = sizeof *p;
    if (first(h, p)) do {
      p->name[259] = 0;
      narrow(name, sizeof name, p->name);
      fn(ctx, name, p->id, p->threads);
    } while (++n < 200 && next(h, p));
  }
  end(h);
  pl_free(p);
  return n ? 0 : -1;
}

/* GetAdaptersInfo, by the offsets that SPAppstore uses (IP_ADAPTER_INFO, 32 bit); the hardware address is left out */
int pl_adapters(pl_net_fn fn, void *ctx)
{
  typedef DWORD (*gaifn)(void *, DWORD *);
  HANDLE m = LoadLibraryW(L"iphlpapi.dll");
  gaifn getinfo = m ? (gaifn)GetProcAddressW(m, L"GetAdaptersInfo") : 0;
  DWORD sz = 0;
  u8 *buf, *a;
  int rc = -1;
  if (!getinfo) return -1;
  getinfo(0, &sz);
  if (!sz || sz > 65536 || !(buf = pl_alloc(sz))) return -1;
  if (getinfo(buf, &sz) == 0) {
    rc = 0;
    for (a = buf; a; a = *(u8 **)a)
      fn(ctx, (const char *)(a + 8), (const char *)(a + 0x10c), *(u32 *)(a + 0x1a0), (const char *)(a + 0x1b0), (const char *)(a + 0x1c0), (const char *)(a + 0x1d8));
  }
  pl_free(buf);
  return rc;
}

/* GetTcpTable: a count, then state, address, port, remote address, remote port; GetUdpTable: address, port. Ports are in network order */
int pl_sockets(pl_sock_fn fn, void *ctx)
{
  typedef DWORD (*tabfn)(void *, DWORD *, BOOL);
  HANDLE m = LoadLibraryW(L"iphlpapi.dll");
  int k, rc = -1;
  for (k = 0; m && k < 2; k++) {
    tabfn tab = (tabfn)GetProcAddressW(m, k ? L"GetUdpTable" : L"GetTcpTable");
    DWORD sz = 0, i, row = k ? 2 : 5;
    u32 *b;
    if (!tab) continue;
    tab(0, &sz, 1);
    sz += 2000;                                       /* room for some that are opened meanwhile */
    if (sz > 262144 || !(b = pl_alloc(sz))) continue;
    if (tab(b, &sz, 1) == 0) {
      rc = 0;
      for (i = 0; i < b[0] && i < 500; i++) {
        const u32 *r = b + 1 + i * row;
#define PORT(v) (((v) & 0xffu) << 8 | ((v) >> 8 & 0xffu))
        if (k) fn(ctx, 1, r[0], PORT(r[1]), 0, 0, 0); else fn(ctx, 0, r[1], PORT(r[2]), r[3], PORT(r[4]), r[0]);
      }
    }
    pl_free(b);
  }
  return rc;
}

/* HKLM\Drivers\Active\<n>: the device manager's list of what is loaded, with "Name" (as in COM1:) and "Key" */
int pl_drivers(pl_drv_fn fn, void *ctx)
{
  typedef LONG (*enumfn)(HANDLE, DWORD, LPWSTR, DWORD *, DWORD *, LPWSTR, DWORD *, FILETIME *);
  enumfn each = (enumfn)core_proc(L"RegEnumKeyExW");
  HANDLE top, k;
  DWORD i, n, type;
  wchar_t sub[64], text[260];
  char name[80], key[260];
  if (!each || RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Drivers\\Active", 0, 0x20019u, &top)) return -1;     /* KEY_READ */
  for (i = 0; i < 300; i++) {
    n = 64;
    if (each(top, i, sub, &n, 0, 0, 0, 0)) break;
    if (RegOpenKeyExW(top, sub, 0, 0x20019u, &k)) continue;
    name[0] = key[0] = 0;
    memset(text, 0, sizeof text); n = sizeof text - 2;
    if (!RegQueryValueExW(k, L"Name", 0, &type, text, &n) && type == REG_SZ) narrow(name, sizeof name, text);
    memset(text, 0, sizeof text); n = sizeof text - 2;
    if (!RegQueryValueExW(k, L"Key", 0, &type, text, &n) && type == REG_SZ) narrow(key, sizeof key, text);
    RegCloseKey(k);
    if (name[0] || key[0]) fn(ctx, name, key);
  }
  RegCloseKey(top);
  return 0;
}
#endif
