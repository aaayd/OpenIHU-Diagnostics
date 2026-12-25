/* sockets.c - TCP and UDP, used the same way on the IHU and on a PC. */
#include "util/util.h"
#include "platform/platform.h"
#include "platform/win.h"

#define ST_FIONBIO 0x8004667Eu

int pl_net_init(void)
{
  static int done;
  char data[1024];
  if (done) return 0;
  if (WSAStartup(0x0202, (void *)data)) return -1;
  done = 1;
  return 0;
}

static u16 swap16(u16 v) { return (u16)((v << 8) | (v >> 8)); }

static int wait_sock(SOCKET s, int for_write, u32 timeout_ms)
{
  fd_set set, err;
  struct timeval tv;
  int r;
  set.fd_count = 1; set.fd_array[0] = s;
  err.fd_count = 1; err.fd_array[0] = s;
  tv.tv_sec = (long)(timeout_ms / 1000u);
  tv.tv_usec = (long)((timeout_ms % 1000u) * 1000u);
  r = select(0, for_write ? 0 : &set, for_write ? &set : 0, &err, &tv);
  if (r == 0) return -2;
  if (r < 0) return -1;
  if (for_write && !set.fd_count) return -1;       /* only the error set fired */
  return 0;
}

int pl_parse_ip(const char *s, u32 *out)
{
  u32 parts = 0, v = 0, digits = 0, ip = 0;
  for (;; s++) {
    if (*s >= '0' && *s <= '9') { v = v * 10 + (u32)(*s - '0'); if (++digits > 3 || v > 255) return 0; }
    else if (*s == '.' || *s == 0) {
      if (!digits) return 0;
      ip |= v << (8 * parts);                       /* network byte order in memory */
      parts++; v = 0; digits = 0;
      if (*s == 0) break;
      if (parts > 3) return 0;
    } else return 0;
  }
  if (parts != 4) return 0;
  *out = ip;
  return 1;
}

/* what the numbers mean that a blocked or missing connection gives */
static const char *net_reason(int e)
{
  return e == 10013 ? "the head unit's firewall did not permit it" : e == 10060 || e == -2 ? "no answer" : e == 10061 ? "refused: nothing is listening there"
       : e == 10050 || e == 10051 || e == 10065 ? "there is no route to that address; is the head unit on the adapter's Wi-Fi?" : "it failed";
}

int pl_connect(u32 ip, u16 port, u32 timeout_ms, char *why, u32 whycap)
{
  struct sockaddr_in sa;
  const u8 *b = (const u8 *)&ip;
  u32 on = 1, off = 0;
  int e = 0;
  SOCKET s;
  if (pl_net_init()) { st_copy(why, whycap, "the network could not be started"); return -1; }
  s = socket(2, 1, 6);                                /* AF_INET, SOCK_STREAM, IPPROTO_TCP */
  if (s == (SOCKET)~(SOCKET)0) { st_copy(why, whycap, "no socket could be made"); return -1; }
  memset(&sa, 0, sizeof sa);
  sa.sin_family = 2;
  sa.sin_port = swap16(port);
  memcpy(&sa.sin_addr, &ip, 4);
  ioctlsocket(s, (long)ST_FIONBIO, (void *)&on);
  if (connect(s, (void *)&sa, sizeof sa) != 0) {
    e = WSAGetLastError();
    if (e == 10035) {
      e = wait_sock(s, 1, timeout_ms);
      if (e == -1) {                                  /* the socket holds the reason */
        int so = 0, n = sizeof so;
        if (getsockopt(s, 0xffff, 0x1007, (void *)&so, &n) == 0 && so) e = so;
      }
    }
  }
  if (e) {
    closesocket(s);
    st_fmt(why, whycap, "%u.%u.%u.%u:%u: %s (%d)", (u32)b[0], (u32)b[1], (u32)b[2], (u32)b[3], (u32)port, net_reason(e), e);
    return -1;
  }
  ioctlsocket(s, (long)ST_FIONBIO, (void *)&off);
  return (int)s;
}

/* ---- UDP: its functions are not known to be exported by every unit's ws2.dll, so they are looked up ------------ */

typedef int (WS_CALL *sendto_fn)(SOCKET, const char *, int, int, const void *, int);
typedef int (WS_CALL *recvfrom_fn)(SOCKET, char *, int, int, void *, int *);
typedef int (WS_CALL *setopt_fn)(SOCKET, int, int, const char *, int);
static sendto_fn g_sendto;
static recvfrom_fn g_recvfrom;

int pl_udp_open(void)
{
  setopt_fn setopt;
  SOCKET s;
  u32 on = 1;
  if (pl_net_init()) return -1;
  g_sendto = (sendto_fn)ws_proc("sendto");
  g_recvfrom = (recvfrom_fn)ws_proc("recvfrom");
  setopt = (setopt_fn)ws_proc("setsockopt");
  if (!g_sendto || !g_recvfrom || !setopt) return -1;
  s = socket(2, 2, 17);                               /* AF_INET, SOCK_DGRAM, IPPROTO_UDP */
  if (s == (SOCKET)~(SOCKET)0) return -1;
  setopt(s, 0xffff, 0x20, (const char *)&on, 4);      /* SO_BROADCAST */
  return (int)s;
}

int pl_udp_send(int s, u32 ip, u16 port, const void *buf, u32 n)
{
  struct sockaddr_in sa;
  memset(&sa, 0, sizeof sa);
  sa.sin_family = 2;
  sa.sin_port = swap16(port);
  memcpy(&sa.sin_addr, &ip, 4);
  return g_sendto((SOCKET)s, buf, (int)n, 0, &sa, sizeof sa) == (int)n ? 0 : -1;
}

int pl_udp_recv(int s, void *buf, u32 n, u32 *from, u32 timeout_ms)
{
  struct sockaddr_in sa;
  int len = sizeof sa, r = wait_sock((SOCKET)s, 0, timeout_ms);
  if (r) return r;
  memset(&sa, 0, sizeof sa);
  r = g_recvfrom((SOCKET)s, buf, (int)n, 0, &sa, &len);
  if (r < 0) return -1;
  memcpy(from, &sa.sin_addr, 4);
  return r;
}

int pl_listen_loopback(u16 port)
{
  struct sockaddr_in sa;
  SOCKET s;
  if (pl_net_init()) return -1;
  s = socket(2, 1, 6);
  if (s == (SOCKET)~(SOCKET)0) return -1;
  memset(&sa, 0, sizeof sa);
  sa.sin_family = 2;
  sa.sin_port = swap16(port);
  ((u8 *)&sa.sin_addr)[0] = 127; ((u8 *)&sa.sin_addr)[3] = 1;    /* 127.0.0.1 only */
  if (bind(s, (void *)&sa, sizeof sa) != 0 || listen(s, 8) != 0) { closesocket(s); return -1; }
  return (int)s;
}

int pl_accept(int ls, u32 timeout_ms)
{
  SOCKET s;
  int r = wait_sock((SOCKET)ls, 0, timeout_ms);
  if (r) return r;
  s = accept((SOCKET)ls, 0, 0);
  return s == (SOCKET)~(SOCKET)0 ? -1 : (int)s;
}

int pl_send(int s, const void *buf, u32 n)
{
  const char *p = buf;
  while (n) {
    int r = send((SOCKET)s, p, (int)(n > 16384 ? 16384 : n), 0);
    if (r <= 0) return -1;
    p += r; n -= (u32)r;
  }
  return 0;
}

int pl_recv(int s, void *buf, u32 n, u32 timeout_ms)
{
  int r = wait_sock((SOCKET)s, 0, timeout_ms);
  if (r == -2) return -2;
  r = recv((SOCKET)s, buf, (int)n, 0);
  return r < 0 ? -1 : r;
}

void pl_closesock(int s) { closesocket((SOCKET)s); }
