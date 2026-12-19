#ifndef NET_H
#define NET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A socket handle. -1 is always invalid. */
typedef intptr_t NetSocket;
#define NET_SOCKET_INVALID ((NetSocket)-1)

typedef enum {
    NET_OK = 1,
    NET_WOULD_BLOCK = 0,
    NET_CLOSED = -1,
    NET_ERROR = -2
} NetResult;

/* Process-wide socket startup. net_init is idempotent. */
bool net_init(void);
void net_shutdown(void);

/* Last native socket error (WSAGetLastError / errno), for logging only. */
int net_last_error(void);

/* Server side: non-blocking listener on all interfaces (host NULL) or a specific IPv4 address. */
NetResult net_tcp_listen(const char *port, int backlog, NetSocket *out);
NetResult net_tcp_listen_at(const char *host, const char *port, int backlog, NetSocket *out);
NetResult net_tcp_accept(NetSocket listener, NetSocket *out);
bool net_socket_port(NetSocket sock, uint16_t *port_out);

/*
 * Client side: resolves and starts a non-blocking connect. Returns
 * NET_SOCKET_INVALID only if resolution or socket creation failed; otherwise
 * poll net_connect_poll until it returns NET_OK or NET_ERROR.
 */
NetSocket net_tcp_connect_start(const char *host, const char *port);
NetResult net_connect_poll(NetSocket sock);

/* Non-blocking TCP I/O. */
NetResult net_send(NetSocket sock, const void *data, size_t len, size_t *sent);
NetResult net_recv(NetSocket sock, void *buffer, size_t cap, size_t *received);
void net_close(NetSocket sock);

#endif /* NET_H */
