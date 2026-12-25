/* unit_pc.c - what a PC does in place of unit_ihu.c and firewall_ihu.c. It gives the PC's own values: they show that
 * the way to the screen works, and nothing about a head unit. */
#include "util/util.h"
#include "platform/platform.h"
#include "platform/win.h"

#ifndef ST_IHU
#include <tlhelp32.h>

void *ws_proc(const char *name) { return (void *)GetProcAddress(LoadLibraryW(L"ws2_32.dll"), name); }

int pl_allow_out(u32 ip, u16 port, int udp) { (void)ip; (void)port; (void)udp; return 0; }     /* a PC's firewall is none of our business */
void pl_allow_end(void) {}

void pl_unit_read(pl_unit *u)
{
  MEMORYSTATUSEX m;
  SYSTEM_INFO si;
  FILETIME idle, a, b;
  memset(u, 0xff, sizeof *u);
  m.dwLength = sizeof m;
  if (GlobalMemoryStatusEx(&m)) { u->mem_total_kb = (u32)(m.ullTotalPhys / 1024); u->mem_free_kb = (u32)(m.ullAvailPhys / 1024); }
  GetSystemInfo(&si);
  u->cpus = si.dwNumberOfProcessors;
  if (GetSystemTimes(&idle, &a, &b)) u->idle_ms = (u32)((((unsigned long long)idle.dwHighDateTime << 32) | idle.dwLowDateTime) / 10000);
}

int pl_processes(pl_proc_fn fn, void *ctx)
{
  PROCESSENTRY32W p;
  char name[520];
  int n = 0;
  HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (h == INVALID_HANDLE_VALUE) return -1;
  p.dwSize = sizeof p;
  if (Process32FirstW(h, &p)) do {
    if (WideCharToMultiByte(CP_UTF8, 0, p.szExeFile, -1, name, sizeof name, 0, 0) > 0) fn(ctx, name, p.th32ProcessID, p.cntThreads);
  } while (++n < 40 && Process32NextW(h, &p));
  CloseHandle(h);
  return 0;
}

const char *pl_test_gateway = "0.0.0.0";
int pl_adapters(pl_net_fn fn, void *ctx) { fn(ctx, "loopback", "PC test build", 24, "127.0.0.1", "255.0.0.0", pl_test_gateway); return 0; }
int pl_sockets(pl_sock_fn fn, void *ctx) { fn(ctx, 0, 0x0100007Fu, 47120, 0, 0, 2); return 0; }
int pl_drivers(pl_drv_fn fn, void *ctx) { (void)fn; (void)ctx; return -1; }
#endif
