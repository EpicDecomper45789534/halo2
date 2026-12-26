#ifndef __TRANSPORT_ENDPOINT_SET_WINSOCK_H__
#define __TRANSPORT_ENDPOINT_SET_WINSOCK_H__

/* ---------- headers */

#include "bungie_net/network/transport_endpoint_winsock.h"

/* ---------- forward declarations */

struct transport_endpoint_set;

/* ---------- prototypes */

long transport_initialize(void);
short transport_dispose(void);
boolean transport_network_available(void);
short transport_server_initialize(void);
short transport_server_terminate(void);
void transport_push_key(void const *key, void const *key_id);
void transport_pop_key(void);
void transport_get_nonce(void *dst, long bytes);
boolean transport_nonce_is_equal(void const *src, void const *dst);
boolean transport_is_nonce(void const *src, long bytes);
void transport_client_stop(void);

struct transport_endpoint_set *create_endpoint_set(short max_endpoints);
short delete_endpoint_set(struct transport_endpoint_set *set);
long poll_endpoint_set(struct transport_endpoint_set *set, unsigned short timeout_milliseconds);
long add_endpoint_to_set(struct transport_endpoint *ep, struct transport_endpoint_set *set);
long remove_endpoint_from_set(struct transport_endpoint *ep, struct transport_endpoint_set *set);
void rewind_endpoint_set(struct transport_endpoint_set *set);
struct transport_endpoint *get_next_endpoint_from_set(struct transport_endpoint_set *set);
short count_endpoints_in_set(struct transport_endpoint_set *set);
void transport_client_start(void const *host_address, void const *key, void const *key_id, unsigned short port, struct transport_address *address);

#endif
