/*
NETWORK_CONNECTION.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "bungie_net/common/message_header.h"
#include "bungie_net/network/transport_address.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "bungie_net/network/transport_endpoint_winsock.h"
#include "memory/circular_queue.h"
#include "networking/network_connection.h"

#include <stdio.h>

#define THIS_FILE "c:\\halo\\SOURCE\\networking\\network_connection.c"

/* ---------- constants */

enum
{
	_connection_closed_bit = 4,
	_connection_going_stale_bit
};

enum
{
	MAXIMUM_RESERVED_NETWORK_PORT = 1023,
	MAXIMUM_SERVER_CLIENT_CONNECTIONS = 4,
	MAXIMUM_SERVER_ENDPOINTS = MAXIMUM_SERVER_CLIENT_CONNECTIONS + 1,
	SERVER_UNRELIABLE_INCOMING_QUEUE_SIZE = 16 * DATAGRAM_MAXIMUM_SIZE,
	CLIENT_RELIABLE_INCOMING_QUEUE_SIZE = 16 * RELIABLE_MESSAGE_MAXIMUM_SIZE,
	CLIENT_UNRELIABLE_INCOMING_QUEUE_SIZE = 4 * DATAGRAM_MAXIMUM_SIZE,
	CONNECTION_GOING_STALE_MILLISECONDS = 5000,
	CONNECTION_BLOCKED_WARNING_MILLISECONDS = 1000,
	TRAFFIC_LOG_NAME_LENGTH = 256,
	DATAGRAM_OVERHEAD_SIZE = 28,
	STREAM_OVERHEAD_SIZE = 40
};

enum
{
	_network_connection_traffic_event_open = 0,
	_network_connection_traffic_event_close,
	_network_connection_traffic_event_datagram_sent,
	_network_connection_traffic_event_datagram_received,
	_network_connection_traffic_event_stream_bytes_sent,
	_network_connection_traffic_event_stream_bytes_received,
	_network_connection_traffic_event_stream_message_sent,
	_network_connection_traffic_event_stream_message_received,
	NUMBER_OF_NETWORK_CONNECTION_TRAFFIC_EVENTS
};

/* ---------- macros */

#define TRAFFIC_LOG_SECONDS(connection) ((system_milliseconds() - (connection)->traffic_log_start_time) / 1000.0)

/* ---------- types */

struct network_connection
{
	struct transport_endpoint *reliable_endpoint;
	struct transport_endpoint *unreliable_endpoint;
	unsigned long last_activity;
	network_connection_rejection_procedure rejection_proc;
	struct circular_queue *reliable_incoming_queue;
	struct circular_queue *unreliable_incoming_queue;
#ifdef DEBUG
	FILE *traffic_log;
	unsigned long traffic_log_start_time;
	long datagrams_sent;
	long datagrams_received;
	long stream_messages_sent;
	long stream_messages_received;
#endif
	unsigned long flags;
	word well_known_port;
};

struct server_network_connection
{
	struct network_connection connection;
	struct transport_endpoint_set *endpoint_set;
	struct network_connection *client_list[MAXIMUM_SERVER_CLIENT_CONNECTIONS];
	boolean accepting_connections;
};

/* ---------- prototypes */

static struct network_connection *network_connection_create_client_from_endpoint(struct transport_endpoint *reliable_endpoint);
static boolean network_client_reliable_connection_read(struct network_connection *connection, message_header *message, word *buffer_size, struct transport_address *source_address);
static boolean network_client_unreliable_connection_read(struct network_connection *connection, message_header *message, word *buffer_size, struct transport_address *source_address);
static boolean network_connection_idle_server_reliable_endpoint(struct server_network_connection *connection, struct network_connection **new_client_connection);
static boolean network_connection_idle_client_reliable_endpoint(struct network_connection *connection);
#ifdef DEBUG
static void network_connection_log_traffic_event(struct network_connection *connection, long event, long amount);
#else
#define network_connection_log_traffic_event(connection, event, amount)
#endif

/* ---------- globals */

boolean global_connection_dont_timeout = FALSE;

/* ---------- public code */

void network_connection_initialize(
	void)
{
}

struct network_connection *network_connection_new(
	unsigned long flags,
	unsigned short well_known_port)
{
	struct network_connection *connection = NULL;
	long reliable_queue_size;
	long unreliable_queue_size;

	match_assert(THIS_FILE, 157, (flags&FLAG(_connection_create_server_bit))|| (flags&FLAG(_connection_create_clientside_client_bit)));

	if (flags & FLAG(_connection_create_server_bit))
	{
		struct server_network_connection *server;

		match_assert(THIS_FILE, 163, well_known_port > MAXIMUM_RESERVED_NETWORK_PORT);

		server = (struct server_network_connection *)match_calloc(THIS_FILE, 165, 1, sizeof(struct server_network_connection));
		if (server)
		{
			server->accepting_connections = TRUE;
			server->endpoint_set = create_endpoint_set(MAXIMUM_SERVER_ENDPOINTS);
			if (server->endpoint_set)
			{
				connection = &server->connection;
				reliable_queue_size = 0;
				unreliable_queue_size = SERVER_UNRELIABLE_INCOMING_QUEUE_SIZE;
			}
			else
			{
				network_connection_delete(&server->connection);
			}
		}
	}
	else if (flags & FLAG(_connection_create_clientside_client_bit))
	{
		connection = (struct network_connection *)match_calloc(THIS_FILE, 182, 1, sizeof(struct network_connection));
		if (connection)
		{
			reliable_queue_size = CLIENT_RELIABLE_INCOMING_QUEUE_SIZE;
			unreliable_queue_size = CLIENT_UNRELIABLE_INCOMING_QUEUE_SIZE;
		}
	}

	if (connection)
	{
		boolean success = FALSE;

		network_connection_keep_alive(connection);
		connection->flags = flags;
		connection->reliable_endpoint = create_transport_endpoint(_transport_type_tcp);
		if (connection->reliable_endpoint)
		{
			success = TRUE;
			if (flags & FLAG(_connection_create_server_bit))
			{
				struct transport_address address = { 0 };

				address.address_length = IPV4_ADDRESS_LENGTH;
				address.port = well_known_port;

				success = !bind_endpoint(connection->reliable_endpoint, &address) &&
					!set_endpoint_blocking(connection->reliable_endpoint, FALSE) &&
					!listen_endpoint(connection->reliable_endpoint) &&
					!(short)add_endpoint_to_set(connection->reliable_endpoint, ((struct server_network_connection *)connection)->endpoint_set);
			}

			if (success)
			{
				connection->unreliable_endpoint = create_transport_endpoint(_transport_type_udp);
				if (connection->unreliable_endpoint)
				{
					struct transport_address address;

					address.address_length = IPV4_ADDRESS_LENGTH;
					address.address.ipv4_address = 0;
					address.port = well_known_port;
					connection->well_known_port = well_known_port;

					success = !bind_endpoint(connection->unreliable_endpoint, &address) &&
						!set_endpoint_blocking(connection->unreliable_endpoint, FALSE);
				}
				else
				{
					success = FALSE;
				}
			}
		}

		if (success && reliable_queue_size)
		{
			connection->reliable_incoming_queue = circular_queue_new("incoming-reliable", reliable_queue_size);
			if (!connection->reliable_incoming_queue)
			{
				success = FALSE;
			}
		}

		if (success && unreliable_queue_size)
		{
			connection->unreliable_incoming_queue = circular_queue_new("incoming-unreliable", unreliable_queue_size);
			if (!connection->unreliable_incoming_queue)
			{
				success = FALSE;
			}
		}

		if (!success)
		{
			network_connection_delete(connection);
			connection = NULL;
		}
		else
		{
			network_connection_log_traffic_event(connection, _network_connection_traffic_event_open, 1);
		}
	}

	return connection;
}

void network_connection_delete(
	struct network_connection *connection)
{
	if (connection)
	{
		network_connection_log_traffic_event(connection, _network_connection_traffic_event_close, 1);

		if (connection->reliable_endpoint)
		{
			delete_transport_endpoint(connection->reliable_endpoint);
		}

		if (connection->unreliable_endpoint)
		{
			delete_transport_endpoint(connection->unreliable_endpoint);
		}

		if (connection->reliable_incoming_queue)
		{
			circular_queue_delete(connection->reliable_incoming_queue);
		}

		if (connection->unreliable_incoming_queue)
		{
			circular_queue_delete(connection->unreliable_incoming_queue);
		}

		if (connection->flags & FLAG(_connection_create_server_bit))
		{
			struct server_network_connection *server = (struct server_network_connection *)connection;

			if (server->client_list)
			{
				long client_index;

				for (client_index = 0; client_index < MAXIMUM_SERVER_CLIENT_CONNECTIONS; client_index++)
				{
					if (server->client_list[client_index])
					{
						if (server->endpoint_set)
						{
							remove_endpoint_from_set(server->client_list[client_index]->reliable_endpoint, server->endpoint_set);
						}
						network_connection_delete(server->client_list[client_index]);
					}
				}
			}

			if (server->endpoint_set)
			{
				delete_endpoint_set(server->endpoint_set);
			}
		}

		match_free(THIS_FILE, 325, connection);
	}
}

void network_server_allow_client_connections(
	struct network_connection *server_connection,
	boolean allow_client_connections)
{
	struct server_network_connection *server = (struct server_network_connection *)server_connection;

	match_assert(THIS_FILE, 337, server_connection);
	match_assert(THIS_FILE, 338, server_connection->flags&FLAG(_connection_create_server_bit));

	server->accepting_connections = allow_client_connections;
}

boolean network_connection_connected(
	struct network_connection *connection)
{
	match_assert(THIS_FILE, 348, connection);

	return ((connection->flags & FLAG(_connection_create_clientside_client_bit)) || (connection->flags & FLAG(_connection_create_serverside_client_bit))) &&
		connection->reliable_endpoint &&
		endpoint_connected(connection->reliable_endpoint);
}

boolean network_connection_write(
	struct network_connection *connection,
	message_header *message,
	unsigned short buffer_size,
	struct transport_address const *dest_address,
	boolean reliable)
{
	boolean success;
	long result = 0;

	match_assert(THIS_FILE, 368, message);
	match_assert(THIS_FILE, 369, buffer_size);
	match_assert(THIS_FILE, 370, connection);
	match_vassert(THIS_FILE, 372, GET_MESSAGE_SIZE(*message) == buffer_size, "bad message or buffer_size parameter");

	byte_swap_message_header(message, _byte_order_network);

	if (connection->flags & FLAG(_connection_create_server_bit))
	{
		match_assert(THIS_FILE, 379, !reliable);
		match_assert(THIS_FILE, 380, dest_address);

		if (buffer_size > DATAGRAM_MAXIMUM_SIZE)
		{
			error(_error_silent, "buffer size was %d max is %d", buffer_size, DATAGRAM_MAXIMUM_SIZE);
			match_assert(THIS_FILE, 386, buffer_size <= DATAGRAM_MAXIMUM_SIZE);
		}

		result = write_to_endpoint(connection->unreliable_endpoint, message, buffer_size, dest_address);
		network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_sent, buffer_size);
	}
	else if (reliable)
	{
		boolean would_block;
		long bytes_sent;

		match_vassert(THIS_FILE, 398, buffer_size <= RELIABLE_MESSAGE_MAXIMUM_SIZE, "message size exceeds maximum allowed size");
		match_assert(THIS_FILE, 400, (connection->flags&FLAG(_connection_create_clientside_client_bit)) || (connection->flags&FLAG(_connection_create_serverside_client_bit)));

		do
		{
			bytes_sent = write_endpoint(connection->reliable_endpoint, message, buffer_size);
			would_block = FALSE;

			if (bytes_sent > 0)
			{
				result = 1;
				network_connection_log_traffic_event(connection, _network_connection_traffic_event_stream_bytes_sent, bytes_sent);
				network_connection_log_traffic_event(connection, _network_connection_traffic_event_stream_message_sent, result);
			}
			else if (bytes_sent == _transport_result_operation_would_block)
			{
				would_block = TRUE;
			}
			else
			{
				error(_error_silent, "client call to write_endpoint() returned error '%s'", transport_error_to_string((short)bytes_sent));
			}
		} while (would_block);
	}
	else if (connection->unreliable_endpoint)
	{
		match_vassert(THIS_FILE, 432, buffer_size <= DATAGRAM_MAXIMUM_SIZE, "message size exceeds maximum allowed size");

		if (!dest_address)
		{
			if (endpoint_connected(connection->unreliable_endpoint))
			{
				write_endpoint(connection->unreliable_endpoint, message, buffer_size);
				network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_sent, buffer_size);
			}
		}
		else
		{
			write_to_endpoint(connection->unreliable_endpoint, message, buffer_size, dest_address);
			network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_sent, buffer_size);
		}
	}

	if (!reliable)
	{
		success = TRUE;
	}
	else
	{
		success = result > 0;
	}

	return success;
}

boolean network_connection_read(
	struct network_connection *connection,
	message_header *message,
	unsigned short *buffer_size,
	struct transport_address *source_address)
{
	boolean success;

	if (connection->flags & FLAG(_connection_create_server_bit))
	{
		success = network_client_unreliable_connection_read(connection, message, buffer_size, source_address);
	}
	else
	{
		match_assert(THIS_FILE, 480, connection->flags&FLAG(_connection_create_clientside_client_bit) || connection->flags&FLAG(_connection_create_serverside_client_bit));

		success = network_client_reliable_connection_read(connection, message, buffer_size, source_address);
		if (!success && (connection->flags & FLAG(_connection_create_clientside_client_bit)))
		{
			success = network_client_unreliable_connection_read(connection, message, buffer_size, source_address);
		}
	}

	return success;
}

boolean network_server_close_client_connection(
	struct network_connection *server_connection,
	struct network_connection *client_connection)
{
	boolean success = FALSE;
	struct server_network_connection *server = (struct server_network_connection *)server_connection;
	long client_index;

	match_assert(THIS_FILE, 503, server_connection);
	match_assert(THIS_FILE, 504, client_connection);
	match_assert(THIS_FILE, 505, server_connection->flags & FLAG(_connection_create_server_bit));
	match_assert(THIS_FILE, 506, server->endpoint_set);
	match_assert(THIS_FILE, 507, server->client_list);

	for (client_index = 0; client_index < MAXIMUM_SERVER_ENDPOINTS; client_index++)
	{
		if (server->client_list[client_index] && server->client_list[client_index] == client_connection)
		{
			if (client_connection->reliable_endpoint &&
				(short)remove_endpoint_from_set(server->client_list[client_index]->reliable_endpoint, server->endpoint_set))
			{
				error(_error_silent, "failed to remove a client endpoint from the server's endpoint set (maybe it was already removed)");
			}
			network_connection_delete(server->client_list[client_index]);
			server->client_list[client_index] = NULL;
			success = TRUE;
			break;
		}
	}

	return success;
}

boolean network_connection_idle(
	struct network_connection *connection,
	long timeout,
	struct network_connection **new_client_connection)
{
	unsigned long time = system_milliseconds();
	boolean success = TRUE;

	match_assert(THIS_FILE, 541, connection);

	SET_FLAG(connection->flags, _connection_going_stale_bit, FALSE);

	if (timeout)
	{
		if (time > connection->last_activity + CONNECTION_GOING_STALE_MILLISECONDS)
		{
			SET_FLAG(connection->flags, _connection_going_stale_bit, TRUE);
		}

		if (time > connection->last_activity + timeout)
		{
			if (global_connection_dont_timeout)
			{
				error(_error_silent, "dont timeout is active so not timing out of a connection");
				connection->last_activity = time;
			}
			else
			{
				error(_error_silent, "timeout in network_connection_idle");
				success = FALSE;
			}
		}
	}
	else
	{
		connection->last_activity = time;
	}

	if (success)
	{
		if (connection->flags & FLAG(_connection_create_server_bit))
		{
			success = network_connection_idle_server_reliable_endpoint((struct server_network_connection *)connection, new_client_connection);
			if (!success)
			{
				error(_error_silent, "network_connection_idle_server_reliable_endpoint failed");
			}
		}
		else if ((connection->flags & FLAG(_connection_create_clientside_client_bit)) || (connection->flags & FLAG(_connection_create_serverside_client_bit)))
		{
			success = network_connection_idle_client_reliable_endpoint(connection);
			if (!success)
			{
				error(_error_silent, "network_connection_idle_client_reliable_endpoint failed");
			}
		}

		if (success && connection->unreliable_endpoint)
		{
			byte buffer[DATAGRAM_MAXIMUM_SIZE + sizeof(unsigned long)];
			long free_space = circular_queue_free_space(connection->unreliable_incoming_queue);

			while (success && free_space >= DATAGRAM_MAXIMUM_SIZE + sizeof(unsigned long))
			{
				struct transport_address source_address;
				long bytes_read;
				unsigned long ipv4_address;

				if (endpoint_connected(connection->unreliable_endpoint))
				{
					bytes_read = read_endpoint(connection->unreliable_endpoint, buffer, DATAGRAM_MAXIMUM_SIZE);
					if (bytes_read > 0)
					{
						if (get_endpoint_address(connection->unreliable_endpoint, &source_address))
						{
							csmemset(&source_address, 0, sizeof(source_address));
							source_address.address_length = IPV4_ADDRESS_LENGTH;
						}
						network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_received, bytes_read);
					}
				}
				else
				{
					bytes_read = read_from_endpoint(connection->unreliable_endpoint, buffer, DATAGRAM_MAXIMUM_SIZE, &source_address);
					if (bytes_read > 0)
					{
						network_connection_log_traffic_event(connection, _network_connection_traffic_event_datagram_received, bytes_read);
					}
				}

				match_vassert(THIS_FILE, 621, bytes_read <= DATAGRAM_MAXIMUM_SIZE, "endpoint read buffer overflowed");

				if (bytes_read > 0)
				{
					ipv4_address = source_address.address.ipv4_address;
					if (ipv4_address)
					{
						csmemcpy(&buffer[bytes_read], &ipv4_address, sizeof(ipv4_address));
						success = circular_queue_queue_data(connection->unreliable_incoming_queue, buffer, bytes_read + sizeof(ipv4_address));
						match_vassert(THIS_FILE, 633, success, "circular_queue_queue_data() failed though it should have had enough room");
					}
					else
					{
						error(_error_silent, "datagram received from unknown address");
					}
				}
				else
				{
					break;
				}

				free_space = circular_queue_free_space(connection->unreliable_incoming_queue);
			}
		}
	}

	return success;
}

void network_connection_get_address(
	struct network_connection *connection,
	struct transport_address *reliable_address,
	struct transport_address *unreliable_address)
{
	match_assert(THIS_FILE, 658, connection);

	if (reliable_address)
	{
		if (connection->reliable_endpoint)
		{
			if (get_endpoint_address(connection->reliable_endpoint, reliable_address))
			{
				csmemset(reliable_address, 0, sizeof(*reliable_address));
				reliable_address->address_length = IPV4_ADDRESS_LENGTH;
			}
		}
		else
		{
			csmemset(reliable_address, 0, sizeof(*reliable_address));
			reliable_address->address_length = IPV4_ADDRESS_LENGTH;
		}
	}

	if (unreliable_address)
	{
		if (connection->unreliable_endpoint)
		{
			if (get_endpoint_address(connection->unreliable_endpoint, unreliable_address))
			{
				csmemset(unreliable_address, 0, sizeof(*unreliable_address));
				unreliable_address->address_length = IPV4_ADDRESS_LENGTH;
			}
		}
		else
		{
			csmemset(unreliable_address, 0, sizeof(*unreliable_address));
			unreliable_address->address_length = IPV4_ADDRESS_LENGTH;
		}
	}
}

boolean network_connection_connect(
	struct network_connection *connection,
	struct transport_address const *remote_address,
	struct transport_connect_process **process_ref_ptr)
{
	boolean success;

	match_assert(THIS_FILE, 704, connection);
	match_assert(THIS_FILE, 705, remote_address);

	success = connection->reliable_endpoint || connection->unreliable_endpoint;

	if (success)
	{
		if (connection->unreliable_endpoint)
		{
			short error_code = connect_endpoint(connection->unreliable_endpoint, remote_address);

			if (!error_code)
			{
				success = TRUE;
			}
			else
			{
				error(_error_silent, "connect_endpoint() on unreliable endpoint returned error '%s'", transport_error_to_string(error_code));
				success = FALSE;
			}
		}

		if (success && connection->reliable_endpoint)
		{
			if (process_ref_ptr)
			{
				short error_code = connect_endpoint_async(connection->reliable_endpoint, remote_address, process_ref_ptr);

				if (!error_code || error_code == _transport_result_connect_in_progress)
				{
					success = TRUE;
				}
				else
				{
					error(_error_silent, "connect_endpoint_async() returned error '%s'", transport_error_to_string(error_code));
					success = FALSE;
				}
			}
			else
			{
				short error_code = connect_endpoint(connection->reliable_endpoint, remote_address);

				if (error_code)
				{
					error(_error_silent, "connect_endpoint() on reliable endpoint returned error '%s'", transport_error_to_string(error_code));
					success = FALSE;
				}
			}
		}
	}

	return success;
}

boolean network_connection_disconnect(
	struct network_connection *connection)
{
	boolean success = TRUE;

	if (network_connection_connected(connection))
	{
		if ((connection->flags & FLAG(_connection_create_clientside_client_bit)) || (connection->flags & FLAG(_connection_create_serverside_client_bit)))
		{
			network_connection_idle_client_reliable_endpoint(connection);
		}
		disconnect_endpoint(connection->reliable_endpoint);
	}

	if (connection->unreliable_endpoint && connection->well_known_port)
	{
		struct transport_address address;

		address.address_length = IPV4_ADDRESS_LENGTH;
		address.address.ipv4_address = 0;
		address.port = connection->well_known_port;
		delete_transport_endpoint(connection->unreliable_endpoint);
		connection->unreliable_endpoint = create_transport_endpoint(_transport_type_udp);
		success = connection->unreliable_endpoint &&
			!bind_endpoint(connection->unreliable_endpoint, &address) &&
			!set_endpoint_blocking(connection->unreliable_endpoint, FALSE);
	}

	return success;
}

void network_connection_set_connection_rejection_procedure(
	struct network_connection *connection,
	network_connection_rejection_procedure connection_rejection_procedure)
{
	match_assert(THIS_FILE, 792, connection);

	connection->rejection_proc = connection_rejection_procedure;
}

boolean network_connection_server_accept_client_connection(
	struct network_connection *server_connection,
	struct network_connection *client_connection)
{
	boolean success;

	match_assert(THIS_FILE, 804, server_connection);
	match_assert(THIS_FILE, 805, server_connection->flags&FLAG(_connection_create_server_bit));
	match_assert(THIS_FILE, 806, client_connection);

	success = !(short)add_endpoint_to_set(client_connection->reliable_endpoint, ((struct server_network_connection *)server_connection)->endpoint_set);

	return success;
}

boolean network_connection_active(
	struct network_connection *connection)
{
	match_assert(THIS_FILE, 816, connection);

	return !TEST_FLAG(connection->flags, _connection_closed_bit);
}

boolean network_connection_going_stale(
	struct network_connection *connection)
{
	match_assert(THIS_FILE, 824, connection);

	return TEST_FLAG(connection->flags, _connection_going_stale_bit);
}

/* ---------- private code */

static struct network_connection *network_connection_create_client_from_endpoint(
	struct transport_endpoint *reliable_endpoint)
{
	struct network_connection *connection;

	match_assert(THIS_FILE, 837, reliable_endpoint);

	connection = (struct network_connection *)match_calloc(THIS_FILE, 839, 1, sizeof(struct network_connection));
	if (connection)
	{
		connection->flags = FLAG(_connection_create_serverside_client_bit);
		connection->reliable_endpoint = reliable_endpoint;
		connection->reliable_incoming_queue = circular_queue_new("incoming-reliable", CLIENT_RELIABLE_INCOMING_QUEUE_SIZE);
		if (!connection->reliable_incoming_queue)
		{
			network_connection_delete(connection);
			connection = NULL;
		}
		else
		{
			network_connection_log_traffic_event(connection, _network_connection_traffic_event_open, 1);
		}
	}

	return connection;
}

static boolean network_client_reliable_connection_read(
	struct network_connection *connection,
	message_header *message,
	word *buffer_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;
	message_header header;

	match_assert(THIS_FILE, 881, connection && connection->reliable_incoming_queue);
	match_assert(THIS_FILE, 882, message);
	match_assert(THIS_FILE, 883, buffer_size);
	match_assert(THIS_FILE, 884, *buffer_size>sizeof(message_header));

	if (circular_queue_dequeue_data(connection->reliable_incoming_queue, &header, sizeof(header), FALSE))
	{
		boolean reset_queue = FALSE;
		word length;

		byte_swap_message_header(&header, _byte_order_host);
		length = GET_MESSAGE_SIZE(header);

		if (length > RELIABLE_MESSAGE_MAXIMUM_SIZE)
		{
			error(_error_silent, "got an unusually large message (#d bytes); resetting reliable incoming queue", length);
			reset_queue = TRUE;
		}
		else if (length > *buffer_size)
		{
			error(_error_silent, "packet in queue is #%d bytes, but we can only handle #%d bytes!; resetting reliable incoming queue", length, *buffer_size);
			reset_queue = TRUE;
		}
		else if (length <= circular_queue_size(connection->reliable_incoming_queue) &&
			circular_queue_dequeue_data(connection->reliable_incoming_queue, message, length, TRUE))
		{
			*message = header;
			if (GET_MESSAGE_FLAGS(header) & FLAG(_message_flag_encrypted_bit))
			{
				match_vassert(THIS_FILE, 916, FALSE, "encryption should not be active");
			}

			if (source_address)
			{
				if (get_endpoint_address(connection->reliable_endpoint, source_address))
				{
					csmemset(source_address, 0, sizeof(*source_address));
					source_address->address_length = IPV4_ADDRESS_LENGTH;
				}
			}

			*buffer_size = length;
			success = TRUE;
			network_connection_log_traffic_event(connection, _network_connection_traffic_event_stream_message_received, 1);
		}

		if (reset_queue == TRUE)
		{
			circular_queue_reset(connection->reliable_incoming_queue);
		}
	}

	return success;
}

static boolean network_client_unreliable_connection_read(
	struct network_connection *connection,
	message_header *message,
	word *buffer_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;
	message_header header;

	match_assert(THIS_FILE, 954, connection && connection->unreliable_incoming_queue && !(connection->flags&FLAG(_connection_create_serverside_client_bit)));
	match_assert(THIS_FILE, 955, message);
	match_assert(THIS_FILE, 956, buffer_size);
	match_assert(THIS_FILE, 957, *buffer_size>sizeof(message_header));

	if (circular_queue_dequeue_data(connection->unreliable_incoming_queue, &header, sizeof(header), FALSE))
	{
		boolean reset_queue = FALSE;
		word length;
		unsigned long ipv4_address;

		byte_swap_message_header(&header, _byte_order_host);
		length = GET_MESSAGE_SIZE(header);

		if (length > DATAGRAM_MAXIMUM_SIZE)
		{
			error(_error_silent, "got an unusually large datagram (#d bytes); resetting unreliable incoming queue", length);
			reset_queue = TRUE;
		}
		else if (length > *buffer_size)
		{
			error(_error_silent, "packet in queue is #%d bytes, but we can only handle #%d bytes!; resetting unreliable incoming queue", length, *buffer_size);
			reset_queue = TRUE;
		}
		else if (length + sizeof(ipv4_address) <= circular_queue_size(connection->unreliable_incoming_queue) &&
			circular_queue_dequeue_data(connection->unreliable_incoming_queue, message, length, TRUE) &&
			circular_queue_dequeue_data(connection->unreliable_incoming_queue, &ipv4_address, sizeof(ipv4_address), TRUE))
		{
			*message = header;
			if (GET_MESSAGE_FLAGS(header) & FLAG(_message_flag_encrypted_bit))
			{
				match_vassert(THIS_FILE, 991, FALSE, "encryption should not be active");
			}

			if (source_address)
			{
				source_address->address.ipv4_address = ipv4_address;
				source_address->port = 0;
				source_address->address_length = IPV4_ADDRESS_LENGTH;
			}

			*buffer_size = length;
			success = TRUE;
		}
		else
		{
			error(_error_silent, "partial datagram in queue (#%d of #%d bytes); resetting queue", circular_queue_size(connection->unreliable_incoming_queue), length);
			reset_queue = TRUE;
		}

		if (reset_queue == TRUE)
		{
			circular_queue_reset(connection->unreliable_incoming_queue);
		}
	}

	return success;
}

static boolean network_connection_idle_server_reliable_endpoint(
	struct server_network_connection *connection,
	struct network_connection **new_client_connection)
{
	boolean success = TRUE;
	short err;

	match_assert(THIS_FILE, 1029, connection != NULL);
	match_assert(THIS_FILE, 1030, connection->connection.reliable_endpoint);
	match_assert(THIS_FILE, 1031, connection->endpoint_set);
	match_assert(THIS_FILE, 1032, new_client_connection);

	*new_client_connection = NULL;

	err = (short)poll_endpoint_set(connection->endpoint_set, 0);
	if (!err)
	{
		struct transport_endpoint *endpoint;

		rewind_endpoint_set(connection->endpoint_set);

		while (success && (endpoint = get_next_endpoint_from_set(connection->endpoint_set)) != NULL && !err)
		{
			if (endpoint_readable(endpoint, 0))
			{
				if (endpoint == connection->connection.reliable_endpoint)
				{
					if (connection->accepting_connections && count_endpoints_in_set(connection->endpoint_set) < MAXIMUM_SERVER_ENDPOINTS)
					{
						struct network_connection *client_connection;

						endpoint = accept_endpoint(endpoint);
						if (endpoint &&
							!set_endpoint_blocking(endpoint, FALSE) &&
							(client_connection = network_connection_create_client_from_endpoint(endpoint)) != NULL)
						{
							long client_index;

							for (client_index = 0; client_index < MAXIMUM_SERVER_CLIENT_CONNECTIONS; client_index++)
							{
								if (!connection->client_list[client_index])
								{
									*new_client_connection = client_connection;
									connection->client_list[client_index] = client_connection;
									break;
								}
							}

							if (client_index >= MAXIMUM_SERVER_CLIENT_CONNECTIONS)
							{
								error(_error_silent, "error adding new client");
							}
						}
						else
						{
							error(_error_silent, "accept_endpoint() returned NULL");
						}
					}
					else if (connection->connection.rejection_proc)
					{
						endpoint = accept_endpoint(endpoint);
						if (endpoint)
						{
							connection->connection.rejection_proc(endpoint);
							delete_transport_endpoint(endpoint);
						}
					}
					else
					{
						err = reject_endpoint(endpoint);
					}
				}
				else
				{
					long client_index;

					for (client_index = 0; client_index < MAXIMUM_SERVER_CLIENT_CONNECTIONS; client_index++)
					{
						if (connection->client_list[client_index] && connection->client_list[client_index]->reliable_endpoint == endpoint)
						{
							success = network_connection_idle_client_reliable_endpoint(connection->client_list[client_index]);
							if (!success)
							{
								if ((short)remove_endpoint_from_set(connection->client_list[client_index]->reliable_endpoint, connection->endpoint_set))
								{
									error(_error_silent, "failed to remove a client endpoint from the server's endpoint set");
								}
								SET_FLAG(connection->client_list[client_index]->flags, _connection_closed_bit, TRUE);
								success = TRUE;
							}
							break;
						}
					}

					match_vassert(THIS_FILE, 1129, client_index < MAXIMUM_SERVER_CLIENT_CONNECTIONS, "rogue endpoint connected to the server");
				}
			}
		}
	}
	else if (err != _transport_result_poll_timeout)
	{
		error(_error_silent, "poll_endpoint_set() returned error '%s'", transport_error_to_string(err));
		success = FALSE;
	}

	return success;
}

static boolean network_connection_idle_client_reliable_endpoint(
	struct network_connection *connection)
{
	unsigned long initial_time = system_milliseconds();
	boolean success = TRUE;

	match_assert(THIS_FILE, 1153, connection);
	match_assert(THIS_FILE, 1154, connection->reliable_endpoint);
	match_assert(THIS_FILE, 1155, connection->reliable_incoming_queue);

	if (success == TRUE)
	{
		byte buffer[RELIABLE_MESSAGE_MAXIMUM_SIZE];
		long free_space = circular_queue_free_space(connection->reliable_incoming_queue);

		while (success && endpoint_readable(connection->reliable_endpoint, 0) && free_space > 0)
		{
			long bytes_read = read_endpoint(connection->reliable_endpoint, buffer, MIN(RELIABLE_MESSAGE_MAXIMUM_SIZE, free_space));

			if (bytes_read > 0)
			{
				network_connection_keep_alive(connection);
				network_connection_log_traffic_event(connection, _network_connection_traffic_event_stream_bytes_received, bytes_read);
				if (!circular_queue_queue_data(connection->reliable_incoming_queue, buffer, bytes_read))
				{
					error(_error_silent, "circular_queue_queue_data() failed");
					success = FALSE;
				}
				free_space = circular_queue_free_space(connection->reliable_incoming_queue);
			}
			else if (bytes_read == _transport_result_operation_would_block)
			{
				break;
			}
			else
			{
				if (bytes_read == _transport_error_connection_lost)
				{
					SET_FLAG(connection->flags, _connection_closed_bit, TRUE);
				}
				else if (bytes_read)
				{
					error(_error_silent, "error '%s' reading from client reliable endpoint", transport_error_to_string((short)bytes_read));
				}
				else
				{
					error(_error_silent, "client reliable connection lost");
				}
				success = FALSE;
			}
		}
	}

	if (system_milliseconds() - initial_time > CONNECTION_BLOCKED_WARNING_MILLISECONDS)
	{
		error(_error_silent, "blocked in network_connection_idle_client_reliable_endpoint");
	}

	return success;
}

#ifdef DEBUG
static void network_connection_log_traffic_event(
	struct network_connection *connection,
	long event,
	long amount)
{
	match_assert(THIS_FILE, 1228, connection);

	if (amount > 0)
	{
		switch (event)
		{
		case _network_connection_traffic_event_open:
		{
			struct transport_address address;
			long i;

			if (get_endpoint_address(connection->reliable_endpoint, &address))
			{
				if (get_endpoint_address(connection->unreliable_endpoint, &address))
				{
					csmemset(&address, 0, sizeof(address));
					address.address_length = IPV4_ADDRESS_LENGTH;
				}
			}

			{
				char file_name[TRAFFIC_LOG_NAME_LENGTH] = "";

				csstrcpy(file_name, transport_address_to_string(&address));
				for (i = 0; file_name[i]; i++)
				{
					if (file_name[i] == ':')
					{
						file_name[i] = '\0';
						break;
					}
				}
				csstrcat(file_name, "_traffic_log.xls");

				connection->traffic_log = fopen(file_name, "w");
				if (connection->traffic_log)
				{
					fprintf(connection->traffic_log, "time, seconds\tudp bytes out\tudp bytes in\ttcp bytes out\ttcp bytes in\n");
					fflush(connection->traffic_log);
				}
				connection->traffic_log_start_time = system_milliseconds();
			}
			break;
		}
		case _network_connection_traffic_event_close:
		{
			if (connection->traffic_log)
			{
				struct transport_address address;

				if (get_endpoint_address(connection->reliable_endpoint, &address))
				{
					csmemset(&address, 0, sizeof(address));
					address.address_length = IPV4_ADDRESS_LENGTH;
				}

				fprintf(connection->traffic_log, "\n\n");
				fprintf(connection->traffic_log, "datagrams sent\t%ld\n", connection->datagrams_sent);
				fprintf(connection->traffic_log, "datagrams received\t%ld\n", connection->datagrams_received);
				fprintf(connection->traffic_log, "stream messages sent\t%ld\n", connection->stream_messages_sent);
				fprintf(connection->traffic_log, "stream messages received\t%ld\n", connection->stream_messages_received);
				fprintf(connection->traffic_log, "datagram overhead (headers)\t%ld\tbytes per packet\n", DATAGRAM_OVERHEAD_SIZE);
				fprintf(connection->traffic_log, "stream overhead (headers)\t%ld\tbytes per chunk\n", STREAM_OVERHEAD_SIZE);
				fprintf(connection->traffic_log, "NOTE: header overhead is not included in the above traffic graph\n");
				fprintf(connection->traffic_log, "connection lifetime\t%g\tseconds\n", TRAFFIC_LOG_SECONDS(connection));
				fprintf(connection->traffic_log, "connection's remote address was: %s\n", transport_address_to_string(&address));
				fclose(connection->traffic_log);
				connection->traffic_log = NULL;
			}
			break;
		}
		case _network_connection_traffic_event_datagram_sent:
		{
			if (connection->traffic_log)
			{
				double seconds = TRAFFIC_LOG_SECONDS(connection);

				fprintf(connection->traffic_log, "%g\t%ld\t%ld\t%ld\t%ld\n", seconds, amount, 0, 0, 0);
				fflush(connection->traffic_log);
			}
			connection->datagrams_sent++;
			break;
		}
		case _network_connection_traffic_event_datagram_received:
		{
			if (connection->traffic_log)
			{
				double seconds = TRAFFIC_LOG_SECONDS(connection);

				fprintf(connection->traffic_log, "%g\t%ld\t%ld\t%ld\t%ld\n", seconds, 0, amount, 0, 0);
				fflush(connection->traffic_log);
			}
			connection->datagrams_received++;
			break;
		}
		case _network_connection_traffic_event_stream_bytes_sent:
		{
			if (connection->traffic_log)
			{
				double seconds = TRAFFIC_LOG_SECONDS(connection);

				fprintf(connection->traffic_log, "%g\t%ld\t%ld\t%ld\t%ld\n", seconds, 0, 0, amount, 0);
				fflush(connection->traffic_log);
			}
			break;
		}
		case _network_connection_traffic_event_stream_bytes_received:
		{
			if (connection->traffic_log)
			{
				double seconds = TRAFFIC_LOG_SECONDS(connection);

				fprintf(connection->traffic_log, "%g\t%ld\t%ld\t%ld\t%ld\n", seconds, 0, 0, 0, amount);
				fflush(connection->traffic_log);
			}
			break;
		}
		case _network_connection_traffic_event_stream_message_sent:
			connection->stream_messages_sent++;
			break;
		case _network_connection_traffic_event_stream_message_received:
			connection->stream_messages_received++;
			break;
		default:
			match_assert(THIS_FILE, 1367, !"unknown traffic event");
			break;
		}
	}
}
#endif

void network_connection_keep_alive(
	struct network_connection *connection)
{
	connection->last_activity = system_milliseconds();
}
