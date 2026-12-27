#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state.h"

void *c_gamestate_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	return game_state_malloc(name, type, size);
}

void c_gamestate_allocation::deallocate(void *pointer, char const *file, long line)
{
}
