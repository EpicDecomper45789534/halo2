#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok.h"
#include "physics/havok_debug.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_debug.cpp"

// Only the virtual destructor slot is needed by the game shutdown code.
class hkVisualDebugger
{
public:
	virtual ~hkVisualDebugger();
};
extern hkVisualDebugger *g_debugger;

void havok_debug_initialize_for_new_map()
{
	match_assert(THIS_FILE, 29, !g_debugger);
}

void havok_debug_dispose_from_old_map()
{
	if (g_debugger)
	{
		delete g_debugger;
		g_debugger = NULL;
	}
}

bool havok_debug_force_malloc()
{
	return false;
}
