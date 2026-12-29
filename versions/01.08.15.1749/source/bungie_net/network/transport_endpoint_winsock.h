#ifndef __TRANSPORT_ENDPOINT_WINSOCK_H__
#define __TRANSPORT_ENDPOINT_WINSOCK_H__

/* ---------- headers */

#include "bungie_net/network/transport_address.h"

/* ---------- constants */

enum
{
	_endpoint_connected_bit = 0,
	_endpoint_listening_bit,
	_endpoint_readable_bit,
	_endpoint_in_set_bit,
	_endpoint_non_blocking_bit,
	_endpoint_clientside_bit
};

/* ---------- types */

struct transport_endpoint
{
	unsigned int socket;
	unsigned char flags;
	char type;
	short error;
};

struct transport_connect_process;

/* ---------- prototypes */

struct transport_endpoint *create_transport_endpoint(long type);
void delete_transport_endpoint(struct transport_endpoint *ep);
long get_endpoint_type(struct transport_endpoint *ep);
long read_endpoint(struct transport_endpoint *ep, void *buffer, long length);
long write_endpoint(struct transport_endpoint *ep, void const *buffer, long length);
boolean endpoint_readable(struct transport_endpoint *ep, unsigned short timeout_milliseconds);
boolean endpoint_writeable(struct transport_endpoint *ep, unsigned short timeout_milliseconds);
boolean endpoint_connected(struct transport_endpoint *ep);
long endpoint_listening(struct transport_endpoint *ep);
long endpoint_blocking(struct transport_endpoint *ep);
short get_endpoint_error(struct transport_endpoint *ep);
long endpoint_equivalent(struct transport_endpoint *a, struct transport_endpoint *b);
char const *winsock_error_to_string(long error_code);
short get_endpoint_address(struct transport_endpoint *ep, struct transport_address *address);
short set_endpoint_blocking(struct transport_endpoint *ep, long blocking);
short bind_endpoint(struct transport_endpoint *ep, struct transport_address const *address);
short connect_endpoint(struct transport_endpoint *ep, struct transport_address const *address);
void disconnect_endpoint(struct transport_endpoint *ep);
short connect_endpoint_async(struct transport_endpoint *ep, struct transport_address const *address, struct transport_connect_process **process_ref_ptr);
void cancel_connect_process(struct transport_connect_process *input);
short listen_endpoint(struct transport_endpoint *ep);
struct transport_endpoint *accept_endpoint(struct transport_endpoint *listening_endpoint);
long read_from_endpoint(struct transport_endpoint *ep, void *buffer, long length, struct transport_address *src_addr);
long write_to_endpoint(struct transport_endpoint *ep, void const *buffer, long length, struct transport_address const *dest_addr);
short reject_endpoint(struct transport_endpoint *listening_endpoint);

#endif
