#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "cache/cache_file_verification.h"

/* ---------- public code */

void cache_file_scenario_verify_close_file_handle(void *file_handle)
{
	if (file_handle != INVALID_HANDLE_VALUE)
	{
		CloseHandle(file_handle);
	}
}
