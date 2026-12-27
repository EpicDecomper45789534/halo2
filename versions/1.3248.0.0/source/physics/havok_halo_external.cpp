#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "main/console.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_halo_external.cpp"

void __cdecl halo_external_breakpoint()
{
	match_vassert(THIS_FILE, 23, false, "havok breakpoint :-)");
}

void __cdecl halo_external_message_error(char const *string)
{
	char buffer[1024];

	match_assert(THIS_FILE, 34, string);
	match_vassert(THIS_FILE, 36, false, csnzprintf(buffer, sizeof(buffer), "havok error: %s", string));
}

void __cdecl halo_external_message_message(char const *string)
{
	match_assert(THIS_FILE, 45, string);
	console_printf("havok message: %s", string);
}

void __cdecl halo_external_message_warning(char const *string)
{
	match_assert(THIS_FILE, 84, string);
}
