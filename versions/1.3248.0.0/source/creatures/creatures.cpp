#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "ai/ai_creatures.h"
#endif
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_id.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/character_physics_utilities.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/physics_constants.h"
#include "render/render_debug.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "units/units.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\creatures\\creatures.cpp"

static real const k_creature_attached_damage_interval = 0.2f;
#ifndef TAG_BUILD
static real const k_creature_impact_search_distance = 0.1f;
static real const k_creature_impact_bounce_restitution = 0.7f;
static real const k_creature_impact_bounce_minimum_velocity = 0.4f;
#endif
static real const k_creature_landing_time = 0.15f;
static real const k_creature_airborne_time = 0.15f;
static real const k_creature_climbing_time_scale = 3.0f;

#ifndef TAG_BUILD
enum
{
	k_creature_impact_collision_flags = FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_bipeds_bit)
		| FLAG(_collision_test_objects_vehicles_bit)
		| FLAG(_collision_test_front_facing_surfaces_bit)
		| FLAG(_collision_test_back_facing_surfaces_bit)
};
#endif

/* ---------- types */

struct s_creature_animation_control
{
	string_id mode_name;
	string_id state_name;
	bool movement_state;
	bool action_initiated;
	bool action_looping;
	bool action_finished;
};

/* ---------- prototypes */

#ifdef DEBUG
void creature_verify_vectors(long creature_index, char const *description);
#else
#define creature_verify_vectors(creature_index, description) ((void)0)
#endif

/* ---------- code */

void creature_get_head_position(long creature_index, real_point3d *head_position)
{
	object_marker head_marker;

	if (object_get_markers_by_string_id(creature_index, _string_id_head, &head_marker, 1) > 0)
	{
		*head_position = head_marker.matrix.position;
	}
	else
	{
		creature_datum *creature = creature_get(creature_index);

		*head_position = creature->object.bounding_sphere_center;
	}
}

void creature_control_verify(s_creature_control_data const *data)
{
	match_assert(THIS_FILE, 599, data);
	match_assert(THIS_FILE, 601, VALID_BITS(data->control_flags, k_creature_control_flags_count));
	match_assert(THIS_FILE, 602, data->turning_speed>=0 && data->turning_speed<k_creature_turning_speeds_count);
	match_assert_valid_real_vector3d(THIS_FILE, 603, &data->throttle);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 604, &data->forward, &data->up);
}
