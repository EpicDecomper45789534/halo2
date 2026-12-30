/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/actors.h"
#include "cseries/errors.h"
#include "cutscene/recorded_animations.h"
#include "effects/material_effects.h"
#include "cseries/profile.h"
#include "interface/first_person_weapons.h"
#include "items/weapons.h"
#include "ai/actor_moving.h"
#include "cutscene/cinematics.h"
#include "game/player_rumble.h"
#include "math/random_math.h"
#include "objects/damage_effect_definitions.h"
#include "devices/devices.h"
#include "devices/device_machines.h"
#include "physics/collision_debug.h"
#include "physics/collision_features.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/bsp3d.h"
#include "game/cheats.h"
#include "game/game.h"
#include "physics/collision_models.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_bsp.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "physics/breakable_surfaces.h"
#include "render/render_debug.h"
#include "math/color_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "structures/structure_bsp_definitions.h"
#include "units/biped_limp_noodle.h"
#include "units/bipeds.h"
#include "units/vehicles.h"
#include "units/unit_dialogue.h"
#include "ai/ai_communication.h"

/* ---------- constants */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.017453292f)

#define THIS_FILE "c:\\halo\\SOURCE\\units\\bipeds.c"

enum
{
	_ai_communication_vehicle_woohoo = 38,
	_ai_communication_vehicle_scared,
	_ai_communication_vehicle_falling
};

enum
{
	_first_person_animation_melee = 13
};

enum
{
	_material_effect_biped_walk = 0,
	_material_effect_biped_run,
	_material_effect_biped_slide,
	_material_effect_biped_shuffle,
	_material_effect_biped_jump = 4,
	_material_effect_biped_jump_land
};

enum
{
	_unit_base_seat_standing = 2
};

struct biped_physics
{
	long biped_index;
	word in_flags;
	real_point3d position;
	real_vector3d forward;
	real_vector3d aiming;
	real_vector3d velocity;
	real crouch_velocity;
	real_vector3d movement_desired;
	real movement_penalty;
	real acceleration_maximum;
	real airborne_acceleration_maximum;
	real height;
	real width;
	real ground_tangential_velocity_max;
	real ground_tangential_angle;
	real minimum_normal_k;
	real downhill_k0;
	real downhill_k1;
	real downhill_velocity_scale;
	real uphill_k0;
	real uphill_k1;
	real uphill_velocity_scale;
	real_plane3d ground_plane;
	long existing_support_surface_index;
	real gravity;
	long bumped_object_index;
	long elevator_object_index;
	word out_flags;
	long support_surface_index;
	long stick_surface_index;
	real_point3d new_position;
	real_vector3d new_velocity;
	real landing_velocity;
	real collision_velocity;
};

enum
{
	_biped_physics_in_airborne_bit = 0,
	_biped_physics_in_slipping_bit,
	_biped_physics_in_crouched_bit,
	_biped_physics_in_trying_to_stand_bit,
	_biped_physics_in_flying_bit,
	_biped_physics_in_absolute_movement_bit,
	_biped_physics_in_no_collision_bit,
	_biped_physics_in_dead_bit,
	_biped_physics_in_pass_through_bipeds_bit,
	_biped_physics_in_climb_any_surface_bit
};

enum
{
	_biped_physics_out_airborne_bit = 0,
	_biped_physics_out_slipping_bit,
	_biped_physics_out_cannot_stand_bit,
	_biped_physics_out_splatter_bit,
	_biped_physics_out_volatile_collision_bit
};

enum
{
	MAXIMUM_BIPED_PHYSICS_COLLISIONS = 16,
	_biped_collision_passthrough_living_flags = 0xc2a0,
	_biped_collision_dead_flags = 0xc0a0
};

/* ---------- prototypes */

static void biped_bumped_object(long biped_index, long object_index, real_vector3d const *old_velocity);
static boolean biped_check_discard(long biped_index);
static void biped_falling_damage(long biped_index, real collision_velocity);
static void biped_start_landing(long biped_index, real landing_velocity);
static void biped_make_footstep(long biped_index, short event_index, short contact_point_index);
static long biped_find_ground_surface(long biped_index, real ground_distance, real_vector3d const *ground_direction, real_point3d *surface_point, real_vector3d *surface_normal);
static void biped_falling_danger(long biped_index);
static void biped_vehicle_speech(long biped_index);
static void biped_apply_rotation(long biped_index);
static void biped_find_nearby_support_surface(long biped_index);
static void biped_snap_facing(long biped_index);
#ifdef DEBUG
static void biped_verify_object_vectors(long biped_index, char const *debug_string);
#else
#define biped_verify_object_vectors(biped_index, debug_string)
#endif
static void biped_update_turning(long biped_index, struct unit_animation_update_data *animation);
static void biped_update_moving(long biped_index, struct unit_animation_update_data *animation);
static void biped_update_physics(struct biped_physics *physics);
static void biped_update_dead(long biped_index, struct unit_animation_update_data *animation);
static void biped_update_airborne(long biped_index, struct unit_animation_update_data *animation);
static void biped_update_landing(long biped_index, struct unit_animation_update_data *animation);
static void biped_update_slipping(long biped_index, struct unit_animation_update_data *animation);
static void biped_update_jumping(long biped_index, struct unit_animation_update_data *animation);
static boolean biped_jump(long biped_index);
static void biped_try_to_make_footsteps(long biped_index);

/* ---------- globals */

boolean debug_objects_biped_physics_pills;
boolean debug_objects_biped_autoaim_pills;
boolean debug_biped_physics = FALSE;
boolean debug_biped_skip_update = FALSE;
boolean debug_biped_skip_collision = FALSE;
boolean debug_biped_limp_body_disable = FALSE;
boolean rider_ejection = TRUE;

static __inline long scenario_cluster_index_from_point(real_point3d const *point)
{
	return scenario_leaf_index_from_point(point) != NONE ? TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, scenario_leaf_index_from_point(point) & LONG_MAX, struct structure_leaf)->cluster_index : NONE;
}

/* ---------- code */

void bipeds_initialize(void)
{
}

void bipeds_initialize_for_new_map(void)
{
}

void bipeds_dispose_from_old_map(void)
{
}

void bipeds_dispose(void)
{
}

void biped_place(
	long biped_index,
	struct scenario_biped_datum *scenario_biped)
{
	unit_place(biped_index, &scenario_biped->unit);
	object_add_scenario_permutation(biped_index, &scenario_biped->permutation);
}

void biped_delete(
	long biped_index)
{
}

void biped_reset(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);

	csmemset(&biped->biped, 0, sizeof(biped->biped));
	biped->biped.ground_plane = depths_of_hell;
	biped->biped.last_falling_communication_time = NONE;
}

void biped_disconnect_from_structure_bsp(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);

	biped->biped.support_surface_index = NONE;
	biped->biped.pathfinding_surface_index = NONE;
	biped->biped.last_pathfinding_surface_index = NONE;
}

void biped_get_physics_pill(
	long biped_index,
	real_point3d *base,
	real *height,
	real *width)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	object_get_origin(biped_index, base);

	if (!TEST_FLAG(biped_definition->biped.flags, _biped_definition_physics_pill_centered_at_origin_bit))
	{
		base->z += biped_definition->biped.collision_radius;
	}

	if (!TEST_FLAG(biped_definition->biped.flags, _biped_definition_spherical_bit) &&
		(biped->unit.player_index != NONE || TEST_FLAG(biped->object.flags, 22)))
	{
		*height = ((biped_definition->biped.collision_height_crouching - biped_definition->biped.collision_height_standing) * biped->biped.crouch + biped_definition->biped.collision_height_standing) - 2.0f * biped_definition->biped.collision_radius;
	}
	else
	{
		*height = 0.0f;
	}
	*width = biped_definition->biped.collision_radius;
}

void biped_stop_melee_attack(
	long biped_index)
{
	struct biped_datum *biped = (struct biped_datum *)object_try_and_get_and_verify_type(biped_index, _object_mask_biped);

	if (biped)
	{
		biped->biped.player_melee_ticks = 0;
	}
}

void biped_start_limp_body_physics(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	boolean limp = TEST_FLAG(biped_definition->biped.flags, _biped_definition_limp_body_physics_bit);

#ifdef DEBUG
	if (debug_biped_limp_body_disable)
	{
		limp = FALSE;
	}
#endif
	if (limp &&
		TEST_FLAG(biped->object.flags, _object_at_rest_bit) &&
		!(biped->biped.flags & (FLAG(_biped_airborne_bit) | FLAG(_biped_limp_body_physics_active_bit))))
	{
		biped->biped.limp_body_current_relaxation_iterations = 0;
		biped->biped.limp_body_max_relaxation_iterations = biped_limp_noodle_get_max_relaxation_iterations(biped_index);
		SET_FLAG(biped->object.flags, 23, TRUE);
		SET_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit, TRUE);
	}
}

void biped_stop_limp_body_physics(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_limp_body_physics_bit) &&
		TEST_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit))
	{
		SET_FLAG(biped->object.flags, 23, FALSE);
		SET_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit, FALSE);
	}
}

static void biped_bumped_object(
	long biped_index,
	long object_index,
	real_vector3d const *old_velocity)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (biped->biped.bump_ticks < 0)
	{
		if (object_index == NONE)
		{
			biped->biped.bump_ticks += 1;
		}
		else
		{
			biped->biped.bump_ticks = -15;
		}
	}
	else if (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);

		ai_handle_bump(biped_index, object_index, old_velocity);
		if (biped->unit.player_index != NONE || recorded_animation_controlling_unit(biped_index))
		{
			if (biped->biped.bump_object_index != object_index)
			{
				biped->biped.bump_object_index = object_index;
				biped->biped.bump_ticks = 0;
			}
			else
			{
				biped->biped.bump_ticks += 1;
				if (biped->biped.bump_ticks > 3)
				{
					switch (object->object.type)
					{
					case _object_type_biped:
						if (cheat.bump_possession)
						{
							short local_player_index = unit_get_local_player_index(biped_index);

							if (local_player_index != NONE)
							{
								struct biped_datum *bumped_biped = (struct biped_datum *)object;

								bumped_biped->biped.bump_ticks = -15;
								players_set_local_player_unit(local_player_index, object_index);
							}
						}
						break;
					}
					biped->biped.bump_ticks = -15;
				}
			}
		}
	}
}

static boolean biped_check_discard(
	long biped_index)
{
	boolean result = FALSE;
	struct biped_datum *biped = biped_get(biped_index);

	if (!game_engine_running())
	{
		if ((TEST_FLAG(biped->object.flags, _object_outside_of_map_bit) || biped->object.location.cluster_index == NONE) &&
			biped->object.position.z < -2000.0f)
		{
#ifdef DEBUG
			long actor_index = biped->unit.swarm_actor_index != NONE ? biped->unit.swarm_actor_index : biped->unit.actor_index;

			char const *description = ai_debug_describe_actor(actor_index, biped_index, TRUE, temporary, sizeof(temporary));

			error(_error_silent, "WARNING: biped %s (%s) is in a bad place (%.1f %.1f %.1f), erasing",
				tag_name_strip_path(tag_get_name(biped->definition_index)),
				biped->object.position.x,
				biped->object.position.y,
				biped->object.position.z,
				description);
#endif
			object_delete(biped_index);
		}
	}

	return result;
}

static void biped_falling_damage(
	long biped_index,
	real collision_velocity)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	struct game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, struct game_globals_falling_damage);
	boolean immune = TEST_FLAG(biped->unit.flags, _unit_no_falling_damage_bit) || TEST_FLAG(biped_definition->biped.flags, _biped_definition_immune_to_falling_damage_bit);

	if (cheat.jetpack && biped->unit.player_index != NONE)
	{
	}
	else if (collision_velocity > falling_damage->runtime_minimum_damage_velocity)
	{
		if (!immune)
		{
			struct damage_data damage_data;

			damage_data_new(&damage_data, falling_damage->falling_damage.index);
			damage_data.scale = (collision_velocity - falling_damage->runtime_minimum_damage_velocity) / (falling_damage->runtime_maximum_damage_velocity - falling_damage->runtime_minimum_damage_velocity);
			damage_data.scale = PIN(damage_data.scale, 0.0f, 1.0f);
			object_cause_damage(&damage_data, biped_index, NONE, NONE, NONE, NULL);
		}
	}
	else if (!TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) && -falling_damage->runtime_maximum_falling_velocity > biped->object.translational_velocity.k)
	{
		if (!immune && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			struct damage_data damage_data;

			damage_data_new(&damage_data, falling_damage->maximum_distance_damage.index);
			object_cause_damage(&damage_data, biped_index, NONE, NONE, NONE, NULL);
		}

		if (!game_engine_running() && TEST_FLAG(biped->object.flags, _object_outside_of_map_bit) && player_index_from_unit_index(biped_index) == NONE)
		{
#ifdef DEBUG
			long actor_index = biped->unit.swarm_actor_index != NONE ? biped->unit.swarm_actor_index : biped->unit.actor_index;

			error(_error_silent, "WARNING: biped %s (%s) fell outside world and was erased",
				tag_name_strip_path(tag_get_name(biped->definition_index)),
				ai_debug_describe_actor(actor_index, biped_index, TRUE, temporary, sizeof(temporary)));
			#endif
			object_delete(biped_index);
		}
	}
}

boolean biped_flying_through_air(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	return biped->biped.airborne_ticks > 3 && (!TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) || TEST_FLAG(biped->object.damage_flags, _object_dead_bit));
}

static void biped_start_landing(
	long biped_index,
	real landing_velocity)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	real minimum_soft_landing_velocity = biped_definition->biped.minimum_soft_landing_velocity * SECONDS_PER_TICK;
	real minimum_hard_landing_velocity = biped_definition->biped.minimum_hard_landing_velocity * SECONDS_PER_TICK;

	if (landing_velocity < minimum_soft_landing_velocity)
	{
	}
	else
	{
		short landing;
		real landing_scale;
		real velocity_range;
		real maximum_landing_time;

		if (landing_velocity < minimum_hard_landing_velocity)
		{
			landing_scale = landing_velocity - minimum_soft_landing_velocity;
			velocity_range = minimum_hard_landing_velocity - minimum_soft_landing_velocity;
			maximum_landing_time = biped_definition->biped.maximum_soft_landing_time * TICKS_PER_SECOND;
			landing = _biped_landing_soft;
		}
		else
		{
			landing_scale = landing_velocity;
			velocity_range = biped_definition->biped.maximum_hard_landing_velocity * SECONDS_PER_TICK - minimum_hard_landing_velocity;
			maximum_landing_time = biped_definition->biped.maximum_hard_landing_time * TICKS_PER_SECOND;
			landing = _biped_landing_hard;
		}

		if (velocity_range > 0.0f)
		{
			landing_scale /= velocity_range;
			landing_scale = PIN(landing_scale, 0.0f, 1.0f);
			biped->biped.landing = landing;
			biped->biped.landing_recovery_counter = 0;
			biped->biped.landing_recovery_time = (char)(landing_scale * maximum_landing_time);
		}
	}
}

static void biped_make_footstep(
	long biped_index,
	short event_index,
	short contact_point_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	collision_log_begin_user(THIS_FILE, 3919, _collision_user_bipeds);

	if (contact_point_index < biped_definition->biped.contact_points.count &&
		biped_definition->biped.material_effects.index != NONE &&
		material_effect_visible(&biped->object.bounding_sphere_center))
	{
		struct biped_contact_point *contact_point = TAG_BLOCK_GET_ELEMENT(&biped_definition->biped.contact_points, contact_point_index, struct biped_contact_point);
		struct object_marker marker;

		if (object_get_marker_by_name(biped_index, contact_point->marker_name, &marker, 1))
		{
			material_effect_new_from_point(biped_definition->biped.material_effects.index, event_index, &marker.matrix.position, 0.0f);
		}
	}

	collision_log_end_user(THIS_FILE, 3936);
}

void biped_adjust_placement(
	long biped_index,
	struct object_placement_data *data)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_physics_pill_centered_at_origin_bit) &&
		!TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit))
	{
		point_from_line3d(&data->position, &data->up, (real)(biped_definition->biped.collision_radius), &data->position);
	}
}

void biped_export_function_values(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		short function_mode = biped_definition->biped.function_modes[function_index];

		if (function_mode != _biped_function_none)
		{
			real value = 0.0f;

			switch (function_mode)
			{
			case _biped_function_flying_speed:
				value = magnitude3d(&biped->object.translational_velocity) / (biped_definition->biped.flying_velocity * SECONDS_PER_TICK);
				value = PIN(value, 0.0f, 1.0f);
				break;
			}

			biped->object.incoming_function_values[function_index] = value;
		}
	}
}

void biped_get_sight_position(
	long biped_index,
	short estimate_mode,
	real_point3d const *estimated_body_position,
	real_vector3d *desired_facing,
	real_vector3d const *desired_gun_offset,
	real_point3d *sight_position)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	match_assert(THIS_FILE, 759, (estimate_mode == _unit_estimate_none) || (estimated_body_position != NULL));
	match_assert(THIS_FILE, 760, (estimate_mode != _unit_estimate_gun_position) || (desired_facing != NULL));

	if (estimate_mode == _unit_estimate_none)
	{
		object_get_origin(biped_index, sight_position);
	}
	else
	{
		*sight_position = *estimated_body_position;
	}

	if (estimate_mode == _unit_estimate_gun_position)
	{
		real_vector3d desired_left_vector;

		match_assert(THIS_FILE, 775, desired_facing && desired_gun_offset);

		desired_left_vector.i = -desired_facing->j;
		desired_left_vector.j = desired_facing->i;
		desired_left_vector.k = 0.0f;
		point_from_line3d(sight_position, desired_facing, desired_gun_offset->i, sight_position);
		point_from_line3d(sight_position, &desired_left_vector, (real)(desired_gun_offset->j), sight_position);
		sight_position->z += desired_gun_offset->k;
	}
	else
	{
		real crouch;

		switch (estimate_mode)
		{
		case _unit_estimate_head_standing:
			crouch = 0.0f;
			break;
		case _unit_estimate_head_crouching:
			crouch = 1.0f;
			break;
		default:
			crouch = biped->biped.crouch;
			break;
		}

		sight_position->z += crouch * biped_definition->biped.crouching_camera_height + (1.0f - crouch) * biped_definition->biped.standing_camera_height;
	}
}

void biped_get_autoaim_pill(
	long biped_index,
	real_point3d *base,
	real_vector3d *height,
	real *width)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (biped_definition->biped.runtime_pelvis_node_index != NONE && biped_definition->biped.runtime_head_node_index != NONE)
	{
		real_matrix4x3 *pelvis_matrix = object_get_node_matrix(biped_index, biped_definition->biped.runtime_pelvis_node_index);
		real_matrix4x3 *head_matrix = object_get_node_matrix(biped_index, biped_definition->biped.runtime_head_node_index);

		if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_spherical_bit))
		{
			midpoint3d(&pelvis_matrix->position, &head_matrix->position, base);
			*height = *global_zero_vector3d;
		}
		else
		{
			*base = pelvis_matrix->position;
			vector_from_points3d(&pelvis_matrix->position, &head_matrix->position, height);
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

boolean biped_fix_position(
	long biped_index,
	long line_of_sight_object_index,
	real_point3d const *new_position,
	real_point3d *final_position,
	real maximum_radius_fudge_factor,
	boolean fix_below_new_position,
	boolean dont_teleport,
	boolean use_radius_as_multiplier)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 893, final_position || !dont_teleport);

	collision_log_begin_user(THIS_FILE, 895, _collision_user_bipeds);

	if (biped_index != NONE || line_of_sight_object_index != NONE)
	{
		static real_vector3d const fudge_vectors[] =
		{
			{ 0.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f },
			{ 0.70710677f, 0.0f, 0.70710677f },
			{ 0.57735026f, 0.57735026f, 0.57735026f },
			{ 0.57735026f, -0.57735026f, 0.57735026f },
			{ 0.70710677f, 0.70710677f, 0.0f },
			{ 0.70710677f, -0.70710677f, 0.0f },
			{ 0.0f, 0.70710677f, 0.70710677f },
			{ 0.0f, -0.70710677f, 0.70710677f },
			{ -1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, -1.0f, 0.0f },
			{ -0.70710677f, -0.70710677f, 0.0f },
			{ -0.70710677f, 0.70710677f, 0.0f },
			{ -0.70710677f, 0.0f, 0.70710677f },
			{ -0.57735026f, -0.57735026f, 0.57735026f },
			{ -0.57735026f, 0.57735026f, 0.57735026f },
			{ 0.0f, 0.0f, -1.0f },
			{ 0.70710677f, 0.0f, -0.70710677f },
			{ -0.70710677f, 0.0f, -0.70710677f },
			{ 0.0f, 0.70710677f, -0.70710677f },
			{ 0.0f, -0.70710677f, -0.70710677f },
			{ 0.57735026f, 0.57735026f, -0.57735026f },
			{ 0.57735026f, -0.57735026f, -0.57735026f },
			{ -0.57735026f, -0.57735026f, -0.57735026f },
			{ -0.57735026f, 0.57735026f, -0.57735026f }
		};
		struct biped_datum *biped;
		struct biped_definition *biped_definition;
		real_point3d fixed_position;
		real_point3d anchor_position;
		real width;
		real height;
		unsigned long collision_flags;

		if (line_of_sight_object_index != NONE)
		{
			real anchor_radius;

			object_get_bounding_sphere(line_of_sight_object_index, &anchor_position, &anchor_radius);
		}

		{
			boolean teleporting_null_object = FALSE;

			if (biped_index == NONE)
			{
				biped_index = line_of_sight_object_index;
				teleporting_null_object = TRUE;
			}

			biped = biped_get(biped_index);
			biped_definition = biped_definition_get(biped->definition_index);
			collision_flags = TEST_FLAG(biped_definition->biped.flags, _biped_definition_passes_through_other_bipeds_bit) ? _biped_collision_passthrough_living_flags : _collision_test_for_bipeds_living_flags;

			if (new_position)
			{
				real_point3d position;

				fixed_position = *new_position;
				biped_get_physics_pill(biped_index, &position, &height, &width);
			}
			else
			{
				biped_get_physics_pill(biped_index, &fixed_position, &height, &width);
			}

			if (teleporting_null_object)
			{
				biped_index = NONE;
			}

			{
				struct collision_model_instance instance;
				short fudge_count = NUMBEROF(fudge_vectors) - (fix_below_new_position ? 0 : 9);
				short fudge_index;
				real_vector3d right;
				real_vector3d height_vector;

				if (line_of_sight_object_index != NONE)
				{
					collision_model_instance_new(&instance, line_of_sight_object_index);
				}

				cross_product3d(&biped->object.forward, &biped->object.up, &right);
				normalize3d(&right);
				scale_vector3d(global_up3d, height, &height_vector);

				if (use_radius_as_multiplier)
				{
					maximum_radius_fudge_factor *= width;
				}

				for (fudge_index = 0; !success && fudge_index < fudge_count; fudge_index++)
				{
					struct collision_result result;
					real_point3d fudge_position;

					if (fix_below_new_position)
					{
						point_from_line3d(&fixed_position, &biped->object.forward, fudge_vectors[fudge_index].i * maximum_radius_fudge_factor, &fudge_position);
						point_from_line3d(&fudge_position, &right, fudge_vectors[fudge_index].j * maximum_radius_fudge_factor, &fudge_position);
						point_from_line3d(&fudge_position, &biped->object.up, fudge_vectors[fudge_index].k * maximum_radius_fudge_factor, &fudge_position);
					}
					else
					{
						point_from_line3d(&fixed_position, &fudge_vectors[fudge_index], maximum_radius_fudge_factor, &fudge_position);
					}

					if (scenario_cluster_index_from_point(&fudge_position) != NONE)
					{
						struct collision_model_test_pill_result model_pill_result;
						struct collision_result collision;

						if (collision_fix_pill(collision_flags, &fudge_position, width * 2.0f, height, width, biped_index, &fudge_position) &&
							!collision_test_pill(collision_flags, &fudge_position, &height_vector, width, biped_index, &result) &&
							(line_of_sight_object_index == NONE ||
							!collision_model_test_pill(&instance, &fudge_position, &height_vector, width, &model_pill_result)) &&
							(line_of_sight_object_index == NONE ||
							(!collision_test_line(collision_flags, &fudge_position, &anchor_position, biped_index, &collision) || collision.object_index == line_of_sight_object_index) &&
							(!collision_test_line(collision_flags, &anchor_position, &fudge_position, line_of_sight_object_index, &collision) || collision.object_index == biped_index)))
						{
							struct biped_definition *definition = biped_definition_get(biped->definition_index);
							struct location fixed_location;

							scenario_location_from_point(&fixed_location, &fudge_position);
							match_assert(THIS_FILE, 1054, fixed_location.cluster_index!=NONE);

							if (!TEST_FLAG(definition->biped.flags, _biped_definition_physics_pill_centered_at_origin_bit))
							{
								fudge_position.z -= definition->biped.collision_radius;
							}

							if (biped_index != NONE && !dont_teleport)
							{
								biped->object.position = fudge_position;
								object_compute_node_matrices_recursive(biped_index);
								object_translate(biped_index, &fudge_position, &fixed_location);
							}

							if (final_position)
							{
								*final_position = fudge_position;
							}

							success = TRUE;
						}
					}
				}
			}
		}
	}

	collision_log_end_user(THIS_FILE, 1080);

	return success;
}

void biped_render_debug(
	long biped_index)
{
#ifdef DEBUG
	real_point3d base;
	real height;
	real width;
	real_vector3d height_vector;

	if (debug_objects_biped_physics_pills)
	{
		biped_get_physics_pill(biped_index, &base, &height, &width);
		if (height > 0.0f)
		{
			scale_vector3d(global_up3d, height, &height_vector);
			render_debug_pill(TRUE, &base, &height_vector, width, global_real_argb_white);
		}
		else
		{
			render_debug_sphere(TRUE, &base, width, global_real_argb_white);
		}
	}

	if (debug_objects_biped_autoaim_pills)
	{
		biped_get_autoaim_pill(biped_index, &base, &height_vector, &width);
		if (magnitude_squared3d(&height_vector) > 0.0f)
		{
			render_debug_pill(TRUE, &base, &height_vector, width, global_real_argb_red);
		}
		else
		{
			render_debug_sphere(TRUE, &base, width, global_real_argb_red);
		}
	}
#endif
}

static long biped_find_ground_surface(
	long biped_index,
	real ground_distance,
	real_vector3d const *ground_direction,
	real_point3d *surface_point,
	real_vector3d *surface_normal)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct collision_bsp const *collision_bsp = global_collision_bsp_get();
	real_point3d collision_origin;
	real_vector3d collision_vector;
	struct collision_bsp_test_vector_result result;
	long surface_index = NONE;

	collision_log_begin_user(THIS_FILE, 1146, _collision_user_bipeds);

	object_get_origin(biped_index, &collision_origin);
	point_from_line3d(&collision_origin, global_up3d, 0.4f, &collision_origin);
	scale_vector3d(ground_direction, ground_distance, &collision_vector);

	if (collision_bsp_test_vector(FLAG(_collision_bsp_test_front_facing_surfaces_bit), collision_bsp, 0, NULL, &collision_origin, &collision_vector, FLT_MAX, &result))
	{
		surface_index = result.surface_index;

		if (surface_point)
		{
			point_from_line3d(&collision_origin, &collision_vector, result.t, surface_point);
		}

		if (surface_normal)
		{
			*surface_normal = result.plane->n;
		}
	}

	collision_log_end_user(THIS_FILE, 1168);

	return surface_index;
}

long biped_approximate_surface_index(
	long biped_index,
	real_point3d *surface_point)
{
	return biped_find_ground_surface(biped_index, 2.0f, global_down3d, surface_point, NULL);
}

long biped_find_pathfinding_surface_index(
	long biped_index,
	real_point3d *pathfinding_point)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		biped->biped.pathfinding_surface_index = NONE;
		object_get_origin(biped_index, pathfinding_point);
	}
	else if (biped->biped.pathfinding_surface_index == NONE)
	{
		long game_time = game_time_get();

		if (game_time > biped->biped.last_pathfinding_attempt_time)
		{
			struct collision_bsp *collision_bsp = global_collision_bsp_get();
			real_point3d found_point = biped->biped.pathfinding_point;

			biped->biped.last_pathfinding_attempt_time = game_time;

			if (biped->biped.support_surface_index != NONE)
			{
				real_point2d closest_point;

				collision_surface_find_closest_point2d(collision_bsp, biped->biped.support_surface_index, 2, TRUE, (real_point2d *)&biped->biped.pathfinding_point, &closest_point);
				collision_surface_project_point2d(collision_bsp, biped->biped.support_surface_index, 2, TRUE, &closest_point, &found_point);
				biped->biped.pathfinding_surface_index = biped->biped.support_surface_index;
			}
			else if (biped->biped.last_pathfinding_surface_index != NONE &&
				collision_surface_test_point2d(collision_bsp, biped->biped.last_pathfinding_surface_index, 2, TRUE, (real_point2d *)&biped->biped.pathfinding_point))
			{
				biped->biped.pathfinding_surface_index = biped->biped.last_pathfinding_surface_index;
				collision_surface_project_point2d(collision_bsp, biped->biped.pathfinding_surface_index, 2, TRUE, (real_point2d *)&biped->biped.pathfinding_point, &found_point);
				biped->biped.pathfinding_surface_index = biped->biped.last_pathfinding_surface_index;
			}

			if (biped->biped.pathfinding_surface_index == NONE)
			{
				biped->biped.pathfinding_surface_index = biped_find_ground_surface(biped_index, 2.0f, global_down3d, &found_point, NULL);
			}

			if (biped->biped.pathfinding_surface_index != NONE)
			{
				biped->biped.pathfinding_point = found_point;
				biped->biped.last_pathfinding_surface_index = biped->biped.pathfinding_surface_index;
			}
		}
	}

	match_assert(THIS_FILE, 1255, pathfinding_point);
	*pathfinding_point = biped->biped.pathfinding_point;

	return biped->biped.pathfinding_surface_index;
}

void biped_exit_seat_end(
	long biped_index,
	long old_vehicle_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	biped->object.forward.k = 0.0f;
	if (normalize3d(&biped->object.forward) == 0.0f)
	{
		biped->object.forward = *global_forward3d;
	}
	biped->object.up = *global_up3d;
	SET_FLAG(biped->biped.flags, _biped_airborne_bit, TRUE);

	if (!biped_fix_position(biped_index, old_vehicle_index, NULL, NULL, 2.0f, TRUE, FALSE, TRUE))
	{
		real_point3d new_position;
		real radius;

		object_get_bounding_sphere(old_vehicle_index, &new_position, &radius);
		if (!biped_fix_position(biped_index, old_vehicle_index, &new_position, NULL, radius, TRUE, FALSE, FALSE))
		{
			error(_error_silent, "couldn't teleport the biped out far enough from the vehicle...");
		}
	}
}

static void biped_falling_danger(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (!TEST_FLAG(biped->object.damage_flags, _object_dead_bit) &&
		!TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) &&
		!TEST_FLAG(biped_definition->biped.flags, _biped_definition_immune_to_falling_damage_bit) &&
		!TEST_FLAG(biped->unit.flags, _unit_no_falling_damage_bit) &&
		biped->unit.actor_index != NONE &&
		biped->unit.animation.state != _unit_state_ai_impulse)
	{
		long game_time = game_time_get();

		if (biped->biped.airborne_ticks > 30)
		{
			if (biped->biped.last_falling_communication_time == NONE || biped->biped.last_falling_communication_time + 15 < game_time)
			{
				struct game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, struct game_globals_falling_damage);
				boolean scream = TRUE;
				real_point3d ground_point;

				biped->biped.last_falling_communication_time = game_time;
				if (biped_find_ground_surface(biped_index, 6.0f, global_down3d, &ground_point, NULL) != NONE)
				{
					real_point3d biped_position;

					object_get_origin(biped_index, &biped_position);
					if (biped->object.translational_velocity.k > 0.0f)
					{
						scream = FALSE;
					}
					else
					{
						real velocity_squared = biped->object.translational_velocity.k * biped->object.translational_velocity.k + 2.0f * ((biped_position.z - ground_point.z) * global_gravity);

						if (velocity_squared < falling_damage->runtime_maximum_damage_velocity * falling_damage->runtime_maximum_damage_velocity)
						{
							scream = FALSE;
						}
					}
				}

				if (scream)
				{
					unit_scream(biped_index, 0);
				}
			}
		}
	}
}

static void biped_vehicle_speech(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct vehicle_datum *vehicle = vehicle_get(biped->object.parent_object_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (TEST_FLAG(vehicle_definition->unit.flags, _unit_causes_passenger_dialogue_bit) &&
		biped->unit.actor_index != NONE &&
		biped->unit.animation.state != _unit_state_ai_impulse &&
		biped->unit.gunner_inactive_ticks > 120)
	{
		long game_time = game_time_get();

		if (vehicle->vehicle.airborne_ticks > 30)
		{
			if (biped->biped.last_falling_communication_time == NONE || biped->biped.last_falling_communication_time + 15 < game_time)
			{
				boolean falling = FALSE;

				biped->biped.last_falling_communication_time = game_time;
				if (biped_find_ground_surface(biped_index, 8.0f, global_down3d, NULL, NULL) == NONE)
				{
					real_vector3d approximate_direction;

					falling = TRUE;
					scale_vector3d(&vehicle->object.translational_velocity, 60.0f, &approximate_direction);
					approximate_direction.k -= 1800.0f * global_gravity;
					if (normalize3d(&approximate_direction) > 0.0f)
					{
						real_vector3d ground_surface_normal;

						if (biped_find_ground_surface(biped_index, 8.0f, &approximate_direction, NULL, &ground_surface_normal) != NONE &&
							ground_surface_normal.k > 0.3f)
						{
							falling = FALSE;
						}
					}
				}

				if (falling)
				{
					ai_communication_event(_ai_communication_vehicle_falling, biped_index, NONE, NONE, NONE, NONE, NULL);
				}
				else if (vehicle->object.up.k > 0.6f && magnitude3d(&vehicle->object.angular_velocity) < 3.0f * (_pi / 180.0f))
				{
					ai_communication_event(_ai_communication_vehicle_woohoo, biped_index, NONE, NONE, NONE, NONE, NULL);
				}
				else
				{
					ai_communication_event(_ai_communication_vehicle_scared, biped_index, NONE, NONE, NONE, NONE, NULL);
				}
			}
		}
	}
}

static void biped_apply_rotation(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	real_vector3d axis = biped->object.angular_velocity;
	real angle = normalize3d(&axis);
	real cosine_angle = cosine(angle);
	real sine_angle = sine(angle);

	rotate_vector_about_axis(&biped->object.forward, &axis, sine_angle, cosine_angle);
	normalize3d(&biped->object.forward);
	{
		real_vector3d new_up;
		real_vector3d new_right;

		new_up = biped->object.up;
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

static void biped_update_turning(
	long biped_index,
	struct unit_animation_update_data *animation)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		real_vector3d final_facing_vector;
		real_rectangle2d facing_bounds;
		real angular_velocity_limit;
		real angular_acceleration_limit;
		boolean exact_facing = FALSE;

		if (magnitude_squared3d(&biped->object.translational_velocity) < (0.5f / 30.0f) * (0.5f / 30.0f) &&
			magnitude_squared3d(&biped->object.angular_velocity) < (DEGREES_TO_RADIANS(2.0f) / 30.0f) * (DEGREES_TO_RADIANS(2.0f) / 30.0f) &&
			magnitude_squared3d(&biped->unit.throttle) < 0.1f * 0.1f)
		{
			real threshold = TEST_FLAG(biped->unit.control_flags, 5) ? 0.99f : biped_definition->biped.runtime_cosine_stationary_turning_threshold;

			exact_facing = dot_product3d(&biped->unit.desired_facing_vector, &biped->object.forward) > threshold;
		}

		if (exact_facing)
		{
			final_facing_vector = biped->object.forward;
		}
		else
		{
			real pitch = biped_definition->biped.flying_pitch_amount * biped->unit.throttle.k;

			final_facing_vector = biped->unit.desired_facing_vector;
			if (pitch != 0.0f)
			{
				final_facing_vector.k += pitch;
				if (normalize3d(&final_facing_vector) == 0.0f)
				{
					final_facing_vector = biped->unit.desired_facing_vector;
				}
			}
		}

		{
			real desired_bank;
			real bank_scale;
			real weight;
			real_vector3d right_vector;
			real interpolation_time;

			cross_product3d(&biped->object.forward, &biped->object.up, &right_vector);
			bank_scale = dot_product3d(&right_vector, &biped->unit.desired_facing_vector) * (1.0f / 0.3f);
			desired_bank = bank_scale * biped->unit.throttle.i - biped->unit.throttle.j;
			desired_bank = MIN(desired_bank, 1.5f) * biped_definition->biped.flying_bank_amount;

			if (desired_bank * biped->biped.bank <= 0.0f)
			{
				weight = 1.0f;
			}
			else
			{
				weight = 1.0f - MIN(biped->biped.bank / desired_bank, 1.0f);
			}

			interpolation_time = weight * biped_definition->biped.flying_bank_apply_time + (1.0f - weight) * biped_definition->biped.flying_bank_decay_time;
			if (interpolation_time > 0.0f)
			{
				biped->biped.bank = (desired_bank - biped->biped.bank) / (30.0f * interpolation_time) + biped->biped.bank;
			}
			else
			{
				biped->biped.bank = desired_bank;
			}
		}

		facing_bounds.x0 = -_pi;
		facing_bounds.x1 = _pi;
		facing_bounds.y0 = -_pi / 2.0f;
		facing_bounds.y1 = _pi / 2.0f;
		angular_velocity_limit = biped_definition->biped.flying_angular_velocity * (1.0f / 30.0f);
		angular_acceleration_limit = biped_definition->biped.flying_angular_acceleration * (1.0f / 900.0f);
		if (angular_acceleration_limit == 0.0f)
		{
			biped->object.forward = final_facing_vector;
		}
		else
		{
			unit_euler_aiming_update(NULL, &biped->object.forward, &final_facing_vector, &biped->object.angular_velocity, &facing_bounds, angular_velocity_limit, angular_acceleration_limit);
		}

		biped_snap_facing(biped_index);
		biped_verify_object_vectors(biped_index, "post-fly-turn");
	}
	else
	{
		boolean asleep = FALSE;
		boolean ignore_stationary_turning = FALSE;
		real_vector3d desired_facing_vector;
		real facing_cross;
		real facing_dot;
		boolean turn_right;

		if (biped->unit.animation.base_seat_index == 0)
		{
			asleep = TRUE;
		}
		else if (biped->unit.animation.base_seat_index == 5)
		{
			ignore_stationary_turning = TRUE;
		}

		if (!asleep)
		{
			if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_can_climb_any_surface_bit))
			{
				real_vector3d cross_vector;
				real_vector3d desired_left_vector;

				cross_product3d(&biped->object.up, &biped->unit.desired_facing_vector, &desired_left_vector);
				cross_product3d(&desired_left_vector, &biped->object.up, &desired_facing_vector);
				if (normalize3d(&desired_facing_vector) == 0.0f)
				{
					desired_facing_vector = biped->object.forward;
				}
				cross_product3d(&desired_facing_vector, &biped->object.forward, &cross_vector);
				facing_cross = dot_product3d(&cross_vector, &biped->object.up);
				facing_dot = dot_product3d(&desired_facing_vector, &biped->object.forward);
			}
			else
			{
				desired_facing_vector = biped->unit.desired_facing_vector;
				desired_facing_vector.k = 0.0f;
				if (normalize2d((real_vector2d *)&desired_facing_vector) == 0.0f)
				{
					desired_facing_vector = biped->object.forward;
				}
				facing_cross = cross_product2d((real_vector2d *)&desired_facing_vector, (real_vector2d *)&biped->object.forward);
				facing_dot = dot_product2d((real_vector2d *)&desired_facing_vector, (real_vector2d *)&biped->object.forward);
			}

			turn_right = facing_cross > 0.0f;
			if (facing_dot < -0.9f)
			{
				if (biped->unit.animation.state == _unit_state_turn_right)
				{
					turn_right = TRUE;
				}
				else if (biped->unit.animation.state == _unit_state_turn_left)
				{
					turn_right = FALSE;
				}
			}

			if (biped->biped.state == _biped_state_moving || TEST_FLAG(biped_definition->biped.flags, _biped_definition_turns_without_animation_bit))
			{
				if (!TEST_FLAG(biped->unit.control_flags, 8))
				{
					real turning_speed = biped_definition->biped.moving_turning_speed * (1.0f / 30.0f);
					real cosine_turning_speed = cosine(turning_speed);
					real sine_turning_speed = sine(turning_speed);

					if (turn_right)
					{
						sine_turning_speed = -sine_turning_speed;
					}

					if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_can_climb_any_surface_bit))
					{
						real_vector3d cross_vector;

						rotate_vector_about_axis(&biped->object.forward, &biped->object.up, sine_turning_speed, cosine_turning_speed);
						cross_product3d(&desired_facing_vector, &biped->object.forward, &cross_vector);
						facing_cross = dot_product3d(&cross_vector, &biped->object.up);
					}
					else
					{
						rotate_vector2d((real_vector2d *)&biped->object.forward, sine_turning_speed, cosine_turning_speed, (real_vector2d *)&biped->object.forward);
						facing_cross = cross_product2d((real_vector2d *)&desired_facing_vector, (real_vector2d *)&biped->object.forward);
					}

					if ((turn_right && facing_cross < 0.0f) || (!turn_right && facing_cross > 0.0f))
					{
						if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_can_climb_any_surface_bit))
						{
							real_vector3d left_vector;

							cross_product3d(&biped->object.up, &desired_facing_vector, &left_vector);
							if (normalize3d(&left_vector) > 0.0f)
							{
								cross_product3d(&left_vector, &biped->object.up, &biped->object.forward);
							}
						}
						else
						{
							set_real_vector3d(&biped->object.forward, desired_facing_vector.i, desired_facing_vector.j, 0.0f);
							biped->object.up = *global_up3d;
						}
						normalize3d(&biped->object.forward);
					}

					biped_verify_object_vectors(biped_index, "post-moving-turn");
				}
			}
			else if (biped->biped.state == _biped_state_idle)
			{
				if (!ignore_stationary_turning &&
					!TEST_FLAG(biped->unit.flags, 14) &&
					!TEST_FLAG(biped->unit.control_flags, 8))
				{
					real threshold = TEST_FLAG(biped->unit.control_flags, 5) ? 0.99f : biped_definition->biped.runtime_cosine_stationary_turning_threshold;

					if (facing_dot < threshold && !TEST_FLAG(biped_definition->unit.flags, 20))
					{
						animation->state_desired = turn_right ? _unit_state_turn_right : _unit_state_turn_left;
					}

					biped_verify_object_vectors(biped_index, "post-standing-turn");
				}
			}
		}
	}
}

static void biped_update_moving(
	long biped_index,
	struct unit_animation_update_data *animation)
{
	struct biped_datum *biped = biped_get(biped_index);

	if (!TEST_FLAG(biped->object.flags, 5) ||
		!TEST_FLAG(biped->object.damage_flags, _object_dead_bit) ||
		!TEST_FLAG(biped->unit.animation.flags, 2))
	{
		struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		struct biped_physics physics;

		physics.biped_index = biped_index;
		physics.in_flags = 0;
		physics.forward = biped->object.forward;
		if (TEST_FLAG(biped_definition->unit.flags, 11))
		{
			physics.aiming = physics.forward;
		}
		else
		{
			unit_get_aiming_vector(biped_index, &physics.aiming);
		}
		physics.velocity = biped->object.translational_velocity;
		physics.crouch_velocity = 0.0f;
		physics.acceleration_maximum = 0.0053333333f;
		physics.airborne_acceleration_maximum = 0.0f;
		biped_get_physics_pill(biped_index, &physics.position, &physics.height, &physics.width);
		physics.minimum_normal_k = biped_definition->biped.runtime_minimum_normal_k;
		physics.downhill_k0 = biped_definition->biped.runtime_downhill_k0;
		physics.downhill_k1 = biped_definition->biped.runtime_downhill_k1;
		physics.downhill_velocity_scale = biped_definition->biped.downhill_velocity_scale;
		physics.uphill_k0 = biped_definition->biped.runtime_uphill_k0;
		physics.uphill_k1 = biped_definition->biped.runtime_uphill_k1;
		physics.uphill_velocity_scale = biped_definition->biped.uphill_velocity_scale;
		physics.ground_plane = biped->biped.ground_plane;
		physics.existing_support_surface_index = biped->biped.support_surface_index;
		physics.ground_tangential_velocity_max = REAL_MAX;
		physics.ground_tangential_angle = 0.0f;

		if (biped->biped.landing == _biped_landing_hard)
		{
			set_real_vector3d(&physics.movement_desired, 0.0f, 0.0f, 0.0f);
			physics.movement_penalty = 1.0f;
		}
		else
		{
			real random_movement_modifier = 1.0f;

			if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_random_speed_increase_bit) && !biped->unit.aiming_speed)
			{
				real infection_form_toughness = game_difficulty_get_value(_game_difficulty_infection_form_toughness);

				random_movement_modifier = 1.0f + ((real)((unsigned long)biped_index % 137) / 137.0f) * infection_form_toughness;
			}

			if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
			{
				animation->state_desired = _unit_state_idle;
			}
			else if (biped->unit.throttle.i != 0.0f || biped->unit.throttle.j != 0.0f || biped->unit.throttle.k != 0.0f)
			{
				boolean stunned = biped->unit.body_stun > 0.2f;

				if (biped_definition->unit.stunned_movement_threshold > 0.0f && biped->object.recent_body_damage > biped_definition->unit.stunned_movement_threshold)
				{
					stunned = TRUE;
				}

				if (fabs(biped->unit.throttle.i) < fabs(biped->unit.throttle.j))
				{
					if (biped->unit.throttle.j < 0.0f)
					{
						animation->state_desired = stunned ? _unit_state_stunned_move_right : _unit_state_move_right;
					}
					else
					{
						animation->state_desired = stunned ? _unit_state_stunned_move_left : _unit_state_move_left;
					}
				}
				else if (biped->unit.throttle.i < 0.0f)
				{
					animation->state_desired = stunned ? _unit_state_stunned_move_back : _unit_state_move_back;
				}
				else
				{
					animation->state_desired = stunned ? _unit_state_stunned_move_front : _unit_state_move_front;
				}
			}

			physics.movement_desired = *global_zero_vector3d;
			if (biped->object.animation.animation_index != NONE &&
				(TEST_FLAG(biped->object.damage_flags, _object_dead_bit) || !TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit)) &&
				!TEST_FLAG(biped->unit.animation.flags, 2))
			{
				struct model *model = (struct model *)tag_get('mode', biped_definition->object.model.index);
				struct animation_graph *graph = (struct animation_graph *)tag_get('antr', biped->object.animation.animation_graph_index);
				struct animation *graph_animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, biped->object.animation.animation_index, struct animation);
				real yaw = 0.0f;

				switch (graph_animation->frame_info_type)
				{
				case 1:
				{
					real *frame_info = (real *)animation_get_frame_info(graph_animation, biped->object.animation.frame_index, 2 * sizeof(real));

					physics.movement_desired.i = frame_info[0];
					physics.movement_desired.j = frame_info[1];
					break;
				}

				case 2:
				{
					real *frame_info = (real *)animation_get_frame_info(graph_animation, biped->object.animation.frame_index, 3 * sizeof(real));

					physics.movement_desired.i = frame_info[0];
					physics.movement_desired.j = frame_info[1];
					yaw = frame_info[2];
					break;
				}

				case 3:
				{
					real *frame_info = (real *)animation_get_frame_info(graph_animation, biped->object.animation.frame_index, 4 * sizeof(real));

					physics.movement_desired.i = frame_info[0];
					physics.movement_desired.j = frame_info[1];
					physics.movement_desired.k = frame_info[2];
					yaw = frame_info[3];
					break;
				}
				}

				scale_vector3d(&physics.movement_desired, random_movement_modifier, &physics.movement_desired);

				if (!realcmp(yaw, 0.0f))
				{
					real_vector3d new_forward = biped->object.forward;

					rotate_vector_about_axis(&new_forward, &biped->object.up, sine(yaw), cosine(yaw));
					if (TEST_FLAG(biped->unit.control_flags, 5) &&
						(biped->unit.animation.state == _unit_state_turn_left || biped->unit.animation.state == _unit_state_turn_right) &&
						dot_product3d(&biped->unit.desired_facing_vector, &biped->object.forward) > 0.5f)
					{
						real_vector3d previous_cross_desired;
						real_vector3d current_cross_desired;

						cross_product3d(&biped->unit.desired_facing_vector, &biped->object.forward, &previous_cross_desired);
						cross_product3d(&biped->unit.desired_facing_vector, &new_forward, &current_cross_desired);
						if (dot_product3d(&previous_cross_desired, &biped->object.up) * dot_product3d(&current_cross_desired, &biped->object.up) <= 0.0f)
						{
							new_forward = biped->unit.desired_facing_vector;
							unit_abort_animation(biped_index);
						}
					}
					biped->object.forward = new_forward;
					biped_snap_facing(biped_index);
				}
			}

			if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
			{
				real deceleration_fraction = 1.0f - MIN(magnitude3d(&biped->unit.throttle), 1.0f);
				real crouch_scale = 1.0f;

				if (biped_definition->biped.flying_crouch_velocity_modifier > 0.0f)
				{
					if (biped->biped.crouch == 1.0f)
					{
						crouch_scale = biped_definition->biped.flying_crouch_velocity_modifier;
					}
					else if (biped->biped.crouch > 0.0f)
					{
						crouch_scale = (biped_definition->biped.flying_crouch_velocity_modifier - 1.0f) * biped->biped.crouch + 1.0f;
					}
				}

				physics.movement_desired.i = crouch_scale * biped_definition->biped.flying_velocity * random_movement_modifier;
				physics.movement_desired.j = random_movement_modifier * crouch_scale * biped_definition->biped.flying_sidestep_velocity;
				physics.movement_desired.k = random_movement_modifier * crouch_scale * biped_definition->biped.flying_sidestep_velocity;
				physics.acceleration_maximum = ((1.0f - deceleration_fraction) * biped_definition->biped.flying_acceleration + deceleration_fraction * biped_definition->biped.flying_deceleration) * crouch_scale * random_movement_modifier;
				physics.movement_desired.i = physics.movement_desired.i * biped->unit.throttle.i * (1.0f / 30.0f);
				physics.movement_desired.j = physics.movement_desired.j * biped->unit.throttle.j * (1.0f / 30.0f);
				physics.movement_desired.k = physics.movement_desired.k * biped->unit.throttle.k * (1.0f / 30.0f);
				physics.acceleration_maximum *= (1.0f / 30.0f);
				physics.airborne_acceleration_maximum = physics.acceleration_maximum;
			}
			else if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_uses_player_physics_bit) && biped->unit.animation.state != _unit_state_user_animation)
			{
				struct game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information);
				real speed_scale = 1.0f;

				if (biped->unit.player_index != NONE)
				{
					speed_scale = player_get(biped->unit.player_index)->multiplayer.speed_multiplier;
				}
				speed_scale *= 1.0f - player_information->stun_movement_penalty * biped->unit.body_stun;
				speed_scale *= random_movement_modifier;

				if (biped->unit.throttle.i > 0.0f)
				{
					physics.movement_desired.i = (1.0f - biped->biped.crouch) * player_information->run_forward_speed + player_information->sneak_forward_speed * biped->biped.crouch;
				}
				else
				{
					physics.movement_desired.i = (1.0f - biped->biped.crouch) * player_information->run_backward_speed + player_information->sneak_backward_speed * biped->biped.crouch;
				}
				physics.movement_desired.j = (1.0f - biped->biped.crouch) * player_information->run_sideways_speed + player_information->sneak_sideways_speed * biped->biped.crouch;
				physics.movement_desired.k = 0.0f;
				physics.acceleration_maximum = (1.0f - biped->biped.crouch) * player_information->run_acceleration + player_information->sneak_acceleration * biped->biped.crouch;

				if (biped->unit.animation.base_seat_index == 1)
				{
					physics.movement_desired.i = biped->unit.throttle.i > 0.0f ? player_information->walking_speed : 0.0f;
					physics.movement_desired.j = 0.0f;
				}

				physics.movement_desired.i = speed_scale * physics.movement_desired.i * biped->unit.throttle.i * (1.0f / 30.0f);
				physics.movement_desired.j = speed_scale * biped->unit.throttle.j * physics.movement_desired.j * (1.0f / 30.0f);
				physics.acceleration_maximum *= (1.0f / 30.0f);
				physics.airborne_acceleration_maximum = player_information->airborne_acceleration * (1.0f / 30.0f);

				if (!TEST_FLAG(biped->unit.control_flags, 8))
				{
					physics.forward = biped->unit.desired_facing_vector;
				}

				if (game_players_are_double_speed())
				{
					scale_vector3d(&physics.movement_desired, player_information->double_speed_multiplier, &physics.movement_desired);
				}
			}
			else if (!TEST_FLAG(biped->biped.flags, _biped_slipping_bit) && !TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
			{
				biped->object.translational_velocity.i = physics.movement_desired.i;
				biped->object.translational_velocity.j = physics.movement_desired.j;
				physics.acceleration_maximum = REAL_MAX;
			}

			if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
			{
				boolean leaping = FALSE;

				if (biped->biped.airborne_ticks < 22 && biped->unit.actor_index != NONE && actor_is_leaping(biped->unit.actor_index))
				{
					leaping = TRUE;
				}

				if (leaping)
				{
					physics.ground_tangential_velocity_max = 0.1f;
					physics.ground_tangential_angle = 0.5f;
				}
			}

			physics.movement_penalty = 0.0f;
		}

		{
			real crouch_velocity;

			if (biped->unit.animation.base_seat_index == 3)
			{
				crouch_velocity = 1.0f - biped->biped.crouch;
				if (crouch_velocity > biped_definition->biped.runtime_crouch_transition_velocity)
				{
					biped->biped.crouch += biped_definition->biped.runtime_crouch_transition_velocity;
					crouch_velocity = biped_definition->biped.runtime_crouch_transition_velocity;
				}
				else
				{
					biped->biped.crouch = 1.0f;
				}
			}
			else
			{
				crouch_velocity = -biped->biped.crouch;
				if (crouch_velocity < -biped_definition->biped.runtime_crouch_transition_velocity)
				{
					biped->biped.crouch -= biped_definition->biped.runtime_crouch_transition_velocity;
					crouch_velocity = -biped_definition->biped.runtime_crouch_transition_velocity;
				}
				else
				{
					biped->biped.crouch = 0.0f;
				}
			}

			if (fabs(crouch_velocity) > 0.01f && TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
			{
				physics.crouch_velocity = (biped_definition->biped.collision_height_standing - biped_definition->biped.collision_height_crouching) * crouch_velocity;
			}
		}

		if (biped->biped.crouch != 0.0f)
		{
			physics.in_flags |= FLAG(_biped_physics_in_crouched_bit);
			if (!animation->crouching)
			{
				physics.in_flags |= FLAG(_biped_physics_in_trying_to_stand_bit);
			}
		}
		if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_airborne_bit);
		}
		if (TEST_FLAG(biped->biped.flags, _biped_slipping_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_slipping_bit);
		}
		if (TEST_FLAG(biped->biped.flags, _biped_absolute_movement_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_absolute_movement_bit);
		}
		if (TEST_FLAG(biped->biped.flags, _biped_no_collision_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_no_collision_bit);
		}
		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_dead_bit);
		}
		if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_flying_bit);
		}
		if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_passes_through_other_bipeds_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_pass_through_bipeds_bit);
		}
		if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_can_climb_any_surface_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			physics.in_flags |= FLAG(_biped_physics_in_climb_any_surface_bit);
		}

		biped_update_physics(&physics);

		if (physics.elevator_object_index != NONE)
		{
			biped->biped.bump_ticks = 60;
			biped->biped.bump_object_index = physics.elevator_object_index;
		}
		else if (biped->biped.bump_ticks > 0)
		{
			biped->biped.bump_ticks -= 1;
		}
		else
		{
			biped->biped.bump_object_index = NONE;
		}

		if (TEST_FLAG(biped->unit.flags, 24))
		{
			physics.new_velocity = *global_zero_vector3d;
			SET_FLAG(physics.out_flags, _biped_physics_out_airborne_bit, FALSE);
			physics.velocity = physics.new_velocity;
			physics.new_position = physics.position;
		}

		{
			real_point3d new_biped_position = physics.new_position;

			if (!TEST_FLAG(biped_definition->biped.flags, _biped_definition_physics_pill_centered_at_origin_bit))
			{
				new_biped_position.z = physics.new_position.z - physics.width;
			}
			object_translate(biped_index, &new_biped_position, NULL);
			biped->object.translational_velocity = physics.new_velocity;
			biped->biped.support_surface_index = physics.support_surface_index;
			biped->biped.pathfinding_point = new_biped_position;
			biped->biped.pathfinding_surface_index = NONE;
		}

		if (!animation->crouching && TEST_FLAG(physics.out_flags, _biped_physics_out_cannot_stand_bit))
		{
			animation->crouching = TRUE;
		}

		SET_FLAG(biped->biped.flags, _biped_airborne_bit, TEST_FLAG(physics.out_flags, _biped_physics_out_airborne_bit));
		SET_FLAG(biped->biped.flags, _biped_slipping_bit, TEST_FLAG(physics.out_flags, _biped_physics_out_slipping_bit));
		SET_FLAG(biped->biped.flags, _biped_movement_passes_through_bipeds_bit, TEST_FLAG(biped_definition->biped.flags, _biped_definition_passes_through_other_bipeds_bit));
		biped->biped.ground_plane = physics.ground_plane;

		if (physics.landing_velocity > 0.0f)
		{
			biped_start_landing(biped_index, physics.landing_velocity);
		}

		if (!TEST_FLAG(physics.out_flags, _biped_physics_out_cannot_stand_bit))
		{
			biped_update_jumping(biped_index, animation);
		}

		if (biped->unit.melee_attack_state == 3 && biped->biped.impact_target_object_index != NONE)
		{
			struct object_datum *impact_object = object_get(biped->biped.impact_target_object_index);
			real_vector3d movement_vector;

			collision_log_begin_user(THIS_FILE, 2157, _collision_user_melee);

			vector_from_points3d(&physics.position, &physics.new_position, &movement_vector);
			if (fast_vector_intersects_sphere(&physics.position, &movement_vector, &impact_object->object.bounding_sphere_center, impact_object->object.bounding_sphere_radius))
			{
				struct collision_model_instance instance;
				struct collision_model_test_vector_result vector_result;

				if (collision_model_instance_new(&instance, biped->biped.impact_target_object_index) &&
					collision_model_test_vector(&instance, 3, &physics.position, &movement_vector, &vector_result))
				{
					struct collision_result collision;

					if (!collision_test_vector(_biped_collision_passthrough_living_flags, &physics.position, &movement_vector, biped_index, &collision))
					{
						real_point3d collision_point;
						real_plane3d collision_plane;

						point_from_line3d(&physics.position, &movement_vector, vector_result.bsp_result.t, &collision_point);
						matrix4x3_transform_plane(&instance.matrices[vector_result.node_index], vector_result.bsp_result.plane, &collision_plane);
						if (vector_result.bsp_result.plane_designator & LONG_MIN)
						{
							plane3d_negate(&collision_plane, &collision_plane);
						}

						unit_impact_melee_damage(biped_index, biped->biped.impact_target_object_index, vector_result.node_index, vector_result.region_index, vector_result.bsp_result.material_index, &collision_point, &collision_plane.n, &collision.location);
					}
				}
			}

			collision_log_end_user(THIS_FILE, 2200);
		}

		biped_bumped_object(biped_index, physics.bumped_object_index, &physics.velocity);
		biped_falling_damage(biped_index, physics.landing_velocity);

		if (!TEST_FLAG(physics.in_flags, _biped_physics_in_flying_bit) && !TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
		{
			SET_FLAG(biped->object.flags, 1, TRUE);
		}
		else
		{
			SET_FLAG(biped->object.flags, 1, FALSE);
		}

		if (!TEST_FLAG(physics.in_flags, _biped_physics_in_flying_bit) && !TEST_FLAG(biped->biped.flags, _biped_airborne_bit) &&
			!TEST_FLAG(physics.out_flags, 4) && magnitude_squared3d(&biped->object.translational_velocity) < 0.0001f)
		{
			SET_FLAG(biped->object.flags, 5, TRUE);
		}
		else
		{
			SET_FLAG(biped->object.flags, 5, FALSE);
		}

		if (TEST_FLAG(biped->object.flags, 1))
		{
			biped->object.angular_velocity = *global_zero_vector3d;
		}
	}
}

static void biped_update_dead(
	long biped_index,
	struct unit_animation_update_data *animation)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit) &&
		biped->biped.limp_body_current_relaxation_iterations < biped->biped.limp_body_max_relaxation_iterations)
	{
#ifdef DEBUG
		if (!debug_biped_limp_body_disable)
#endif
		{
			biped_limp_noodle_relax_nodes_onto_environment(biped_index);
		}
		biped_verify_object_vectors(biped_index, "post-limp-noodle");
	}
	else if (biped->biped.airborne_ticks < 3 || TEST_FLAG(biped_definition->biped.flags, _biped_definition_has_no_dying_airborne_bit))
	{
		if (biped->unit.animation.state == _unit_state_dying_airborne)
		{
			biped->biped.bank = 0.0f;
			biped_snap_facing(biped_index);
		}
		animation->state_desired = _unit_state_dying;
		biped_verify_object_vectors(biped_index, "post-dying");
	}
	else
	{
		if (biped->unit.animation.state == _unit_state_dying_airborne)
		{
			biped_apply_rotation(biped_index);
		}
		animation->state_desired = _unit_state_dying_airborne;
		biped_verify_object_vectors(biped_index, "post-dying-airborne");
	}
	animation->crouching = FALSE;
}

static void biped_update_airborne(
	long biped_index,
	struct unit_animation_update_data *animation)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	boolean flying = FALSE;

	if (biped_flying_through_air(biped_index))
	{
		flying = TRUE;
		if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_rotate_while_airborne_bit))
		{
			if (biped->unit.animation.state != _unit_state_melee_airborne && biped->unit.animation.state != _unit_state_leap_melee)
			{
				real acceleration_magnitude = real_seed_random_range(get_global_random_seed_address(), 3.0f * (_pi / 180.0f), DEGREES_TO_RADIANS(5.0f));
				boolean valid_axis = FALSE;
				real_vector3d angular_acceleration_axis;

				if (biped->object.up.k < 0.8f)
				{
					cross_product3d(&biped->object.up, global_up3d, &angular_acceleration_axis);
					if (normalize3d(&angular_acceleration_axis) > 0.0f)
					{
						valid_axis = TRUE;
					}
				}

				if (!valid_axis)
				{
					vector3d_from_angle(&angular_acceleration_axis, real_random_range(0.0f, 2.0f * _pi));
				}
				point_from_line3d((real_point3d const *)&biped->object.angular_velocity, &angular_acceleration_axis, acceleration_magnitude, (real_point3d *)&biped->object.angular_velocity);
			}
			biped_apply_rotation(biped_index);
		}
	}

	match_assert(THIS_FILE, 2657, TEST_FLAG(biped->biped.flags, _biped_airborne_bit));

	if (biped->unit.animation.state == _unit_state_leap_start || biped->unit.animation.state == _unit_state_leap_airborne)
	{
		animation->state_desired = _unit_state_leap_airborne;
	}
	else if (biped->unit.animation.state == _unit_state_airborne || flying)
	{
		animation->state_desired = _unit_state_airborne;
	}

	biped_verify_object_vectors(biped_index, "post-airborne");
}

static void biped_update_landing(
	long biped_index,
	struct unit_animation_update_data *animation)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	biped->biped.landing_recovery_counter += 1;
	if (biped->biped.landing_recovery_counter >= biped->biped.landing_recovery_time)
	{
		biped->biped.landing = NONE;
	}

	if (!cinematic_in_progress() &&
		(biped->biped.landing_recovery_counter == 2 || (biped->biped.landing == NONE && biped->biped.landing_recovery_time < 2)))
	{
		biped_make_footstep(biped_index, _material_effect_biped_jump_land, 0);
		biped_make_footstep(biped_index, _material_effect_biped_jump_land, 1);
	}

	animation->state_desired = biped->biped.landing == _biped_landing_hard ? _unit_state_land_hard : _unit_state_land_soft;

	biped_verify_object_vectors(biped_index, "post-landing");
}

static void biped_update_slipping(
	long biped_index,
	struct unit_animation_update_data *animation)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (biped->biped.slipping_ticks > 3 &&
		magnitude_squared3d(&biped->object.translational_velocity) > (1.0f / 30.0f) * (1.0f / 30.0f))
	{
		biped_make_footstep(biped_index, _material_effect_biped_slide, 0);
		biped_make_footstep(biped_index, _material_effect_biped_slide, 1);
	}

	biped_verify_object_vectors(biped_index, "post-slipping");
}

static void biped_update_jumping(
	long biped_index,
	struct unit_animation_update_data *animation)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (!TEST_FLAG(biped->biped.flags, _biped_airborne_bit) && biped->biped.landing != _biped_landing_hard)
	{
		if (biped->biped.jump_recovery_timer < 127)
		{
			biped->biped.jump_recovery_timer += 1;
		}
		if (TEST_FLAG(biped->unit.control_flags, 1) && biped->biped.jump_recovery_timer > 5)
		{
			biped_jump(biped_index);
		}
	}

#ifdef DEBUG
	if (cheat.jetpack && biped->unit.player_index != NONE)
	{
		struct player_datum *player = player_get(biped->unit.player_index);
		real const min_acceleration = 0.01f;
		real const max_acceleration = 0.05f;
		real const max_speed = 1.4f;
		real const damping = 0.8f;
		boolean jetpacking = FALSE;

		if (TEST_FLAG(biped->unit.control_flags, 11) && TEST_FLAG(biped->unit.control_flags, 13))
		{
			real speed = FLOOR(dot_product3d(&biped->object.translational_velocity, &biped->unit.aiming_vector), 0.0f);
			real scale = PIN(speed / max_speed, 0.0f, 1.0f);
			real_vector3d perpendicular_velocity;

			point_from_line3d((real_point3d const *)&biped->object.translational_velocity, &biped->unit.aiming_vector, -speed, (real_point3d *)&perpendicular_velocity);
			point_from_line3d((real_point3d const *)&biped->object.translational_velocity, &perpendicular_velocity, damping - 1.0f, (real_point3d *)&biped->object.translational_velocity);
			point_from_line3d((real_point3d const *)&biped->object.translational_velocity, &biped->unit.aiming_vector, scale * (max_acceleration - min_acceleration) - scale * scale * max_acceleration + min_acceleration, (real_point3d *)&biped->object.translational_velocity);
			SET_FLAG(biped->biped.flags, _biped_airborne_bit, TRUE);
			jetpacking = TRUE;
		}
		else if (TEST_FLAG(biped->unit.control_flags, 0) && TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
		{
			scale_vector3d(&biped->object.translational_velocity, damping - 1.0f, &biped->object.translational_velocity);
		}

		if (player->local_player_index != NONE && jetpacking)
		{
			struct vibrate_definition rumble;

			csmemset(&rumble, 0, sizeof(rumble));
			rumble.vibrate_frequencies[0].frequency = 1.0f;
			rumble.vibrate_frequencies[0].duration = 0.3f;
			rumble.vibrate_frequencies[0].fade_function = 3;
			rumble_player_impulse(player->local_player_index, &rumble, 1.0f, 1.0f);
		}
	}
#endif
}

static boolean biped_jump(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	boolean jumped = FALSE;

	if (!TEST_FLAG(biped->biped.flags, _biped_airborne_bit) && biped->biped.landing != _biped_landing_hard)
	{
		real jump_magnitude;
		real_vector3d new_velocity;

		jumped = TRUE;
		jump_magnitude = biped_definition->biped.jump_velocity;
		if (biped->unit.player_index != NONE)
		{
			struct game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information);

			jump_magnitude *= 1.0f - biped->unit.body_stun * player_information->stun_turning_penalty;
		}
		if (cheat.super_jump && biped->unit.player_index != NONE)
		{
			jump_magnitude *= 4.0f;
		}

		new_velocity = biped->object.translational_velocity;

		{
			real up_velocity = dot_product3d(&new_velocity, &biped->object.up);

			if (up_velocity < jump_magnitude)
			{
				point_from_line3d((real_point3d const *)&new_velocity, &biped->object.up, jump_magnitude - up_velocity, (real_point3d *)&new_velocity);
			}
		}

		{
			long actor_index = biped->unit.swarm_actor_index != NONE ? biped->unit.swarm_actor_index : biped->unit.actor_index;

			if (actor_index != NONE)
			{
				boolean leaping = biped->unit.animation.state == _unit_state_leap_start || biped->unit.animation.state == _unit_state_leap_airborne;

				jumped = actor_aim_jump(actor_index, biped_index, leaping, jump_magnitude, &new_velocity);
			}
		}

		if (jumped)
		{
			biped->object.translational_velocity = new_velocity;
			SET_FLAG(biped->biped.flags, _biped_airborne_bit, TRUE);
			biped->biped.jump_recovery_timer = 0;
			biped->biped.support_surface_index = NONE;
			biped_make_footstep(biped_index, _material_effect_biped_jump, 0);
			biped_make_footstep(biped_index, _material_effect_biped_jump, 1);
		}
	}

	return jumped;
}

void biped_build_flying_axes(
	real_vector3d const *forward_vector,
	real_vector3d *left_vector,
	real_vector3d *up_vector)
{
	match_assert(THIS_FILE, 2963, forward_vector && left_vector && up_vector);

	*up_vector = *global_up3d;
	cross_product3d(up_vector, forward_vector, left_vector);
	if (normalize3d(left_vector) == 0.0f)
	{
		*up_vector = *global_forward3d;
		cross_product3d(up_vector, forward_vector, left_vector);
		normalize3d(left_vector);
	}
	cross_product3d(forward_vector, left_vector, up_vector);
	normalize3d(up_vector);

	match_assert_valid_real_vector3d_axes3(THIS_FILE, 2978, forward_vector, left_vector, up_vector);
}

static void biped_update_physics(
	struct biped_physics *physics)
{
	boolean climb_anything = TEST_FLAG(physics->in_flags, _biped_physics_in_climb_any_surface_bit);
	real rawdx = 0.0f;
	real rawdy = 0.0f;

	match_assert_valid_real_point3d(THIS_FILE, 2990, &physics->position);
	match_assert_valid_real_vector3d(THIS_FILE, 2991, &physics->velocity);

	physics->out_flags = 0;

	if (TEST_FLAG(physics->in_flags, _biped_physics_in_flying_bit))
	{
		real_vector3d desired_velocity;
		real_vector3d desired_acceleration;
		real_vector3d acceleration;

		{
			real_vector3d left_vector;
			real_vector3d up_vector;

			biped_build_flying_axes(&physics->forward, &left_vector, &up_vector);
			desired_velocity.i = physics->movement_desired.i * physics->forward.i + physics->movement_desired.j * left_vector.i + physics->movement_desired.k * up_vector.i;
			desired_velocity.j = physics->movement_desired.i * physics->forward.j + physics->movement_desired.j * left_vector.j + physics->movement_desired.k * up_vector.j;
			desired_velocity.k = physics->movement_desired.i * physics->forward.k + physics->movement_desired.j * left_vector.k + physics->movement_desired.k * up_vector.k;
		}

		scale_vector3d(&desired_velocity, 1.0f - physics->movement_penalty, &desired_velocity);
		subtract_vectors3d(&desired_velocity, &physics->velocity, &desired_acceleration);
		{
			real_vector3d desired_acceleration_direction = desired_acceleration;
			real desired_acceleration_magnitude = normalize3d(&desired_acceleration_direction);

			if (desired_acceleration_magnitude > physics->acceleration_maximum)
			{
				scale_vector3d(&desired_acceleration_direction, physics->acceleration_maximum, &acceleration);
			}
			else
			{
				acceleration = desired_acceleration;
			}
		}

		add_vectors3d(&physics->velocity, &acceleration, &physics->new_velocity);
		SET_FLAG(physics->out_flags, _biped_physics_out_slipping_bit, FALSE);
		SET_FLAG(physics->out_flags, _biped_physics_out_airborne_bit, TRUE);
	}
	else if (TEST_FLAG(physics->in_flags, _biped_physics_in_absolute_movement_bit))
	{
		physics->new_velocity.k = physics->movement_desired.k;
		physics->new_velocity.i = physics->movement_desired.i * physics->forward.i - physics->movement_desired.j * physics->forward.j;
		rawdx = physics->new_velocity.i;
		physics->new_velocity.j = physics->movement_desired.j * physics->forward.i + physics->movement_desired.i * physics->forward.j;
		rawdy = physics->new_velocity.j;
	}
	else if (TEST_FLAG(physics->in_flags, _biped_physics_in_airborne_bit))
	{
		real_vector2d desired_velocity;
		real_vector2d desired_acceleration;
		real_vector2d acceleration;

		desired_velocity.i = physics->movement_desired.i * physics->forward.i - physics->movement_desired.j * physics->forward.j;
		desired_velocity.j = physics->movement_desired.j * physics->forward.i + physics->movement_desired.i * physics->forward.j;
		scale_vector2d(&desired_velocity, 1.0f - physics->movement_penalty, &desired_velocity);
		desired_acceleration.i = desired_velocity.i - physics->velocity.i;
		desired_acceleration.j = desired_velocity.j - physics->velocity.j;
		{
			real_vector2d desired_acceleration_direction = desired_acceleration;
			real desired_acceleration_magnitude = normalize2d(&desired_acceleration_direction);

			if (desired_acceleration_magnitude > physics->airborne_acceleration_maximum)
			{
				scale_vector2d(&desired_acceleration_direction, physics->airborne_acceleration_maximum, &acceleration);
			}
			else
			{
				acceleration = desired_acceleration;
			}
		}

		physics->new_velocity.i = physics->velocity.i + acceleration.i;
		physics->new_velocity.j = physics->velocity.j + acceleration.j;
		physics->new_velocity.k = physics->velocity.k - global_gravity;
		SET_FLAG(physics->out_flags, _biped_physics_out_slipping_bit, TEST_FLAG(physics->in_flags, _biped_physics_in_slipping_bit));
	}
	else
	{
		real_vector3d desired_velocity;
		real_vector3d desired_acceleration;
		real_vector3d acceleration;
		real desired_velocity_magnitude = magnitude3d(&physics->movement_desired);
		real_vector3d desired_direction;

		if (TEST_FLAG(physics->in_flags, _biped_physics_in_climb_any_surface_bit))
		{
			real_vector3d forward = physics->aiming;
			real_vector3d left;

			cross_product3d(&physics->ground_plane.n, &forward, &left);
			if (normalize3d(&left) == 0.0f)
			{
				cross_product3d(&physics->ground_plane.n, global_up3d, &left);
				if (normalize3d(&left) == 0.0f)
				{
					cross_product3d(&physics->ground_plane.n, global_forward3d, &left);
					normalize3d(&left);
				}
			}
			cross_product3d(&left, &physics->ground_plane.n, &forward);
			normalize3d(&forward);
			desired_direction.i = physics->movement_desired.i * forward.i + physics->movement_desired.j * left.i;
			desired_direction.j = physics->movement_desired.i * forward.j + physics->movement_desired.j * left.j;
			desired_direction.k = physics->movement_desired.i * forward.k + physics->movement_desired.j * left.k + physics->movement_desired.k;
			normalize3d(&desired_direction);
		}
		else if (physics->ground_plane.n.k > _real_epsilon)
		{
			desired_direction.i = physics->movement_desired.i * physics->forward.i - physics->movement_desired.j * physics->forward.j;
			rawdx = desired_direction.i;
			desired_direction.j = physics->movement_desired.j * physics->forward.i + physics->movement_desired.i * physics->forward.j;
			rawdy = desired_direction.j;
			desired_direction.k = physics->movement_desired.k - (desired_direction.i * physics->ground_plane.n.i + desired_direction.j * physics->ground_plane.n.j) / physics->ground_plane.n.k;
			normalize3d(&desired_direction);
		}
		else
		{
			real_vector3d forward = physics->aiming;
			real_vector3d left;

			cross_product3d(global_up3d, &physics->aiming, &left);
			normalize3d(&left);
			point_from_line3d((real_point3d const *)&forward, &physics->ground_plane.n, -dot_product3d(&forward, &physics->ground_plane.n), (real_point3d *)&forward);
			point_from_line3d((real_point3d const *)&left, &physics->ground_plane.n, -dot_product3d(&left, &physics->ground_plane.n), (real_point3d *)&left);
			rawdx = physics->movement_desired.i * physics->forward.i - physics->movement_desired.j * physics->forward.j;
			rawdy = physics->movement_desired.j * physics->forward.i + physics->movement_desired.i * physics->forward.j;
			desired_direction.i = physics->movement_desired.i * forward.i + physics->movement_desired.j * left.i;
			desired_direction.j = physics->movement_desired.i * forward.j + physics->movement_desired.j * left.j;
			desired_direction.k = physics->movement_desired.i * forward.k + physics->movement_desired.j * left.k + physics->movement_desired.k;
			if (!climb_anything)
			{
				desired_direction.k *= 5.0f;
			}
			normalize3d(&desired_direction);
		}

		if (!TEST_FLAG(physics->in_flags, _biped_physics_in_climb_any_surface_bit))
		{
			if (desired_direction.k <= physics->downhill_k1)
			{
				desired_velocity_magnitude *= physics->downhill_velocity_scale;
			}
			else if (desired_direction.k < physics->downhill_k0)
			{
				desired_velocity_magnitude *= (desired_direction.k - physics->downhill_k0) * (physics->downhill_velocity_scale - 1.0f) / (physics->downhill_k1 - physics->downhill_k0) + 1.0f;
			}
			else if (desired_direction.k >= physics->uphill_k1)
			{
				desired_velocity_magnitude *= physics->uphill_velocity_scale;
			}
			else if (desired_direction.k > physics->uphill_k0)
			{
				desired_velocity_magnitude *= (desired_direction.k - physics->uphill_k0) * (physics->uphill_velocity_scale - 1.0f) / (physics->uphill_k1 - physics->uphill_k0) + 1.0f;
			}
		}

		{
			boolean slipping = FALSE;

			desired_velocity_magnitude *= 1.0f - physics->movement_penalty;
			scale_vector3d(&desired_direction, desired_velocity_magnitude, &desired_velocity);
			subtract_vectors3d(&desired_velocity, &physics->velocity, &desired_acceleration);
			{
				real_vector3d desired_acceleration_direction = desired_acceleration;
				real desired_acceleration_magnitude = normalize3d(&desired_acceleration_direction);

				if (desired_acceleration_magnitude > physics->acceleration_maximum)
				{
					if (!TEST_FLAG(physics->in_flags, _biped_physics_in_climb_any_surface_bit))
					{
						slipping = TEST_FLAG(physics->in_flags, _biped_physics_in_slipping_bit);
					}

					scale_vector3d(&desired_acceleration_direction, physics->acceleration_maximum, &acceleration);
				}
				else
				{
					acceleration = desired_acceleration;
				}
			}

			point_from_line3d((real_point3d const *)&acceleration, &physics->ground_plane.n, -1.0f / 128.0f, (real_point3d *)&acceleration);
			SET_FLAG(physics->out_flags, _biped_physics_out_slipping_bit, slipping);
		}

		add_vectors3d(&physics->velocity, &acceleration, &physics->new_velocity);
		if (TEST_FLAG(physics->out_flags, _biped_physics_out_slipping_bit))
		{
			physics->new_velocity.k -= global_gravity;
		}
	}

	{
		unsigned long collision_flags;
		real_point3d position;
		real_point3d new_position;
		real_vector3d velocity;
		short collision_count;
		real_vector3d new_velocity;
		struct collision_plane collisions[MAXIMUM_BIPED_PHYSICS_COLLISIONS];

		if (TEST_FLAG(physics->in_flags, _biped_physics_in_no_collision_bit))
		{
			collision_flags = 0;
		}
		else if (TEST_FLAG(physics->in_flags, _biped_physics_in_dead_bit))
		{
			collision_flags = _biped_collision_dead_flags;
		}
		else
		{
			collision_flags = TEST_FLAG(physics->in_flags, _biped_physics_in_pass_through_bipeds_bit) ? _biped_collision_passthrough_living_flags : _collision_test_for_bipeds_living_flags;
		}

		position = physics->position;
		velocity = physics->new_velocity;
		velocity.k += physics->crouch_velocity;

		if (debug_biped_skip_collision)
		{
			collision_count = 1;
			collisions[0].t = 0.0f;
			collisions[0].point = physics->position;
			collisions[0].plane.n = *global_up3d;
			collisions[0].plane.d = -position.z;
			collisions[0].object_index = physics->biped_index;
			collisions[0].surface_index = NONE;
			collisions[0].flags = 0;
			collisions[0].breakable_surface_index = 0;
			collisions[0].material_index = NONE;
			new_velocity = velocity;
			new_velocity.k = 0.0f;
			add_vectors3d((real_vector3d const *)&position, &new_velocity, (real_vector3d *)&new_position);
		}
		else
		{
			collision_count = collision_move_pill(collision_flags, &position, &velocity, physics->height, physics->width, physics->biped_index, &new_position, &new_velocity, MAXIMUM_BIPED_PHYSICS_COLLISIONS, collisions);
		}

		if (debug_biped_physics && object_get(physics->biped_index)->object.owner_player_index != NONE)
		{
			collision_debug_point = position;
			collision_debug_vector = velocity;
			collision_debug_repeat = TRUE;
			collision_debug_length = 1.0f;
			collision_debug_width = physics->width;
			collision_debug_height = physics->height;
		}

		SET_FLAG(physics->out_flags, _biped_physics_out_splatter_bit, collision_count >= MAXIMUM_BIPED_PHYSICS_COLLISIONS);

		physics->stick_surface_index = NONE;
		if (!collision_count && physics->existing_support_surface_index != NONE)
		{
			struct collision_bsp *collision_bsp = global_collision_bsp_get();
			long stick_surface_index = NONE;
			real_point3d original_plane_point;
			real_plane3d original_plane;
			real_plane3d stick_surface_plane;
			real stick_edge_distance_sq = REAL_MAX;
			real stick_velocity;

			if (physics->existing_support_surface_index >= 0 && physics->existing_support_surface_index < collision_bsp->surfaces.count)
			{
				real distance;
				struct collision_surface *original_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, physics->existing_support_surface_index, struct collision_surface);
				long edge_index = original_surface->first_edge_index;

				bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, original_surface->plane_designator, &original_plane);
				distance = plane3d_distance_to_point(&original_plane, &new_position);
				point_from_line3d(&new_position, &original_plane.n, -distance, &original_plane_point);
				do
				{
					struct collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, struct collision_edge);
					boolean reverse_edge = physics->existing_support_surface_index == edge->surface_indices[1];
					long adjacent_surface_index = edge->surface_indices[!reverse_edge];

					if (adjacent_surface_index != NONE)
					{
						struct collision_surface *adjacent_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, adjacent_surface_index, struct collision_surface);

						if (TEST_FLAG(physics->in_flags, _biped_physics_in_climb_any_surface_bit) || TEST_FLAG(adjacent_surface->flags, _collision_surface_climbable_bit))
						{
							real_plane3d adjacent_plane;
							real velocity_dot_n;

							bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, adjacent_surface->plane_designator, &adjacent_plane);
							velocity_dot_n = dot_product3d(&new_velocity, &adjacent_plane.n);
							if (velocity_dot_n > 0.0f && plane3d_distance_to_point(&adjacent_plane, &new_position) > -0.5f * physics->width)
							{
								real_vector3d p0_p1;
								real_vector3d p0_q;
								real_point3d edge_point;
								real_point3d *p0 = &TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[0], struct collision_vertex)->point;
								real_point3d *p1 = &TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[1], struct collision_vertex)->point;
								real t;
								real edge_distance_sq;

								vector_from_points3d(p0, p1, &p0_p1);
								vector_from_points3d(p0, &original_plane_point, &p0_q);
								t = dot_product3d(&p0_q, &p0_p1) / magnitude_squared3d(&p0_p1);
								if (t < 0.0f)
								{
									edge_point = *p0;
								}
								else if (t > 1.0f)
								{
									edge_point = *p1;
								}
								else
								{
									point_from_line3d(p0, &p0_p1, t, &edge_point);
								}

								edge_distance_sq = distance_squared3d(&original_plane_point, &edge_point);
								if (edge_distance_sq < stick_edge_distance_sq)
								{
									stick_surface_index = adjacent_surface_index;
									stick_edge_distance_sq = edge_distance_sq;
									stick_surface_plane = adjacent_plane;
									stick_velocity = velocity_dot_n;
								}
							}
						}
					}

					edge_index = edge->edge_indices[reverse_edge];
				}
				while (edge_index != original_surface->first_edge_index);
			}

			if (stick_surface_index != NONE &&
				stick_edge_distance_sq <= (2.0f * physics->width) * (2.0f * physics->width) &&
				stick_velocity <= 1.6f / 30.0f)
			{
				real distance = dot_product3d((real_vector3d *)&new_position, &stick_surface_plane.n) - (stick_surface_plane.d + physics->width);

				if (fabs(distance) <= 0.5f * physics->width)
				{
					real new_velocity_dot = dot_product3d(&new_velocity, &stick_surface_plane.n);

					point_from_line3d(&new_position, &stick_surface_plane.n, -distance, &new_position);
					if (new_velocity_dot > -(1.0f / 30.0f))
					{
						point_from_line3d((real_point3d *)&new_velocity, &stick_surface_plane.n, -(new_velocity_dot + 1.0f / 30.0f), (real_point3d *)&new_velocity);
					}

					collision_count = 1;
					collisions[0].t = 0.0f;
					point_from_line3d(&new_position, &stick_surface_plane.n, -physics->width, &collisions[0].point);
					collisions[0].plane = stick_surface_plane;
					collisions[0].object_index = NONE;
					collisions[0].surface_index = stick_surface_index;
					collisions[0].flags = 0;
					collisions[0].breakable_surface_index = 0;
					collisions[0].material_index = NONE;
					physics->stick_surface_index = stick_surface_index;
				}
			}
		}

		{
			real magnitude_squared = rawdx * rawdx + rawdy * rawdy;

			if (magnitude_squared > _real_epsilon * _real_epsilon)
			{
				real inverse_magnitude = (real)(1.0 / sqrt(magnitude_squared));

				rawdx *= inverse_magnitude;
				rawdy *= inverse_magnitude;
			}
		}

		{
			short ground_collision_index = NONE;
			boolean ground_collision_is_ladder = FALSE;
			boolean ground_collision_is_stuck = FALSE;
			real ground_collision_k = -REAL_MAX;
			real ground_collision_dot_vel = -REAL_MAX;

			if (!TEST_FLAG(physics->in_flags, _biped_physics_in_flying_bit))
			{
				short i;

				for (i = 0; i < collision_count; i++)
				{
					boolean collision_is_ladder = !TEST_FLAG(physics->in_flags, _biped_physics_in_dead_bit) && (climb_anything || TEST_FLAG(collisions[i].flags, _collision_surface_climbable_bit));
					boolean collision_is_stuck = physics->stick_surface_index != NONE && collisions[ground_collision_index].surface_index == physics->stick_surface_index;
					real collision_dot_vel = -dot_product3d(&physics->new_velocity, &collisions[i].plane.n);
					boolean replace = FALSE;

					if (collision_is_ladder && !climb_anything && rawdx * collisions[i].plane.n.i + rawdy * collisions[i].plane.n.j > 0.5f)
					{
						replace = FALSE;
					}
					else if (collision_is_ladder && !ground_collision_is_ladder)
					{
						replace = TRUE;
					}
					else if (collision_is_ladder)
					{
						if (collision_is_stuck)
						{
							replace = TRUE;
						}
						else if (!ground_collision_is_stuck)
						{
							replace = collision_dot_vel > ground_collision_dot_vel;
						}
					}
					else if (!ground_collision_is_ladder)
					{
						replace = collisions[i].plane.n.k > ground_collision_k;
					}

					if (replace)
					{
						ground_collision_index = i;
						ground_collision_is_ladder = collision_is_ladder;
						ground_collision_is_stuck = collision_is_stuck;
						ground_collision_k = collisions[i].plane.n.k;
						ground_collision_dot_vel = collision_dot_vel;
					}

					if (!TEST_FLAG(physics->out_flags, _biped_physics_out_volatile_collision_bit) &&
						(TEST_FLAG(collisions[i].flags, _collision_surface_breakable_bit) ||
						(collisions[i].object_index != NONE && !TEST_FLAG(_object_mask_scenery, object_get_type(collisions[i].object_index)))))
					{
						SET_FLAG(physics->out_flags, _biped_physics_out_volatile_collision_bit, TRUE);
					}
				}
			}

			{
				boolean grounded = FALSE;

				if (ground_collision_index != NONE)
				{
					real_plane3d ground_plane = collisions[ground_collision_index].plane;
					real ground_normal_velocity = -dot_product3d(&velocity, &ground_plane.n);

					if (ground_collision_is_ladder || ground_collision_is_stuck)
					{
						grounded = TRUE;
					}
					else if (ground_collision_k >= physics->minimum_normal_k)
					{
						grounded = TRUE;
						if (TEST_FLAG(physics->in_flags, _biped_physics_in_airborne_bit) && physics->ground_tangential_velocity_max < REAL_MAX)
						{
							real_vector3d tangential_velocity;

							point_from_line3d((real_point3d const *)&velocity, &ground_plane.n, ground_normal_velocity, (real_point3d *)&tangential_velocity);
							if (magnitude_squared3d(&tangential_velocity) > physics->ground_tangential_velocity_max * physics->ground_tangential_velocity_max &&
								ground_normal_velocity / magnitude3d(&velocity) < physics->ground_tangential_angle)
							{
								grounded = FALSE;
							}
						}
					}
				}

				if (grounded)
				{
					SET_FLAG(physics->out_flags, _biped_physics_out_airborne_bit, FALSE);
					physics->ground_plane = collisions[ground_collision_index].plane;
					physics->support_surface_index = collisions[ground_collision_index].surface_index;
					if (physics->support_surface_index != NONE &&
						physics->support_surface_index == physics->stick_surface_index)
					{
						physics->landing_velocity = 0.0f;
					}
					else
					{
						physics->landing_velocity = -dot_product3d(&velocity, &physics->ground_plane.n);
					}
				}
				else
				{
					SET_FLAG(physics->out_flags, _biped_physics_out_airborne_bit, TRUE);
					physics->ground_plane = depths_of_hell;
					physics->support_surface_index = NONE;
					physics->landing_velocity = 0.0f;
				}
			}
		}

		{
			long bumped_object_index = NONE;
			short bumped_object_type;
			real bumped_object_velocity_magnitude_squared;
			short i;

			for (i = 0; i < collision_count; i++)
			{
				if (collisions[i].object_index != NONE)
				{
					struct object_datum *this_object = object_get(collisions[i].object_index);
					real_vector3d object_relative_velocity;
					real magnitude_squared;
					boolean select = FALSE;

					subtract_vectors3d(&this_object->object.translational_velocity, &new_velocity, &object_relative_velocity);
					magnitude_squared = magnitude_squared3d(&object_relative_velocity);
					if (bumped_object_index == NONE)
					{
						select = TRUE;
					}
					else if (bumped_object_type == _object_type_vehicle && this_object->object.type != _object_type_vehicle)
					{
						select = FALSE;
					}
					else if (bumped_object_type != _object_type_vehicle && this_object->object.type == _object_type_vehicle)
					{
						select = TRUE;
					}
					else
					{
						select = magnitude_squared > bumped_object_velocity_magnitude_squared;
					}

					if (select)
					{
						bumped_object_index = collisions[i].object_index;
						bumped_object_type = this_object->object.type;
						bumped_object_velocity_magnitude_squared = magnitude_squared;
					}
				}
			}
			physics->bumped_object_index = bumped_object_index;
		}

		{
			short i;

			physics->elevator_object_index = NONE;
			for (i = 0; i < collision_count; i++)
			{
				long object_index = collisions[i].object_index;

				if (object_index != NONE)
				{
					struct machine_datum *machine = machine_try_and_get(object_index);

					if (machine)
					{
						struct machine_definition *machine_definition = machine_definition_get(machine->definition_index);

						if (TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit) && machine_definition->machine.elevator_node_index != NONE)
						{
							physics->elevator_object_index = object_index;
						}
					}
				}
			}
		}

		{
			real_vector3d velocity_change;

			subtract_vectors3d(&velocity, &new_velocity, &velocity_change);
			physics->new_position = new_position;
			physics->new_velocity = new_velocity;
			physics->collision_velocity = magnitude3d(&velocity_change);
			physics->new_velocity.k -= physics->crouch_velocity;
		}

		if (TEST_FLAG(physics->in_flags, _biped_physics_in_crouched_bit) &&
			TEST_FLAG(physics->in_flags, _biped_physics_in_trying_to_stand_bit) &&
			biped_get(physics->biped_index)->unit.player_index != NONE)
		{
			struct biped_datum *biped = biped_get(physics->biped_index);
			struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

			if (!TEST_FLAG(biped_definition->biped.flags, _biped_definition_physics_pill_centered_at_origin_bit) && !TEST_FLAG(biped_definition->biped.flags, _biped_definition_spherical_bit))
			{
				unsigned long flags = TEST_FLAG(physics->in_flags, _biped_physics_in_dead_bit) ? _biped_collision_dead_flags : _collision_test_for_bipeds_living_flags;
				real_point3d center = physics->new_position;
				real radius = 0.5f * biped_definition->biped.collision_height_standing;
				struct collision_feature_list features;

				center.z += radius;
				if (collision_get_features_in_sphere(flags, &center, radius, 0.0f, biped_definition->biped.collision_radius, physics->biped_index, &features))
				{
					real_vector3d vector;
					struct collision_plane collision;

					scale_vector3d(global_up3d, biped_definition->biped.collision_height_standing - 2.0f * biped_definition->biped.collision_radius, &vector);
					if (collision_features_test_vector(&features, &physics->new_position, &vector, &collision))
					{
						SET_FLAG(physics->out_flags, _biped_physics_out_cannot_stand_bit, TRUE);
					}
				}
			}
		}
	}

	match_assert_valid_real_point3d(THIS_FILE, 3810, &physics->new_position);
	match_assert_valid_real_vector3d(THIS_FILE, 3811, &physics->new_velocity);
}

static void biped_snap_facing(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		real_vector3d new_right;
		real_vector3d new_up;
		real bank_cosine;
		real bank_sine;

		match_assert_valid_real_normal3d(THIS_FILE, 4005, &biped->object.forward);

		cross_product3d(&biped->object.forward, global_up3d, &new_right);
		cross_product3d(&new_right, &biped->object.forward, &new_up);
		if (normalize3d(&new_up) == 0.0f)
		{
			new_up = *global_forward3d;
			new_right = *global_left3d;
		}
		bank_cosine = cosine(biped->biped.bank);
		bank_sine = sine(biped->biped.bank);
		scale_vector3d(&new_up, bank_cosine, &new_up);
		normalize3d(&new_right);
		point_from_line3d((real_point3d const *)&new_up, &new_right, bank_sine, (real_point3d *)&biped->object.up);
		biped_verify_object_vectors(biped_index, "post-bank-snapfacing");
	}
	else if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_can_climb_any_surface_bit) && !TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
	{
		boolean aligned = FALSE;
		real_vector3d rotation_axis;
		real_vector3d new_up;

		if (biped->biped.support_surface_index == NONE)
		{
			new_up = biped->object.up;
			aligned = TRUE;
		}
		else
		{
			new_up = biped->biped.ground_plane.n;
			cross_product3d(&biped->object.up, &new_up, &rotation_axis);
			if (normalize3d(&rotation_axis) == 0.0f)
			{
				if (dot_product3d(&biped->object.up, &new_up) > 0.0f)
				{
					aligned = TRUE;
				}
				else
				{
					rotation_axis = biped->object.forward;
				}
			}
		}

		if (!aligned)
		{
			real_vector3d rotated_up = biped->object.up;
			real_vector3d continuing_rotation_axis;

			rotate_vector_about_axis(&rotated_up, &rotation_axis, sine(DEGREES_TO_RADIANS(10.0f)), cosine(DEGREES_TO_RADIANS(10.0f)));
			cross_product3d(&rotated_up, &new_up, &continuing_rotation_axis);
			if (dot_product3d(&rotation_axis, &continuing_rotation_axis) > 0.0f)
			{
				new_up = rotated_up;
			}
		}

		{
			real_vector3d new_right;
			real_vector3d new_forward;

			cross_product3d(&biped->object.forward, &new_up, &new_right);
			cross_product3d(&new_up, &new_right, &new_forward);
			if (normalize3d(&new_forward) == 0.0f)
			{
				cross_product3d(&new_up, &biped->object.up, &new_right);
				cross_product3d(&new_up, &new_right, &new_forward);
				if (normalize3d(&new_forward) == 0.0f)
				{
					new_up = *global_up3d;
					new_forward = *global_forward3d;
				}
			}
			biped->object.forward = new_forward;
			biped->object.up = new_up;
		}
		biped_verify_object_vectors(biped_index, "post-climb-snapfacing");
	}
	else if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit) && !TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
	{
		real cos_rotation;

		biped_verify_object_vectors(biped_index, "pre-deadplane-snapfacing");
		cos_rotation = dot_product3d(&biped->object.up, &biped->biped.ground_plane.n);
		if (!(fabs(cos_rotation - 1.0f) < _real_epsilon))
		{
			real rotation = (real)acos(cos_rotation);

			if (rotation != 0.0f)
			{
				real_vector3d rotation_axis;

				cross_product3d(&biped->object.up, &biped->biped.ground_plane.n, &rotation_axis);
				if (normalize3d(&rotation_axis) != 0.0f)
				{
					real rotation_cosine = cosine(rotation);
					real rotation_sine = sine(rotation);

					rotate_vector_about_axis(&biped->object.up, &rotation_axis, rotation_sine, rotation_cosine);
					rotate_vector_about_axis(&biped->object.forward, &rotation_axis, rotation_sine, rotation_cosine);
					normalize3d(&biped->object.up);
					normalize3d(&biped->object.forward);
				}
			}
		}
		biped_verify_object_vectors(biped_index, "post-deadplane-snapfacing");
	}
	else
	{
		biped->object.forward.k = 0.0f;
		if (normalize3d(&biped->object.forward) == 0.0f)
		{
			biped->object.forward = *global_forward3d;
		}
		biped->object.up = *global_up3d;
		biped_verify_object_vectors(biped_index, "post-normal-snapfacing");
	}
}

boolean biped_new(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	biped->biped.ground_plane = depths_of_hell;
	biped->biped.jump_recovery_timer = 127;
	biped->biped.support_surface_index = NONE;
	biped->biped.pathfinding_surface_index = NONE;
	object_get_origin(biped_index, &biped->biped.pathfinding_point);
	biped->biped.last_pathfinding_surface_index = NONE;
	biped->biped.last_pathfinding_attempt_time = NONE;
	biped->biped.impact_target_object_index = NONE;

	if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_can_climb_any_surface_bit))
	{
		biped_find_nearby_support_surface(biped_index);
	}

	biped_snap_facing(biped_index);

	biped->biped.elevator_object_index = NONE;
	biped->biped.elevator_ticks = 0;

	return TRUE;
}

void biped_preprocess_node_orientations(
	long biped_index,
	real_orientation *node_orientations)
{
	biped_verify_object_vectors(biped_index, "preprocess-nodes");
}

static void biped_find_nearby_support_surface(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct collision_bsp *collision_bsp = global_collision_bsp_get();
	struct collision_bsp_test_sphere_result sphere_test_result;
	real_point3d center;
	real height;
	real width;

	biped_get_physics_pill(biped_index, &center, &height, &width);

	collision_log_begin_user(THIS_FILE, 3953, _collision_user_bipeds);

	if (collision_bsp_test_sphere(collision_bsp, MAXIMUM_BREAKABLE_SURFACES_PER_MAP, breakable_surface_flags_get(), &center, width + 0.05f, &sphere_test_result))
	{
		long best_surface_index = NONE;
		real best_distance = REAL_MAX;
		real_plane3d best_plane;
		short index;

		for (index = 0; index < sphere_test_result.surface_count; index++)
		{
			struct collision_surface *nearby_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, sphere_test_result.surface_indices[index], struct collision_surface);
			real_plane3d plane;
			real distance;

			{
				real_plane3d *surface_plane = TAG_BLOCK_GET_ELEMENT(&collision_bsp->bsp3d.planes, nearby_surface->plane_designator & LONG_MAX, real_plane3d);

				if (nearby_surface->plane_designator & LONG_MIN)
				{
					plane3d_negate(surface_plane, &plane);
				}
				else
				{
					plane = *surface_plane;
				}
			}
			distance = plane3d_distance_to_point(&plane, &center);
			if (distance < best_distance)
			{
				best_distance = distance;
				best_surface_index = sphere_test_result.surface_indices[index];
				best_plane = plane;
			}
		}

		if (best_surface_index != NONE)
		{
			biped->biped.support_surface_index = best_surface_index;
			biped->biped.ground_plane = best_plane;
			biped->object.up = best_plane.n;
		}
	}

	collision_log_end_user(THIS_FILE, 3988);
}

#ifdef DEBUG
static void biped_verify_object_vectors(
	long biped_index,
	char const *debug_string)
{
	struct biped_datum *biped = biped_get(biped_index);

	if (!valid_real_vector3d_axes2(&biped->object.forward, &biped->object.up))
	{
		struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
		char const *limping_string = TEST_FLAG(biped->biped.flags, _biped_limp_body_physics_active_bit) ? "/limping" : "";
		char const *dead_string = TEST_FLAG(biped->object.damage_flags, _object_dead_bit) ? "/dead" : "";
		char const *type_string = TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit) ? "flying" :
			TEST_FLAG(biped_definition->biped.flags, _biped_definition_uses_player_physics_bit) ? "player-physics" :
			TEST_FLAG(biped_definition->biped.flags, _biped_definition_can_climb_any_surface_bit) ? "climb" : "normal";

		match_vassert(THIS_FILE, 1373, FALSE, csprintf(temporary,
			"biped %s (%s%s%s): %s vector failure: (%f, %f, %f) / (%f, %f, %f)",
			tag_name_strip_path(tag_get_name(biped->definition_index)),
			type_string,
			dead_string,
			limping_string,
			debug_string,
			biped->object.forward.i, biped->object.forward.j, biped->object.forward.k,
			biped->object.up.i, biped->object.up.j, biped->object.up.k));
	}
}
#endif

static void biped_try_to_make_footsteps(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	boolean is_moving = FALSE;
	boolean is_turning = FALSE;

	switch (biped->unit.animation.state)
	{
	case _unit_state_turn_left:
	case _unit_state_turn_right:
		is_turning = TRUE;
		break;

	case _unit_state_move_front:
	case _unit_state_move_back:
	case _unit_state_move_left:
	case _unit_state_move_right:
		if (magnitude_squared3d(&biped->unit.throttle) > 0.25f)
		{
			is_moving = TRUE;
		}
		break;
	}

	if (biped->object.animation.animation_index != NONE)
	{
		struct animation_graph *graph = (struct animation_graph *)tag_get('antr', biped->object.animation.animation_graph_index);
		struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, biped->object.animation.animation_index, struct animation);

		if (is_turning)
		{
			if (biped->object.animation.frame_index == 0)
			{
				biped_make_footstep(biped_index, _material_effect_biped_shuffle, 0);
				biped_make_footstep(biped_index, _material_effect_biped_shuffle, 1);
			}
		}
		else if (is_moving && (animation->private_left_foot_frame_index || animation->private_right_foot_frame_index))
		{
			boolean footstep = FALSE;
			boolean right_foot;

			if (biped->object.animation.frame_index == animation->private_left_foot_frame_index)
			{
				right_foot = FALSE;
				footstep = TRUE;
			}
			else if (biped->object.animation.frame_index == animation->private_right_foot_frame_index)
			{
				right_foot = TRUE;
				footstep = TRUE;
			}

			if (footstep)
			{
				biped_make_footstep(biped_index, biped->unit.animation.base_seat_index == _unit_base_seat_standing ? _material_effect_biped_run : _material_effect_biped_walk, right_foot ? 1 : 0);
			}
		}
	}

	switch (biped->biped.state)
	{
	case _biped_state_idle:
		if (biped->biped.stop_ticks > 0)
		{
			biped->biped.stop_ticks++;
			if (biped->biped.stop_ticks > 3)
			{
				biped_make_footstep(biped_index, _material_effect_biped_shuffle, 0);
				biped_make_footstep(biped_index, _material_effect_biped_shuffle, 1);
				biped->biped.stop_ticks = 0;
			}
		}
		break;

	case _biped_state_moving:
		biped->biped.stop_ticks = 1;
		break;

	default:
		biped->biped.stop_ticks = 0;
		break;
	}
}

void biped_accelerate(
	long biped_index,
	real_vector3d *acceleration)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (!TEST_FLAG(biped_definition->unit.flags, 20))
	{
		biped_verify_object_vectors(biped_index, "pre-accel");

		if (!TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			scale_vector3d(acceleration, 0.5f, acceleration);
		}
		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
		{
			biped_stop_limp_body_physics(biped_index);
		}

		add_vectors3d(&biped->object.translational_velocity, acceleration, &biped->object.translational_velocity);
		SET_FLAG(biped->object.flags, _object_at_rest_bit, FALSE);
		SET_FLAG(biped->biped.flags, _biped_slipping_bit, TRUE);
		SET_FLAG(biped->biped.flags, _biped_airborne_bit, TRUE);

		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit) ||
			(biped_definition->biped.flags & (FLAG(_biped_definition_flying_bit) | FLAG(_biped_definition_can_climb_any_surface_bit))))
		{
			real_vector3d angular_acceleration_axis;

			normalize3d(cross_product3d(global_up3d, acceleration, &angular_acceleration_axis));
			point_from_line3d((real_point3d const *)&biped->object.angular_velocity, &angular_acceleration_axis, real_seed_random(get_global_random_seed_address()) * magnitude3d(acceleration) * (_pi / 2.0f), (real_point3d *)&biped->object.angular_velocity);
		}

		if (biped->object.parent_object_index == NONE)
		{
			real_vector3d new_forward = *acceleration;

			if (normalize3d(&new_forward) > 0.0f)
			{
				biped->object.forward = new_forward;
				biped_snap_facing(biped_index);
				biped_verify_object_vectors(biped_index, "post-accel");
			}
		}
	}
}

boolean biped_update(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

	if (!debug_biped_skip_update)
	{
		static struct profile_section profile_section_biped_update = { "biped_update", NONE, TRUE };
		struct unit_animation_update_data animation;

		profile_enter(profile_section_biped_update);

		biped_verify_object_vectors(biped_index, "pre-update");

		animation.state_desired = _unit_state_idle;
		animation.crouching = FALSE;

		if (biped->object.parent_object_index != NONE)
		{
			struct object_datum *object = object_get(biped->object.parent_object_index);

			if (object->object.type == _object_type_vehicle)
			{
				struct vehicle_datum *vehicle = vehicle_get(biped->object.parent_object_index);

				biped_vehicle_speech(biped_index);

				if (TEST_FLAG(biped->unit.control_flags, 6))
				{
					unit_try_and_exit_seat(biped_index);
				}

				if (rider_ejection && vehicle->object.up.k < 0.0f && TEST_FLAG(vehicle->object.flags, 1))
				{
					unit_exit_seat_end(biped_index);
				}
			}
			else if (object->object.type == _object_type_biped)
			{
				animation.state_desired = TEST_FLAG(object->object.damage_flags, _object_dead_bit) ? _unit_state_feeding : _unit_state_melee_continuous;
			}
		}
		else
		{
			biped_snap_facing(biped_index);

			if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit) ||
				!(biped_definition->biped.flags & (FLAG(_biped_definition_flying_bit) | FLAG(_biped_definition_can_climb_any_surface_bit))))
			{
				biped->unit.desired_facing_vector.k = 0.0f;
				if (normalize3d(&biped->unit.desired_facing_vector) == 0.0f)
				{
					biped->unit.desired_facing_vector = *global_forward3d;
				}
			}

			switch (biped->unit.animation.state)
			{
			case _unit_state_move_front:
			case _unit_state_move_back:
			case _unit_state_move_left:
			case _unit_state_move_right:
				biped->biped.state = _biped_state_moving;
				break;

			case _unit_state_idle:
			case _unit_state_turn_left:
			case _unit_state_turn_right:
				biped->biped.state = _biped_state_idle;
				break;

			default:
				biped->biped.state = _biped_state_unknown;
				break;
			}

			if (magnitude_squared3d(&biped->unit.throttle) < 0.1f * 0.1f)
			{
				biped->unit.throttle = *global_zero_vector3d;
			}

			if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
			{
				if (biped->biped.airborne_ticks < 127)
				{
					biped->biped.airborne_ticks += 1;
				}
			}
			else
			{
				biped->biped.airborne_ticks = 0;
			}

			if (TEST_FLAG(biped->biped.flags, _biped_slipping_bit))
			{
				if (biped->biped.slipping_ticks < 127)
				{
					biped->biped.slipping_ticks += 1;
				}
			}
			else
			{
				biped->biped.slipping_ticks = 0;
			}

			animation.state_desired = _unit_state_idle;
			animation.crouching = TEST_FLAG(biped->unit.control_flags, 0);

			biped_verify_object_vectors(biped_index, "pre-turning");

			if (!TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
			{
				biped_update_turning(biped_index, &animation);
				biped_verify_object_vectors(biped_index, "post-turning");
			}

			biped_update_moving(biped_index, &animation);
			biped_verify_object_vectors(biped_index, "post-moving");

			if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit))
			{
				biped_update_dead(biped_index, &animation);
			}
			else if (TEST_FLAG(biped->biped.flags, _biped_airborne_bit))
			{
				biped_update_airborne(biped_index, &animation);
			}
			else if (biped->biped.landing != NONE)
			{
				biped_update_landing(biped_index, &animation);
			}
			else if (TEST_FLAG(biped->biped.flags, _biped_slipping_bit))
			{
				biped_update_slipping(biped_index, &animation);
			}

			biped_verify_object_vectors(biped_index, "post-dead/air/land/slip");

			if (!biped->biped.player_melee_ticks)
			{
				if (biped->unit.player_index != NONE && TEST_FLAG(biped->unit.control_flags, 7))
				{
					long weapon_index = unit_inventory_get_weapon(biped_index, unit_get(biped_index)->unit.current_weapon_index);

					if (!weapon_prevents_melee_attack(weapon_index) && biped->unit.current_zoom_level == NONE)
					{
						char reduction;

						unit_animation_start_action(biped_index, _unit_action_melee);
						weapon_stop_reload(weapon_index);
						first_person_weapon_message_from_unit(biped_index, _first_person_weapon_message_melee);

						biped->biped.player_melee_ticks = (char)weapon_get_first_person_animation_time(weapon_index, 0, _first_person_animation_melee, NONE);
						biped->biped.player_melee_attack_tick = biped->biped.player_melee_ticks - (char)weapon_get_first_person_animation_time(weapon_index, 1, _first_person_animation_melee, NONE);

						reduction = biped->biped.player_melee_ticks >> 2;
						biped->biped.player_melee_ticks -= reduction;
						biped->biped.player_melee_attack_tick -= reduction;
					}
				}
			}
			else
			{
				if (biped->biped.player_melee_ticks == biped->biped.player_melee_attack_tick)
				{
					unit_cause_player_melee_damage(biped_index);
				}
				biped->biped.player_melee_ticks -= 1;
			}

			biped_try_to_make_footsteps(biped_index);
			biped_falling_danger(biped_index);
			biped_check_discard(biped_index);
		}

		if (unit_update_animation(biped_index, &animation) == 1)
		{
			biped_jump(biped_index);
		}

		if (TEST_FLAG(biped->object.damage_flags, _object_dead_bit) && TEST_FLAG(biped->object.flags, _object_at_rest_bit))
		{
			biped->object.idle_ticks += 1;
		}
		else
		{
			biped->object.idle_ticks = 0;
		}

		biped_verify_object_vectors(biped_index, "post-update");

		profile_exit(profile_section_biped_update);
	}

	return TRUE;
}
