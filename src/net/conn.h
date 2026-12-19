#ifndef CONN_H
#define CONN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "net.h"
#include "protocol/protocol.h"

#define CONN_OUT_CAP 65536u

typedef enum {
    CONN_ERROR = -1,
    CONN_AGAIN = 0,
    CONN_OK = 1,
    CONN_CLOSED = 2
} ConnResult;

/*
 * A framed, non-blocking TCP connection. Conn embeds fixed buffers, so it is
 * about 74 KB and should live inside a heap object or static storage.
 */
typedef struct {
    NetSocket sock;
    ProtoBuffer in;
    uint8_t out_data[CONN_OUT_CAP];
    size_t out_start;
    size_t out_count;
    bool open;
} Conn;

void conn_init(Conn *conn);
bool conn_open(Conn *conn, NetSocket sock);
void conn_close(Conn *conn);
bool conn_is_open(const Conn *conn);

/* Queues one complete frame. Returns false if the peer is too slow / queue full. */
bool conn_send(Conn *conn, uint8_t kind, const void *payload, size_t length);
bool conn_send_empty(Conn *conn, uint8_t kind);
/* Queues an already framed wire buffer (output of protocol_frame_encode or a typed encoder). */
bool conn_send_wire(Conn *conn, const uint8_t *wire, size_t wire_len);

/* Sends queued bytes without blocking. CONN_AGAIN means pending data remains. */
ConnResult conn_flush(Conn *conn);

/*
 * Reads and parses at most one frame. CONN_OK means out holds a frame;
 * CONN_AGAIN means no complete frame is ready yet.
 */
ConnResult conn_receive(Conn *conn, ProtoFrame *out);

#endif /* CONN_H */
