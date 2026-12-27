#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok.h"
#include "physics/havok_memory.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "interface/terminal.h"
#include "objects/scenery_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok.cpp"

class hkMonitorCaptureStreamUtility;

struct s_havok_globals
{
	hkMonitorCaptureStreamUtility *monitor_capture_stream_utility;
	hkRigidBody *environment_body;
	long gamestate_disconnection_level;
	long rigid_bodies_connected_to_world_count;
	long last_time_object_rigid_bodies_added_to_world;
	bool rigid_bodies_active;
	bool environment_active;
	bool disable_rebuilding_environment_mopp;
	bool garbage_collection_locked;
};

extern s_havok_globals g_havok_globals;
extern hkWorld *g_havok_world;
extern s_havok_constants g_havok_constants;

void havok_object_delete_internal(long object_index);
void havok_activate_object_neighbors(long object_index);

bool havok_must_rebuild_environtment_when_tag_of_this_group_changes(unsigned long group_tag)
{
	bool must_rebuild = false;

	switch (group_tag)
	{
	case COLLISION_MODEL_DEFINITION_TAG:
	case MODEL_DEFINITION_TAG:
	case PHYSICS_MODEL_DEFINITION_TAG:
	case SCENERY_DEFINITION_TAG:
		must_rebuild = true;
		break;
	}

	return must_rebuild;
}

void havok_display_stats_printf(bool error_output, real_argb_color const *color, char const *format, ...)
{
	char buffer[258];
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, 255, format, arglist);
	va_end(arglist);

	if (error_output)
	{
		error(_error_silent, "%s", buffer);
	}
	else
	{
		terminal_printf(NULL, "%s", buffer);
	}
}

bool havok_can_modify_state()
{
	return is_havok_update_memory_initialized() || visibility_collection_is_available();
}

bool havok_collision_damage_is_disabled()
{
	bool disabled = false;

	if (g_havok_globals.last_time_object_rigid_bodies_added_to_world != NONE)
	{
		long game_time = game_time_get();
		long const k_collision_damge_disabled_after_adding_rigid_bodies_time = 3;

		disabled = IN_RANGE(g_havok_globals.last_time_object_rigid_bodies_added_to_world, game_time - k_collision_damge_disabled_after_adding_rigid_bodies_time, game_time);
	}

	return disabled;
}

void havok_object_new_recursive(long ultimate_parent_object_index, long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	if (object->object.havok_component_index == NONE)
	{
		havok_object_new(object_index);
	}

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		if (child_object_index == ultimate_parent_object_index)
		{
			match_vassert(THIS_FILE, 1261, false, csnzprintf(temporary, sizeof(temporary), "object %s is in a circular loop with itself", object_describe(object_index)));
			break;
		}

		havok_object_new_recursive(ultimate_parent_object_index, child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

void havok_object_delete_recursive(long ultimate_parent_object_index, long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	havok_object_delete_internal(object_index);

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		if (child_object_index == ultimate_parent_object_index)
		{
			match_vassert(THIS_FILE, 1374, false, csnzprintf(temporary, sizeof(temporary), "object %s is in a circular loop with itself", object_describe(object_index)));
			break;
		}

		havok_object_delete_recursive(ultimate_parent_object_index, child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

bool havok_garbage_collection_locked()
{
	return g_havok_globals.garbage_collection_locked;
}

void havok_garbage_collection_lock(bool lock)
{
	match_assert(THIS_FILE, 3504, g_havok_globals.garbage_collection_locked!=lock);
	g_havok_globals.garbage_collection_locked = lock;
}

bool havok_rigid_bodies_are_active()
{
	match_assert(THIS_FILE, 3514, !g_havok_globals.rigid_bodies_active || g_havok_world!=NULL);
	return g_havok_globals.rigid_bodies_active;
}

s_havok_constants const *get_havok_constants()
{
	return &g_havok_constants;
}

void havok_reset_allocated_state()
{
	havok_dispose_all_allocated_state();
	havok_initialize_all_allocated_state();
}

void havok_dispose_all_allocated_state()
{
	havok_dispose_from_old_structure_bsp();
}

void havok_initialize_all_allocated_state()
{
	match_assert(THIS_FILE, 3940, g_havok_globals.disable_rebuilding_environment_mopp==false);

	g_havok_globals.disable_rebuilding_environment_mopp = true;
	havok_initialize_for_new_structure_bsp();
	g_havok_globals.disable_rebuilding_environment_mopp = false;
}

void havok_notify_object_changing_region_permutation(long object_index)
{
	if (object_get_type(object_index) == _object_type_scenery)
	{
		scenery_datum *scenery = scenery_get(object_index);

		if (scenery->object.scenario_datum_index != NONE && !TEST_BIT(scenery->scenery.flags, _scenery_detached_from_physics_bit))
		{
			havok_activate_object_neighbors(object_index);
		}
	}
}
