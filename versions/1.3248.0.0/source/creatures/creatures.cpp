#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_creatures.h"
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
static real const k_creature_impact_search_distance = 0.1f;
static real const k_creature_impact_bounce_restitution = 0.7f;
static real const k_creature_impact_bounce_minimum_velocity = 0.4f;
static real const k_creature_landing_time = 0.15f;
static real const k_creature_airborne_time = 0.15f;
static real const k_creature_climbing_time_scale = 3.0f;

enum
{
	k_creature_impact_collision_flags = FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_bipeds_bit)
		| FLAG(_collision_test_objects_vehicles_bit)
		| FLAG(_collision_test_front_facing_surfaces_bit)
		| FLAG(_collision_test_back_facing_surfaces_bit)
};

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
bool creature_vectors_are_valid(long creature_index);

/* ---------- code */

bool creature_move_update_jumping(long creature_index)
{
	bool jumped = false;
	creature_datum *creature = creature_get(creature_index);

	if (TEST_BIT(creature->creature.control_data.control_flags, _creature_control_action_jump_bit)
		&& !creature->creature.flags.test(_creature_airborne_bit)
		&& creature->creature.ai_state_type != NONE)
	{
		real_vector3d translational_velocity;

		if (ai_creature_aim_jump(creature_index, &translational_velocity))
		{
			object_set_velocities(creature_index, &translational_velocity, NULL);
			jumped = true;
		}
	}

	return jumped;
}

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

bool creature_is_busy(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);

	return creature->creature.flags.test(_creature_action_playing_bit);
}

void creature_control(long creature_index, s_creature_control_data const *data)
{
	creature_datum *creature = creature_get(creature_index);

	match_assert(THIS_FILE, 574, data);

	creature_control_verify(data);
	creature->creature.control_data = *data;
}

void creature_control_verify(s_creature_control_data const *data)
{
	match_assert(THIS_FILE, 599, data);
	match_assert(THIS_FILE, 601, VALID_BITS(data->control_flags, k_creature_control_flags_count));
	match_assert(THIS_FILE, 602, data->turning_speed>=0 && data->turning_speed<k_creature_turning_speeds_count);
	match_assert_valid_real_vector3d(THIS_FILE, 603, &data->throttle);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 604, &data->forward, &data->up);
}

void creature_set_actively_controlled(long creature_index, bool actively_controlled)
{
	creature_datum *creature = creature_get(creature_index);

	if (creature->object.damage_flags.test(_object_dead_bit))
	{
		actively_controlled = false;
	}
	creature->creature.flags.set(_creature_actively_controlled_bit, actively_controlled);
}

void creature_effected_by_shape_phantom_this_tick(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);

	creature->creature.flags.set(_creature_effected_by_phantom_this_tick_bit, true);
}

#ifdef DEBUG
void creature_verify_vectors(long creature_index, char const *description)
{
	if (!creature_vectors_are_valid(creature_index))
	{
		creature_datum const *creature = creature_get(creature_index);

		error(_error_silent, "**** creature_verify_vectors: problems with %s at location %s", object_describe(creature_index), description);
		error(_error_silent, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f",
			creature->object.relative_position.x, creature->object.relative_position.y, creature->object.relative_position.z,
			creature->object.forward.i, creature->object.forward.j, creature->object.forward.k,
			creature->object.up.i, creature->object.up.j, creature->object.up.k);
		error(_error_silent, "  desired fwd %f %f %f up %f %f %f, ang-vel %f %f %f turning %f %f %f",
			creature->creature.control_data.forward.i, creature->creature.control_data.forward.j, creature->creature.control_data.forward.k,
			creature->creature.control_data.up.i, creature->creature.control_data.up.j, creature->creature.control_data.up.k,
			creature->object.angular_velocity.i, creature->object.angular_velocity.j, creature->object.angular_velocity.k,
			creature->creature.turning_velocity.i, creature->creature.turning_velocity.j, creature->creature.turning_velocity.k);
		error(_error_silent, "  warning, hex dump follows...");
		error(_error_silent, "  object: pos %08X %08X %08X, fwd %08X %08X %08X, up %08X %08X %08X",
			*(long const *)&creature->object.relative_position.x, *(long const *)&creature->object.relative_position.y, *(long const *)&creature->object.relative_position.z,
			*(long const *)&creature->object.forward.i, *(long const *)&creature->object.forward.j, *(long const *)&creature->object.forward.k,
			*(long const *)&creature->object.up.i, *(long const *)&creature->object.up.j, *(long const *)&creature->object.up.k);
		error(_error_silent, "  desired fwd %08X %08X %08X up %08X %08X %08X, ang-vel %08X %08X %08X turning 0x%08X %08X %08X",
			*(long const *)&creature->creature.control_data.forward.i, *(long const *)&creature->creature.control_data.forward.j, *(long const *)&creature->creature.control_data.forward.k,
			*(long const *)&creature->creature.control_data.up.i, *(long const *)&creature->creature.control_data.up.j, *(long const *)&creature->creature.control_data.up.k,
			*(long const *)&creature->object.angular_velocity.i, *(long const *)&creature->object.angular_velocity.j, *(long const *)&creature->object.angular_velocity.k,
			*(long const *)&creature->creature.turning_velocity.i, *(long const *)&creature->creature.turning_velocity.j, *(long const *)&creature->creature.turning_velocity.k);

		match_vassert(THIS_FILE, 1490, creature_vectors_are_valid(creature_index), "creature_verify_vectors FAILURE, see above for details");
	}
}
#endif

bool creature_vectors_are_valid(long creature_index)
{
	creature_datum const *creature = creature_get(creature_index);
	bool valid = true;

	valid = valid && valid_real_vector3d_axes2(&creature->object.forward, &creature->object.up);
	valid = valid && valid_real_vector3d_axes2(&creature->creature.control_data.forward, &creature->creature.control_data.up);
	valid = valid && valid_real_vector3d(&creature->object.angular_velocity);
	valid = valid && valid_real_vector3d(&creature->creature.turning_velocity);

	return valid;
}
