#ifndef __TRANSPORT_H__
#define __TRANSPORT_H__

/* ---------- constants */

enum
{
	_transport_error_none = 0,
	_transport_error_unknown = -1,
	_transport_error_endpoint_io = -2,
	_transport_error_connection_lost = -3,
	_transport_result_operation_would_block = -4,
	_transport_error_not_initialized = -5,
	_transport_result_already_initialized = -6,
	_transport_error_bad_input_parameters = -7,
	_transport_error_dns_lookup_failure = -8,
	_transport_error_out_of_memory = -9,
	_transport_error_seg_fault = -10,
	_transport_error_buffers_full = -11,
	_transport_error_bad_endpoint = -12,
	_transport_result_poll_timeout = -13,
	_transport_error_bind_endpoint = -14,
	_transport_error_address_unknown = -15,
	_transport_error_connect_failed = -16,
	_transport_error_listen_failed = -17,
	_transport_error_options_failed = -18,
	_transport_error_endpoint_not_in_set = -19,
	_transport_error_endpoint_set_full = -20,
	_transport_error_poll_error = -21,
	_transport_result_dns_lookup_in_progress = -22,
	_transport_result_connect_in_progress = -23
};

enum
{
	_transport_type_udp = 17,
	_transport_type_tcp
};

enum
{
	IPV4_ADDRESS_LENGTH = 4,
	IPV6_ADDRESS_LENGTH = 16
};

/* ---------- globals */

extern boolean transport_initialized;

#endif
