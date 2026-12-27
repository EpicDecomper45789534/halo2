#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_link.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/replication/replication_scheduler.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_scheduler.cpp"

/* ---------- prototypes */

int __cdecl compare_replication_requests(void const *a, void const *b);

/* ---------- code */

int __cdecl compare_replication_requests(void const *a, void const *b)
{
	s_replication_outgoing_request const *request1 = static_cast<s_replication_outgoing_request const *>(a);
	s_replication_outgoing_request const *request2 = static_cast<s_replication_outgoing_request const *>(b);
	real difference = request2->priority - request1->priority;
	int result;

	if (difference > 0.0f)
	{
		result = 1;
	}
	else if (difference < 0.0f)
	{
		result = -1;
	}
	else
	{
		result = 0;
	}

	return result;
}
