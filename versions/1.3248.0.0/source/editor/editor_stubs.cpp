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

void editor_initialize_for_new_structure_bsp(void)
{
}

void editor_dispose_from_old_structure_bsp(void)
{
}

bool editor_switch_structure_bsp(short structure_bsp_index)
{
	return scenario_switch_structure_bsp(structure_bsp_index);
}

void editor_update(void)
{
}

void editor_orphan_object(e_object_type object_type, long scenario_datum_index)
{
}

void editor_register_new_object(e_object_type object_type, long scenario_datum_index, long object_index)
{
}

void editor_reset_script_referenced_blocks(void)
{
}
