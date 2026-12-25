/* win.h - for the files of platform/ only: the Win32 declarations, on the IHU
 * (Windows CE 7, through import thunks) and on a Windows PC, and what these
 * files share. Only functions that exist on both are used outside *_ihu.c and *_pc.c. */
#pragma once
#include "util/util.h"

#ifdef ST_IHU
#include <ihu/ihu.h>
#include "ihu_ws2.h"
#define ST_THREADCALL
#define WS_CALL
#define CP_UTF8 65001
#define ERROR_ALREADY_EXISTS 183
#define MAX_PATH 260
typedef struct { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
#else
#include <winsock2.h>
#include <windows.h>
#define ST_THREADCALL WINAPI
#define WS_CALL WSAAPI
#endif

int wpath(const char *p, wchar_t *out, u32 cap);      /* device path (UTF-8) -> wide path; 0 if it does not fit */
void *ws_proc(const char *name);                      /* a function of the Winsock library, 0 if there is none */
