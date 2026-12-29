/*
TRANSPORT_ENDPOINT_WINSOCK.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "bungie_net/common/thread_win32.h"
#include "bungie_net/network/transport_endpoint_winsock.h"
#include "memory/byte_swapping.h"

#include <xtl.h>

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\network\\transport_endpoint_winsock.c"

/* ---------- constants */

#define MAXIMUM_NUMBER_OF_CONNECTION_THREADS 64
#define MINIMUM_SOCKET_BUFFER_SIZE 0x4000
#define MAXIMUM_PENDING_CONNECTIONS 32
#define CONNECT_TIMEOUT_MILLISECONDS 10000
#define CONNECT_MUTEX_TIMEOUT_MILLISECONDS 1000

/* ---------- types */

struct connection_thread
{
	struct thread *thread;
	boolean terminated;
};

struct transport_connect_process
{
	struct transport_endpoint *ep;
	struct transport_address address;
	struct thread *thread;
	struct mutex *mutex;
	boolean cancelled;
};

/* ---------- prototypes */

static boolean add_connect_thread(struct thread *thread);
static void mark_connection_thread_as_terminated(struct thread *thread);
static void connection_thread_list_maintenance(void);
static SOCKET create_socket(int family, int type, int protocol);
static unsigned long __stdcall connect_async_thread_proc(void *parameter);

/* ---------- globals */

static struct connection_thread connection_threads[MAXIMUM_NUMBER_OF_CONNECTION_THREADS];

/* ---------- private code */

static boolean add_connect_thread(
	struct thread *thread)
{
	long i;

	i = 0;
	while (connection_threads[i].thread && i < MAXIMUM_NUMBER_OF_CONNECTION_THREADS)
	{
		i++;
	}

	if (i < MAXIMUM_NUMBER_OF_CONNECTION_THREADS)
	{
		connection_threads[i].thread = thread;
		connection_threads[i].terminated = FALSE;
	}
	else
	{
		i = NONE;
	}

	return i != NONE;
}

static void mark_connection_thread_as_terminated(
	struct thread *thread)
{
	long i;

	match_assert(THIS_FILE, 79, thread);

	for (i = 0; i < MAXIMUM_NUMBER_OF_CONNECTION_THREADS; i++)
	{
		if (connection_threads[i].thread == thread)
		{
			connection_threads[i].terminated = TRUE;
			break;
		}
	}
}

static void connection_thread_list_maintenance(
	void)
{
	long i;

	for (i = 0; i < MAXIMUM_NUMBER_OF_CONNECTION_THREADS; i++)
	{
		if (connection_threads[i].thread && connection_threads[i].terminated)
		{
			dispose_thread(connection_threads[i].thread);
			connection_threads[i].thread = NULL;
			connection_threads[i].terminated = FALSE;
		}
	}
}

/* ---------- public code */

struct transport_endpoint *create_transport_endpoint(
	long type)
{
	struct transport_endpoint *ep = NULL;

	match_assert(THIS_FILE, 206, transport_initialized);

	connection_thread_list_maintenance();

	if (type == _transport_type_udp || type == _transport_type_tcp)
	{
		ep = (struct transport_endpoint *)match_malloc(THIS_FILE, 212, sizeof(struct transport_endpoint));
		if (ep)
		{
			ep->error = _transport_error_none;
			ep->type = (char)type;
			ep->socket = INVALID_SOCKET;
			ep->flags = 0;
		}
	}

	return ep;
}

long get_endpoint_type(
	struct transport_endpoint *ep)
{
	match_assert(THIS_FILE, 300, ep);
	match_assert(THIS_FILE, 301, transport_initialized);

	return ep->type;
}

long read_endpoint(
	struct transport_endpoint *ep,
	void *buffer,
	long length)
{
	long result;

	match_assert(THIS_FILE, 802, ep && buffer && (length > 0));
	match_assert(THIS_FILE, 803, transport_initialized);

	result = recv(ep->socket, (char *)buffer, length, 0);
	if (result == SOCKET_ERROR)
	{
		switch (WSAGetLastError())
		{
		case WSAEWOULDBLOCK:
			result = _transport_result_operation_would_block;
			break;

		case WSAENETRESET:
		case WSAECONNABORTED:
		case WSAECONNRESET:
		case WSAENOTCONN:
		case WSAESHUTDOWN:
		case WSAETIMEDOUT:
			SET_FLAG(ep->flags, _endpoint_connected_bit, FALSE);
			SET_FLAG(ep->flags, _endpoint_readable_bit, FALSE);
			result = _transport_error_connection_lost;
			break;

		default:
			SET_FLAG(ep->flags, _endpoint_readable_bit, FALSE);
			result = _transport_error_endpoint_io;
			break;
		}

		ep->error = (short)result;
	}
	else if (!result)
	{
		result = _transport_error_connection_lost;
	}

	return result;
}

long write_endpoint(
	struct transport_endpoint *ep,
	void const *buffer,
	long length)
{
	long result;

	match_assert(THIS_FILE, 848, ep && buffer && (length > 0));
	match_assert(THIS_FILE, 849, transport_initialized);

	result = send(ep->socket, (char const *)buffer, length, 0);
	if (result == SOCKET_ERROR)
	{
		switch (WSAGetLastError())
		{
		case WSAEWOULDBLOCK:
			result = _transport_result_operation_would_block;
			break;

		case WSAENETRESET:
		case WSAECONNABORTED:
		case WSAECONNRESET:
		case WSAENOTCONN:
		case WSAESHUTDOWN:
		case WSAETIMEDOUT:
			SET_FLAG(ep->flags, _endpoint_connected_bit, FALSE);
			result = _transport_error_connection_lost;
			break;

		default:
			result = _transport_error_endpoint_io;
			break;
		}

		ep->error = (short)result;
	}

	return result;
}

boolean endpoint_readable(
	struct transport_endpoint *ep,
	unsigned short timeout_milliseconds)
{
	boolean result = FALSE;

	match_assert(THIS_FILE, 1011, ep);

	if (ep->socket != INVALID_SOCKET)
	{
		fd_set fds;
		struct timeval timeout;

		if (TEST_FLAG(ep->flags, _endpoint_in_set_bit))
		{
			result = TEST_FLAG(ep->flags, _endpoint_readable_bit);
		}
		else
		{
			FD_ZERO(&fds);
			FD_SET(ep->socket, &fds);
			timeout.tv_sec = 0;
			timeout.tv_usec = timeout_milliseconds * 1000;

			result = select(1, &fds, NULL, NULL, &timeout) > 0 && FD_ISSET(ep->socket, &fds);
		}
	}

	return result;
}

boolean endpoint_writeable(
	struct transport_endpoint *ep,
	unsigned short timeout_milliseconds)
{
	fd_set fds;
	struct timeval timeout;

	match_assert(THIS_FILE, 1047, ep && (ep->socket != INVALID_SOCKET));

	FD_ZERO(&fds);
	FD_SET(ep->socket, &fds);
	timeout.tv_sec = 0;
	timeout.tv_usec = timeout_milliseconds * 1000;

	if (select(1, NULL, &fds, NULL, &timeout) > 0 && FD_ISSET(ep->socket, &fds))
	{
		return TRUE;
	}

	return FALSE;
}

boolean endpoint_connected(
	struct transport_endpoint *ep)
{
	match_assert(THIS_FILE, 1062, ep);

	return ep->flags & FLAG(_endpoint_connected_bit);
}

long endpoint_listening(
	struct transport_endpoint *ep)
{
	match_assert(THIS_FILE, 1070, ep);

	return (ep->flags & FLAG(_endpoint_listening_bit)) >> _endpoint_listening_bit;
}

long endpoint_blocking(
	struct transport_endpoint *ep)
{
	match_assert(THIS_FILE, 1078, ep);

	return !TEST_FLAG(ep->flags, _endpoint_non_blocking_bit);
}

short get_endpoint_error(
	struct transport_endpoint *ep)
{
	match_assert(THIS_FILE, 1086, ep);

	return ep->error;
}

long endpoint_equivalent(
	struct transport_endpoint *a,
	struct transport_endpoint *b)
{
	match_assert(THIS_FILE, 1095, a);
	match_assert(THIS_FILE, 1096, b);

	return a->socket != INVALID_SOCKET && a->socket == b->socket;
}

char const *winsock_error_to_string(
	long error_code)
{
	static char const *string;
	static long last_error_code;

	switch (error_code)
	{
	case 6: string = "WSA_INVALID_HANDLE"; break;
	case 8: string = "WSA_NOT_ENOUGH_MEMORY"; break;
	case 0: string = "WSA_INVALID_EVENT"; break;
	case 64: string = "WSA_MAXIMUM_WAIT_EVENTS"; break;
	case NONE: string = "WSA_WAIT_FAILED"; break;
	case 87: string = "WSA_INVALID_PARAMETER"; break;
	case 258: string = "WSA_WAIT_TIMEOUT"; break;
	case 192: string = "WSA_WAIT_IO_COMPLETION"; break;
	case 995: string = "WSA_OPERATION_ABORTED"; break;
	case 996: string = "WSA_IO_INCOMPLETE"; break;
	case 997: string = "WSA_IO_PENDING"; break;
	case WSAEINTR: string = "WSAEINTR"; break;
	case WSAEBADF: string = "WSAEBADF"; break;
	case WSAEACCES: string = "WSAEACCES"; break;
	case WSAEFAULT: string = "WSAEFAULT"; break;
	case WSAEINVAL: string = "WSAEINVAL"; break;
	case WSAEMFILE: string = "WSAEMFILE"; break;
	case WSAEWOULDBLOCK: string = "WSAEWOULDBLOCK"; break;
	case WSAEINPROGRESS: string = "WSAEINPROGRESS"; break;
	case WSAEALREADY: string = "WSAEALREADY"; break;
	case WSAENOTSOCK: string = "WSAENOTSOCK"; break;
	case WSAEDESTADDRREQ: string = "WSAEDESTADDRREQ"; break;
	case WSAEMSGSIZE: string = "WSAEMSGSIZE"; break;
	case WSAEPROTOTYPE: string = "WSAEPROTOTYPE"; break;
	case WSAENOPROTOOPT: string = "WSAENOPROTOOPT"; break;
	case WSAEPROTONOSUPPORT: string = "WSAEPROTONOSUPPORT"; break;
	case WSAESOCKTNOSUPPORT: string = "WSAESOCKTNOSUPPORT"; break;
	case WSAEOPNOTSUPP: string = "WSAEOPNOTSUPP"; break;
	case WSAEPFNOSUPPORT: string = "WSAEPFNOSUPPORT"; break;
	case WSAEAFNOSUPPORT: string = "WSAEAFNOSUPPORT"; break;
	case WSAEADDRINUSE: string = "WSAEADDRINUSE"; break;
	case WSAEADDRNOTAVAIL: string = "WSAEADDRNOTAVAIL"; break;
	case WSAENETDOWN: string = "WSAENETDOWN"; break;
	case WSAENETUNREACH: string = "WSAENETUNREACH"; break;
	case WSAENETRESET: string = "WSAENETRESET"; break;
	case WSAECONNABORTED: string = "WSAECONNABORTED"; break;
	case WSAECONNRESET: string = "WSAECONNRESET"; break;
	case WSAENOBUFS: string = "WSAENOBUFS"; break;
	case WSAEISCONN: string = "WSAEISCONN"; break;
	case WSAENOTCONN: string = "WSAENOTCONN"; break;
	case WSAESHUTDOWN: string = "WSAESHUTDOWN"; break;
	case WSAETOOMANYREFS: string = "WSAETOOMANYREFS"; break;
	case WSAETIMEDOUT: string = "WSAETIMEDOUT"; break;
	case WSAECONNREFUSED: string = "WSAECONNREFUSED"; break;
	case WSAELOOP: string = "WSAELOOP"; break;
	case WSAENAMETOOLONG: string = "WSAENAMETOOLONG"; break;
	case WSAEHOSTDOWN: string = "WSAEHOSTDOWN"; break;
	case WSAEHOSTUNREACH: string = "WSAEHOSTUNREACH"; break;
	case WSAENOTEMPTY: string = "WSAENOTEMPTY"; break;
	case WSAEPROCLIM: string = "WSAEPROCLIM"; break;
	case WSAEUSERS: string = "WSAEUSERS"; break;
	case WSAEDQUOT: string = "WSAEDQUOT"; break;
	case WSAESTALE: string = "WSAESTALE"; break;
	case WSAEREMOTE: string = "WSAEREMOTE"; break;
	case WSASYSNOTREADY: string = "WSASYSNOTREADY"; break;
	case WSAVERNOTSUPPORTED: string = "WSAVERNOTSUPPORTED"; break;
	case WSANOTINITIALISED: string = "WSANOTINITIALISED"; break;
	case 10101: string = "WSAEDISCON"; break;
	case 10102: string = "WSAENOMORE"; break;
	case 10103: string = "WSAECANCELLED"; break;
	case 10104: string = "WSAEINVALIDPROCTABLE"; break;
	case 10105: string = "WSAEINVALIDPROVIDER"; break;
	case 10106: string = "WSAEPROVIDERFAILEDINIT"; break;
	case 10107: string = "WSASYSCALLFAILURE"; break;
	case 10108: string = "WSASERVICE_NOT_FOUND"; break;
	case 10109: string = "WSATYPE_NOT_FOUND"; break;
	case 10110: string = "WSA_E_NO_MORE"; break;
	case 10111: string = "WSA_E_CANCELLED"; break;
	case 10112: string = "WSAEREFUSED"; break;
	case 11001: string = "WSAHOST_NOT_FOUND"; break;
	case 11002: string = "WSATRY_AGAIN"; break;
	case 11003: string = "WSANO_RECOVERY"; break;
	case 11004: string = "WSANO_DATA"; break;
	case 11005: string = "WSA_QOS_RECEIVERS"; break;
	case 11006: string = "WSA_QOS_SENDERS"; break;
	case 11007: string = "WSA_QOS_NO_SENDERS"; break;
	case 11008: string = "WSA_QOS_NO_RECEIVERS"; break;
	case 11009: string = "WSA_QOS_REQUEST_CONFIRMED"; break;
	case 11010: string = "WSA_QOS_ADMISSION_FAILURE"; break;
	case 11011: string = "WSA_QOS_POLICY_FAILURE"; break;
	case 11012: string = "WSA_QOS_BAD_STYLE"; break;
	case 11013: string = "WSA_QOS_BAD_OBJECT"; break;
	case 11014: string = "WSA_QOS_TRAFFIC_CTRL_ERROR"; break;
	case 11015: string = "WSA_QOS_GENERIC_ERROR"; break;
	default: string = "<unknown error>"; break;
	}

	if (error_code != last_error_code)
	{
		error(_error_log, "winsock error #%d: %s", error_code, string);
		last_error_code = error_code;
	}

	return string;
}

static SOCKET create_socket(
	int family,
	int type,
	int protocol)
{
	SOCKET s = socket(family, type, protocol);

	if (s != INVALID_SOCKET)
	{
		int value;
		int value_length;

		if (type == SOCK_DGRAM)
		{
			value = NONE;
			if (setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char const *)&value, sizeof(value)))
			{
				winsock_error_to_string(WSAGetLastError());
			}
		}

		value = TRUE;
		if (setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (char const *)&value, sizeof(value)))
		{
			winsock_error_to_string(WSAGetLastError());
		}

		value_length = sizeof(value);
		if (getsockopt(s, SOL_SOCKET, SO_SNDBUF, (char *)&value, &value_length)
			|| (value < MINIMUM_SOCKET_BUFFER_SIZE
				&& (value = MINIMUM_SOCKET_BUFFER_SIZE, setsockopt(s, SOL_SOCKET, SO_SNDBUF, (char const *)&value, sizeof(value)))))
		{
			winsock_error_to_string(WSAGetLastError());
		}

		value_length = sizeof(value);
		if (getsockopt(s, SOL_SOCKET, SO_RCVBUF, (char *)&value, &value_length)
			|| (value < MINIMUM_SOCKET_BUFFER_SIZE
				&& (value = MINIMUM_SOCKET_BUFFER_SIZE, setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char const *)&value, sizeof(value)))))
		{
			winsock_error_to_string(WSAGetLastError());
		}
	}
	else
	{
		winsock_error_to_string(WSAGetLastError());
	}

	return s;
}

short get_endpoint_address(
	struct transport_endpoint *ep,
	struct transport_address *address)
{
	short result = _transport_error_none;
	struct sockaddr_in socket_address;
	int socket_address_length = sizeof(socket_address);

	match_assert(THIS_FILE, 247, ep && address);
	match_assert(THIS_FILE, 248, transport_initialized);

	if (ep->socket != INVALID_SOCKET)
	{
		if (!getpeername(ep->socket, (struct sockaddr *)&socket_address, &socket_address_length))
		{
			if (socket_address.sin_family == AF_INET)
			{
				address->address.ipv4_address = SWAP4(socket_address.sin_addr.s_addr);
				address->address_length = IPV4_ADDRESS_LENGTH;
				address->port = SWAP2(socket_address.sin_port);
			}
			else
			{
				winsock_error_to_string(WSAGetLastError());
				result = _transport_error_address_unknown;
			}
		}
		else if (!getsockname(ep->socket, (struct sockaddr *)&socket_address, &socket_address_length)
			&& socket_address.sin_family == AF_INET)
		{
			address->address.ipv4_address = SWAP4(socket_address.sin_addr.s_addr);
			address->address_length = IPV4_ADDRESS_LENGTH;
			address->port = SWAP2(socket_address.sin_port);
		}
		else
		{
			winsock_error_to_string(WSAGetLastError());
			result = _transport_error_address_unknown;
		}
	}
	else
	{
		result = _transport_error_address_unknown;
	}

	ep->error = result;

	return result;
}

short set_endpoint_blocking(
	struct transport_endpoint *ep,
	long blocking)
{
	short result = _transport_error_none;
	unsigned long non_blocking;

	match_assert(THIS_FILE, 313, ep);
	match_assert(THIS_FILE, 314, transport_initialized);

	if (!endpoint_blocking(ep))
	{
		if (blocking)
		{
			non_blocking = FALSE;
			result = (short)ioctlsocket(ep->socket, FIONBIO, &non_blocking);
			if (!result)
			{
				SET_FLAG(ep->flags, _endpoint_non_blocking_bit, FALSE);
			}
			else
			{
				winsock_error_to_string(WSAGetLastError());
				result = _transport_error_options_failed;
			}
		}
	}
	else if (!blocking)
	{
		non_blocking = TRUE;
		result = (short)ioctlsocket(ep->socket, FIONBIO, &non_blocking);
		if (!result)
		{
			SET_FLAG(ep->flags, _endpoint_non_blocking_bit, TRUE);
		}
		else
		{
			winsock_error_to_string(WSAGetLastError());
			result = _transport_error_options_failed;
		}
	}

	ep->error = result;

	return result;
}

short bind_endpoint(
	struct transport_endpoint *ep,
	struct transport_address const *address)
{
	short result = _transport_error_none;

	match_assert(THIS_FILE, 364, ep && address);
	match_assert(THIS_FILE, 365, transport_initialized);

	if (ep->socket == INVALID_SOCKET)
	{
		long type;

		if (ep->type == _transport_type_tcp)
		{
			type = SOCK_STREAM;
		}
		else if (ep->type == _transport_type_udp)
		{
			type = SOCK_DGRAM;
		}
		else
		{
			result = _transport_error_bad_endpoint;
		}

		if (!result)
		{
			ep->socket = create_socket(AF_INET, type, 0);
			if (ep->socket == INVALID_SOCKET)
			{
				result = _transport_error_unknown;
			}
		}
	}

	if (ep->socket != INVALID_SOCKET && !result)
	{
		struct sockaddr_in socket_address;

		socket_address.sin_family = AF_INET;
		socket_address.sin_addr.s_addr = SWAP4(address->address.ipv4_address);
		socket_address.sin_port = SWAP2(address->port);

		if (bind(ep->socket, (struct sockaddr const *)&socket_address, sizeof(socket_address)))
		{
			winsock_error_to_string(WSAGetLastError());
			result = _transport_error_bind_endpoint;
		}
	}
	else
	{
		result = _transport_error_unknown;
	}

	ep->error = result;

	return result;
}

short connect_endpoint(
	struct transport_endpoint *ep,
	struct transport_address const *address)
{
	short result = _transport_error_none;
	long type;

	match_assert(THIS_FILE, 437, ep && address);
	match_assert(THIS_FILE, 438, transport_initialized);

	if (ep->type == _transport_type_udp)
	{
		type = SOCK_DGRAM;
	}
	else if (ep->type == _transport_type_tcp)
	{
		type = SOCK_STREAM;
	}
	else
	{
		result = _transport_error_bad_endpoint;
	}

	if (!result)
	{
		struct sockaddr_in socket_address;
		boolean blocking;

		if (ep->socket == INVALID_SOCKET)
		{
			ep->socket = create_socket(AF_INET, type, 0);
		}

		socket_address.sin_family = AF_INET;
		socket_address.sin_addr.s_addr = SWAP4(address->address.ipv4_address);
		socket_address.sin_port = SWAP2(address->port);

		blocking = endpoint_blocking(ep);
		set_endpoint_blocking(ep, FALSE);

		if (connect(ep->socket, (struct sockaddr const *)&socket_address, sizeof(socket_address)))
		{
			long error_code = WSAGetLastError();

			if (error_code == WSAEWOULDBLOCK)
			{
				unsigned long end_time = system_milliseconds() + CONNECT_TIMEOUT_MILLISECONDS;
				struct timeval timeout;

				timeout.tv_sec = 1;
				timeout.tv_usec = 0;

				do
				{
					fd_set fds;

					FD_ZERO(&fds);
					FD_SET(ep->socket, &fds);

					if (select(1, NULL, &fds, NULL, &timeout) == 1)
					{
						error_code = 0;
					}
					else
					{
						error_code = WSAGetLastError();
					}

					if (system_milliseconds() > end_time)
					{
						closesocket(ep->socket);
						error_code = WSAEINPROGRESS;
						break;
					}
				} while (error_code == WSAEINPROGRESS);
			}

			if (error_code)
			{
				winsock_error_to_string(error_code);
				result = _transport_error_connect_failed;
			}
		}

		if (!result)
		{
			set_endpoint_blocking(ep, blocking);
			SET_FLAG(ep->flags, _endpoint_non_blocking_bit, FALSE);
			SET_FLAG(ep->flags, _endpoint_connected_bit, TRUE);
			SET_FLAG(ep->flags, _endpoint_clientside_bit, TRUE);
		}
	}

	ep->error = result;

	return result;
}

void disconnect_endpoint(
	struct transport_endpoint *ep)
{
	match_assert(THIS_FILE, 545, ep);
	match_assert(THIS_FILE, 546, transport_initialized);

	if (ep->socket != INVALID_SOCKET)
	{
		if (closesocket(ep->socket))
		{
			winsock_error_to_string(WSAGetLastError());
		}
		ep->socket = INVALID_SOCKET;
	}
	SET_FLAG(ep->flags, _endpoint_connected_bit, FALSE);
}

static unsigned long __stdcall connect_async_thread_proc(
	void *parameter)
{
	struct transport_connect_process *input = (struct transport_connect_process *)parameter;
	struct mutex *mutex = NULL;
	struct thread *thread;
	short result;

	match_assert(THIS_FILE, 569, input);
	match_assert(THIS_FILE, 570, input->ep);
	match_assert(THIS_FILE, 571, input->thread);
	match_assert(THIS_FILE, 572, transport_initialized);

	result = connect_endpoint(input->ep, &input->address);
	if (take_mutex(input->mutex, CONNECT_MUTEX_TIMEOUT_MILLISECONDS))
	{
		if (input->cancelled)
		{
			disconnect_endpoint(input->ep);
		}
		thread = input->thread;
		mutex = input->mutex;
	}
	else
	{
		result = _transport_error_unknown;
	}

	input->ep->error = result;

	if (mutex)
	{
		match_free(THIS_FILE, 594, input);
		release_mutex(mutex);
		dispose_mutex(mutex);
	}
	if (thread)
	{
		mark_connection_thread_as_terminated(thread);
	}

	return result;
}

short connect_endpoint_async(
	struct transport_endpoint *ep,
	struct transport_address const *address,
	struct transport_connect_process **process_ref_ptr)
{
	short result;
	struct transport_connect_process *input;

	connection_thread_list_maintenance();

	match_assert(THIS_FILE, 616, ep && address && process_ref_ptr);
	match_assert(THIS_FILE, 617, transport_initialized);

	input = (struct transport_connect_process *)match_calloc(THIS_FILE, 619, 1, sizeof(struct transport_connect_process));
	if (input)
	{
		input->ep = ep;
		input->address = *address;
		input->cancelled = FALSE;

		if (create_mutex(&input->mutex)
			&& create_thread(FLAG(_thread_lowest_priority_bit), connect_async_thread_proc, input, &input->thread))
		{
			if (add_connect_thread(input->thread))
			{
				*process_ref_ptr = input;
				result = _transport_result_connect_in_progress;
			}
			else
			{
				dispose_thread(input->thread);
				dispose_mutex(input->mutex);
				input->thread = NULL;
				result = _transport_error_unknown;
			}
		}
		else
		{
			match_free(THIS_FILE, 642, input);
			result = _transport_error_connect_failed;
		}
	}
	else
	{
		result = _transport_error_out_of_memory;
	}

	ep->error = result;

	return result;
}

void cancel_connect_process(
	struct transport_connect_process *input)
{
	match_assert(THIS_FILE, 664, input && input->ep && input->thread);

	connection_thread_list_maintenance();

	if (take_mutex(input->mutex, CONNECT_MUTEX_TIMEOUT_MILLISECONDS))
	{
		disconnect_endpoint(input->ep);
		input->ep->error = _transport_error_none;
		input->cancelled = TRUE;
		release_mutex(input->mutex);
	}
	else
	{
		match_assert(THIS_FILE, 677, !"unable to get mutex in cancel_connect_process()!");
	}
}

short listen_endpoint(
	struct transport_endpoint *ep)
{
	short result = _transport_error_none;

	match_assert(THIS_FILE, 688, ep);
	match_assert(THIS_FILE, 689, transport_initialized);

	if (ep->socket != INVALID_SOCKET)
	{
		if (!listen(ep->socket, MAXIMUM_PENDING_CONNECTIONS))
		{
			SET_FLAG(ep->flags, _endpoint_listening_bit, TRUE);
		}
		else
		{
			winsock_error_to_string(WSAGetLastError());
			result = _transport_error_listen_failed;
		}
	}
	else
	{
		result = _transport_error_bad_endpoint;
	}

	ep->error = result;

	return result;
}

struct transport_endpoint *accept_endpoint(
	struct transport_endpoint *listening_endpoint)
{
	struct transport_endpoint *result = NULL;
	struct sockaddr_in socket_address;
	int socket_address_length = sizeof(socket_address);
	SOCKET s;

	match_assert(THIS_FILE, 721, listening_endpoint && (listening_endpoint->socket >= 0));
	match_assert(THIS_FILE, 722, transport_initialized);

	s = accept(listening_endpoint->socket, (struct sockaddr *)&socket_address, &socket_address_length);
	if (s != INVALID_SOCKET)
	{
		result = create_transport_endpoint(listening_endpoint->type);
		if (result)
		{
			result->socket = s;
			SET_FLAG(result->flags, _endpoint_connected_bit, TRUE);
		}
		else
		{
			listening_endpoint->error = _transport_error_out_of_memory;
		}
	}
	else
	{
		winsock_error_to_string(WSAGetLastError());
		listening_endpoint->error = _transport_error_unknown;
	}

	return result;
}

long read_from_endpoint(
	struct transport_endpoint *ep,
	void *buffer,
	long length,
	struct transport_address *src_addr)
{
	long result;
	struct sockaddr_in socket_address;
	int socket_address_length = sizeof(socket_address);

	match_assert(THIS_FILE, 887, ep && buffer && src_addr && (length > 0));
	match_assert(THIS_FILE, 888, transport_initialized);

	if (ep->socket == INVALID_SOCKET)
	{
		match_assert(THIS_FILE, 892, ep->type == _transport_type_udp);

		ep->socket = create_socket(AF_INET, SOCK_DGRAM, 0);
		if (ep->socket != INVALID_SOCKET)
		{
			struct transport_address bind_address = { 0 };
			short err;

			bind_address.address_length = IPV4_ADDRESS_LENGTH;
			err = bind_endpoint(ep, &bind_address);
			match_assert(THIS_FILE, 900, err == _transport_error_none);
		}
	}

	if (ep->socket != INVALID_SOCKET)
	{
		match_assert(THIS_FILE, 907, !endpoint_connected(ep));

		result = recvfrom(ep->socket, (char *)buffer, length, 0, (struct sockaddr *)&socket_address, &socket_address_length);
	}
	else
	{
		ep->error = _transport_error_unknown;
		result = SOCKET_ERROR;
	}

	if (result == SOCKET_ERROR)
	{
		switch (WSAGetLastError())
		{
		case WSAEWOULDBLOCK:
			result = _transport_result_operation_would_block;
			break;

		case WSAENETRESET:
		case WSAECONNABORTED:
		case WSAECONNRESET:
		case WSAENOTCONN:
		case WSAESHUTDOWN:
		case WSAETIMEDOUT:
			SET_FLAG(ep->flags, _endpoint_connected_bit, FALSE);
			SET_FLAG(ep->flags, _endpoint_readable_bit, FALSE);
			result = _transport_error_connection_lost;
			break;

		default:
			SET_FLAG(ep->flags, _endpoint_readable_bit, FALSE);
			result = _transport_error_endpoint_io;
			break;
		}
	}
	else if (result >= 0)
	{
		src_addr->address.ipv4_address = SWAP4(socket_address.sin_addr.s_addr);
		src_addr->address_length = IPV4_ADDRESS_LENGTH;
		src_addr->port = SWAP2(socket_address.sin_port);
	}

	return result;
}

long write_to_endpoint(
	struct transport_endpoint *ep,
	void const *buffer,
	long length,
	struct transport_address const *dest_addr)
{
	long result;
	struct sockaddr_in socket_address;

	match_assert(THIS_FILE, 957, ep && buffer && (length > 0) && dest_addr);
	match_assert(THIS_FILE, 958, transport_initialized);

	socket_address.sin_family = AF_INET;
	socket_address.sin_addr.s_addr = SWAP4(dest_addr->address.ipv4_address);
	socket_address.sin_port = SWAP2(dest_addr->port);

	if (ep->socket == INVALID_SOCKET)
	{
		match_assert(THIS_FILE, 966, ep->type == _transport_type_udp);

		ep->socket = create_socket(AF_INET, SOCK_DGRAM, 0);
	}

	if (ep->socket != INVALID_SOCKET)
	{
		result = sendto(ep->socket, (char const *)buffer, length, 0, (struct sockaddr const *)&socket_address, sizeof(socket_address));
	}
	else
	{
		ep->error = _transport_error_unknown;
		result = SOCKET_ERROR;
	}

	if (result == SOCKET_ERROR)
	{
		switch (WSAGetLastError())
		{
		case WSAEWOULDBLOCK:
			result = _transport_result_operation_would_block;
			break;

		case WSAENETRESET:
		case WSAECONNABORTED:
		case WSAECONNRESET:
		case WSAENOTCONN:
		case WSAESHUTDOWN:
		case WSAETIMEDOUT:
			SET_FLAG(ep->flags, _endpoint_connected_bit, FALSE);
			result = _transport_error_connection_lost;
			break;

		default:
			result = _transport_error_endpoint_io;
			break;
		}
	}

	return result;
}

void delete_transport_endpoint(
	struct transport_endpoint *ep)
{
	match_assert(THIS_FILE, 228, ep);
	match_assert(THIS_FILE, 229, transport_initialized);

	disconnect_endpoint(ep);
	match_free(THIS_FILE, 232, ep);
	connection_thread_list_maintenance();
}

short reject_endpoint(
	struct transport_endpoint *listening_endpoint)
{
	struct transport_endpoint *ep = accept_endpoint(listening_endpoint);

	if (ep)
	{
		delete_transport_endpoint(ep);
	}

	return _transport_error_none;
}
