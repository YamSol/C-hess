#include "conn.h"

#include <string.h>

void conn_init(Conn *conn)
{
    memset(conn, 0, sizeof(*conn));
    conn->sock = NET_SOCKET_INVALID;
}

bool conn_open(Conn *conn, NetSocket sock)
{
    if (sock == NET_SOCKET_INVALID) return false;
    conn_init(conn);
    conn->sock = sock;
    conn->open = true;
    return true;
}

void conn_close(Conn *conn)
{
    if (!conn) return;
    if (conn->sock != NET_SOCKET_INVALID) net_close(conn->sock);
    conn->sock = NET_SOCKET_INVALID;
    conn->open = false;
    conn->out_start = 0;
    conn->out_count = 0;
    conn->in.len = 0;
}

bool conn_is_open(const Conn *conn)
{
    return conn && conn->open;
}

bool conn_send(Conn *conn, uint8_t kind, const void *payload, size_t length)
{
    if (!conn || !conn->open) return false;
    if (length > PROTOCOL_MAX_PAYLOAD) return false;

    size_t frame_size = PROTOCOL_HEADER_SIZE + length;
    if (frame_size > CONN_OUT_CAP) return false;

    if (conn->out_start + conn->out_count + frame_size > CONN_OUT_CAP) {
        if (conn->out_count > 0 && conn->out_start > 0) {
            memmove(conn->out_data, conn->out_data + conn->out_start, conn->out_count);
            conn->out_start = 0;
        }
        if (conn->out_count + frame_size > CONN_OUT_CAP) return false;
    }

    size_t encoded = 0;
    size_t space = CONN_OUT_CAP - (conn->out_start + conn->out_count);
    if (!protocol_frame_encode(kind, payload, length,
                               conn->out_data + conn->out_start + conn->out_count,
                               space, &encoded)) {
        return false;
    }
    conn->out_count += encoded;
    return true;
}

bool conn_send_empty(Conn *conn, uint8_t kind)
{
    return conn_send(conn, kind, NULL, 0);
}

bool conn_send_wire(Conn *conn, const uint8_t *wire, size_t wire_len)
{
    if (!conn || !conn->open || !wire) return false;
    if (wire_len < PROTOCOL_HEADER_SIZE || wire_len > PROTOCOL_FRAME_CAP) return false;

    if (conn->out_start + conn->out_count + wire_len > CONN_OUT_CAP) {
        if (conn->out_count > 0 && conn->out_start > 0) {
            memmove(conn->out_data, conn->out_data + conn->out_start, conn->out_count);
            conn->out_start = 0;
        }
        if (conn->out_count + wire_len > CONN_OUT_CAP) return false;
    }

    memcpy(conn->out_data + conn->out_start + conn->out_count, wire, wire_len);
    conn->out_count += wire_len;
    return true;
}

ConnResult conn_flush(Conn *conn)
{
    if (!conn || !conn->open) return CONN_CLOSED;

    while (conn->out_count > 0) {
        size_t sent = 0;
        NetResult result = net_send(conn->sock, conn->out_data + conn->out_start, conn->out_count, &sent);
        if (result == NET_OK) {
            conn->out_start += sent;
            conn->out_count -= sent;
            if (conn->out_count == 0) conn->out_start = 0;
            continue;
        }
        if (result == NET_WOULD_BLOCK) return CONN_AGAIN;
        return result == NET_CLOSED ? CONN_CLOSED : CONN_ERROR;
    }

    conn->out_start = 0;
    return CONN_OK;
}

ConnResult conn_receive(Conn *conn, ProtoFrame *out)
{
    if (!conn || !conn->open || !out) return CONN_ERROR;

    for (;;) {
        ProtoParseResult parsed = protocol_buffer_parse(&conn->in, out);
        if (parsed == PROTO_PARSE_OK) return CONN_OK;
        if (parsed == PROTO_PARSE_ERROR) return CONN_ERROR;

        if (conn->in.len >= sizeof(conn->in.data)) return CONN_ERROR;

        size_t received = 0;
        NetResult result = net_recv(conn->sock, conn->in.data + conn->in.len,
                                    sizeof(conn->in.data) - conn->in.len, &received);
        if (result == NET_WOULD_BLOCK) return CONN_AGAIN;
        if (result == NET_CLOSED) return CONN_CLOSED;
        if (result == NET_ERROR) return CONN_ERROR;
        conn->in.len += received;
    }
}
