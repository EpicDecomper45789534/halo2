#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_private.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\transport\\transport_address.cpp"

/* ---------- public code */

char *transport_address_to_string(
	transport_address const *address,
	s_transport_secure_address const *secure_address,
	char *string,
	short maximum_string_length,
	bool include_port,
	bool include_authentication_info);

char const *transport_address_get_string(
	transport_address const *addr)
{
	static char static_string[256];

	return transport_address_to_string(addr, NULL, static_string, sizeof(static_string), true, false);
}
