#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior_misc.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_combat.cpp"

/* ---------- prototypes */

static bool actor_combat_enable_special_fire_situation(long actor_index, short special_fire_situation);
static bool actor_combat_allow_special_fire_situation(long actor_index, short special_fire_situation);
static void actor_get_weapon_vector(long actor_index, real_vector3d *weapon_vector);
bool character_firing_pattern_calculate(long actor_index, real accuracy, character_firing_pattern *firing_pattern);
static void actor_start_burst(long actor_index, character_weapon_properties *weapon_properties, character_firing_pattern *firing_pattern);
static void actor_combat_find_nearby_target(real_point3d *target_point, real miss_distance);
static void actor_start_pause(long actor_index, character_weapon_properties *weapon_properties, character_firing_pattern *firing_pattern);
static bool actor_start_first_burst_delay(long actor_index, character_weapon_properties *weapon_properties, character_firing_pattern *firing_pattern);
static bool actor_combat_retarget_grenade(long actor_index, ai_point3d const *desired_grenade_target);
static bool actor_combat_reaim_grenade(long actor_index, real_point3d const *grenade_origin);
static long actor_get_grenade_definition(short grenade_type);
static bool actor_combat_build_grenade_trajectory(short grenade_type, real_point3d const *grenade_origin, real velocity_ideal, real velocity_max, real_point3d const *desired_impact_point, real *optional_ballistic_fraction_min, bool lob, real_vector3d *aim_vector, real *aim_speed, real *arc_time, real_vector3d *arc_initial_velocity, real *arc_acceleration);
bool actor_target_get_target_point(long actor_index, long pref_index, real_point3d *world_position_ref, ai_point3d *target_position_ref);

/* ---------- code */

weapon_definition *actor_get_weapon_definition(
	long actor_index)
{
	struct weapon_definition *weapon_definition = NULL;
	long weapon_index = actor_get_weapon(actor_index);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		weapon_definition = weapon_definition_get(weapon->definition_index);
	}

	return weapon_definition;
}
