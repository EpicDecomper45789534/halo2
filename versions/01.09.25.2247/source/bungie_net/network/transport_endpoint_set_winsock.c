/*
TRANSPORT_ENDPOINT_SET_WINSOCK.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "memory/byte_swapping.h"

#include <stdio.h>
#include <xtl.h>

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\network\\transport_endpoint_set_winsock.c"

/* ---------- constants */

#define MAXIMUM_ENDPOINTS_PER_SET FD_SETSIZE
#define TITLE_ADDRESS_TIMEOUT_MILLISECONDS 10000

/* ---------- types */

struct transport_endpoint_set
{
	fd_set read_fds;
	struct transport_endpoint **ep_array;
	long array_size;
	long max_index;
	long current_index;
	long needs_compaction;
};

struct server_transport_globals
{
	boolean initialized;
};

/* ---------- prototypes */

void net_startup_debug(void);
static long get_next_available_set_array_index(struct transport_endpoint_set *set);
static int __cdecl poll_ep_array_compare_proc(void const *a, void const *b);

/* ---------- globals */

boolean transport_initialized;
static boolean global_client_active;
static struct server_transport_globals server_transport_globals;
static XNKEY global_key;
static XNKID global_key_id;
static long global_key_depth;
static byte global_nonce[8];
static XNADDR global_address;

/* ---------- private code */

void net_startup_debug(
	void)
{
}

static long get_next_available_set_array_index(
	struct transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 57, set);

	return set->max_index > set->array_size - 1 ? NONE : set->max_index + 1;
}

/* ---------- public code */

void transport_push_key(
	void const *key,
	void const *key_id)
{
	global_key = *(XNKEY const *)key;
	global_key_id = *(XNKID const *)key_id;

	if (!global_key_depth)
	{
		long error = XNetRegisterKey(&global_key_id, &global_key);

		match_assert(THIS_FILE, 92, 0 == error);
	}
	global_key_depth++;
}

void transport_pop_key(
	void)
{
	match_assert(THIS_FILE, 102, global_key_depth > 0);

	if (!--global_key_depth)
	{
		XNetUnregisterKey(&global_key_id);
	}
}

void transport_get_nonce(
	void *dst,
	long bytes)
{
	match_assert(THIS_FILE, 151, dst != NULL);
	match_assert(THIS_FILE, 152, bytes == sizeof(global_nonce));

	csmemcpy(dst, global_nonce, sizeof(global_nonce));
}

boolean transport_nonce_is_equal(
	void const *src,
	void const *dst)
{
	match_assert(THIS_FILE, 163, src != NULL);
	match_assert(THIS_FILE, 164, dst != NULL);

	return (boolean)(0 == csmemcmp(src, dst, sizeof(global_nonce)));
}

boolean transport_is_nonce(
	void const *src,
	long bytes)
{
	match_assert(THIS_FILE, 175, src != NULL);
	match_assert(THIS_FILE, 176, bytes == sizeof(global_nonce));

	return transport_nonce_is_equal(src, global_nonce);
}

void transport_client_stop(
	void)
{
	if (global_client_active)
	{
		transport_pop_key();
		global_client_active = FALSE;
	}
}

XNADDR transport_get_xnaddr(
	void)
{
	return global_address;
}

XNKID transport_get_key_id(
	void)
{
	match_assert(THIS_FILE, 224, global_key_depth > 0);

	return global_key_id;
}

XNKEY transport_get_key(
	void)
{
	match_assert(THIS_FILE, 231, global_key_depth > 0);

	return global_key;
}

long transport_initialize(
	void)
{
	long err = _transport_error_none;

	if (!transport_initialized)
	{
		WSADATA wsa_data = { 0 };
		XNetStartupParams params = { 0 };
		unsigned long link_status;
		short error_code;
		unsigned long timeout;
		unsigned long address_status;

		params.cfgSizeOfStruct = sizeof(params);
		params.cfgFlags = 0;
		params.cfgPrivatePoolSizeInPages = 24;
		params.cfgEnetReceiveQueueLength = 8;
		params.cfgIpFragMaxSimultaneous = 4;
		params.cfgIpFragMaxPacketDiv256 = 8;
		params.cfgSockMaxSockets = 128;
		params.cfgSockDefaultRecvBufsizeInK = 0;
		params.cfgSockDefaultSendBufsizeInK = 0;
		params.cfgKeyRegMax = 1;
		params.cfgSecRegMax = 32;

		link_status = XNetGetEthernetLinkStatus();
		error(_error_log, "xbox ethernet link is %s%s%s%s%s",
			(link_status & XNET_ETHERNET_LINK_ACTIVE) ? "connected" : "not connected",
			(link_status & XNET_ETHERNET_LINK_100MBPS) ? " at 100 Mbps" : "",
			(link_status & XNET_ETHERNET_LINK_10MBPS) ? " at 10 Mbps" : "",
			(link_status & XNET_ETHERNET_LINK_FULL_DUPLEX) ? " in full-duplex mode" : "",
			(link_status & XNET_ETHERNET_LINK_HALF_DUPLEX) ? " in half-duplex mode" : "");

		params.cfgSizeOfStruct = sizeof(params);
		params.cfgFlags = 0;

#ifdef DEBUG
		{
			FILE *file = fopen("d:\\bypass_security.txt", "r");

			if (file)
			{
				error(_error_silent, "XNET_STARTUP_BYPASS_SECURITY [ON]");
				params.cfgFlags |= XNET_STARTUP_BYPASS_SECURITY;
				fclose(file);
			}
		}
#endif

		if (XNetStartup(&params))
		{
			err = _transport_error_not_initialized;
			goto done;
		}

		error_code = (short)WSAStartup(MAKEWORD(2, 0), &wsa_data);
		if (error_code)
		{
			XNetCleanup();
			winsock_error_to_string(error_code);
			err = _transport_error_not_initialized;
			goto done;
		}

		timeout = system_milliseconds() + TITLE_ADDRESS_TIMEOUT_MILLISECONDS;
		do
		{
			address_status = XNetGetTitleXnAddr(&global_address);
			if (system_milliseconds() > timeout)
			{
				address_status = XNET_GET_XNADDR_NONE;
				break;
			}
		}
		while (address_status == XNET_GET_XNADDR_PENDING);

		if (address_status == XNET_GET_XNADDR_NONE)
		{
			WSACleanup();
			XNetCleanup();
			err = _transport_error_not_initialized;
			goto done;
		}

		XNetRandom(global_nonce, sizeof(global_nonce));
		err = _transport_error_none;
		transport_initialized = TRUE;
	}

done:
	return err;
}

short transport_dispose(
	void)
{
	short result = _transport_error_none;

	if (transport_initialized)
	{
		WSACleanup();
		XNetCleanup();
		transport_initialized = FALSE;
	}
	else
	{
		result = _transport_error_not_initialized;
	}

	return result;
}

boolean transport_network_available(
	void)
{
	return (boolean)(XNetGetEthernetLinkStatus() & XNET_ETHERNET_LINK_ACTIVE);
}

struct transport_endpoint_set *create_endpoint_set(
	short max_endpoints)
{
	struct transport_endpoint_set *set;

	match_assert(THIS_FILE, 406, transport_initialized);
	match_assert(THIS_FILE, 407, max_endpoints > 0);

	set = (struct transport_endpoint_set *)match_malloc(THIS_FILE, 409, sizeof(struct transport_endpoint_set));
	if (set)
	{
		if (max_endpoints <= MAXIMUM_ENDPOINTS_PER_SET)
		{
			set->needs_compaction = FALSE;
			set->read_fds.fd_count = 0;

			set->ep_array = (struct transport_endpoint **)match_calloc(THIS_FILE, 418, max_endpoints, sizeof(struct transport_endpoint *));
			if (set->ep_array)
			{
				set->array_size = max_endpoints;
				set->max_index = NONE;
				set->current_index = 0;
			}
			else
			{
				match_free(THIS_FILE, 426, set);
				set = NULL;
			}
		}
		else
		{
			match_free(THIS_FILE, 432, set);
			set = NULL;
		}
	}

	return set;
}

short delete_endpoint_set(
	struct transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 443, set && set->ep_array);
	match_assert(THIS_FILE, 444, transport_initialized);

	match_free(THIS_FILE, 446, set->ep_array);
	match_free(THIS_FILE, 447, set);

	return _transport_error_none;
}

static int __cdecl poll_ep_array_compare_proc(
	void const *a,
	void const *b)
{
	struct transport_endpoint *ep_a = *(struct transport_endpoint *const *)a;
	struct transport_endpoint *ep_b = *(struct transport_endpoint *const *)b;

	if (!ep_a && ep_b)
	{
		return 1;
	}
	if (ep_a && !ep_b)
	{
		return NONE;
	}

	return 0;
}

long poll_endpoint_set(
	struct transport_endpoint_set *set,
	unsigned short timeout_milliseconds)
{
	long i = 0;
	struct timeval timeout;
	fd_set fds;
	long result;

	match_assert(THIS_FILE, 477, set);
	match_assert(THIS_FILE, 478, transport_initialized);

	timeout.tv_usec = timeout_milliseconds * 1000;
	timeout.tv_sec = 0;

	if (set->needs_compaction)
	{
		qsort(set->ep_array, set->max_index + 1, sizeof(struct transport_endpoint *), poll_ep_array_compare_proc);
		while (!set->ep_array[set->max_index])
		{
			set->max_index--;
		}

		FD_ZERO(&set->read_fds);
		for (; i <= set->max_index; i++)
		{
			FD_SET(set->ep_array[i]->socket, &set->read_fds);
			SET_FLAG(set->ep_array[i]->flags, _endpoint_readable_bit, FALSE);
		}
		set->needs_compaction = FALSE;
	}
	else
	{
		for (; i <= set->max_index; i++)
		{
			SET_FLAG(set->ep_array[i]->flags, _endpoint_readable_bit, FALSE);
		}
	}

	csmemcpy(&fds, &set->read_fds, sizeof(fds));

	result = select(set->max_index + 1, &fds, NULL, NULL, &timeout);
	if (result > 0)
	{
		for (i = 0; i <= set->max_index; i++)
		{
			if (set->ep_array[i]->socket == INVALID_SOCKET)
			{
				return _transport_error_bad_endpoint;
			}
			if (FD_ISSET(set->ep_array[i]->socket, &fds))
			{
				SET_FLAG(set->ep_array[i]->flags, _endpoint_readable_bit, TRUE);
			}
		}

		return _transport_error_none;
	}
	else if (result < 0)
	{
		winsock_error_to_string(WSAGetLastError());
		return _transport_error_poll_error;
	}
	else if (result == SOCKET_ERROR)
	{
		winsock_error_to_string(WSAGetLastError());
		return _transport_error_poll_error;
	}

	return _transport_result_poll_timeout;
}

long add_endpoint_to_set(
	struct transport_endpoint *ep,
	struct transport_endpoint_set *set)
{
	long index;

	match_assert(THIS_FILE, 559, ep && set);
	match_assert(THIS_FILE, 560, transport_initialized);

	index = get_next_available_set_array_index(set);
	if (index >= 0)
	{
		set->ep_array[index] = ep;
		if (TEST_FLAG(ep->flags, _endpoint_listening_bit))
		{
			FD_SET(set->ep_array[index]->socket, &set->read_fds);
		}
		else
		{
			FD_SET(set->ep_array[index]->socket, &set->read_fds);
		}
		set->max_index++;
		SET_FLAG(ep->flags, _endpoint_in_set_bit, TRUE);

		return _transport_error_none;
	}

	return _transport_error_endpoint_set_full;
}

long remove_endpoint_from_set(
	struct transport_endpoint *ep,
	struct transport_endpoint_set *set)
{
	long err = _transport_error_endpoint_not_in_set;
	long i = 0;

	match_assert(THIS_FILE, 597, ep && set);
	match_assert(THIS_FILE, 598, transport_initialized);

	for (; i <= set->max_index; i++)
	{
		if (set->ep_array[i] == ep)
		{
			FD_CLR(ep->socket, &set->read_fds);
			SET_FLAG(ep->flags, _endpoint_in_set_bit, FALSE);
			set->ep_array[i] = NULL;
			set->needs_compaction = TRUE;

			err = _transport_error_none;
			break;
		}
	}

	return err;
}

void rewind_endpoint_set(
	struct transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 621, set);
	match_assert(THIS_FILE, 622, transport_initialized);

	set->current_index = 0;
}

struct transport_endpoint *get_next_endpoint_from_set(
	struct transport_endpoint_set *set)
{
	struct transport_endpoint *ep = NULL;

	match_assert(THIS_FILE, 634, set);
	match_assert(THIS_FILE, 635, transport_initialized);

	if (set->current_index <= set->max_index)
	{
		ep = set->ep_array[set->current_index++];
	}

	return ep;
}

long count_endpoints_in_set(
	struct transport_endpoint_set *set)
{
	match_assert(THIS_FILE, 649, set);
	match_assert(THIS_FILE, 650, transport_initialized);

	return set->max_index + 1;
}

short transport_server_initialize(
	void)
{
	XNKEY key;
	XNKID key_id;

	transport_client_stop();
	match_assert(THIS_FILE, 121, 0 == global_key_depth);

	server_transport_globals.initialized = TRUE;
	XNetCreateKey(&key_id, &key);
	transport_push_key(&key, &key_id);

	return _transport_error_none;
}

short transport_server_terminate(
	void)
{
	transport_client_stop();
	transport_pop_key();
	csmemset(&server_transport_globals, 0, sizeof(server_transport_globals));

	return _transport_error_none;
}

void transport_client_start(
	XNADDR const *xnaddr,
	XNKEY const *key,
	XNKID const *key_id,
	unsigned short port,
	struct transport_address *address)
{
	IN_ADDR ina;

	transport_client_stop();
	transport_push_key(key, key_id);
	XNetXnAddrToInAddr(xnaddr, key_id, &ina);

	address->address.ipv4_address = SWAP4(ina.s_addr);
	address->address_length = IPV4_ADDRESS_LENGTH;
	address->port = port;
	address->file_socket_name = NULL;

	global_client_active = TRUE;
}
