/*
TELNET_CONSOLE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bungie_net/network/transport_endpoint_winsock.h"
#include "hs/hs.h"
#include "networking/telnet_console.h"

#include <ctype.h>

/* ---------- constants */

#define TELNET_PORT 23
#define MAXIMUM_NUMBER_OF_TELNET_CLIENTS 1
#define TELNET_CLIENT_BUFFER_SIZE 128
#define TELNET_READ_BUFFER_SIZE 32

/* ---------- types */

struct telnet_client
{
	struct transport_endpoint *endpoint;
	char buffer[TELNET_CLIENT_BUFFER_SIZE];
};

struct telnet_console_globals
{
	struct transport_endpoint *listening_endpoint;
	struct telnet_client clients[MAXIMUM_NUMBER_OF_TELNET_CLIENTS];
	boolean initialized;
};

/* ---------- prototypes */

static boolean process_telnet_client_buffer(struct telnet_client *client, char *buffer, long length);

/* ---------- globals */

static struct telnet_console_globals telnet_console_globals;

/* ---------- public code */

void telnet_console_initialize(
	void)
{
	csmemset(&telnet_console_globals, 0, sizeof(telnet_console_globals));

	telnet_console_globals.listening_endpoint = create_transport_endpoint(_transport_type_tcp);
	if (telnet_console_globals.listening_endpoint)
	{
		struct transport_address address = { 0 };

		address.address_length = IPV4_ADDRESS_LENGTH;
		address.port = TELNET_PORT;

		if (!bind_endpoint(telnet_console_globals.listening_endpoint, &address))
		{
			if (!listen_endpoint(telnet_console_globals.listening_endpoint))
			{
				telnet_console_globals.initialized = TRUE;
			}
			else
			{
				error(_error_silent, "listen_endpoint() failed on telnet console endpoint");
				delete_transport_endpoint(telnet_console_globals.listening_endpoint);
				telnet_console_globals.listening_endpoint = NULL;
			}
		}
		else
		{
			error(_error_silent, "bind_endpoint() failed on telnet console endpoint");
			delete_transport_endpoint(telnet_console_globals.listening_endpoint);
			telnet_console_globals.listening_endpoint = NULL;
		}
	}
	else
	{
		error(_error_silent, "create_transport_endpoint() failed on telnet console endpoint");
	}
}

void telnet_console_dispose(
	void)
{
	if (telnet_console_globals.initialized)
	{
		long i;

		if (telnet_console_globals.listening_endpoint)
		{
			delete_transport_endpoint(telnet_console_globals.listening_endpoint);
		}

		for (i = 0; i < MAXIMUM_NUMBER_OF_TELNET_CLIENTS; i++)
		{
			if (telnet_console_globals.clients[i].endpoint)
			{
				delete_transport_endpoint(telnet_console_globals.clients[i].endpoint);
			}
		}
	}

	csmemset(&telnet_console_globals, 0, sizeof(telnet_console_globals));
}

void telnet_console_print(
	char const *string)
{
	if (telnet_console_globals.initialized && string && string[0])
	{
		long length = csstrlen(string);
		long i;

		for (i = 0; i < MAXIMUM_NUMBER_OF_TELNET_CLIENTS; i++)
		{
			struct telnet_client *client = &telnet_console_globals.clients[i];

			if (client->endpoint)
			{
				long result = write_endpoint(client->endpoint, "\r\n", 2);

				if (result > 0)
				{
					result = write_endpoint(client->endpoint, string, length);
				}
				if (result > 0 && client->buffer[0])
				{
					result = write_endpoint(client->endpoint, client->buffer, csstrlen(client->buffer));
				}
				if (result <= 0)
				{
					error(_error_silent, "connection lost to telnet client");
					delete_transport_endpoint(client->endpoint);
					client->endpoint = NULL;
				}
			}
		}
	}
}

void telnet_console_process(
	void)
{
	if (telnet_console_globals.initialized)
	{
		long i;

		if (endpoint_readable(telnet_console_globals.listening_endpoint, 0))
		{
			struct transport_endpoint *endpoint = accept_endpoint(telnet_console_globals.listening_endpoint);

			if (endpoint)
			{
				for (i = 0; i < MAXIMUM_NUMBER_OF_TELNET_CLIENTS; i++)
				{
					if (!telnet_console_globals.clients[i].endpoint)
					{
						if (write_endpoint(endpoint, "Would you like to play a game?\r\n", csstrlen("Would you like to play a game?\r\n")) <= 0)
						{
							delete_transport_endpoint(endpoint);
						}
						else
						{
							telnet_console_globals.clients[i].endpoint = endpoint;
							telnet_console_globals.clients[i].buffer[0] = '\0';
						}
						break;
					}
				}

				if (i == MAXIMUM_NUMBER_OF_TELNET_CLIENTS)
				{
					write_endpoint(endpoint, "sorry - the maximum number of clients are already connected. goodbye!\r\n",
						csstrlen("sorry - the maximum number of clients are already connected. goodbye!\r\n"));
					delete_transport_endpoint(endpoint);
				}
			}
		}

		for (i = 0; i < MAXIMUM_NUMBER_OF_TELNET_CLIENTS; i++)
		{
			struct telnet_client *client = &telnet_console_globals.clients[i];

			if (client->endpoint && endpoint_readable(client->endpoint, 0))
			{
				char buffer[TELNET_READ_BUFFER_SIZE];
				long result = read_endpoint(client->endpoint, buffer, sizeof(buffer));
				boolean success = TRUE;

				if (result > 0)
				{
					if (!process_telnet_client_buffer(client, buffer, result))
					{
						error(_error_silent, "error processing telnet client");
						success = FALSE;
					}
				}
				else
				{
					error(_error_silent, "connection lost to telnet client ('%s')", transport_error_to_string((short)result));
					success = FALSE;
				}

				if (!success && client->endpoint)
				{
					delete_transport_endpoint(client->endpoint);
					client->endpoint = NULL;
				}
			}
		}
	}
}

/* ---------- private code */

static boolean process_telnet_client_buffer(
	struct telnet_client *client,
	char *buffer,
	long length)
{
	boolean success = TRUE;
	long i;

	for (i = 0; success && i < length; i++)
	{
		if (buffer[i] <= 127)
		{
			if (!isalnum(buffer[i]) && !ispunct(buffer[i]) && buffer[i] != ' ')
			{
				switch (buffer[i])
				{
				case '\n':
				case '\r':
					if (client->buffer[0])
					{
						char command[TELNET_CLIENT_BUFFER_SIZE];

						csstrncpy(command, client->buffer, TELNET_CLIENT_BUFFER_SIZE - 1);
						command[TELNET_CLIENT_BUFFER_SIZE - 1] = '\0';
						client->buffer[0] = '\0';

						if (hs_compile_and_evaluate(command))
						{
							if (write_endpoint(client->endpoint, "\r\n", 2) <= 0)
							{
								success = FALSE;
							}
						}
					}
					break;

				case '\b':
					if (client->buffer[0])
					{
						long buffer_length = csstrlen(client->buffer);

						if (buffer_length > 0)
						{
							client->buffer[buffer_length - 1] = '\0';
						}
					}
					{
						long result = write_endpoint(client->endpoint, &buffer[i], 1);

						if (result <= 0)
						{
							error(_error_silent, "failed to write to telnet client ('%s')", transport_error_to_string((short)result));
							success = FALSE;
						}
					}
					break;

				case 4:
					write_endpoint(client->endpoint, "\r\ngoodbye!\r\n", csstrlen("\r\ngoodbye!\r\n"));
					delete_transport_endpoint(client->endpoint);
					client->endpoint = NULL;
					i = length;
					break;
				}
			}
			else
			{
				long new_length = csstrlen(client->buffer) + 1;

				if (new_length >= TELNET_CLIENT_BUFFER_SIZE)
				{
					client->buffer[0] = '\0';
					{
						long result = write_endpoint(client->endpoint, "\r\noverflowed client buffer; resetting buffer\r\n",
							csstrlen("\r\noverflowed client buffer; resetting buffer\r\n"));

						if (result <= 0)
						{
							error(_error_silent, "failed to write to telnet client ('%s')", transport_error_to_string((short)result));
							return FALSE;
						}
					}
					break;
				}

				client->buffer[new_length - 1] = buffer[i];
				client->buffer[new_length] = '\0';

				{
					long result = write_endpoint(client->endpoint, &buffer[i], 1);

					if (result <= 0)
					{
						error(_error_silent, "failed to write to telnet client ('%s')", transport_error_to_string((short)result));
						success = FALSE;
					}
				}
			}
		}
	}

	return success;
}
