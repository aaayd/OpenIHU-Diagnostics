/* platform.h - what the service needs of the system it runs on. Taken from SPAppstore and trimmed; what is new here
 * (UDP, the unit's own state) is looked up while running, so that a function this unit lacks is a missing reading and
 * not a program that does not start. */
#pragma once
#include "util/util.h"

/* Paths are UTF-8 with backslashes, as on the unit ("\\HDD3\\Qt\\..."). On a PC
 * the platform layer puts them under the --root folder. */
void pl_init(const char *root);
void *pl_alloc(u32 n);                                /* zeroed; NULL on failure */
void pl_free(void *p);
u32 pl_ticks(void);
#ifndef ST_IHU
extern u32 pl_ticks_from;
extern const char *pl_test_gateway;                     /* what the tests' stand-in unit has for a gateway */
#endif
void pl_sleep(u32 ms);
void pl_log_open(const char *path);
void pl_log(const char *fmt, ...);
u32 pl_unix(void);                                    /* seconds since 1970, UTC, by the unit's clock */
int pl_thread(void (*fn)(void *), void *arg);
void pl_lock(void);                                   /* one lock for all shared state; may be taken again by its owner */
void pl_unlock(void);
void *pl_shared(const wchar_t *name, u32 size);
int pl_single_instance(void);                         /* 0 if another service already runs */

typedef void *pl_file;
#define PL_APPEND 2
pl_file pl_open(const char *path, int write);         /* write 1: create or truncate, PL_APPEND: go on at the end */
int pl_read(pl_file f, void *buf, u32 n);             /* bytes read, -1 on error */
int pl_write(pl_file f, const void *buf, u32 n);      /* 0 ok, -1 error */
int pl_flush(pl_file f);
int pl_seek(pl_file f, u32 pos);
u32 pl_size(pl_file f);
void pl_close(pl_file f);
int pl_exists(const char *path);
int pl_isdir(const char *path);
int pl_mkdirs(const char *path);
int pl_delete(const char *path);
int pl_rmtree(const char *path);
int pl_rename(const char *from, const char *to);
int pl_copy(const char *from, const char *to);
int pl_space(const char *path, double *free_mb, double *total_mb);
void *pl_read_all(const char *path, u32 *size, u32 max); /* terminated with a 0 byte */
int pl_write_all(const char *path, const void *data, u32 n);   /* all or nothing, also when the power goes */
typedef void (*pl_list_fn)(void *ctx, const char *name, int isdir);
int pl_list(const char *dir, pl_list_fn fn, void *ctx);

/* ---- network. Addresses are IPv4, in network order. ------------------------------------ */
int pl_net_init(void);
int pl_parse_ip(const char *s, u32 *out);             /* "1.2.3.4"; 0 if it is not one */
int pl_connect(u32 ip, u16 port, u32 timeout_ms, char *why, u32 whycap);   /* socket or -1 */
int pl_listen_loopback(u16 port);
int pl_accept(int ls, u32 timeout_ms);                /* socket, -1 error, -2 timeout */
int pl_send(int s, const void *buf, u32 n);           /* 0 ok, -1 error */
int pl_recv(int s, void *buf, u32 n, u32 timeout_ms); /* bytes, 0 closed, -1 error, -2 timeout */
void pl_closesock(int s);
int pl_udp_open(void);                                /* may broadcast; -1 if not to be had */
int pl_udp_send(int s, u32 ip, u16 port, const void *buf, u32 n);
int pl_udp_recv(int s, void *buf, u32 n, u32 *from, u32 timeout_ms);   /* as pl_recv */
/* The unit's firewall: lets this app reach one address on one port (tcp and, for DoIP, udp) while the link is open. 0 ok */
int pl_allow_out(u32 ip, u16 port, int udp);
void pl_allow_end(void);

/* ---- the unit itself (unit_ihu.c, unit_pc.c). Anything that could not be read is left at PL_NONE. ----------- */
#define PL_NONE 0xFFFFFFFFu
typedef struct {
  u32 mem_total_kb, mem_free_kb;
  u32 cpus, idle_ms;                                  /* idle_ms: since the start, all processors together */
  u32 os_major, os_minor, os_build;
  u32 screen_w, screen_h;
  u32 board_rev, board_struct;                        /* as SPAppstore reads them */
} pl_unit;
void pl_unit_read(pl_unit *u);
typedef void (*pl_proc_fn)(void *ctx, const char *name, u32 id, u32 threads);
int pl_processes(pl_proc_fn fn, void *ctx);           /* -1: this unit does not tell */
typedef void (*pl_net_fn)(void *ctx, const char *name, const char *what, u32 type, const char *ip, const char *mask, const char *gateway);
int pl_adapters(pl_net_fn fn, void *ctx);
typedef void (*pl_sock_fn)(void *ctx, int udp, u32 ip, u32 port, u32 to, u32 to_port, u32 state);
int pl_sockets(pl_sock_fn fn, void *ctx);             /* the network connections of all programs */
typedef void (*pl_drv_fn)(void *ctx, const char *name, const char *key);
int pl_drivers(pl_drv_fn fn, void *ctx);              /* the drivers that are loaded: HKLM\Drivers\Active */
