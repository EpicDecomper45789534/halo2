#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok.h"
#include "physics/havok_memory.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "interface/terminal.h"
#include "objects/scenery_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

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
