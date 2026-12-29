#ifndef __NETWORK_CONNECTION_H__
#define __NETWORK_CONNECTION_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/message_header.h"
#include "bungie_net/network/transport_address.h"

/* ---------- constants */

enum
{
	DATAGRAM_MAXIMUM_SIZE = 400,
	RELIABLE_MESSAGE_MAXIMUM_SIZE = 2048
};

enum
{
	_connection_create_server_bit = 0,
	_connection_create_clientside_client_bit,
	_connection_create_serverside_client_bit,
	NUMBER_OF_CONNECTION_CREATE_FLAGS
};

/* ---------- types */

struct network_connection;
struct transport_endpoint;
struct transport_connect_process;

typedef void (*network_connection_rejection_procedure)(struct transport_endpoint *endpoint);

/* ---------- prototypes */

void network_connection_initialize(void);
struct network_connection *network_connection_new(unsigned long flags, unsigned short well_known_port);
void network_connection_delete(struct network_connection *connection);
void network_server_allow_client_connections(struct network_connection *server_connection, boolean allow_client_connections);
boolean network_connection_connected(struct network_connection *connection);
boolean network_connection_write(struct network_connection *connection, message_header *message, unsigned short buffer_size, struct transport_address const *dest_address, boolean reliable);
boolean network_connection_read(struct network_connection *connection, message_header *message, unsigned short *buffer_size, struct transport_address *source_address);
boolean network_server_close_client_connection(struct network_connection *server_connection, struct network_connection *client_connection);
boolean network_connection_idle(struct network_connection *connection, long timeout, struct network_connection **new_client_connection);
void network_connection_get_address(struct network_connection *connection, struct transport_address *reliable_address, struct transport_address *unreliable_address);
boolean network_connection_connect(struct network_connection *connection, struct transport_address const *remote_address, struct transport_connect_process **process_ref_ptr);
boolean network_connection_disconnect(struct network_connection *connection);
void network_connection_set_connection_rejection_procedure(struct network_connection *connection, network_connection_rejection_procedure connection_rejection_procedure);
boolean network_connection_server_accept_client_connection(struct network_connection *server_connection, struct network_connection *client_connection);
boolean network_connection_active(struct network_connection *connection);
boolean network_connection_going_stale(struct network_connection *connection);
void network_connection_keep_alive(struct network_connection *connection);

/* ---------- globals */

extern boolean global_connection_dont_timeout;

#endif
