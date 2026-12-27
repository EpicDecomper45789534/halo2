#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "editor/editor_stubs.h"
#include "scenario/scenario.h"

/* ---------- public code */

bool game_in_editor(void)
{
	return false;
}

bool editor_should_render_object(long object_index)
{
	return true;
}

void editor_register_script_referenced_block(tag_block *block)
{
}

void editor_save_progress(void)
{
}
