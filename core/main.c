/* main.c - the diagnostics service (OpenIhuDiagService.exe).
 *
 * On the unit it is started with the app's package, or by the screen if the unit has not. On a PC it runs against a
 * folder that stands in for the unit's drives:  diagsvc --root <folder> [--port N] [--by-hand]  */
#include "api.h"
#include "platform/platform.h"
#include "diag/diag.h"
#include "net/permit.h"
#include "report/report.h"

/* 1: ended; 0: another one runs already */
static int start(const char *root, const char *app_dir, u16 port)
{
  char path[300];
  u32 i, last = 0, n;
  pl_init(root);
  st_copy(g_app, sizeof g_app, app_dir);
  for (i = 0; app_dir[i]; i++) if (app_dir[i] == '\\') last = i;      /* ...\0x000000D1\app -> ...\0x000000D1\data */
  st_copy(g_data, last + 1 < sizeof g_data ? last + 1 : sizeof g_data, app_dir);
  st_cat(g_data, sizeof g_data, "\\data");
  if (!pl_single_instance()) return 0;
  pl_mkdirs(g_data);
  st_fmt(path, sizeof path, "%s\\diag.log", g_data);
  pl_log_open(path);
  pl_log(APP_NAME " " ST_VERSION " starting in %s", g_app);
  settings_load();
  ihu_starts();
  ses_init();
  export_init();
  st_fmt(path, sizeof path, "%s\\content\\dtc.tsv", g_app);
  n = (u32)dtc_load(path);
  if (!n) pl_log("no titles of fault codes: %s is missing", path);
  st_fmt(path, sizeof path, "%s\\content\\guide.json", g_app);
  guide_load(path);
  if (pl_net_init()) pl_log("no network");
#ifdef ST_IHU
  permit_init();
#endif
  vehicle_start();
  api_serve(port);
  return 1;
}

#ifdef ST_IHU
#include <ihu/ihu.h>
#include "../view/args.h"

int svc_qt_run(int *argc, char **argv);                /* view/svc_qt.cpp */
static char g_dir[300];

static DWORD serve(void *arg)
{
  (void)arg;
  /* when another one runs already this one stays, idle: the unit started it and expects it to live */
  if (start(0, g_dir, API_PORT)) TerminateProcess((HANDLE)66, 0);      /* CE's pseudo handle of this process */
  return 0;
}

int ihu_main(void)
{
  static prog_args a;
  wchar_t w[260];
  DWORD tid;
  HANDLE h;
  int n = (int)GetModuleFileNameW(0, w, 260), i;
  while (n > 0 && w[n - 1] != L'\\') n--;
  if (n > 0) n--;
  for (i = 0; i < n && i < (int)sizeof g_dir - 1; i++) g_dir[i] = w[i] < 128 ? (char)w[i] : '?';
  if (!g_dir[0]) st_copy(g_dir, sizeof g_dir, "\\HDD3\\Qt\\0x000000D1\\app");
  args_get(&a);
  if (a.argc >= 3 && (h = CreateThread(0, 0, serve, 0, 0, &tid)) != 0) { CloseHandle(h); return svc_qt_run(&a.argc, a.argv); }      /* started by the unit: register with it */
  serve(0);                                            /* started by the screen */
  return 0;
}
#else
int main(int argc, char **argv)
{
  const char *root = 0;
  u32 port = API_PORT;
  int i;
  for (i = 1; i < argc; i++) {
    if (st_eq(argv[i], "--root") && i + 1 < argc) root = argv[++i];
    else if (st_eq(argv[i], "--gateway") && i + 1 < argc) pl_test_gateway = argv[++i];
    else if (st_eq(argv[i], "--ticks") && i + 1 < argc) st_parse_u32(argv[++i], &pl_ticks_from);
    else if (st_eq(argv[i], "--port") && i + 1 < argc) st_parse_u32(argv[++i], &port);
  }
  if (!root) return 2;
  return start(root, "\\HDD3\\Qt\\0x000000D1\\app", (u16)port) ? 0 : 1;
}
#endif
