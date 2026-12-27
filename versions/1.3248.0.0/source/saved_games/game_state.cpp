#include "cseries/cseries.h"
#include "saved_games/game_state_reference.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state.h"

void *c_gamestate_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	return game_state_malloc(name, type, size);
}

void c_gamestate_allocation::deallocate(void *pointer, char const *file, long line)
{
}

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\game_state.cpp"

enum { k_game_state_size = 0x3FE000 };
extern byte *g_game_state_base;

void *s_game_state_reference::get() const
{
	return handle ? g_game_state_base + handle : NULL;
}

void s_game_state_reference::set(void const *pointer)
{
	if (pointer)
	{
		handle = static_cast<byte const *>(pointer) - g_game_state_base;
		match_assert(THIS_FILE, 250, handle > 0 && handle < k_game_state_size);
	}
	else
	{
		handle = 0;
	}
}
