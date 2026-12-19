#ifndef RELAY_H
#define RELAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RELAY_DEFAULT_PORT 7777

typedef struct Relay Relay;

/*
 * Creates a relay listening on all interfaces (IPv4). port may be 0 for an
 * ephemeral port; query the chosen port with relay_port. Returns NULL on
 * failure and writes a short reason into err when err_cap > 0.
 */
Relay *relay_create(uint16_t port, char *err, size_t err_cap);
void relay_destroy(Relay *relay);
uint16_t relay_port(const Relay *relay);

/* One non-blocking pass: accept, read, route, flush, expire. */
void relay_poll(Relay *relay);

/* Portable short sleep for the server main loop. */
void relay_sleep_ms(unsigned milliseconds);

#endif /* RELAY_H */
