#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/behavior_misc.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/path.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior_misc.cpp"

/* ---------- prototypes */

short smash_obstacle_get_impulse(long actor_index, behavior_state *new_data);
bool smash_obstacle_test_direction(long object_index, real_point3d const *local_point, real_vector3d const *direction, long sector_index, real *distance_ref);
short behavior_blind_panic_get_desire(long actor_index);
bool behavior_blind_panic_activate(long actor_index, behavior_state *data);
void behavior_blind_panic_deactivate(long actor_index, behavior_state *data);
short behavior_blind_panic_next(long actor_index, behavior_state *data, behavior_state *new_data);
bool behavior_blind_panic_perform(long actor_index, behavior_state *data);
void behavior_blind_panic_control(long actor_index, behavior_state *data);

/* ---------- private variables */

static real const k_smash_test_distance = 1.5f;
static long smash_obstacle_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static short _actor_action_null = -1;
static short _actor_action_continue = -2;

/* ---------- globals */

Primitive_behavior blind_panic_behavior(
	_blind_panic_behavior,
	NONE,
	behavior_blind_panic_get_desire,
	behavior_blind_panic_next,
	behavior_blind_panic_activate,
	behavior_blind_panic_deactivate,
	NONE,
	behavior_blind_panic_perform,
	NULL,
	behavior_blind_panic_control);

Behavior_impulse smash_obstacle_impulse(
	_smash_obstacle_impulse,
	smash_obstacle_condition_flags,
	smash_obstacle_get_impulse);

/* ---------- code */

short smash_obstacle_get_impulse(long actor_index, behavior_state *new_data);

bool smash_obstacle_test_direction(
	long object_index,
	real_point3d const *local_point,
	real_vector3d const *direction,
	long sector_index,
	real *distance_ref);

bool behavior_plan_grenade_throw(
	long actor_index,
	ai_point3d const *grenade_target,
	long grenade_target_prop_index,
	bool aim_at_prop);

bool behavior_try_to_throw_grenade(long actor_index);

bool behavior_check_collateral_damage(
	long actor_index,
	real enemy_radius,
	real collateral_damage_radius,
	real_point3d const *target_point,
	short *enemy_count_ref);

pursuit_location *actor_get_pursuit_location(long actor_index);

short behavior_blind_panic_get_desire(long actor_index)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	short result;

	if (actor->meta.unit_index != NONE)
	{
		result = _desire_important;
	}
	else
	{
		result = _desire_none;
	}

	return result;
}

bool behavior_blind_panic_activate(long actor_index, behavior_state *data);

void behavior_blind_panic_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	unit_stop_running_blindly(actor->meta.unit_index);
}

short behavior_blind_panic_next(long actor_index, behavior_state *data, behavior_state *new_data);

bool behavior_blind_panic_perform(long actor_index, behavior_state *data);

void behavior_blind_panic_control(long actor_index, behavior_state *data);
