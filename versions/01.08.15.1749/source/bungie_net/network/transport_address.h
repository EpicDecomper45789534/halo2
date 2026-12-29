#ifndef __TRANSPORT_ADDRESS_H__
#define __TRANSPORT_ADDRESS_H__

/* ---------- headers */

#include "bungie_net/network/transport.h"

/* ---------- types */

union ip_address
{
	unsigned long ipv4_address;
	unsigned char bytes[IPV6_ADDRESS_LENGTH];
	unsigned short words[IPV6_ADDRESS_LENGTH / 2];
};

struct transport_address
{
	union ip_address address;
	unsigned short address_length;
	unsigned short port;
	char *file_socket_name;
};

/* ---------- prototypes */

struct transport_address *create_transport_address(union ip_address const *address, unsigned short address_length, unsigned short port);
void delete_transport_address(struct transport_address *address);
long transport_address_equivalent(struct transport_address const *a, struct transport_address const *b);
char *transport_address_to_string(struct transport_address const *addr);
char const *transport_error_to_string(short error);

#endif
