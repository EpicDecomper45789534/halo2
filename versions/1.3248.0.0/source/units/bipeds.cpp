#include "mcc/vista.h"

/*
BIPEDS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "ai/actor_moving.h"
#endif
#include "ai/actors.h"
#include "ai/ai.h"
#ifndef TAG_BUILD
#include "ai/ai_dialogue.h"
#endif
#include "ai/event_handling.h"
#include "ai/sector.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_reporting.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_dead.h"
#include "physics/character_physics_mode_flying.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/character_physics_mode_melee.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/character_physics_utilities.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_constants.h"

#include "physics/havok_utilities.h"
#include "physics/physics_constants.h"
#include "physics/physics_model_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#ifndef TAG_BUILD
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#endif
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\bipeds.cpp"

static real const k_ragdoll_z_offset = 0.125f;
static real const k_turning_interpolation_cosine = 0.98f;
static real const k_biped_first_person_camera_surface_offset = 0.05f;
static real const k_uber_melee_offset_velocity = 0.15f;

enum
{
	k_vertices_per_triangle_count = 3
};

/* ---------- macros */

/* the assert on the flags of a dead biped has this text */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- types */

struct s_biped_melee_target_parameters
{
	real_euler_angles2d delta_angles;
	real distance_to_target;
};

/* ---------- prototypes */

static char get_biped_state_index_from_string(c_animation_manager *manager, long state_name);
real biped_calculate_crouch_delta(long biped_index);
bool biped_can_melee_target_unit(long biped_index, long target_unit_index);
void biped_get_physics_pill_from_definition(long biped_index, real_point3d *base, real *height, real *width);
bool biped_has_doubled_sided_structure_surface_cached(long biped_index);
bool biped_find_surface(long biped_index, long only_against_this_object_index, long only_against_this_instanced_geometry_index, real ground_distance, real_point3d const *ground_point, real_vector3d const *ground_direction, real_point3d *surface_point, real_vector3d *surface_normal, long *surface_index, long *instanced_geometry_index, long *object_index, unsigned long *bsp_reference);
void biped_verify(long biped_index, char const *description);
void biped_verify_object_vectors(long biped_index, char const *description);
bool biped_start_relaxation(long biped_index, bool perform_z_fixup);
void biped_exit_relaxation(long biped_index, bool fixup_position);
bool biped_bring_ragdoll_inside_world(long biped_index, real_point3d const *safe_position, real safe_radius);
bool biped_bring_rigid_body_to_safe_position(long biped_index, real_point3d const *safe_position, real safe_radius, long rigid_body_index, long constraint_index, long parent_rigid_body_index, bool parent_moved);
static bool biped_bring_ragdoll_inside_world_recursive(long biped_index, real_point3d const *safe_position, real safe_radius, c_runtime_node_to_havok_component_rigid_body_index_mapping const *node_mapping, unsigned long *havok_componet_rigid_bodies_fixed_bit_vector, long parent_rigid_body_index, bool parent_moved);
bool biped_update_moving(long biped_index, unit_animation_control_data *animation, s_character_physics_update_input_datum *physics_input);
bool biped_should_remain_active(long biped_index);
void biped_exit_invisible_crouched_uber_melee(long biped_index);
static void biped_update_choose_seat_and_state_from_physics_animation_state(long biped_index, s_character_physics_update_output_datum::e_animation_state animation_state, bool physics_state_urgent, long *seat_desired, long *state_desired, bool *state_is_urgent);
bool biped_update_dead(long biped_index, unit_animation_control_data *animation, s_character_physics_update_input_datum *physics_input);
void biped_apply_rotation(long biped_index);
void biped_update_landing(long biped_index, unit_animation_control_data *animation);
void biped_make_footstep(long biped_index, e_effect_type effect_type, e_contact_point contact_point_index, real scale);
void biped_enter_dead_physics(long biped_index);
void biped_force_airborne(long biped_index);
static c_character_physics_component::e_mode biped_get_default_movement_type(long biped_index);
void biped_calculate_melee_target_parameters(long biped_index, long biped_melee_target_index, real_vector3d const *aiming_vector, s_biped_melee_target_parameters *parameters);
bool biped_melee_target_parameters_in_range(s_biped_melee_target_parameters const *parameters, bool is_energy_blade);

/* ---------- globals */

bool debug_objects_freeze_ragdolls = false;
bool debug_objects_disable_relaxation = false;
bool debug_biped_landing = false;
bool debug_biped_throttle = false;
bool biped_meter_display = false;
bool debug_objects_biped_autoaim_pills = false;
bool debug_objects_ground_plane = false;
bool debug_objects_movement_mode = false;
bool debug_objects_unit_pathfinding_surface = false;
bool debug_objects_physics_control_node = false;
s_status_line biped_meters[10];

static profile_section biped_update_section = { "biped_update", NONE, true };
static profile_section biped_move_section = { "biped_move", NONE, true };

static profile_section biped_find_pathfinding_location_raycast_section = { "biped_find_pathfinding_location_raycast", NONE, true };
static profile_section biped_find_pathfinding_location_section = { "biped_find_pathfinding_location", NONE, true };
static profile_section biped_exit_seat_end_section = { "biped_exit_seat_end", NONE, true };

static profile_section profile_section_biped_died = { "biped_died", NONE, true };

/* ---------- code */

void bipeds_initialize(void)
{
	status_lines_initialize(biped_meters, &biped_meter_display, NUMBEROF(biped_meters));
}

void biped_place(long biped_index, s_scenario_biped *scenario_biped)
{
	unit_place(biped_index, &scenario_biped->unit);
	object_set_scenario_permutation(biped_index, &scenario_biped->permutation);
}

void biped_adjust_placement(object_placement_data *data)
{
	match_assert(THIS_FILE, 412, data);
	biped_definition *biped_definition = biped_definition_get(data->definition_index);
	match_assert(THIS_FILE, 414, biped_definition);

	if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_centered_at_origin_bit) &&
		!biped_definition->biped.physics.flags.test(s_character_physics_definition::_flying_bit))
	{
		point_from_line3d(&data->position, &data->up, (biped_definition->biped.physics.collision_radius), &data->position);
	}
}

void biped_delete(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress)
	{
		game_notify_ragdoll_destroyed();
	}
}

void biped_handle_deleted_object(long biped_index, long deleted_object_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.melee_target_unit_index == deleted_object_index)
	{
		biped->biped.melee_target_unit_index = NONE;
	}
}

static char get_biped_state_index_from_string(c_animation_manager *manager, long state_name)
{
	char biped_state = _biped_state_unknown;

	switch (state_name)
	{
	case _string_id_airborne:
	case _string_id_airborne_dead:
	case _string_id_move_front:
	case _string_id_move_back:
	case _string_id_move_left:
	case _string_id_move_right:
		biped_state = _biped_state_moving;
		break;

	case _string_id_idle:
	case _string_id_turn_left:
	case _string_id_turn_right:
		biped_state = _biped_state_idle;
		break;
	}

	return biped_state;
}

void biped_move(long biped_index);

real biped_calculate_crouch_delta(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 1081, biped);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 1083, biped_definition);
	real crouch_transition_velocity = biped_definition->biped.runtime_crouch_transition_velocity;
	real crouch_delta;

#ifndef TAG_BUILD
	if (biped->unit.actor_index != NONE)
	{
		actor_get_crouch_velocity(biped->unit.actor_index, &crouch_transition_velocity);
	}

#endif
	crouch_delta = game_tick_length() * crouch_transition_velocity;

	if (biped->unit.flags.test(_unit_crouching_bit))
	{
		crouch_delta = MIN(crouch_delta, 1.0f - biped->unit.crouch);
	}
	else
	{
		crouch_delta = -MIN(crouch_delta, biped->unit.crouch);
	}

	if (biped_is_running_invisible_crouched_uber_melee(biped_index))
	{
		crouch_delta = MIN(1.0f, 1.0f - biped->unit.crouch);
	}

	return crouch_delta;
}

void biped_dash(long biped_index, long target_unit_index, bool uber_dash)
{
	biped_datum *biped = biped_get(biped_index);

	if (target_unit_index != NONE)
	{
		if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_melee)
		{
			biped->biped.flags.set(_biped_invisible_crouched_uber_melee_bit, false);
			biped->biped.uber_melee_offset_ticks = 0;

			match_assert(THIS_FILE, 1797, unit_try_and_get(target_unit_index)!=NULL);

			if (uber_dash || biped->unit.player_index == NONE || biped_can_melee_target_unit(biped_index, target_unit_index))
			{
				biped->biped.melee_target_unit_index = target_unit_index;
				biped->biped.physics.set_mode(c_character_physics_component::_mode_melee);
				biped->biped.physics.get_mode_melee()->set_uber_dash(uber_dash);
				biped->biped.physics.get_mode_melee()->set_initial_aiming_vector(&biped->unit.aiming_vector);

				if (uber_dash && !biped->unit.flags.test(_unit_crouching_bit))
				{
					biped->biped.flags.set(_biped_invisible_crouched_uber_melee_bit, true);
				}
			}
			else
			{
				biped->biped.melee_target_unit_index = NONE;
			}
		}
	}
	else
	{
		biped->biped.melee_target_unit_index = NONE;
	}
}

bool biped_can_melee_target_unit(long biped_index, long target_unit_index)
{
	bool can_melee_target = true;

	if (TEST_BIT(_object_mask_biped, object_get_type(target_unit_index)))
	{
		biped_datum *target_biped = biped_get(target_unit_index);
		match_assert(THIS_FILE, 1726, target_biped);
		biped_definition *target_biped_definition = biped_definition_get(target_biped->definition_index);
		match_assert(THIS_FILE, 1728, target_biped_definition);
		long ray_cast_iterations;
		real_point3d sight_position;
		real_point3d starting_point;
		real height;

		if (target_biped_definition->biped.physics.flags.test(s_character_physics_definition::_centered_at_origin_bit))
		{
			real radius;

			object_get_bounding_sphere(target_unit_index, &starting_point, &radius);
			ray_cast_iterations = 1;
			height = 0.0f;
		}
		else
		{
			real width;

			biped_get_physics_pill_from_definition(target_unit_index, &starting_point, &height, &width);
			height += target_biped_definition->biped.physics.collision_radius;
			starting_point.z -= target_biped_definition->biped.physics.collision_radius * 0.5f;
			ray_cast_iterations = 3;
		}

		biped_get_sight_position(biped_index, _unit_estimate_none, NULL, NULL, NULL, &sight_position);

		can_melee_target = false;
		for (long iteration_index = 0; iteration_index < ray_cast_iterations; iteration_index++)
		{
			collision_result result;
			real_vector3d collision_vector;

			vector_from_points3d(&sight_position, &starting_point, &collision_vector);

#ifndef TAG_BUILD
			if (!collision_test_vector(_collision_test_pathfinding_flags, &sight_position, &collision_vector, biped_index, target_unit_index, &result))
			{
				can_melee_target = true;
				break;
			}

#endif
			if (ray_cast_iterations > 1)
			{
				starting_point.z += height / (ray_cast_iterations - 1);
			}
		}
	}

	return can_melee_target;
}

long biped_dash_time_to_target(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	long time_to_target = NONE;

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee)
	{
		time_to_target = biped->biped.physics.get_mode_melee()->get_time_to_target();
		match_assert(THIS_FILE, 1839, time_to_target>=0);
	}

	return time_to_target;
}

void biped_effected_by_shape_phantom_this_tick(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.flags.set(_biped_effected_by_phantom_this_tick_bit, true);
}

void biped_get_sight_position(long biped_index, short estimate_mode, real_point3d const *estimated_body_position, real_vector3d const *desired_facing_vector, real_vector3d const *desired_gun_offset, real_point3d *sight_position);

void biped_get_physics_pill_from_definition(long biped_index, real_point3d *base, real *height, real *width)
{
	biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 2199, biped_definition);

	object_get_origin(biped_index, base);

	if (!biped_definition->biped.physics.flags.test(s_character_physics_definition::_centered_at_origin_bit))
	{
		base->z += biped_definition->biped.physics.collision_radius;
	}

	if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_shape_spherical_bit))
	{
		*height = 0.0f;
	}
	else
	{
		*height = (biped_definition->biped.physics.collision_height_crouching - biped_definition->biped.physics.collision_height_standing) * biped->unit.crouch
			+ biped_definition->biped.physics.collision_height_standing
			- 2.0f * biped_definition->biped.physics.collision_radius;
	}

	*width = biped_definition->biped.physics.collision_radius;
}

void biped_get_physics_pill(long biped_index, real_point3d *base, real *height, real *width)
{
	biped_get_physics_pill_from_definition(biped_index, base, height, width);
}

void biped_get_autoaim_pill(long biped_index, real_point3d *base, real_vector3d *height, real *width)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 2237, biped);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 2239, biped_definition);

	if (biped_definition->biped.runtime_pelvis_node_index != NONE && biped_definition->biped.runtime_head_node_index != NONE)
	{
		real_matrix4x3 *pelvis = object_get_node_matrix(biped_index, biped_definition->biped.runtime_pelvis_node_index);
		real_matrix4x3 *head = object_get_node_matrix(biped_index, biped_definition->biped.runtime_head_node_index);

		if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_shape_spherical_bit))
		{
			midpoint3d(&pelvis->position, &head->position, base);
			*height = *global_zero_vector3d;
		}
		else
		{
			*base = pelvis->position;
			vector_from_points3d(&pelvis->position, &head->position, height);
		}

		*width = biped_definition->biped.autoaim_width;
	}
	else
	{
		real height_scalar;
		real unused_width_scalar;

		biped_get_physics_pill(biped_index, base, &height_scalar, &unused_width_scalar);
		base->z += 0.5f * height_scalar;
		scale_vector3d(global_up3d, height_scalar * 0.5f, height);
		*width = biped_definition->biped.autoaim_width;
	}
}

bool biped_fix_position(long biped_index, long line_of_site_object_index, real_point3d const *new_position, real_point3d *final_position, real minimum_xy_radius, real max_radius_fudge_factor, bool fix_below_new_position, bool use_radius_as_multiplier)
{
	if (use_radius_as_multiplier)
	{
		real width;
		real height;
		real_point3d dummy;

		biped_get_physics_pill(biped_index, &dummy, &height, &width);
		max_radius_fudge_factor *= width;
	}

	return unit_fix_position(biped_index, line_of_site_object_index, new_position, final_position, minimum_xy_radius, max_radius_fudge_factor, fix_below_new_position);
}

void biped_render_pathfinding_surface(long biped_index, long pathfinding_surface_index, long pathfinding_instanced_geometry_index, long pathfinding_object_index, unsigned long pathfinding_bsp_reference);

bool biped_find_surface(long biped_index, long only_against_this_object_index, long only_against_this_instanced_geometry_index, real ground_distance, real_point3d const *ground_point, real_vector3d const *ground_direction, real_point3d *surface_point, real_vector3d *surface_normal, long *surface_index, long *instanced_geometry_index, long *object_index, unsigned long *bsp_reference)
{
	real_point3d collision_origin;
	real_vector3d collision_vector;

	if (ground_point)
	{
		collision_origin = *ground_point;
	}
	else
	{
		object_get_origin(biped_index, &collision_origin);
	}

	point_from_line3d(&collision_origin, ground_direction, -0.4f, &collision_origin);
	scale_vector3d(ground_direction, ground_distance, &collision_vector);

	collision_result result;
	/* the pathfinding tests are gone from the tools */
	bool success = false;

#ifndef TAG_BUILD
	if (only_against_this_instanced_geometry_index != NONE &&
		instanced_geometry_test_vector(only_against_this_instanced_geometry_index, _collision_test_pathfinding_flags, &collision_origin, &collision_vector, &result))
	{
		success = true;
	}
	else if (only_against_this_object_index != NONE &&
		object_test_vector(only_against_this_object_index, _collision_test_pathfinding_flags, &collision_origin, &collision_vector, NONE, NONE, &result))
	{
		success = true;
	}
	else if (biped_has_doubled_sided_structure_surface_cached(biped_index))
	{
		success = collision_test_vector(_collision_test_pathfinding_structure_only_flags, &collision_origin, &collision_vector, NONE, NONE, &result);
	}
	else
	{
		success = collision_test_vector(_collision_test_pathfinding_flags, &collision_origin, &collision_vector, NONE, NONE, &result);
	}

#endif
	if (success)
	{
		if (surface_index)
		{
			*surface_index = result.surface_index;
		}

		if (object_index)
		{
			*object_index = result.object_index;
		}

		if (bsp_reference)
		{
			*bsp_reference = result.bsp_reference;
		}

		if (surface_point)
		{
			*surface_point = result.point;
		}

		if (surface_normal)
		{
			*surface_normal = result.plane.n;
		}

		if (instanced_geometry_index)
		{
			*instanced_geometry_index = result.instanced_geometry_instance_index;
		}
	}

	return success;
}

void biped_fix_transform(long biped_index, real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	biped_datum *biped = biped_get(biped_index);
	match_assert(THIS_FILE, 2934, biped);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 2936, biped_definition);

	match_assert(THIS_FILE, 2939, (forward==NULL&&up==NULL) || (forward && up && valid_real_vector3d_axes2(forward, up)));

	if (biped->object.parent_object_index != NONE || biped_definition->biped.physics.flags.test(s_character_physics_definition::_climb_any_surface_bit))
	{
		/* attached bipeds and those that climb any surface keep the transform they are given */
	}
	else if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_dead)
	{
		if (up && up->k != global_up3d->k)
		{
			*up = *global_up3d;
		}

		if (forward && forward->k != 0.0f)
		{
			forward->k = 0.0f;
			if (normalize3d(forward) == 0.0f)
			{
				*forward = *global_forward3d;
			}
		}
	}

	match_assert(THIS_FILE, 2968, (forward==NULL&&up==NULL) || valid_real_vector3d_axes2(forward, up));
}

bool biped_calculate_invisible_crouched_uber_melee_z_offset(long biped_index, real *z_offset)
{
	biped_datum *biped = biped_get(biped_index);
	bool has_z_offset = false;

	if (biped->biped.uber_melee_offset_ticks)
	{
		*z_offset = (real)biped->biped.uber_melee_offset_ticks * (k_uber_melee_offset_velocity * game_tick_length());
		has_z_offset = true;
	}

	return has_z_offset;
}

bool biped_is_running_invisible_crouched_uber_melee(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool is_running_invisible_crouched_uber_melee = false;

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee &&
		biped->biped.physics.get_mode_melee()->is_uber_dash() &&
		biped->biped.flags.test(_biped_invisible_crouched_uber_melee_bit))
	{
		is_running_invisible_crouched_uber_melee = true;
	}

	return is_running_invisible_crouched_uber_melee;
}

void biped_update_constraint_limits(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead && biped->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);

		if (havok_component->is_physics_model_havok_component())
		{
			real const k_ragdoll_limit_scales[] = { 2.0f, 1.0f, 1.333f, 1.666f };
			long limit_scale_delta_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(biped_index) % NUMBEROF(k_ragdoll_limit_scales);

			match_assert(THIS_FILE, 3500, _tmpl_IN_RANGE<long>(limit_scale_delta_index, 0, static_cast<long>(NUMBEROF(k_ragdoll_limit_scales))-1));

			real limit_scale_delta = k_ragdoll_limit_scales[limit_scale_delta_index];
			real transition_fraction = biped->biped.physics.get_mode_dead()->get_ragdoll_transition_fraction();
			real limit_scale = (1.0f - transition_fraction) * limit_scale_delta + 1.0f;

			for (long constraint_index = 0; constraint_index < havok_component->get_constraint_count(); constraint_index++)
			{
				havok_component->scale_constraint_limits(constraint_index, limit_scale);
			}
		}
	}
}

real biped_get_physics_model_node_matrix_z_offset(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	real z_offset = 0.0f;

	if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress &&
		biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
	{
		real fraction = biped->biped.physics.get_mode_dead()->get_ragdoll_z_offset_fraction();

		z_offset = -fraction * k_ragdoll_z_offset;
	}

	return z_offset;
}

void biped_notify_deactivated(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress &&
		biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
	{
		biped_exit_relaxation(biped_index, false);
	}
}

bool biped_start_relaxation(long biped_index, bool perform_z_fixup);

void biped_exit_relaxation(long biped_index, bool fixup_position)
{
	biped_datum *biped = biped_get(biped_index);
	bool const was_in_ragdoll = biped->biped.relaxation_state == _biped_relaxation_state_in_progress;

	match_assert(THIS_FILE, 3853, biped->object.parent_object_index==NONE);

	if (object_node_orientations_frozen(biped_index))
	{
		object_freeze_node_orientations(biped_index, false);
		object_start_interpolation(biped_index, k_standard_interpolation_time);
		unit_animation_set_seat_and_state(biped_index, _string_id_current, _string_id_airborne_dead, 0.0f, FLAG(_stop_current_animation_bit) | FLAG(_disable_transitions_bit));
	}

	biped->biped.relaxation_state = _biped_relaxation_state_none;
	biped->biped.flags.set(_biped_relaxation_failed_bit, false);
	biped->biped.flags.set(_biped_waiting_for_relaxation_bit, false);
	biped->biped.flags.set(_biped_created_dead_bit, false);
	object_set_at_rest(biped_index, false);
	havok_object_rebuild(biped_index);

	/* never true, the state was cleared above */
	if (fixup_position && biped->biped.relaxation_state != _biped_relaxation_state_none)
	{
		real_vector3d translational_velocity;

		biped_fix_position(biped_index, NONE, NULL, NULL, 0.0f, 2.0f, false, true);
		object_get_velocities(biped_index, &translational_velocity, NULL);
		if (magnitude_squared3d(&translational_velocity) > 1.4f)
		{
			real_vector3d new_forward = translational_velocity;

			new_forward.k = 0.0f;
			if (normalize3d(&new_forward) != 0.0f)
			{
				object_set_position(biped_index, NULL, &new_forward, global_up3d, NULL);
				biped_verify(biped_index, "exiting-relaxation");
			}
		}
	}

	if (was_in_ragdoll)
	{
		game_notify_ragdoll_destroyed();
	}
}

void biped_bring_ragdoll_inside_world(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress && biped->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
		long object_position_controlling_rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

		if (havok_component->is_physics_model_havok_component() && object_position_controlling_rigid_body_index != NONE)
		{
			real radius = havok_component->rigid_body_calculate_radius(object_position_controlling_rigid_body_index);
			real_point3d center_of_mass;

			havok_component->get_rigid_body_center_of_mass(object_position_controlling_rigid_body_index, &center_of_mass);
			biped_bring_ragdoll_inside_world(biped_index, &center_of_mass, radius);
		}
	}
}

bool biped_bring_ragdoll_inside_world(long biped_index, real_point3d const *safe_position, real safe_radius)
{
	c_runtime_node_to_havok_component_rigid_body_index_mapping mapping(biped_index);
	biped_datum *biped = biped_get(biped_index);
	c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
	long const k_maximum_ragdoll_rigid_bodies = LONG_BITS;
	unsigned long havok_component_rigid_bodies_fixed_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_ragdoll_rigid_bodies)];
	long rigid_body_count = havok_component->get_rigid_body_count();
	bool success = false;

	csmemset(havok_component_rigid_bodies_fixed_bit_vector, 0, sizeof(havok_component_rigid_bodies_fixed_bit_vector));

	if (IN_RANGE(rigid_body_count, 1, k_maximum_ragdoll_rigid_bodies) && mapping.get_node_count() > 0)
	{
		long root_rigid_body_index = mapping.get_rigid_body_index(0);

		if (IN_RANGE(root_rigid_body_index, 0, rigid_body_count - 1))
		{
			bool fixed_up = biped_bring_rigid_body_to_safe_position(biped_index, safe_position, safe_radius, root_rigid_body_index, NONE, NONE, false);

			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 3860, havok_component_rigid_bodies_fixed_bit_vector), root_rigid_body_index, true);

			success = biped_bring_ragdoll_inside_world_recursive(biped_index, safe_position, safe_radius, &mapping, havok_component_rigid_bodies_fixed_bit_vector, root_rigid_body_index, fixed_up);
		}
	}

	return success;
}

bool biped_bring_rigid_body_to_safe_position(long biped_index, real_point3d const *safe_position, real safe_radius, long rigid_body_index, long constraint_index, long parent_rigid_body_index, bool parent_moved);

static bool biped_bring_ragdoll_inside_world_recursive(long biped_index, real_point3d const *safe_position, real safe_radius, c_runtime_node_to_havok_component_rigid_body_index_mapping const *node_mapping, unsigned long *havok_componet_rigid_bodies_fixed_bit_vector, long parent_rigid_body_index, bool parent_moved)
{
	biped_datum *biped = biped_get(biped_index);
	c_havok_component *havok_component = havok_component_get(biped->object.havok_component_index);
	bool success = true;

	match_assert(THIS_FILE, 4110, IN_RANGE(parent_rigid_body_index, 0, havok_component->get_rigid_body_count()-1));
	match_vassert(THIS_FILE, 4019, BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4019, havok_componet_rigid_bodies_fixed_bit_vector), parent_rigid_body_index), "BIT_VECTOR_TEST_FLAG(havok_componet_rigid_bodies_fixed_bit_vector, parent_rigid_body_index)");

	for (long constraint_index = 0; constraint_index < havok_component->get_constraint_count(); constraint_index++)
	{
		long rigid_body_index_a;
		long rigid_body_index_b;
		long next_rigid_body_index = NONE;

		havok_component->get_constraint_rigid_bodies(constraint_index, &rigid_body_index_a, &rigid_body_index_b);

		match_assert(THIS_FILE, 4121, rigid_body_index_a!=rigid_body_index_b);

		if (rigid_body_index_a == parent_rigid_body_index)
		{
			next_rigid_body_index = rigid_body_index_b;
		}
		if (rigid_body_index_b == parent_rigid_body_index)
		{
			next_rigid_body_index = rigid_body_index_a;
		}

		if (next_rigid_body_index != NONE)
		{
			match_assert(THIS_FILE, 4135, IN_RANGE(next_rigid_body_index, 0, havok_component->get_rigid_body_count()-1));

			if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4045, havok_componet_rigid_bodies_fixed_bit_vector), next_rigid_body_index))
			{
				bool fixed_up = biped_bring_rigid_body_to_safe_position(biped_index, safe_position, safe_radius, next_rigid_body_index, constraint_index, parent_rigid_body_index, parent_moved);

				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 4049, havok_componet_rigid_bodies_fixed_bit_vector), next_rigid_body_index, true);

				biped_bring_ragdoll_inside_world_recursive(biped_index, safe_position, safe_radius, node_mapping, havok_componet_rigid_bodies_fixed_bit_vector, next_rigid_body_index, fixed_up);
			}
		}
	}

	return success;
}

bool biped_update_moving(long biped_index, unit_animation_control_data *animation, s_character_physics_update_input_datum *physics_input)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 4066, biped)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 4067, biped)->object.animation_manager);
	bool awake = false;

	biped->biped.flags.set(_biped_sprinting_bit, false);

	if (biped_should_remain_active(biped_index))
	{
		awake = true;
		if (biped->object.physics_flags.test(_object_at_rest_bit))
		{
			object_set_at_rest(biped_index, false);
		}
	}

	if (!biped->object.physics_flags.test(_object_at_rest_bit)
		|| !biped->object.damage_flags.test(_object_dead_bit)
		|| (!animation_manager->paused() && !unit_animation->flags.test(_unit_animation_ignore_translation_bit)))
	{
		s_character_physics_update_output_datum physics_output;
		string_id desired_state;

		biped->biped.physics.update(&physics_output, physics_input);

		biped->object.forward = physics_output.forward;
		physics_input->forward = biped->object.forward;
		biped->object.up = physics_output.up;
		biped->biped.physics.snap_facing(&biped->object.forward, &biped->object.up, physics_input);
		biped_verify_object_vectors(biped_index, "post-physics-update");

		biped_update_choose_seat_and_state_from_physics_animation_state(
			biped_index,
			physics_output.animation_state,
			physics_output.animation_state_urgent,
			(long *)&animation->mode_desired,
			(long *)&animation->state_desired,
			&animation->state_is_urgent);

		if (biped->biped.physics.is_sentinel_mode() && physics_output.sentinel.is_origin_translated_flag)
		{
			object_set_position(biped_index, &physics_output.sentinel.translated_origin, NULL, NULL, NULL);
		}

		desired_state = animation->state_desired;
		if (animation->state_desired == _string_id_idle && biped->biped.state == _biped_state_moving)
		{
			if (biped->biped.last_desired_state != _biped_state_idle)
			{
				biped->biped.desired_idle_ticks = 0;
			}
			else
			{
				biped->biped.desired_idle_ticks++;
			}

			if (game_ticks_to_seconds(biped->biped.desired_idle_ticks) < 0.1f)
			{
				string_id current_state = animation_manager->get_state_name();

				animation->state_desired = current_state;

				c_animation_id animation_id = animation_manager->find_state_animation_id(_string_id_current, _string_id_current, _string_id_idle);
			}
		}
		biped->biped.last_desired_state = get_biped_state_index_from_string(animation_manager, desired_state);

		if (animation_manager->valid()
			&& animation_manager->get_state_name() != _string_id_user_animation)
		{
			if (biped_definition->biped.physics.flags.test(s_character_physics_definition::_use_player_physics_bit))
			{
				real_vector3d object_space_velocity;
				real_matrix4x3 root_matrix;
				real_vector3d translational_velocity = physics_output.new_velocity;

				if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground)
				{
					subtract_vectors3d(&translational_velocity, &physics_output.ground.surface_velocity, &translational_velocity);
				}
				matrix4x3_rotation_from_vectors(&root_matrix, &biped->object.forward, &biped->object.up);
				matrix4x3_inverse_transform_vector(&root_matrix, &translational_velocity, &object_space_velocity);
				animation_manager->update_analog_movement_from_desired_velocity(biped_index, &object_space_velocity);
			}
			else
			{
				animation_manager->update_analog_movement_from_throttle(biped_index, &biped->unit.throttle);
			}
		}

		if (TEST_BIT(physics_output.flags, s_character_physics_update_output_datum::_mode_failed_bit))
		{
			bool enter_default_physics = true;

			switch (biped->biped.physics.get_mode())
			{
			case c_character_physics_component::_mode_posture:
				unit_action_posture_evicted(biped_index);
				break;
			case c_character_physics_component::_mode_melee:
				{
					s_unit_action_state *action_state = (s_unit_action_state *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &biped->unit.action_storage);

					if (action_state->player_melee_state != NONE
						&& action_state->player_melee_tick <= action_state->player_melee_attack_tick)
					{
						enter_default_physics = false;
					}
					else if (biped_is_running_invisible_crouched_uber_melee(biped_index))
					{
						biped_exit_invisible_crouched_uber_melee(biped_index);
					}
				}
				break;
			}

			if (enter_default_physics)
			{
				biped_enter_default_physics(biped_index);
			}
		}

		if (biped->biped.uber_melee_offset_ticks != 0 && !biped_is_running_invisible_crouched_uber_melee(biped_index))
		{
			biped->biped.uber_melee_offset_ticks += biped->biped.uber_melee_offset_ticks > 0 ? -1 : 1;
		}

		{
			bool crouching = biped->unit.flags.test(_unit_crouching_bit);
			bool const desired_crouch = TEST_BIT_64(biped->unit.control_flags, _unit_control_crouch_modifier_bit);
			bool const can_stand = TEST_BIT(physics_output.flags, s_character_physics_update_output_datum::_can_swap_shape_bit);
			bool uber_melee = biped_is_running_invisible_crouched_uber_melee(biped_index);

			if (biped->biped.physics.get_mode() != c_character_physics_component::_mode_posture
				&& !uber_melee
				&& ((!crouching && desired_crouch) || (crouching && !desired_crouch && can_stand)))
			{
				biped->unit.flags.set(_unit_crouching_bit, desired_crouch);
				havok_object_rebuild(biped_index);
			}

			if (!biped->biped.flags.test(_biped_invisible_crouched_uber_melee_offset_bit)
				&& uber_melee
				&& !biped->unit.flags.test(_unit_crouching_bit))
			{
				real z_offset = -(biped_definition->biped.physics.collision_height_standing - biped_definition->biped.physics.collision_height_crouching);
				real tick_count = z_offset / (game_tick_length() * k_uber_melee_offset_velocity);
				long iteratons = (long)(tick_count + 0.5f);

				havok_object_rebuild(biped_index);
				biped->biped.flags.set(_biped_invisible_crouched_uber_melee_bit, true);
				match_assert(THIS_FILE, 4355, IN_RANGE(iteratons, CHAR_MIN, CHAR_MAX));
				biped->biped.uber_melee_offset_ticks = (char)iteratons;
				biped->biped.flags.set(_biped_invisible_crouched_uber_melee_offset_bit, true);
			}

			real crouch_delta = biped_calculate_crouch_delta(biped_index);
			animation->crouching = biped->unit.flags.test(_unit_crouching_bit);

			if (!biped_definition->biped.physics.flags.test(s_character_physics_definition::_shape_spherical_bit)
				&& (biped_in_airborne_state(biped_index) || uber_melee))
			{
				physics_output.new_velocity.k = game_tick_rate() * crouch_delta * (biped_definition->biped.physics.collision_height_standing - biped_definition->biped.physics.collision_height_crouching) + physics_output.new_velocity.k;
			}
			biped->biped.flags.set(_biped_crouch_velocity_delta_applied_bit, true);
		}

		biped->biped.flags.set(_biped_slipping_bit, TEST_BIT(physics_output.flags, s_character_physics_update_output_datum::_slipping_bit));

		if (biped->object.physics_flags.test(_object_connected_to_physics_bit))
		{
			if (!havok_component_get(biped->object.havok_component_index)->is_physics_model_havok_component())
			{
				bool accelerating = biped->biped.relaxation_state == _biped_relaxation_state_none && magnitude_squared3d(&physics_input->desired_movement_speed) > 0.0f;

				object_set_desired_velocities(biped_index, &physics_output.new_velocity, NULL, biped_should_remain_active(biped_index) || accelerating);
			}
		}
		else
		{
			real_point3d new_position;

			point_from_line3d(&biped->object.relative_position, &physics_output.new_velocity, (game_tick_length()), &new_position);
			object_move_position(biped_index, &new_position, NULL, NULL, NULL);
			object_set_desired_velocities(biped_index, global_zero_vector3d, NULL, false);
		}

		{
			bool leaning = false;

			if (biped->unit.crouch == 0.0f && !game_is_multiplayer())
			{
				if (TEST_BIT_64(biped->unit.control_flags, _unit_control_lean_left_bit))
				{
					if ((biped->biped.lean -= game_tick_length() * 4.0f) <= -1.0f)
					{
						biped->biped.lean = -1.0f;
					}
					leaning = true;
				}
				else if (TEST_BIT_64(biped->unit.control_flags, _unit_control_lean_right_bit))
				{
					if ((biped->biped.lean += game_tick_length() * 4.0f) >= 1.0f)
					{
						biped->biped.lean = 1.0f;
					}
					leaning = true;
				}
			}

			if (!leaning)
			{
				if (biped->biped.lean > 0.0f)
				{
					if ((biped->biped.lean -= game_tick_length() * 6.0f) <= 0.0f)
					{
						biped->biped.lean = 0.0f;
					}
				}
				else if (biped->biped.lean < 0.0f)
				{
					if ((biped->biped.lean += game_tick_length() * 6.0f) >= 0.0f)
					{
						biped->biped.lean = 0.0f;
					}
				}
			}
		}

		awake = true;
	}

	return awake;
}

bool biped_should_remain_active(long biped_index);

void biped_exit_invisible_crouched_uber_melee(long biped_index);

static void biped_update_choose_seat_and_state_from_physics_animation_state(long biped_index, s_character_physics_update_output_datum::e_animation_state animation_state, bool physics_state_urgent, long *seat_desired, long *state_desired, bool *state_is_urgent)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.landing != _biped_landing_hard)
	{
		switch (biped->biped.physics.get_mode())
		{
		case c_character_physics_component::_mode_flying:
			if (unit_animation_test_seat(biped_index, _string_id_flight))
			{
				*seat_desired = _string_id_flight;
			}
			break;
		case c_character_physics_component::_mode_climbing:
			*seat_desired = _string_id_climb;
			break;
		}

		if (*state_desired == _string_id_idle)
		{
			switch (animation_state)
			{
				/* the original has this jump in front of the first case; it is never reached */
				break;

			case s_character_physics_update_output_datum::_state_idle:
				*state_desired = _string_id_idle;
				break;
			case s_character_physics_update_output_datum::_state_move_right:
				*state_desired = _string_id_move_right;
				break;
			case s_character_physics_update_output_datum::_state_move_left:
				*state_desired = _string_id_move_left;
				break;
			case s_character_physics_update_output_datum::_state_move_front:
				*state_desired = _string_id_move_front;
				break;
			case s_character_physics_update_output_datum::_state_move_back:
				*state_desired = _string_id_move_back;
				break;
			case s_character_physics_update_output_datum::_state_stunned_move_right:
				*state_desired = _string_id_stunned_right;
				break;
			case s_character_physics_update_output_datum::_state_stunned_move_left:
				*state_desired = _string_id_stunned_left;
				break;
			case s_character_physics_update_output_datum::_state_stunned_move_front:
				*state_desired = _string_id_stunned_front;
				break;
			case s_character_physics_update_output_datum::_state_stunned_move_back:
				*state_desired = _string_id_stunned_back;
				break;
			case s_character_physics_update_output_datum::_state_climb_up:
				*state_desired = _string_id_climb_up;
				break;
			case s_character_physics_update_output_datum::_state_climb_down:
				*state_desired = _string_id_climb_down;
				break;
			}

			if (animation_state != s_character_physics_update_output_datum::_state_none)
			{
				*state_is_urgent = physics_state_urgent;
			}
		}
	}
}

bool biped_update_dead(long biped_index, unit_animation_control_data *animation, s_character_physics_update_input_datum *physics_input)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 4917, biped)->object.animation_manager);
	bool awake = false;

	if (biped_in_airborne_state(biped_index)
		&& !biped->object.physics_flags.test(_object_at_rest_bit)
		&& object_node_orientations_frozen(biped_index))
	{
		object_freeze_node_orientations(biped_index, false);
		object_start_interpolation(biped_index, k_standard_interpolation_time);
		unit_animation_set_seat_and_state(biped_index, _string_id_current, _string_id_airborne_dead, 0.0f, FLAG(_stop_current_animation_bit) | FLAG(_disable_transitions_bit));
		awake = true;
	}
	else if (animation_manager->state_channel_finished()
		&& !object_node_orientations_frozen(biped_index)
		&& animation_manager->get_state_name() != _string_id_airborne_dead)
	{
		object_freeze_node_orientations(biped_index, true);
	}
	else if (biped->biped.relaxation_state != _biped_relaxation_state_none)
	{
		animation->mode_desired = _string_id_current;
		animation->state_desired = _string_id_landing_dead;
		animation->state_is_urgent = false;
		animation->crouching = false;
		if (biped->biped.relaxation_state == _biped_relaxation_state_in_progress)
		{
			awake = true;
		}
	}
	else
	{
		if (biped_in_airborne_state(biped_index)
			&& unit_animation_test_seat_and_state(biped_index, _string_id_current, _string_id_airborne_dead))
		{
			if (animation_manager->get_state_name() == _string_id_airborne_dead)
			{
				biped_apply_rotation(biped_index);
			}
			if (animation_manager->paused())
			{
				animation_manager->pause_playback(false);
			}
			animation->state_desired = _string_id_airborne_dead;
			biped_verify_object_vectors(biped_index, "post-dying-airborne");
			awake = true;
		}
		else
		{
			if (animation_manager->get_state_name() == _string_id_airborne_dead)
			{
				biped->biped.bank = 0.0f;
				physics_input->flying.bank = biped->biped.bank;
				biped->biped.physics.snap_facing(&biped->object.forward, &biped->object.up, physics_input);
			}
			animation->state_desired = _string_id_landing_dead;
			biped_verify_object_vectors(biped_index, "post-dying");
		}

		if (!biped->object.damage_flags.test(_object_dead_bit)
			&& biped_definition->biped.flags.test(_biped_dead_physics_when_stunned_bit)
			&& biped_is_stunned(biped_index))
		{
			animation->mode_desired = _string_id_crouch;
			animation->state_desired = _string_id_idle;
			animation->state_is_urgent = true;
			animation->crouching = true;
			awake = true;
		}
		else
		{
			animation->crouching = false;
		}
	}

	return awake;
}

void biped_apply_rotation(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	real_vector3d axis = biped->object.angular_velocity;
	real angle = normalize3d(&axis) * game_tick_length();
	real cosine_angle = cosine(angle);
	real sine_angle = sine(angle);

	rotate_vector_about_axis(&biped->object.forward, &axis, sine_angle, cosine_angle);
	normalize3d(&biped->object.forward);
	{
		real_vector3d new_up = biped->object.up;
		real_vector3d new_right;

		rotate_vector_about_axis(&new_up, &axis, sine_angle, cosine_angle);
		cross_product3d(&biped->object.forward, &new_up, &new_right);
		cross_product3d(&new_right, &biped->object.forward, &biped->object.up);
	}

	if (normalize3d(&biped->object.up) == 0.0f)
	{
		biped->object.forward = *global_forward3d;
		biped->object.up = *global_up3d;
	}
}

bool biped_is_stunned(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	return biped->biped.stun_ticks > 0;
}

bool biped_in_airborne_state(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	return !biped->object.physics_flags.test(_object_at_rest_bit)
		&& biped->biped.flags.test(_biped_airborne_bit)
		&& biped->biped.airborne_ticks >= game_seconds_to_ticks_round(0.18f)
		&& (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground
			|| biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead)
		&& biped->object.parent_object_index == NONE;
}

void biped_stop_landing(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.landing = NONE;
	biped->biped.landing_recovery_counter = 0;
	biped->biped.landing_recovery_time = 0;
}

void biped_update_landing(long biped_index, unit_animation_control_data *animation)
{
	biped_datum *biped = biped_get(biped_index);
	bool finished;

	match_assert(THIS_FILE, 5302, biped->biped.landing!=NONE);

	biped->biped.landing_recovery_counter = biped->biped.landing_recovery_counter + 1;
	finished = IN_RANGE(biped->biped.landing_recovery_counter, biped->biped.landing_recovery_time, 1);

	if (biped->biped.landing_recovery_counter >= biped->biped.landing_recovery_time)
	{
		biped_stop_landing(biped_index);
	}

	if (biped->biped.landing == _biped_landing_soft
		&& (animation->state_desired == _string_id_move_front
			|| animation->state_desired == _string_id_move_back
			|| animation->state_desired == _string_id_move_left
			|| animation->state_desired == _string_id_move_right)
		&& biped->biped.landing_recovery_counter >= biped->biped.landing_recovery_time >> 1)
	{
		biped_stop_landing(biped_index);
	}

	if (!cinematic_in_progress() && (biped->biped.landing_recovery_counter == 1 || finished))
	{
		biped_make_footstep(biped_index, _material_effect_biped_jump_land, _contact_point_both_feet, 1.0f);
	}

	if (biped->biped.landing != NONE)
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(biped_index, biped, &match_assert_return(THIS_FILE, 5262, biped)->object.animation_manager);

		if ((animation_manager->get_state_name() == _string_id_leap_airborne || animation_manager->get_state_name() == _string_id_leap_land)
			&& unit_animation_test_seat_and_state(biped_index, _string_id_current, _string_id_leap_land))
		{
			animation->state_desired = _string_id_leap_land;
		}
		else if (biped->biped.landing == _biped_landing_hard)
		{
			animation->state_desired = _string_id_land_hard;
		}
		else if (biped->biped.landing == _biped_landing_soft)
		{
			animation->state_desired = _string_id_land_soft;
		}

		biped_verify_object_vectors(biped_index, "post-landing");
	}
}

/* empty in the tools */

bool biped_should_override_deactivation(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool result = false;

	if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_ground)
	{
		result = biped_in_airborne_state(biped_index);
	}

	return result;
}

long biped_get_current_weapon(long biped_index)
{
	long result = NONE;
	biped_datum *biped = biped_get(biped_index);

	if (biped->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(biped->object.parent_object_index);

		if (TEST_MASK(FLAG(parent_object->object.object_identifier.get_type()), _object_mask_unit))
		{
			unit_datum *parent_unit = (unit_datum *)parent_object;

			if (parent_unit->unit.weapon_control_unit_index == biped_index)
			{
				result = unit_get_active_primary_weapon(biped->object.parent_object_index, NULL);
			}
		}
	}

	if (result == NONE)
	{
		result = unit_get_current_primary_weapon(biped_index);
	}

	return result;
}

void biped_impulse_vehicle_seat(long biped_index, e_biped_seat_impulse_type biped_seat_impulse_type)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->object.parent_object_index != NONE && TEST_MASK(FLAG(object_get_type(biped->object.parent_object_index)), _object_mask_vehicle))
	{
		biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		vehicle_datum *vehicle = vehicle_get(biped->object.parent_object_index);

		/* an original bug: the test is the wrong way round, getting in or out only pushes a vehicle that is attached to something */
		if (vehicle->object.parent_object_index != NONE)
		{
			vehicle_definition *vehicle_defintion = vehicle_definition_get(vehicle->definition_index);
			real_point3d biped_position;
			real acceleration_scale = 0.0f;

			object_get_origin(biped_index, &biped_position);

			switch (biped_seat_impulse_type)
			{
			case _biped_seat_impulse_exit:
				match_assert(THIS_FILE, 5985, vehicle_defintion);
				acceleration_scale = vehicle_defintion->vehicle.seat_exit_acceleration_scale;
				break;
			case _biped_seat_impulse_enter:
				match_assert(THIS_FILE, 5989, vehicle_defintion);
				acceleration_scale = vehicle_defintion->vehicle.seat_entrance_acceleration_scale;
				break;
			default:
				match_unreachable(THIS_FILE, 5993);
				break;
			}

			if (acceleration_scale > 0.0f && vehicle->object.havok_component_index != NONE)
			{
				c_havok_component *vehicle_havok_component = havok_component_get(vehicle->object.havok_component_index);
				long rigid_body_index = vehicle_havok_component->calculate_rigid_body_index_from_node_index(biped->object.parent_node_index);

				if (rigid_body_index != NONE)
				{
					real_vector3d acceleration_vector;

					scale_vector3d(
						global_down3d,
						game_tick_length() * acceleration_scale * (biped_definition->biped.physics.collision_mass / vehicle_havok_component->get_rigid_body_mass(rigid_body_index)) * global_gravity_get(),
						&acceleration_vector);
					vehicle_havok_component->rigid_body_apply_acceleration_at_point(rigid_body_index, &biped_position, &acceleration_vector);
				}
			}
		}
	}
}

bool biped_can_trade_weapon_with_player(long player_index, long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool result = false;

	if (biped->unit.actor_index != NONE)
	{
		player_datum *player = player_get(player_index);
		long weapon_index = unit_get_current_primary_weapon(biped_index);
		long player_weapon_index = unit_get_current_primary_weapon(player->unit_index);

		if (weapon_index != NONE && player_weapon_index != NONE)
		{
			real_point3d player_head;
			real_point3d biped_head;
			real_vector3d player_to_biped;
			real distance = 0.0f;

			unit_get_head_position(player->unit_index, &player_head);
			unit_get_head_position(biped_index, &biped_head);
			vector_from_points3d(&player_head, &biped_head, &player_to_biped);
			distance = normalize3d(&player_to_biped);

			if (distance > 0.0f && distance < 1.0f)
			{
				real_vector3d player_aiming;

				unit_get_aiming_vector(player->unit_index, &player_aiming);
				if (dot_product3d(&player_aiming, &player_to_biped) > 0.8f)
				{
					real_vector3d biped_facing;

					unit_get_facing_vector(biped_index, &biped_facing);
					if (dot_product3d(&biped_facing, &player_to_biped) < 0.0f)
					{
						unit_weapon_pickup_result pickup_result;
						unit_weapon_pickup_result pickup_result2;

						if (unit_can_pickup_weapon(biped_index, player_weapon_index, &pickup_result) &&
							pickup_result.can_swap_for_current[_unit_weapon_set_primary] &&
							unit_can_pickup_weapon(player->unit_index, weapon_index, &pickup_result2) &&
							pickup_result2.can_swap_for_current[_unit_weapon_set_primary])
						{
							result = true;
						}
					}
				}
			}
		}
	}

	return result;
}

c_character_physics_component::e_mode biped_get_movement_type(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	return biped->biped.physics.get_mode();
}

bool biped_test_position(long biped_index, real_point3d const *position);

void biped_enter_posture_physics(long biped_index, real_point3d const *origin)
{
	biped_datum *biped = biped_get(biped_index);

	biped_stop_landing(biped_index);
	biped->biped.physics.set_mode(c_character_physics_component::_mode_posture);
	object_set_position(biped_index, origin, NULL, NULL, NULL);
}

void biped_enter_climbing_physics(long biped_index, real_point3d const *origin)
{
	biped_datum *biped = biped_get(biped_index);

	biped_stop_landing(biped_index);
	biped->biped.physics.set_mode(c_character_physics_component::_mode_climbing);
	object_set_position(biped_index, origin, NULL, NULL, NULL);
}

void biped_enter_flying_physics(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.physics.set_mode(c_character_physics_component::_mode_flying);
	biped->biped.landing = NONE;
	biped->biped.landing_recovery_counter = 0;
	biped->biped.landing_recovery_time = 0;
}

void biped_enter_ground_physics(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.physics.set_mode(c_character_physics_component::_mode_ground);
}

void biped_enter_dead_physics(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.physics.set_mode(c_character_physics_component::_mode_dead);
	if (biped_in_airborne_state(biped_index))
	{
		biped->biped.physics.get_mode_dead()->notify_off_ground();
	}
}

void biped_force_airborne(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);

	biped->biped.flags.set(_biped_airborne_bit, true);
	biped->biped.airborne_ticks = (char)game_seconds_to_ticks_round(0.18f);
	object_set_at_rest(biped_index, false);
}

void biped_sentinel_physics_translate_origin(long biped_index, real_vector3d const *translation, bool immediate)
{
	biped_datum *biped = biped_get(biped_index);

	if (biped->biped.physics.is_sentinel_mode())
	{
		if (immediate)
		{
			real_point3d new_position;

			point_from_line3d(&biped->object.relative_position, translation, 1.0f, &new_position);
			object_set_position(biped_index, &new_position, NULL, NULL, NULL);
		}
		else
		{
			biped->biped.physics.get_mode_sentinel()->set_accumulated_sentinel_physics_translation(translation);
		}
	}
}

bool biped_physics_are_localized(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	bool result = false;

	if (biped->biped.physics.get_localized_physics_object_in_use_index() != NONE &&
		(biped->object.physics_flags.test(_object_was_in_local_physics_bit) ||
		biped->object.physics_flags.test(_object_in_local_physics_bit) ||
		biped->biped.physics.get_localized_physics_object_in_use_index() == biped->biped.physics.get_localized_physics_object_index()))
	{
		result = true;
	}

	return result;
}

void biped_enter_default_physics(long biped_index)
{
	switch (biped_get_default_movement_type(biped_index))
	{
	case c_character_physics_component::_mode_ground:
		biped_enter_ground_physics(biped_index);
		break;
	case c_character_physics_component::_mode_flying:
		biped_enter_flying_physics(biped_index);
		break;
	case c_character_physics_component::_mode_dead:
		biped_enter_dead_physics(biped_index);
		break;
	default:
		match_unreachable(THIS_FILE, 6256);
		break;
	}
}

static c_character_physics_component::e_mode biped_get_default_movement_type(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	c_character_physics_component::e_mode mode;

	if (biped->object.damage_flags.test(_object_dead_bit))
	{
		mode = c_character_physics_component::_mode_dead;
	}
	else
	{
		match_assert(THIS_FILE, 6277, biped_definition);
		mode = biped_definition->biped.physics.flags.test(s_character_physics_definition::_flying_bit) ? c_character_physics_component::_mode_flying : c_character_physics_component::_mode_ground;
	}

	return mode;
}

long biped_calculate_better_melee_target(long biped_index, long target_unit_index_a, long target_unit_index_b)
{
	long better_melee_target_index = NONE;
	biped_datum *biped = biped_get(biped_index);
	bool is_energy_blade = weapon_is_melee_only(unit_get_current_primary_weapon(biped_index));

	if (target_unit_index_b == NONE)
	{
		s_biped_melee_target_parameters parameters_a;

		biped_calculate_melee_target_parameters(biped_index, target_unit_index_a, &biped->unit.aiming_vector, &parameters_a);
		if (biped_melee_target_parameters_in_range(&parameters_a, is_energy_blade))
		{
			better_melee_target_index = target_unit_index_a;
		}
	}
	else
	{
		s_biped_melee_target_parameters parameters_a;
		s_biped_melee_target_parameters parameters_b;
		bool a_in_range;
		bool b_in_range;

		biped_calculate_melee_target_parameters(biped_index, target_unit_index_a, &biped->unit.aiming_vector, &parameters_a);
		biped_calculate_melee_target_parameters(biped_index, target_unit_index_b, &biped->unit.aiming_vector, &parameters_b);
		a_in_range = biped_melee_target_parameters_in_range(&parameters_a, is_energy_blade);
		b_in_range = biped_melee_target_parameters_in_range(&parameters_b, is_energy_blade);

		if (a_in_range && b_in_range)
		{
			if (parameters_a.distance_to_target < 0.6f && parameters_b.distance_to_target < 0.6f)
			{
				better_melee_target_index = ABS(parameters_a.delta_angles.yaw) < ABS(parameters_b.delta_angles.yaw) ? target_unit_index_a : target_unit_index_b;
			}
			else
			{
				better_melee_target_index = parameters_a.distance_to_target < parameters_b.distance_to_target ? target_unit_index_a : target_unit_index_b;
			}
		}
		else if (a_in_range && !b_in_range)
		{
			better_melee_target_index = target_unit_index_a;
		}
		else if (!a_in_range && b_in_range)
		{
			better_melee_target_index = target_unit_index_b;
		}
	}

	return better_melee_target_index;
}

void biped_calculate_melee_target_parameters(long biped_index, long biped_melee_target_index, real_vector3d const *aiming_vector, s_biped_melee_target_parameters *parameters)
{
	real_point3d sight_position;
	real_point3d base;
	real_point3d target_base;
	real height;
	real target_height;
	real width;
	real target_width;
	real_point3d target_position;
	real_vector3d aim_vector_to_target;

	match_assert(THIS_FILE, 6384, parameters!=NULL);

	biped_get_physics_pill_from_definition(biped_index, &base, &height, &width);
	biped_get_sight_position(biped_index, _unit_estimate_none, NULL, NULL, NULL, &sight_position);

	if (TEST_MASK(FLAG(object_get_type(biped_melee_target_index)), _object_mask_biped))
	{
		biped_get_physics_pill_from_definition(biped_melee_target_index, &target_base, &target_height, &target_width);
	}
	else
	{
		biped_datum *biped = biped_get(biped_index);
		object_datum *target_object = object_get(biped_melee_target_index);
		real_point3d point_a;
		real_point3d point_b;
		real target_distance;

		match_assert(THIS_FILE, 6398, TEST_BIT(_object_mask_physically_simulated, object_get_type(biped_melee_target_index)));

		if (calculate_closest_points_between_havok_components(biped->object.havok_component_index, target_object->object.havok_component_index, &point_a, &point_b, &target_distance))
		{
			target_base = point_b;
		}
		else
		{
			object_get_origin(biped_melee_target_index, &target_base);
		}
		target_height = 0.0f;
		target_width = 0.0f;
	}

	if (sight_position.z < target_base.z)
	{
		target_position = target_base;
	}
	else if (sight_position.z > target_base.z + target_height)
	{
		target_position = target_base;
		target_position.z += target_height;
	}
	else
	{
		target_position = target_base;
		target_position.z = sight_position.z;
	}

	vector_from_points3d(&sight_position, &target_position, &aim_vector_to_target);
	parameters->distance_to_target = normalize3d(&aim_vector_to_target);
	if (parameters->distance_to_target == 0.0f)
	{
		set_real_euler_angles2d(&parameters->delta_angles, 0.0f, _pi);
	}
	else
	{
		real min_distance = width + target_width;
		real_matrix3x3 rotation;

		parameters->distance_to_target -= min_distance;
		parameters->distance_to_target = FLOOR(parameters->distance_to_target, 0.0f);

		rotation.forward = *aiming_vector;
		generate_up_vector3d(&rotation.forward, &rotation.up);
		cross_product3d(&rotation.up, &rotation.forward, &rotation.left);
		matrix3x3_inverse_transform_vector(&rotation, &aim_vector_to_target, &aim_vector_to_target);
		euler_angles2d_from_vector3d(&parameters->delta_angles, &aim_vector_to_target);
	}
}

bool biped_melee_target_parameters_in_range(s_biped_melee_target_parameters const *parameters, bool is_energy_blade)
{
	real distance = FLOOR(parameters->distance_to_target, 0.0f);
	bool in_range = false;

	if (distance < (is_energy_blade ? 2.0f : 1.2f))
	{
		/* an original bug: the energy blade reaches 2.0, and from about 1.7 on maximum_melee_yaw is negative, so no target is in range */
		real scale = distance / 1.2f;
		real maximum_melee_yaw = 15.0f * k_degrees_to_radians * scale + (1.0f - scale) * (50.0f * k_degrees_to_radians);

		in_range = IN_RANGE(parameters->delta_angles.yaw, -maximum_melee_yaw, maximum_melee_yaw) &&
			IN_RANGE(parameters->delta_angles.pitch, -(30.0f * k_degrees_to_radians), 30.0f * k_degrees_to_radians);
	}

	return in_range;
}

void biped_ragdoll(long biped_index)
{
	if (biped_index != NONE)
	{
		biped_datum *biped = biped_try_and_get(biped_index);

		if (biped)
		{
			biped->object.damage_flags.set(_object_die_act_of_god_silent_bit, true);
			biped->unit.flags.set(_unit_ragdoll_bit, true);
			object_wake(biped_index);
		}
	}
}

void biped_spawn_death_children(long biped_index)
{
	biped_datum *biped = biped_get(biped_index);
	biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 6499, biped_definition);

	if (biped_definition->biped.death_spawn_character.index != NONE && biped_definition->biped.flags.test(_biped_spawn_children_on_destroy_bit))
	{
		real_point3d origin;

		object_get_origin(biped_index, &origin);
#ifndef TAG_BUILD
		actor_spawn_death_character(biped_index, biped_definition->biped.death_spawn_character.index, biped_definition->biped.death_spawn_count, &origin);
#endif
	}
}
