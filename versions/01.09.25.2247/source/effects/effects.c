/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_utilities.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "effects/decals.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/particle_systems.h"
#include "effects/particles.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\effects\\effects.c"

enum
{
	MAXIMUM_EFFECTS_PER_MAP = 256,
	MAXIMUM_EFFECT_LOCATIONS_PER_MAP = 512,
	MAXIMUM_EFFECT_LOCATIONS = 32,
	MAXIMUM_EFFECT_PARTICLES_PER_EVENT = 32,
	MAXIMUM_EFFECT_OBJECT_MARKERS = 16,
	MAXIMUM_EFFECT_EVENTS_PER_UPDATE = 8,
	MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT = 6
};

/* effect_datum.flags */
enum
{
	_effect_in_duration_bit = 0,
	_effect_loop_bit,
	_effect_stopping_bit,
	_effect_stopped_bit,
	_effect_invisible_bit,
	_effect_delete_on_stop_bit,
	_effect_nonviolent_bit
};

/* effect_location_datum.node_designator */
enum
{
	_effect_location_first_person_bit = 15
};

/* effect_definition.flags */
enum
{
	_effect_deleted_when_inactive_bit = 0,
	_effect_must_be_deterministic_bit
};

/* effect_part_definition.flags */
enum
{
	_effect_part_face_down_bit = 0
};

/* effect_particles_definition.flags */
enum
{
	_effect_particle_attached_bit = 0,
	_effect_particle_random_orientation_bit,
	_effect_particle_tint_from_change_color_bit,
	_effect_particle_tint_interpolate_hsv_bit
};

/* effect_part_definition and effect_particles_definition, a_scales and b_scales */
enum
{
	_effect_velocity_bit = 0,
	_effect_velocity_range_bit,
	_effect_velocity_cone_angle_bit,
	_effect_angular_velocity_bit,
	_effect_angular_velocity_range_bit,
	_effect_particle_count_bit,
	_effect_particle_count_range_bit,
	_effect_particle_distribution_radius_bit,
	_effect_particle_distribution_radius_range_bit,
	_effect_particle_radius_bit,
	_effect_particle_radius_range_bit,
	_effect_particle_tint_bit,

	_effect_part_radius_modifier_bit = 5
};

enum
{
	_effect_camera_mode_independent = 0,
	_effect_camera_mode_first_person_only,
	_effect_camera_mode_third_person_only,
	_effect_camera_mode_first_person_if_possible
};

enum
{
	_effect_environment_any = 0,
	_effect_environment_air_only,
	_effect_environment_water_only,
	_effect_environment_space_only
};

enum
{
	_effect_disposition_violent = 1,
	_effect_disposition_nonviolent
};

enum
{
	_effect_distribution_start = 0,
	_effect_distribution_end,
	_effect_distribution_constant,
	_effect_distribution_buildup,
	_effect_distribution_falloff,
	_effect_distribution_buildup_and_falloff
};

/* ---------- macros */

#define effect_definition_get(index) ((struct effect_definition *)tag_get(EFFECT_DEFINITION_TAG, index))
#define effect_get(index) DATUM_GET(effect_data, index, struct effect_datum)
#define effect_location_get(index) DATUM_GET(effect_location_data, index, struct effect_location_datum)

/* ---------- types */

struct effect_location_datum
{
	short identifier;
	short node_designator;
	long next_instance_location_index;
	real_matrix4x3 matrix;
};

struct effect_datum
{
	short identifier;
	word flags;
	long definition_index;
	short scale_a_function_index;
	short scale_b_function_index;
	short change_color_index;
	struct location location;
	real_rgb_color color;
	real_vector3d velocity;
	struct effect_vector_field impulse_field;
	long object_index;
	long owner_object_index;
	real scale_a;
	real scale_b;
	short local_player_index;
	short event_index;
	real event_time;
	real event_duration;
	real last_event_fraction;
	long location_datum_indices[MAXIMUM_EFFECT_LOCATIONS];
	byte particles_counts[MAXIMUM_EFFECT_PARTICLES_PER_EVENT];
};

struct effect_marker_list
{
	short node_index;
	real_matrix4x3 const *node_matrix;
	short count;
	char const **names;
	real_point3d const *points;
	real_vector3d const *forwards;
};

typedef short (*effect_get_markers_proc)(long object_index, char const *name, struct object_marker *markers, short maximum_marker_count);

/* ---------- prototypes */

static boolean effects_object_is_corpse(long object_index);
static real effect_scale(struct effect_datum const *effect, real value, unsigned long a_scale_flags, unsigned long b_scale_flags, short bit_index);
static unsigned long *effect_get_random_seed(long effect_definition_index);
static real effect_real_random_range(unsigned long *seed, struct effect_datum const *effect, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags, short first_bit_index);
static void effect_random_angular_velocity(unsigned long *seed, struct effect_datum const *effect, real_vector3d *result, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags);
static boolean effect_allowed_by_environment(short environment, struct location const *location, real_point3d const *world_point);
static boolean effect_part_allowed_by_disposition(short part_disposition, boolean effect_is_nonviolent);
static void effect_set_event(long effect_index, short event_index);
static long effect_build_location(struct effect_datum *effect, struct object_marker const *marker, short location_index, boolean first_person_weapon);
static struct effect_location_datum *effect_location_get_next_instance(struct effect_datum const *effect, long *location_datum_index, short camera_mode);
static real_matrix4x3 *effect_get_node_matrix(struct effect_datum const *effect, short node_designator);
static real effect_evaluate_function_integral(short function, real fraction);
static void effect_random_translational_velocity(unsigned long *seed, struct effect_datum const *effect, real_vector3d const *forward, real_vector3d *direction, real_vector3d *velocity, real lower_bound, real upper_bound, real cone_angle, unsigned long a_scale_flags, unsigned long b_scale_flags);
static long effect_allocate(long definition_index, long owner_object_index, boolean deterministic);
static void impulse_effect_initialize(struct effect_datum *effect, real scale_a, real scale_b, real_rgb_color const *color, struct effect_vector_field const *impulse_field);
static void effect_build_locations(struct effect_datum *effect, effect_get_markers_proc get_markers_by_name);
static void effect_generate_particles(struct effect_datum *effect);
static void effect_generate_part(struct effect_datum const *effect, struct effect_part_definition const *part_definition, struct effect_location_datum const *location, real_point3d const *world_point, real_vector3d const *world_forward, real_vector3d const *world_up, real scale);
static void effect_marker_list_get_marker(struct object_marker *marker, struct effect_marker_list const *marker_list, short effect_marker_index);
static void effect_generate_parts(struct effect_datum *effect);
static short effect_marker_list_get_markers_by_name(long object_index, char const *name, struct object_marker *markers, short maximum_marker_count);
static void effect_update(long effect_index, real dt);

/* ---------- globals */

boolean effects_corpse_nonviolent = TRUE;
boolean debug_effects_nonviolent = FALSE;

struct data_array *effect_data;
struct data_array *effect_location_data;

static struct effect_marker_list const *global_effect_marker_list;

/* ---------- public code */

void effects_initialize(void)
{
	effect_data = game_state_data_new("effect", MAXIMUM_EFFECTS_PER_MAP, sizeof(struct effect_datum));
	effect_location_data = game_state_data_new("effect location", MAXIMUM_EFFECT_LOCATIONS_PER_MAP, sizeof(struct effect_location_datum));

	if (!effect_data || !effect_location_data)
	{
		error(_error_immediate, "couldn't allocate effect globals");
	}
}

void effects_initialize_for_new_map(void)
{
	data_make_valid(effect_data);
	data_make_valid(effect_location_data);
}

void effects_dispose_from_old_map(void)
{
	data_make_invalid(effect_data);
	data_make_invalid(effect_location_data);
}

void effects_dispose(void)
{
	if (effect_data)
	{
		effect_data = NULL;
	}

	if (effect_location_data)
	{
		effect_location_data = NULL;
	}
}

static boolean effects_object_is_corpse(long object_index)
{
	boolean corpse = FALSE;
	struct unit_datum *unit = (struct unit_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_biped);

	if (unit && TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		corpse = unit->unit.time_of_death != NONE && unit->unit.time_of_death + TICKS_PER_SECOND < game_time_get();
	}

	return corpse;
}

void effect_delete(long effect_index)
{
	struct effect_datum *effect = (struct effect_datum *)datum_try_and_get(effect_data, effect_index);

	if (effect)
	{
		struct effect_definition *definition = effect_definition_get(effect->definition_index);
		short location_index;

		for (location_index = 0; location_index < definition->locations.count; location_index++)
		{
			long location_datum_index = effect->location_datum_indices[location_index];

			while (location_datum_index != NONE)
			{
				struct effect_location_datum *location = effect_location_get(location_datum_index);

				datum_delete(effect_location_data, location_datum_index);
				location_datum_index = location->next_instance_location_index;
			}
		}

		datum_delete(effect_data, effect_index);
	}
}

void effects_stop_on_first_person_weapon(short local_player_index)
{
	long effect_index;

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_definition *definition = effect_definition_get(effect->definition_index);

		if (effect->local_player_index == local_player_index)
		{
			short location_index;

			for (location_index = 0; location_index < definition->locations.count; location_index++)
			{
				long *location_datum_index = &effect->location_datum_indices[location_index];

				while (*location_datum_index != NONE)
				{
					struct effect_location_datum *location = effect_location_get(*location_datum_index);

					if (location->node_designator != NONE && TEST_FLAG(location->node_designator, _effect_location_first_person_bit))
					{
						datum_delete(effect_location_data, *location_datum_index);
						*location_datum_index = location->next_instance_location_index;
					}
					else
					{
						location_datum_index = &location->next_instance_location_index;
					}
				}
			}

			effect->local_player_index = NONE;
		}
	}
}

void effects_information_get(struct effects_information *information)
{
	long effect_index;

	information->effect_count = effect_data->actual_count;
	information->location_count = effect_location_data->actual_count;
	information->active_effect_count = 0;

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);

		if (!TEST_FLAG(effect->flags, _effect_stopped_bit) && !TEST_FLAG(effect->flags, _effect_invisible_bit))
		{
			information->active_effect_count++;
		}
	}
}

void effects_disconnect_from_structure_bsp(void)
{
}

static real effect_scale(struct effect_datum const *effect, real value, unsigned long a_scale_flags, unsigned long b_scale_flags, short bit_index)
{
	real result = value;

	if (TEST_FLAG(a_scale_flags, bit_index))
	{
		result *= effect->scale_a;
	}

	if (TEST_FLAG(b_scale_flags, bit_index))
	{
		result *= effect->scale_b;
	}

	return result;
}

static unsigned long *effect_get_random_seed(long effect_definition_index)
{
	struct effect_definition *definition = effect_definition_get(effect_definition_index);

	if (TEST_FLAG(definition->flags, _effect_must_be_deterministic_bit))
	{
		return get_global_random_seed_address();
	}
	else
	{
		return get_global_local_random_seed_address();
	}
}

static real effect_real_random_range(unsigned long *seed, struct effect_datum const *effect, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags, short first_bit_index)
{
	real lower = effect_scale(effect, lower_bound, a_scale_flags, b_scale_flags, first_bit_index);
	real range = effect_scale(effect, upper_bound - lower_bound, a_scale_flags, b_scale_flags, (short)(first_bit_index + 1));

	return real_seed_random_range(seed, 0.0f, range) + lower;
}

static void effect_random_angular_velocity(unsigned long *seed, struct effect_datum const *effect, real_vector3d *result, real lower_bound, real upper_bound, unsigned long a_scale_flags, unsigned long b_scale_flags)
{
	real angular_velocity = effect_real_random_range(seed, effect, lower_bound, upper_bound, a_scale_flags, b_scale_flags, _effect_angular_velocity_bit);

	if (angular_velocity != 0.0f)
	{
		seed_random_direction3d(seed, result);
		result->i *= angular_velocity;
		result->j *= angular_velocity;
		result->k *= angular_velocity;
	}
	else
	{
		*result = *global_zero_vector3d;
	}
}

static boolean effect_allowed_by_environment(short environment, struct location const *location, real_point3d const *world_point)
{
	boolean result;

	switch (environment)
	{
	case _effect_environment_any:
		result = TRUE;
		break;
	case _effect_environment_air_only:
		result = !scenario_location_underwater(location, world_point, NULL);
		break;
	case _effect_environment_water_only:
		result = scenario_location_underwater(location, world_point, NULL);
		break;
	case _effect_environment_space_only:
		result = FALSE;
		break;
	default:
		match_halt(THIS_FILE, 888);
		break;
	}

	return result;
}

static boolean effect_part_allowed_by_disposition(short part_disposition, boolean effect_is_nonviolent)
{
	if (effect_is_nonviolent)
	{
		return part_disposition != _effect_disposition_violent;
	}

	return part_disposition != _effect_disposition_nonviolent;
}

static void effect_set_event(long effect_index, short event_index)
{
	struct effect_datum *effect = (struct effect_datum *)datum_try_and_get(effect_data, effect_index);

	if (effect)
	{
		struct effect_definition *definition = effect_definition_get(effect->definition_index);

		if (event_index >= 0 && event_index < definition->events.count)
		{
			struct effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&definition->events, event_index, struct effect_event_definition);

			SET_FLAG(effect->flags, _effect_in_duration_bit, FALSE);
			effect->event_index = event_index;
			effect->event_time = 0.0f;
			effect->event_duration = real_seed_random_range(effect_get_random_seed(effect->definition_index), event->delay_lower_bound, event->delay_upper_bound);
		}
	}
}

static long effect_build_location(struct effect_datum *effect, struct object_marker const *marker, short location_index, boolean first_person_weapon)
{
	long location_datum_index = datum_new(effect_location_data);

	if (location_datum_index != NONE)
	{
		struct effect_location_datum *location = effect_location_get(location_datum_index);

		location->node_designator = marker->node_index == NONE ? NONE : first_person_weapon ? marker->node_index | FLAG(_effect_location_first_person_bit) : marker->node_index & MASK(_effect_location_first_person_bit);
		location->matrix = marker->node_matrix;
		location->next_instance_location_index = effect->location_datum_indices[location_index];
		effect->location_datum_indices[location_index] = location_datum_index;
	}

	return location_datum_index;
}

static struct effect_location_datum *effect_location_get_next_instance(struct effect_datum const *effect, long *location_datum_index, short camera_mode)
{
	struct effect_location_datum *location = NULL;

	match_assert(THIS_FILE, 1766, effect);
	match_assert(THIS_FILE, 1767, location_datum_index);

	if (*location_datum_index != NONE)
	{
		location = effect_location_get(*location_datum_index);
		*location_datum_index = location->next_instance_location_index;

		if (camera_mode == _effect_camera_mode_first_person_only ||
			(camera_mode == _effect_camera_mode_first_person_if_possible && effect->local_player_index != NONE && local_player_count() == 1))
		{
			if (!(location->node_designator != NONE && TEST_FLAG(location->node_designator, _effect_location_first_person_bit)))
			{
				location = effect_location_get_next_instance(effect, location_datum_index, camera_mode);
			}
		}
		else
		{
			if (location->node_designator != NONE && TEST_FLAG(location->node_designator, _effect_location_first_person_bit))
			{
				location = effect_location_get_next_instance(effect, location_datum_index, camera_mode);
			}
		}
	}

	return location;
}

static real_matrix4x3 *effect_get_node_matrix(struct effect_datum const *effect, short node_designator)
{
	if (node_designator != NONE && TEST_FLAG(node_designator, _effect_location_first_person_bit))
	{
		return first_person_weapon_get_node_matrix(effect->local_player_index, (short)(node_designator & MASK(_effect_location_first_person_bit)));
	}
	else
	{
		return object_get_node_matrix(effect->object_index, (short)(node_designator == NONE ? NONE : node_designator & MASK(_effect_location_first_person_bit)));
	}
}

static real effect_evaluate_function_integral(short function, real fraction)
{
	real result;

	if (fraction == -1.0f)
	{
		return 0.0f;
	}

	switch (function)
	{
	case _effect_distribution_start:
		result = 1.0f;
		break;
	case _effect_distribution_end:
		result = fraction < 1.0f ? 0.0f : 1.0f;
		break;
	case _effect_distribution_constant:
		result = fraction;
		break;
	case _effect_distribution_buildup:
		result = fraction * fraction;
		break;
	case _effect_distribution_falloff:
		result = (2.0f - fraction) * fraction;
		break;
	case _effect_distribution_buildup_and_falloff:
		result = (3.0f - (fraction + fraction)) * fraction * fraction;
		break;
	default:
		match_halt(THIS_FILE, 1886);
		result = fraction;
		break;
	}

	return result;
}

void effect_stop(long effect_index, boolean and_delete)
{
	struct effect_datum *effect = (struct effect_datum *)datum_try_and_get(effect_data, effect_index);

	if (effect)
	{
		struct effect_definition *definition = effect_definition_get(effect->definition_index);

		if (TEST_FLAG(effect->flags, _effect_loop_bit))
		{
			SET_FLAG(effect->flags, _effect_delete_on_stop_bit, and_delete);

			if (definition->loop_stop_index >= 0 && definition->loop_stop_index + 1 < definition->events.count)
			{
				effect_set_event(effect_index, (short)(definition->loop_stop_index + 1));
				SET_FLAG(effect->flags, _effect_stopping_bit, TRUE);
			}
			else
			{
				SET_FLAG(effect->flags, _effect_stopped_bit, TRUE);
			}
		}
		else
		{
			effect_delete(effect_index);
		}
	}
}

void effects_reconnect_to_structure_bsp(void)
{
	long effect_index;

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);

		if (effect->object_index == NONE)
		{
			long location_datum_index = effect->location_datum_indices[0];
			struct effect_location_datum *location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent);

			if (location)
			{
				scenario_location_from_point(&effect->location, &location->matrix.position);
			}
			else
			{
				effect_delete(effect_index);
			}
		}
	}
}

boolean dangerous_effects_near_player(void)
{
	long effect_index;

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_definition *definition = effect_definition_get(effect->definition_index);

		if (!TEST_FLAG(effect->flags, _effect_stopped_bit) && definition->runtime_danger_radius != 0.0f)
		{
			struct data_iterator iterator;
			struct player_datum *player;

			data_iterator_new(&iterator, player_data);

			while (player = (struct player_datum *)data_iterator_next(&iterator))
			{
				if (player->unit_index != NONE)
				{
					struct object_datum *object = object_get(player->unit_index);
					long location_datum_index = effect->location_datum_indices[0];
					struct effect_location_datum *location;

					while (location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent))
					{
						real_point3d position;
						real radius;

						if (location->node_designator != NONE)
						{
							matrix4x3_transform_point(effect_get_node_matrix(effect, location->node_designator), &location->matrix.position, &position);
						}
						else
						{
							position = location->matrix.position;
						}

						radius = object->object.bounding_sphere_radius + definition->runtime_danger_radius;

						if (distance_squared3d(&object->object.bounding_sphere_center, &position) <= radius * radius)
						{
							return TRUE;
						}
					}
				}
			}
		}
	}

	return FALSE;
}

static void effect_random_translational_velocity(unsigned long *seed, struct effect_datum const *effect, real_vector3d const *forward, real_vector3d *direction, real_vector3d *velocity, real lower_bound, real upper_bound, real cone_angle, unsigned long a_scale_flags, unsigned long b_scale_flags)
{
	real speed = effect_real_random_range(seed, effect, lower_bound, upper_bound, a_scale_flags, b_scale_flags, _effect_velocity_bit);
	real angle = effect_scale(effect, cone_angle, a_scale_flags, b_scale_flags, _effect_velocity_cone_angle_bit);

	angle = real_seed_random(seed) * angle;
	*direction = *forward;

	if (angle != 0.0f)
	{
		real_vector3d axis;

		rotate_vector_about_axis(direction, seed_random_direction3d(seed, &axis), (real)sin(angle), (real)cos(angle));
	}

	scale_vector3d(direction, speed, velocity);
}

static long effect_allocate(long definition_index, long owner_object_index, boolean deterministic)
{
	long effect_index = NONE;

	if (!game_in_editor() && definition_index != NONE)
	{
		struct effect_definition *definition = effect_definition_get(definition_index);

		if (!deterministic && TEST_FLAG(definition->flags, _effect_must_be_deterministic_bit))
		{
			error(_error_silent, "cannot create objects, lights, or damage from an effect created by particles.");
		}
		else if (definition->events.count > 0)
		{
			effect_index = datum_new(effect_data);

			if (effect_index == NONE && TEST_FLAG(definition->flags, _effect_must_be_deterministic_bit))
			{
				for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
				{
					if (!TEST_FLAG(effect_definition_get(effect_get(effect_index)->definition_index)->flags, _effect_must_be_deterministic_bit))
					{
						datum_delete(effect_data, effect_index);
						effect_index = datum_new(effect_data);
						match_assert(THIS_FILE, 941, effect_index!=NONE);
						break;
					}
				}
			}

			if (effect_index != NONE)
			{
				struct effect_datum *effect = effect_get(effect_index);

				effect->definition_index = definition_index;
				effect->owner_object_index = owner_object_index;
				effect->local_player_index = NONE;
				effect->flags = 0;
				effect_set_event(effect_index, 0);
			}
		}
	}

	return effect_index;
}

static void impulse_effect_initialize(struct effect_datum *effect, real scale_a, real scale_b, real_rgb_color const *color, struct effect_vector_field const *impulse_field)
{
	effect->scale_a = scale_a;
	effect->scale_b = scale_b;

	if (!color)
	{
		color = global_real_rgb_white;
	}

	effect->color = *color;
	match_assert_valid_real_rgb_color(THIS_FILE, 980, &effect->color);

	if (impulse_field)
	{
		effect->impulse_field = *impulse_field;
	}
	else
	{
		effect->impulse_field.translational = NULL;
		effect->impulse_field.angular = NULL;
	}
}

static void effect_build_locations(struct effect_datum *effect, effect_get_markers_proc get_markers_by_name)
{
	struct effect_definition *definition = effect_definition_get(effect->definition_index);
	short location_index;

	for (location_index = 0; location_index < definition->locations.count; location_index++)
	{
		struct effect_location_definition *location_definition = TAG_BLOCK_GET_ELEMENT(&definition->locations, location_index, struct effect_location_definition);
		struct object_marker markers[MAXIMUM_EFFECT_OBJECT_MARKERS];
		short marker_count = get_markers_by_name(effect->object_index, location_definition->marker_name, markers, MAXIMUM_EFFECT_OBJECT_MARKERS);
		short marker_index;

		for (marker_index = 0; marker_index < marker_count; marker_index++)
		{
			if (effect_build_location(effect, &markers[marker_index], location_index, get_markers_by_name == first_person_weapon_get_marker_by_name) == NONE)
			{
				break;
			}
		}
	}
}

static void effect_generate_particles(struct effect_datum *effect)
{
	struct effect_definition *definition = effect_definition_get(effect->definition_index);
	struct effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&definition->events, effect->event_index, struct effect_event_definition);
	real last_event_fraction = effect->last_event_fraction;
	real new_event_fraction = effect->event_duration > 0.0f ? effect->event_time / effect->event_duration : 1.0f;
	short particles_index;

	for (particles_index = 0; particles_index < event->particles.count; particles_index++)
	{
		struct effect_particles_definition *particles = TAG_BLOCK_GET_ELEMENT(&event->particles, particles_index, struct effect_particles_definition);

		if (particles->location_index >= 0 && particles->location_index < definition->locations.count &&
			effect_part_allowed_by_disposition(particles->disposition, TEST_FLAG(effect->flags, _effect_nonviolent_bit)))
		{
			word previous_count = (word)(effect_evaluate_function_integral(particles->distribution_function, last_event_fraction) * effect->particles_counts[particles_index]);
			word new_count = (word)(effect_evaluate_function_integral(particles->distribution_function, new_event_fraction) * effect->particles_counts[particles_index]);
			short count_delta = new_count - previous_count;

			match_assert(THIS_FILE, 1411, count_delta>=0);

			if (count_delta > 0)
			{
				long location_datum_index = effect->location_datum_indices[particles->location_index];
				struct effect_location_datum *location;

				while (location = effect_location_get_next_instance(effect, &location_datum_index, particles->camera_mode))
				{
					long particle_number;

					for (particle_number = 0; particle_number < (word)count_delta; particle_number++)
					{
						struct new_particle_data data;
						real_vector3d random_offset;
						real_vector3d relative_offset;
						real_point3d world_point;
						real_vector3d world_direction;
						real_vector3d world_velocity;
						real distribution_radius = effect_real_random_range(
							get_global_local_random_seed_address(),
							effect,
							particles->distribution_radius_lower_bound,
							particles->distribution_radius_upper_bound,
							particles->a_scales,
							particles->b_scales,
							_effect_particle_distribution_radius_bit);

						local_random_direction3d(&random_offset);
						matrix4x3_transform_vector(&location->matrix, &particles->offset, &relative_offset);
						data.position.x = random_offset.i * distribution_radius + location->matrix.position.x + relative_offset.i;
						data.position.y = random_offset.j * distribution_radius + location->matrix.position.y + relative_offset.j;
						data.position.z = random_offset.k * distribution_radius + location->matrix.position.z + relative_offset.k;
						effect_random_translational_velocity(
							get_global_local_random_seed_address(),
							effect,
							&particles->runtime_direction,
							&data.direction,
							&data.velocity,
							particles->velocity_lower_bound,
							particles->velocity_upper_bound,
							particles->velocity_cone_angle,
							particles->a_scales,
							particles->b_scales);
						matrix4x3_transform_normal(&location->matrix, &data.direction, &data.direction);
						matrix4x3_transform_vector(&location->matrix, &data.velocity, &data.velocity);

						if (location->node_designator != NONE)
						{
							real_matrix4x3 *node_matrix = effect_get_node_matrix(effect, location->node_designator);

							matrix4x3_transform_point(node_matrix, &data.position, &world_point);
							matrix4x3_transform_normal(node_matrix, &data.direction, &world_direction);
							matrix4x3_transform_vector(node_matrix, &data.velocity, &world_velocity);
						}
						else
						{
							world_point = data.position;
							world_direction = data.direction;
							world_velocity = data.velocity;
						}

						if (effect_allowed_by_environment(particles->environment, &effect->location, &world_point))
						{
							real tint_scalar;

							data.definition_index = particles->particle.index;

							if (TEST_FLAG(particles->flags, _effect_particle_attached_bit))
							{
								data.object_index = effect->object_index;
								data.node_index = location->node_designator == NONE ? NONE : location->node_designator & MASK(_effect_location_first_person_bit);
								data.initial_impulse = *global_zero_vector3d;
							}
							else
							{
								if (effect->impulse_field.translational)
								{
									effect->impulse_field.translational(&data.initial_impulse, &world_point, effect->impulse_field.identifier);
								}
								else
								{
									data.initial_impulse = *global_zero_vector3d;
								}

								data.object_index = NONE;
								data.position = world_point;
								data.direction = world_direction;
								data.velocity.i = effect->velocity.i * TICKS_PER_SECOND + world_velocity.i;
								data.velocity.j = effect->velocity.j * TICKS_PER_SECOND + world_velocity.j;
								data.velocity.k = effect->velocity.k * TICKS_PER_SECOND + world_velocity.k;
							}

							data.radius = effect_real_random_range(
								get_global_local_random_seed_address(),
								effect,
								particles->radius_lower_bound,
								particles->radius_upper_bound,
								particles->a_scales,
								particles->b_scales,
								_effect_particle_radius_bit);
							data.angular_velocity = effect_real_random_range(
								get_global_local_random_seed_address(),
								effect,
								particles->angular_velocity_lower_bound,
								particles->angular_velocity_upper_bound,
								particles->a_scales,
								particles->b_scales,
								_effect_angular_velocity_bit);
							data.rotation = TEST_FLAG(particles->flags, _effect_particle_random_orientation_bit) ? real_local_random_range(0.0f, _full_circle) : 0.0f;

							if (TEST_FLAG(particles->a_scales, _effect_particle_tint_bit) || TEST_FLAG(particles->b_scales, _effect_particle_tint_bit))
							{
								tint_scalar = effect_scale(effect, 1.0f, particles->a_scales, particles->b_scales, _effect_particle_tint_bit);
							}
							else
							{
								tint_scalar = real_local_random();
							}

							rgb_colors_interpolate(&data.color.rgb, (particles->flags >> _effect_particle_tint_interpolate_hsv_bit) & MASK(2), &particles->tint_lower_bound.rgb, &particles->tint_upper_bound.rgb, tint_scalar);
							data.color.alpha = (1.0f - tint_scalar) * particles->tint_lower_bound.alpha + tint_scalar * particles->tint_upper_bound.alpha;

							if (TEST_FLAG(particles->flags, _effect_particle_tint_from_change_color_bit))
							{
								data.color.rgb.red *= effect->color.red;
								data.color.rgb.green *= effect->color.green;
								data.color.rgb.blue *= effect->color.blue;
							}

							data.local_player_index = effect->local_player_index;
							data.attached_to_local_player = location->node_designator != NONE && TEST_FLAG(location->node_designator, _effect_location_first_person_bit);
							data.dont_draw_first_person = particles->camera_mode == _effect_camera_mode_third_person_only;
							data.dont_draw_third_person = particles->camera_mode == _effect_camera_mode_first_person_only;
							particle_new(&data);
						}
					}
				}
			}
		}
	}

	effect->last_event_fraction = new_event_fraction;
}

static void effect_generate_part(struct effect_datum const *effect, struct effect_part_definition const *part_definition, struct effect_location_datum const *location, real_point3d const *world_point, real_vector3d const *world_forward, real_vector3d const *world_up, real scale)
{
	switch (part_definition->runtime_tag_reference_base_class_tag)
	{
	case 'ligh':
		light_new_unattached(
			part_definition->reference.index,
			effect->object_index,
			(short)(location->node_designator == NONE ? NONE : location->node_designator & MASK(_effect_location_first_person_bit)),
			&location->matrix.position,
			&location->matrix.forward,
			scale);
		break;
	case 'jpt!':
		{
			struct object_datum *object = object_try_and_get(effect->owner_object_index);
			struct damage_data damage;

			damage_data_new(&damage, part_definition->reference.index);

			if (object)
			{
				damage.owner_player_index = object->object.owner_player_index;
				damage.owner_object_index = effect->owner_object_index;
				damage.owner_team_index = object->object.owner_team_index;
			}

			damage.scale = scale;
			damage.location = effect->location;
			damage.epicenter = *world_point;
			damage.origin = *world_point;
			damage.direction = *world_forward;
			area_of_effect_cause_damage(&damage, NONE);
		}
		break;
	case 'deca':
		{
			real_vector3d direction;
			real_vector3d velocity;
			real radius_modifier;

			effect_random_translational_velocity(
				get_global_local_random_seed_address(),
				effect,
				world_forward,
				&direction,
				&velocity,
				part_definition->velocity_lower_bound,
				part_definition->velocity_upper_bound,
				part_definition->velocity_cone_angle,
				part_definition->a_scales,
				part_definition->b_scales);
			radius_modifier = real_local_random_range(part_definition->radius_modifier_lower_bound, part_definition->radius_modifier_upper_bound);
			decal_new(part_definition->reference.index, world_point, &velocity, radius_modifier, FALSE, NONE, NULL);
		}
		break;
	case 'obje':
		{
			struct object_placement_data data;
			real_vector3d direction;

			object_placement_data_new(&data, part_definition->reference.index, effect->owner_object_index);
			data.position = *world_point;
			data.forward = *world_forward;
			data.up = *world_up;
			effect_random_translational_velocity(
				get_global_random_seed_address(),
				effect,
				world_forward,
				&direction,
				&data.translational_velocity,
				part_definition->velocity_lower_bound,
				part_definition->velocity_upper_bound,
				part_definition->velocity_cone_angle,
				part_definition->a_scales,
				part_definition->b_scales);
			data.translational_velocity.i += effect->velocity.i;
			data.translational_velocity.j += effect->velocity.j;
			data.translational_velocity.k += effect->velocity.k;
			effect_random_angular_velocity(
				get_global_random_seed_address(),
				effect,
				&data.angular_velocity,
				part_definition->angular_velocity_lower_bound,
				part_definition->angular_velocity_upper_bound,
				part_definition->a_scales,
				part_definition->b_scales);
			object_new(&data);
		}
		break;
	default:
		match_vassert(THIS_FILE, 1753, FALSE, csprintf("effect %s has a bad part %s", tag_get_name(effect->definition_index), part_definition->reference.name));
		break;
	case 'snd!':
		if (effect->object_index != NONE)
		{
			object_impulse_sound_new(
				effect->object_index,
				part_definition->reference.index,
				(short)(location->node_designator == NONE ? NONE : location->node_designator & MASK(_effect_location_first_person_bit)),
				&location->matrix.position,
				&location->matrix.forward,
				scale);
		}
		else
		{
			struct sound_location sound_location;

			sound_location.position = *world_point;
			sound_location.forward = *world_forward;
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = effect->location;
			unattached_impulse_sound_new(part_definition->reference.index, &sound_location, scale);
		}
		break;
	case 'pctl':
		{
			real_argb_color color;
			real_vector3d direction;
			real_vector3d velocity;

			color.rgb = effect->color;
			color.alpha = 1.0f;
			effect_random_translational_velocity(
				get_global_local_random_seed_address(),
				effect,
				world_forward,
				&direction,
				&velocity,
				part_definition->velocity_lower_bound,
				part_definition->velocity_upper_bound,
				part_definition->velocity_cone_angle,
				part_definition->a_scales,
				part_definition->b_scales);
			velocity.i += effect->velocity.i;
			velocity.j += effect->velocity.j;
			velocity.k += effect->velocity.k;
			particle_system_new_unattached(part_definition->reference.index, world_point, &velocity, &color, scale);
		}
		break;
	}
}

void effects_start_on_first_person_weapon(short local_player_index, long weapon_index)
{
	long effect_index;

	for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
	{
		struct effect_datum *effect = effect_get(effect_index);
		struct effect_definition *definition = effect_definition_get(effect->definition_index);

		if (effect->object_index == weapon_index)
		{
			match_assert(THIS_FILE, 585, effect->local_player_index==NONE);
			effect->local_player_index = local_player_index;
			effect_build_locations(effect, first_person_weapon_get_marker_by_name);
		}
	}
}

static void effect_marker_list_get_marker(struct object_marker *marker, struct effect_marker_list const *marker_list, short effect_marker_index)
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;

	match_assert(THIS_FILE, 1120, effect_marker_index>=0 && effect_marker_index<marker_list->count);
	match_assert_valid_real_normal3d(THIS_FILE, 1121, &marker_list->forwards[effect_marker_index]);

	marker->node_index = marker_list->node_index;

	if (marker_list->node_matrix)
	{
		matrix4x3_inverse_transform_point(marker_list->node_matrix, &marker_list->points[effect_marker_index], &position);
		matrix4x3_inverse_transform_normal(marker_list->node_matrix, &marker_list->forwards[effect_marker_index], &forward);
	}
	else
	{
		position = marker_list->points[effect_marker_index];
		forward = marker_list->forwards[effect_marker_index];
	}

	match_assert_valid_real_normal3d(THIS_FILE, 1136, &forward);
	perpendicular3d(&forward, &up);
	normalize3d(&up);
	matrix4x3_from_point_and_vectors(&marker->node_matrix, &position, &forward, &up);
}

static void effect_generate_parts(struct effect_datum *effect)
{
	struct effect_definition *definition = effect_definition_get(effect->definition_index);
	struct effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&definition->events, effect->event_index, struct effect_event_definition);
	short part_index;

	for (part_index = 0; part_index < event->parts.count; part_index++)
	{
		struct effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, struct effect_part_definition);

		if (part->location_index >= 0 && part->location_index < definition->locations.count &&
			part->reference.index != NONE &&
			effect_part_allowed_by_disposition(part->disposition, TEST_FLAG(effect->flags, _effect_nonviolent_bit)))
		{
			long location_datum_index = effect->location_datum_indices[part->location_index];
			struct effect_location_datum *location;

			while (location = effect_location_get_next_instance(effect, &location_datum_index, _effect_camera_mode_independent))
			{
				real_point3d position;
				real_vector3d forward;
				real_vector3d up;

				if (location->node_designator != NONE)
				{
					real_matrix4x3 *node_matrix = effect_get_node_matrix(effect, location->node_designator);

					matrix4x3_transform_point(node_matrix, &location->matrix.position, &position);
					matrix4x3_transform_normal(node_matrix, &location->matrix.forward, &forward);
					matrix4x3_transform_normal(node_matrix, &location->matrix.up, &up);
				}
				else
				{
					position = location->matrix.position;
					forward = location->matrix.forward;
					up = location->matrix.up;
				}

				if (TEST_FLAG(part->flags, _effect_part_face_down_bit))
				{
					forward = *global_down3d;
					up = *global_forward3d;
				}

				if (effect_allowed_by_environment(part->environment, &effect->location, &position))
				{
					real scale = effect_scale(effect, 1.0f, part->a_scales, part->b_scales, _effect_part_radius_modifier_bit);

					effect_generate_part(effect, part, location, &position, &forward, &up, scale);
				}
			}
		}
	}
}

static short effect_marker_list_get_markers_by_name(long object_index, char const *name, struct object_marker *markers, short maximum_marker_count)
{
	short marker_count = 0;

	if (global_effect_marker_list->names && csstrlen(name))
	{
		short marker_index;

		for (marker_index = 0; marker_count < maximum_marker_count; marker_index++)
		{
			if (marker_index >= global_effect_marker_list->count)
			{
				break;
			}

			if (!csstrcmp(name, global_effect_marker_list->names[marker_index]))
			{
				effect_marker_list_get_marker(&markers[marker_count++], global_effect_marker_list, marker_index);
			}
		}
	}

	if (!marker_count)
	{
		effect_marker_list_get_marker(&markers[0], global_effect_marker_list, 0);
		marker_count = 1;
	}

	return marker_count;
}

static void effect_update(long effect_index, real dt)
{
	struct effect_datum *effect = effect_get(effect_index);
	struct effect_definition *definition = effect_definition_get(effect->definition_index);
	short event_count;

	if (effect->object_index != NONE)
	{
		struct object_datum *object = object_try_and_get(effect->object_index);

		if (object)
		{
			long parent_index = object_get_ultimate_parent(effect->object_index);
			struct object_datum *parent_object = object_get(parent_index);

			if (TEST_FLAG(parent_object->object.flags, _object_connected_to_map_bit))
			{
				effect->location = parent_object->object.location;
				effect->velocity = parent_object->object.translational_velocity;
			}
			else
			{
				effect->location.cluster_index = NONE;
			}

			if (TEST_FLAG(effect->flags, _effect_loop_bit))
			{
				if (!object_get_function_value(effect->object_index, effect->scale_a_function_index, &effect->scale_a))
				{
					if (TEST_FLAG(definition->flags, _effect_deleted_when_inactive_bit))
					{
						struct object_definition *object_definition = object_definition_get(object->definition_index);
						short attachment_index;

						for (attachment_index = 0; attachment_index < object_definition->object.attachments.count; attachment_index++)
						{
							if (object->object.attachment_indices[attachment_index] == effect_index)
							{
								object->object.attachment_indices[attachment_index] = NONE;
								break;
							}
						}

						effect_delete(effect_index);
						return;
					}
					else if (!TEST_FLAG(effect->flags, _effect_stopped_bit) && !TEST_FLAG(effect->flags, _effect_stopping_bit))
					{
						effect_stop(effect_index, FALSE);
					}
				}
				else if (TEST_FLAG(effect->flags, _effect_stopped_bit))
				{
					if (TEST_FLAG(effect->flags, _effect_delete_on_stop_bit))
					{
						effect_delete(effect_index);
					}
					else
					{
						SET_FLAG(effect->flags, _effect_stopped_bit, FALSE);
						effect_set_event(effect_index, 0);
					}
				}

				object_get_function_value(effect->object_index, effect->scale_b_function_index, &effect->scale_b);

				if (effect->change_color_index != NONE)
				{
					effect->color = object->object.outgoing_change_colors[effect->change_color_index];
					match_assert_valid_real_rgb_color(THIS_FILE, 1227, &effect->color);
				}
			}
		}
		else
		{
			effect_delete(effect_index);
			return;
		}
	}

	{
		boolean visible = FALSE;

		if (effect->location.cluster_index != NONE)
		{
			if (TEST_FLAG(definition->flags, _effect_must_be_deterministic_bit))
			{
				visible = scenario_location_potentially_visible(&effect->location);
			}
			else
			{
				visible = scenario_location_potentially_visible_local(&effect->location);
			}
		}

		if (!visible)
		{
			if (!TEST_FLAG(effect->flags, _effect_invisible_bit))
			{
				if (!TEST_FLAG(effect->flags, _effect_loop_bit))
				{
					effect_delete(effect_index);
					return;
				}

				SET_FLAG(effect->flags, _effect_invisible_bit, TRUE);
			}
		}
		else
		{
			if (TEST_FLAG(effect->flags, _effect_invisible_bit))
			{
				SET_FLAG(effect->flags, _effect_invisible_bit, FALSE);
			}
		}
	}

	for (event_count = 0; dt >= 0.0f && !TEST_FLAG(effect->flags, _effect_stopped_bit) && event_count < MAXIMUM_EFFECT_EVENTS_PER_UPDATE; event_count++)
	{
		real event_time_remaining = effect->event_duration - effect->event_time;
		boolean change_states;

		if (event_time_remaining <= dt)
		{
			change_states = TRUE;
			effect->event_time = effect->event_duration;
			dt -= event_time_remaining;
		}
		else
		{
			change_states = FALSE;
			effect->event_time += dt;
			dt = -1.0f;
		}

		if (TEST_FLAG(effect->flags, _effect_in_duration_bit))
		{
			if (!TEST_FLAG(effect->flags, _effect_invisible_bit))
			{
				effect_generate_particles(effect);
			}

			if (change_states)
			{
				short next_event_index;

				if (TEST_FLAG(effect->flags, _effect_loop_bit) && effect->event_index == definition->loop_stop_index && definition->loop_start_index != NONE)
				{
					next_event_index = definition->loop_start_index;
				}
				else
				{
					next_event_index = effect->event_index + 1;
				}

				while (next_event_index < definition->events.count &&
					real_seed_random(effect_get_random_seed(effect->definition_index)) < TAG_BLOCK_GET_ELEMENT(&definition->events, next_event_index, struct effect_event_definition)->skip_fraction)
				{
					next_event_index++;
				}

				if (next_event_index < definition->events.count)
				{
					effect_set_event(effect_index, next_event_index);
				}
				else
				{
					if (TEST_FLAG(effect->flags, _effect_loop_bit))
					{
						SET_FLAG(effect->flags, _effect_stopped_bit, TRUE);
					}
					else
					{
						effect_delete(effect_index);
					}

					return;
				}
			}
		}
		else if (change_states)
		{
			struct effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&definition->events, effect->event_index, struct effect_event_definition);
			short particles_index;

			SET_FLAG(effect->flags, _effect_in_duration_bit, TRUE);
			effect->event_time = 0.0f;
			effect->last_event_fraction = -1.0f;
			effect->event_duration = real_seed_random_range(effect_get_random_seed(effect->definition_index), event->duration_lower_bound, event->duration_upper_bound);

			for (particles_index = 0; particles_index < event->particles.count; particles_index++)
			{
				struct effect_particles_definition *particles = TAG_BLOCK_GET_ELEMENT(&event->particles, particles_index, struct effect_particles_definition);

				effect->particles_counts[particles_index] = (byte)effect_real_random_range(
					get_global_local_random_seed_address(),
					effect,
					particles->count_lower_bound,
					particles->count_upper_bound,
					particles->a_scales,
					particles->b_scales,
					_effect_particle_count_bit);

				if (effect->particles_counts[particles_index] > MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT)
				{
					effect->particles_counts[particles_index] = (byte)(((real)effect->particles_counts[particles_index] - MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT) / local_player_count() + MAXIMUM_SPLIT_SCREEN_PARTICLE_COUNT);
				}
			}

			if (!TEST_FLAG(effect->flags, _effect_invisible_bit))
			{
				effect_generate_parts(effect);
			}
		}
	}
}

long effect_new_looping(long definition_index, long object_index, short primary_scale_function_index, short secondary_scale_function_index, short change_color_index)
{
	long effect_index;

	match_assert(THIS_FILE, 249, object_index!=NONE);
	effect_index = effect_allocate(definition_index, object_index, TRUE);

	if (effect_index != NONE)
	{
		struct effect_datum *effect = effect_get(effect_index);

		effect->object_index = object_index;
		effect->local_player_index = (short)first_person_weapon_get_local_index(object_index);
		effect->scale_a_function_index = primary_scale_function_index;
		effect->scale_b_function_index = secondary_scale_function_index;
		effect->change_color_index = change_color_index;
		effect->impulse_field.translational = NULL;
		effect->impulse_field.angular = NULL;

		if (effect->change_color_index == NONE)
		{
			effect->color = *global_real_rgb_white;
		}

		SET_FLAG(effect->flags, _effect_loop_bit, TRUE);
		csmemset(effect->location_datum_indices, NONE, sizeof(effect->location_datum_indices));
		effect_build_locations(effect, object_get_marker_by_name);

		if (effect->local_player_index != NONE)
		{
			effect_build_locations(effect, first_person_weapon_get_marker_by_name);
		}

		effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

long effect_new_from_object(long definition_index, long owner_object_index, long object_index, short force_local_player_index, real scale_a, real scale_b, real_rgb_color const *color, struct effect_vector_field const *impulse_field)
{
	long effect_index;

	match_assert(THIS_FILE, 305, object_index!=NONE);
	match_vassert(THIS_FILE, 306, scale_a>=0.0f && scale_a<=1.0f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert(THIS_FILE, 307, scale_b>=0.0f && scale_b<=1.0f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));
	effect_index = effect_allocate(definition_index, owner_object_index, TRUE);

	if (effect_index != NONE)
	{
		struct effect_datum *effect = effect_get(effect_index);

		impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);
		effect->object_index = object_index;
		effect->local_player_index = (short)first_person_weapon_get_local_index(object_index);

		if (effects_corpse_nonviolent && effects_object_is_corpse(effect->object_index))
		{
			SET_FLAG(effect->flags, _effect_nonviolent_bit, TRUE);
		}

#ifdef DEBUG
		if (debug_effects_nonviolent)
		{
			struct object_datum *object = object_try_and_get(object_index);

			error(_error_silent, "created %sviolent %s on %s", TEST_FLAG(effect->flags, _effect_nonviolent_bit) ? "non" : "", tag_name_strip_path(tag_get_name(definition_index)), !object ? "<none>" : tag_name_strip_path(tag_get_name(object->definition_index)));
		}
#endif

		csmemset(effect->location_datum_indices, NONE, sizeof(effect->location_datum_indices));
		effect_build_locations(effect, object_get_marker_by_name);

		if (effect->local_player_index != NONE)
		{
			effect_build_locations(effect, first_person_weapon_get_marker_by_name);
		}

		if (force_local_player_index != NONE)
		{
			effect->local_player_index = force_local_player_index;
		}

		effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

long effect_new_attached_from_markers(long definition_index, long owner_object_index, long object_index, short node_index, short marker_count, char const **marker_names, real_point3d const *marker_points, real_vector3d const *marker_forwards, real scale_a, real scale_b, real_rgb_color const *color, struct effect_vector_field const *impulse_field)
{
	long effect_index;

	match_assert(THIS_FILE, 375, object_index!=NONE);
	match_assert(THIS_FILE, 377, marker_count>0);
	match_assert(THIS_FILE, 379, marker_points);
	match_assert(THIS_FILE, 380, marker_forwards);
	match_vassert(THIS_FILE, 381, scale_a>=0.0f && scale_a<=1.0f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert(THIS_FILE, 382, scale_b>=0.0f && scale_b<=1.0f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));
	effect_index = effect_allocate(definition_index, owner_object_index, TRUE);

	if (effect_index != NONE)
	{
		struct effect_marker_list marker_list;
		struct effect_datum *effect = effect_get(effect_index);

		impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);
		effect->object_index = object_index;

		if (effects_corpse_nonviolent && effects_object_is_corpse(effect->object_index))
		{
			SET_FLAG(effect->flags, _effect_nonviolent_bit, TRUE);
		}

#ifdef DEBUG
		if (debug_effects_nonviolent)
		{
			struct object_datum *object = object_try_and_get(object_index);

			error(_error_silent, "created %sviolent %s on %s", TEST_FLAG(effect->flags, _effect_nonviolent_bit) ? "non" : "", tag_name_strip_path(tag_get_name(definition_index)), !object ? "<none>" : tag_name_strip_path(tag_get_name(object->definition_index)));
		}
#endif

		marker_list.count = marker_count;
		marker_list.names = marker_names;
		marker_list.points = marker_points;
		marker_list.forwards = marker_forwards;
		marker_list.node_index = node_index == NONE ? 0 : node_index;
		marker_list.node_matrix = object_get_node_matrix(object_index, marker_list.node_index);
		global_effect_marker_list = &marker_list;
		csmemset(effect->location_datum_indices, NONE, sizeof(effect->location_datum_indices));
		effect_build_locations(effect, effect_marker_list_get_markers_by_name);
		effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

long effect_new_unattached_from_markers(long definition_index, long owner_object_index, real_vector3d const *translational_velocity, short marker_count, char const **marker_names, real_point3d const *marker_points, real_vector3d const *marker_forwards, real scale_a, real scale_b, real_rgb_color const *color, struct effect_vector_field const *impulse_field, boolean deterministic)
{
	long effect_index;

	match_assert(THIS_FILE, 448, !translational_velocity || valid_real_vector3d(translational_velocity));
	match_assert(THIS_FILE, 449, marker_count>0);
	match_assert(THIS_FILE, 451, marker_points);
	match_assert(THIS_FILE, 452, marker_forwards);
	match_vassert(THIS_FILE, 453, scale_a>=0.0f && scale_a<=1.0f, csprintf(temporary, "scale_a %f not in [0,1]", scale_a));
	match_vassert(THIS_FILE, 454, scale_b>=0.0f && scale_b<=1.0f, csprintf(temporary, "scale_b %f not in [0,1]", scale_b));
	effect_index = effect_allocate(definition_index, owner_object_index, deterministic);

	if (effect_index != NONE)
	{
		struct effect_marker_list marker_list;
		struct effect_datum *effect = effect_get(effect_index);

		impulse_effect_initialize(effect, scale_a, scale_b, color, impulse_field);
		effect->object_index = NONE;
		marker_list.count = marker_count;
		marker_list.names = marker_names;
		marker_list.points = marker_points;
		marker_list.forwards = marker_forwards;
		marker_list.node_index = NONE;
		marker_list.node_matrix = NULL;
		scenario_location_from_point(&effect->location, marker_points);
		effect->velocity = translational_velocity ? *translational_velocity : *global_zero_vector3d;
		global_effect_marker_list = &marker_list;
		csmemset(effect->location_datum_indices, NONE, sizeof(effect->location_datum_indices));
		effect_build_locations(effect, effect_marker_list_get_markers_by_name);
		effect_update(effect_index, 0.0f);
	}

	return effect_index;
}

void effects_update(real dt)
{
	profile_function_enter(effects_update);

	{
		long effect_index;

		for (effect_index = data_next_index(effect_data, NONE); effect_index != NONE; effect_index = data_next_index(effect_data, effect_index))
		{
			effect_update(effect_index, dt);
		}
	}

	profile_function_exit(effects_update);
}
