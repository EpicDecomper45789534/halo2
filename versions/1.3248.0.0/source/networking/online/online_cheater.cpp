#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/online_cheater.h"
#include "networking/panorama/panorama_data_section.h"
#include <windows.h>

/* ---------- types */

struct s_cheater_globals
{
	size_t detection_memory_size;
	void *detection_memory_page;
};

/* ---------- globals */

/* it does not say what it is for */
static wchar_t const *g_cheater_data_section_name = L"Achievement Progress";

bool g_cheater_test_enabled = false;
static bool g_cheater_detected = false;
s_cheater_globals g_cheater_globals = { 0, NULL };

/* ---------- public code */

void online_cheater_dispose()
{
	if (g_cheater_globals.detection_memory_page != NULL && g_cheater_globals.detection_memory_size > 0)
	{
		panorama_unregister_data_section(g_cheater_data_section_name);
		VirtualFree(g_cheater_globals.detection_memory_page, 0, MEM_RELEASE);
		g_cheater_globals.detection_memory_page = NULL;
		g_cheater_globals.detection_memory_size = 0;
	}
}
