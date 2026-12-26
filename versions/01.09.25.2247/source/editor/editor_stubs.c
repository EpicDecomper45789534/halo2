/* The game has no editor: these stand in for the functions of one. */

#include "cseries/cseries.h"

void editor_initialize(void)
{
}

void editor_dispose(void)
{
}

void editor_initialize_for_new_map(void)
{
}

void editor_dispose_from_old_map(void)
{
}

void editor_update(void)
{
}

void editor_render(void)
{
}

boolean game_in_editor(void)
{
	return FALSE;
}

boolean editor_preprocess_rendered_object(
	long object_index,
	void *data)
{
	return TRUE;
}

boolean editor_should_exit(void)
{
	return FALSE;
}
