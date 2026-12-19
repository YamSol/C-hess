#include "net.h"

#include <errno.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int NetSockLen;
typedef SOCKET NetNative;
#define NET_INVALID_NATIVE INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
typedef socklen_t NetSockLen;
typedef int NetNative;
#define NET_INVALID_NATIVE (-1)
#endif

#if defined(_WIN32)
static bool winsock_ready;
#endif

static NetSocket native_to_net(NetNative native)
{
    return (native == NET_INVALID_NATIVE) ? NET_SOCKET_INVALID : (NetSocket)native;
}

static NetNative net_to_native(NetSocket sock)
{
    return (NetNative)sock;
}

static bool native_invalid(NetNative native)
{
    return native == NET_INVALID_NATIVE;
}

bool net_init(void)
{
#if defined(_WIN32)
    if (winsock_ready) return true;
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
    winsock_ready = true;
    return true;
#else
    return true;
#endif
}

void net_shutdown(void)
{
#if defined(_WIN32)
    if (winsock_ready) {
        WSACleanup();
        winsock_ready = false;
    }
#endif
}

int net_last_error(void)
{
#if defined(_WIN32)
    return WSAGetLastError();
#else
    return errno;
#endif
}

static bool would_block_error(int error)
{
#if defined(_WIN32)
    return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS;
#else
    return error == EAGAIN || error == EWOULDBLOCK || error == EINPROGRESS;
#endif
}

static bool closed_error(int error)
{
#if defined(_WIN32)
    return error == WSAECONNRESET || error == WSAECONNABORTED || error == WSAENOTCONN;
#else
    return error == ECONNRESET || error == EPIPE || error == ENOTCONN;
#endif
}

static bool set_nonblocking(NetSocket sock)
{
    NetNative native = net_to_native(sock);
#if defined(_WIN32)
    u_long mode = 1;
    long command = (long)(int)FIONBIO;
    return ioctlsocket(native, command, &mode) == 0;
#else
    int flags = fcntl(native, F_GETFL, 0);
    if (flags < 0) return false;
    return fcntl(native, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

static void set_nodelay(NetSocket sock)
{
    NetNative native = net_to_native(sock);
    int one = 1;
    (void)setsockopt(native, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, (NetSockLen)sizeof(one));
}

NetResult net_tcp_listen(const char *port, int backlog, NetSocket *out)
{
    return net_tcp_listen_at(NULL, port, backlog, out);
}

NetResult net_tcp_listen_at(const char *host, const char *port, int backlog, NetSocket *out)
{
    if (!out) return NET_ERROR;
    *out = NET_SOCKET_INVALID;

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = host ? 0 : AI_PASSIVE;

    struct addrinfo *results = NULL;
    if (getaddrinfo(host, port, &hints, &results) != 0) return NET_ERROR;

    NetResult result = NET_ERROR;
    for (struct addrinfo *ai = results; ai != NULL; ai = ai->ai_next) {
        NetNative native = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (native_invalid(native)) continue;

        int one = 1;
#if defined(_WIN32)
        /* On Windows SO_REUSEADDR lets a second socket steal an active port. */
        (void)setsockopt(native, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&one, (NetSockLen)sizeof(one));
#else
        (void)setsockopt(native, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, (NetSockLen)sizeof(one));
#endif

        if (bind(native, ai->ai_addr, (NetSockLen)ai->ai_addrlen) != 0 ||
            listen(native, backlog) != 0) {
            net_close(native_to_net(native));
            continue;
        }

        NetSocket sock = native_to_net(native);
        if (!set_nonblocking(sock)) {
            net_close(sock);
            continue;
        }
        *out = sock;
        result = NET_OK;
        break;
    }

    freeaddrinfo(results);
    return result;
}

NetResult net_tcp_accept(NetSocket listener, NetSocket *out)
{
    if (!out) return NET_ERROR;
    *out = NET_SOCKET_INVALID;

    NetNative native = accept(net_to_native(listener), NULL, NULL);
    if (native_invalid(native)) {
        return would_block_error(net_last_error()) ? NET_WOULD_BLOCK : NET_ERROR;
    }

    NetSocket sock = native_to_net(native);
    if (!set_nonblocking(sock)) {
        net_close(sock);
        return NET_ERROR;
    }
    set_nodelay(sock);
    *out = sock;
    return NET_OK;
}

bool net_socket_port(NetSocket sock, uint16_t *port_out)
{
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    NetSockLen len = (NetSockLen)sizeof(addr);
    if (getsockname(net_to_native(sock), (struct sockaddr *)&addr, &len) != 0) return false;
    *port_out = ntohs(addr.sin_port);
    return true;
}

NetSocket net_tcp_connect_start(const char *host, const char *port)
{
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    struct addrinfo *results = NULL;
    if (getaddrinfo(host, port, &hints, &results) != 0) return NET_SOCKET_INVALID;

    NetSocket connected = NET_SOCKET_INVALID;
    for (struct addrinfo *ai = results; ai != NULL; ai = ai->ai_next) {
        NetNative native = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (native_invalid(native)) continue;

        NetSocket sock = native_to_net(native);
        if (!set_nonblocking(sock)) {
            net_close(sock);
            continue;
        }

        int rc = connect(native, ai->ai_addr, (NetSockLen)ai->ai_addrlen);
        if (rc == 0) {
            set_nodelay(sock);
            connected = sock;
            break;
        }

        int error = net_last_error();
#if defined(_WIN32)
        bool in_progress = error == WSAEWOULDBLOCK || error == WSAEINPROGRESS || error == WSAEINVAL;
#else
        bool in_progress = error == EINPROGRESS || error == EINTR;
#endif
        if (in_progress) {
            connected = sock;
            break;
        }
        net_close(sock);
    }

    freeaddrinfo(results);
    return connected;
}

NetResult net_connect_poll(NetSocket sock)
{
    NetNative native = net_to_native(sock);

    fd_set writable;
    fd_set except_set;
    FD_ZERO(&writable);
    FD_ZERO(&except_set);
    FD_SET(native, &writable);
    FD_SET(native, &except_set);

    struct timeval timeout;
    timeout.tv_sec = 0;
    timeout.tv_usec = 0;

#if defined(_WIN32)
    int nfds = 0;
#else
    int nfds = native + 1;
#endif

    int rc = select(nfds, NULL, &writable, &except_set, &timeout);
    if (rc < 0) return NET_ERROR;
    if (rc == 0) return NET_WOULD_BLOCK;
    if (FD_ISSET(native, &except_set) && !FD_ISSET(native, &writable)) return NET_ERROR;

    int so_error = 0;
    NetSockLen len = (NetSockLen)sizeof(so_error);
    if (getsockopt(native, SOL_SOCKET, SO_ERROR, (char *)&so_error, &len) != 0) return NET_ERROR;
    if (so_error != 0) return NET_ERROR;

    set_nodelay(sock);
    return NET_OK;
}

NetResult net_send(NetSocket sock, const void *data, size_t len, size_t *sent)
{
    if (sent) *sent = 0;
    if (len == 0) return NET_OK;

    NetNative native = net_to_native(sock);
#if defined(_WIN32)
    int chunk = (len > (1u << 20)) ? (1 << 20) : (int)len;
    int rc = send(native, (const char *)data, chunk, 0);
    if (rc == SOCKET_ERROR) {
        int error = WSAGetLastError();
        if (would_block_error(error)) return NET_WOULD_BLOCK;
        return closed_error(error) ? NET_CLOSED : NET_ERROR;
    }
    if (rc == 0) return NET_CLOSED;
    if (sent) *sent = (size_t)rc;
    return NET_OK;
#else
    for (;;) {
        int flags = 0;
#ifdef MSG_NOSIGNAL
        flags = MSG_NOSIGNAL;
#endif
        ssize_t rc = send(native, data, len, flags);
        if (rc < 0) {
            int error = errno;
            if (error == EINTR) continue;
            if (would_block_error(error)) return NET_WOULD_BLOCK;
            return closed_error(error) ? NET_CLOSED : NET_ERROR;
        }
        if (rc == 0) return NET_CLOSED;
        if (sent) *sent = (size_t)rc;
        return NET_OK;
    }
#endif
}

NetResult net_recv(NetSocket sock, void *buffer, size_t cap, size_t *received)
{
    if (received) *received = 0;
    if (cap == 0) return NET_OK;

    NetNative native = net_to_native(sock);
#if defined(_WIN32)
    int chunk = (cap > (1u << 20)) ? (1 << 20) : (int)cap;
    int rc = recv(native, (char *)buffer, chunk, 0);
    if (rc == 0) return NET_CLOSED;
    if (rc == SOCKET_ERROR) {
        int error = WSAGetLastError();
        if (would_block_error(error)) return NET_WOULD_BLOCK;
        return closed_error(error) ? NET_CLOSED : NET_ERROR;
    }
    if (received) *received = (size_t)rc;
    return NET_OK;
#else
    for (;;) {
        ssize_t rc = recv(native, buffer, cap, 0);
        if (rc == 0) return NET_CLOSED;
        if (rc < 0) {
            int error = errno;
            if (error == EINTR) continue;
            if (would_block_error(error)) return NET_WOULD_BLOCK;
            return closed_error(error) ? NET_CLOSED : NET_ERROR;
        }
        if (received) *received = (size_t)rc;
        return NET_OK;
    }
#endif
}

void net_close(NetSocket sock)
{
    if (sock == NET_SOCKET_INVALID) return;
    NetNative native = net_to_native(sock);
    if (native_invalid(native)) return;
#if defined(_WIN32)
    closesocket(native);
#else
    close(native);
#endif
}
