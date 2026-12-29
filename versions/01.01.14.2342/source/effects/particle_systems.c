/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "effects/particle_system_definitions.h"
#include "effects/particle_systems.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "physics/point_physics.h"
#include "physics/point_physics_definitions.h"
#include "render/render.h"
#include "render/render_sprite.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\effects\\particle_systems.c"

enum
{
	MAXIMUM_NUMBER_OF_PARTICLE_SYSTEMS_PER_MAP = 64,
	MAXIMUM_NUMBER_OF_SYSTEM_PARTICLES_PER_MAP = 512,
	MAXIMUM_NUMBER_OF_PARTICLE_SYSTEM_TYPES = 4,
	MAXIMUM_NUMBER_OF_PARTICLE_SYSTEM_MARKERS = 8,
	MAXIMUM_NUMBER_OF_PARTICLES_CREATED_PER_UPDATE = 128
};

enum
{
	NUMBER_OF_PARTICLE_SYSTEM_UPDATE_PHYSICS = 2,
	NUMBER_OF_PARTICLE_SYSTEM_TYPE_CREATION_PHYSICS = 3,
	NUMBER_OF_PARTICLE_SYSTEM_TYPE_UPDATE_PHYSICS = 1
};

/* particle_system_datum.flags */
enum
{
	_particle_system_active_bit = 0,
	_particle_system_initializing_bit
};

enum
{
	_particle_system_complex_sprite_render_mode_rotational = 1
};

enum
{
	_explosion_type_definition_physics_constant_xy_spread = 0,
	_explosion_type_definition_physics_constant_z_spread,
	_explosion_type_definition_physics_constant_intensity
};

enum
{
	_jet_type_definition_physics_constant_velocity = 0,
	_jet_type_definition_physics_constant_spread_fraction,
	_jet_type_definition_physics_constant_rotates_up
};

/* ---------- macros */

#define particle_system_definition_get(index) ((struct particle_system_definition *)tag_get(PARTICLE_SYSTEM_DEFINITION_TAG, index))
#define particle_system_get(index) DATUM_GET(particle_systems, index, struct particle_system_datum)
#define system_particle_get(index) DATUM_GET(system_particles, index, struct system_particle_datum)

/* ---------- types */

struct particle_type
{
	short state_index;
	short transition_state_index;
	real time_left_in_state;
	real state_length;
	struct particle_system_type_state_interpolated_variables variables;
	real creation_fraction;
	boolean states_moving_forward;
	short particle_count;
	long first_particle_index;
};

struct particle_system_datum
{
	short identifier;
	unsigned long flags;
	long definition_index;
	long object_index;
	short attachment_index;
	short function_index;
	real scale;
	struct location location;
	real_point3d position;
	real_vector3d velocity;
	real_argb_color color;
	real_rgb_color lighting;
	boolean grounded;
	struct particle_type types[MAXIMUM_NUMBER_OF_PARTICLE_SYSTEM_TYPES];
};

struct system_particle_datum
{
	short identifier;
	boolean states_moving_forward;
	boolean valid;
	long next_particle_index;
	short state_index;
	short transition_state_index;
	real time_left_in_state;
	real state_length;
	struct location location;
	real_point3d position;
	real_vector3d velocity;
	real_vector3d axis;
	real rotation;
	real animation_frame;
	struct particle_system_type_particle_state_interpolated_randomized_variables variables;
	struct particle_system_type_particle_state_interpolated_randomized_variables next_variables;
};

typedef void (*particle_system_update_proc)(struct particle_system_datum *system, real dtime);
typedef void (*particle_system_particle_creation_proc)(struct particle_system_datum *system, short type_index, struct system_particle_datum *particle, struct object_marker *marker);
typedef void (*particle_system_particle_update_proc)(struct particle_system_datum *system, short type_index, real dtime, struct system_particle_datum *particle);

/* ---------- prototypes */

static boolean particle_system_initialize(long system_index);
static void particle_system_delete(long system_index);
static void particle_system_update(real dtime, long system_index);
static void particle_system_new_particles(struct particle_system_datum *system, short type_index, real dtime);
static void randomize_particle_variables(struct particle_system_type *type_definition, struct particle_system_type_particle_state_interpolated_randomized_variables *variables, short state_index);
static void particle_system_next_type_state_index(struct particle_system_datum *system, struct particle_type *type, struct particle_system_type *type_definition);
static void particle_system_next_particle_state_index(struct system_particle_datum *particle, struct particle_system_type *type_definition);
static void particle_system_render(long system_index);
static void particle_system_update_default(struct particle_system_datum *system, real dtime);
static void particle_system_new_particle_default(struct particle_system_datum *system, short type_index, struct system_particle_datum *particle, struct object_marker *marker);
static void particle_system_update_particle_default(struct particle_system_datum *system, short type_index, real dtime, struct system_particle_datum *particle);
static void particle_system_update_explosion(struct particle_system_datum *system, real dtime);
static void particle_system_new_particle_explosion(struct particle_system_datum *system, short type_index, struct system_particle_datum *particle, struct object_marker *marker);
static void particle_system_new_particle_jet(struct particle_system_datum *system, short type_index, struct system_particle_datum *particle, struct object_marker *marker);

/* ---------- globals */

static particle_system_update_proc const system_update_functions[NUMBER_OF_PARTICLE_SYSTEM_UPDATE_PHYSICS] =
{
	particle_system_update_default,
	particle_system_update_explosion
};

static particle_system_particle_creation_proc const particle_creation_functions[NUMBER_OF_PARTICLE_SYSTEM_TYPE_CREATION_PHYSICS] =
{
	particle_system_new_particle_default,
	particle_system_new_particle_explosion,
	particle_system_new_particle_jet
};

static particle_system_particle_update_proc const particle_update_functions[NUMBER_OF_PARTICLE_SYSTEM_TYPE_UPDATE_PHYSICS] =
{
	particle_system_update_particle_default
};

real const ground_error = 0.05f;
static real const seconds_per_tick = 1.0f / TICKS_PER_SECOND;

struct data_array *particle_systems;
struct data_array *system_particles;

/* ---------- public code */

void particle_systems_initialize(void)
{
	particle_systems = game_state_data_new("particle systems", MAXIMUM_NUMBER_OF_PARTICLE_SYSTEMS_PER_MAP, sizeof(struct particle_system_datum));
	system_particles = game_state_data_new("particle system particles", MAXIMUM_NUMBER_OF_SYSTEM_PARTICLES_PER_MAP, sizeof(struct system_particle_datum));
}

void particle_systems_initialize_for_new_map(void)
{
	data_make_valid(particle_systems);
	data_make_valid(system_particles);
}

void particle_system_orphan(long system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);

	SET_FLAG(system->flags, _particle_system_active_bit, FALSE);
	system->object_index = NONE;
}

static void particle_system_delete(long system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	short type_index;

	for (type_index = 0; type_index < definition->types.count; type_index++)
	{
		struct particle_type *type = &system->types[type_index];
		long particle_index = type->first_particle_index;

		while (particle_index != NONE)
		{
			long next_particle_index = system_particle_get(particle_index)->next_particle_index;

			datum_delete(system_particles, particle_index);
			particle_index = next_particle_index;
		}
	}

	datum_delete(particle_systems, system_index);
}

void particle_systems_dispose(void)
{
}

void particle_systems_disconnect_from_structure_bsp(void)
{
}

void particle_systems_reconnect_to_structure_bsp(void)
{
	long system_index;

	for (system_index = data_next_index(particle_systems, NONE); system_index != NONE; system_index = data_next_index(particle_systems, system_index))
	{
		struct particle_system_datum *system = particle_system_get(system_index);
		struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
		short type_index;

		if (system->object_index != NONE)
		{
			object_get_location(system->object_index, &system->location);
		}
		else
		{
			scenario_location_from_point(&system->location, &system->position);

			if (system->location.cluster_index == NONE)
			{
				particle_system_delete(system_index);
				continue;
			}
		}

		for (type_index = 0; type_index < definition->types.count; type_index++)
		{
			struct particle_type *type = &system->types[type_index];
			long *particle_index_reference = &type->first_particle_index;

			while (*particle_index_reference != NONE)
			{
				struct system_particle_datum *particle = system_particle_get(*particle_index_reference);

				scenario_location_from_point(&particle->location, &particle->position);

				if (particle->location.cluster_index == NONE)
				{
					datum_delete(system_particles, *particle_index_reference);
					*particle_index_reference = particle->next_particle_index;
				}
				else
				{
					particle_index_reference = &particle->next_particle_index;
				}
			}
		}
	}
}

static void particle_system_next_type_state_index(struct particle_system_datum *system, struct particle_type *type, struct particle_system_type *type_definition)
{
	short direction = type->states_moving_forward ? 1 : -1;
	short state_index = type->state_index;

	type->transition_state_index = state_index + direction;

	if (type->transition_state_index < 0 || type->transition_state_index >= type_definition->type_states.count)
	{
		unsigned long flags = type_definition->flags;

		if (TEST_FLAG(flags, _particle_system_type_loop_type_states_bit) && system->object_index != NONE && type_definition->type_states.count > 0)
		{
			if (TEST_FLAG(flags, _particle_system_type_ping_pong_type_states_bit))
			{
				type->transition_state_index = PIN(state_index - direction, 0, type_definition->type_states.count - 1);
				type->states_moving_forward = !type->states_moving_forward;
			}
			else
			{
				type->transition_state_index = 0;
			}
		}
		else
		{
			type->state_index = NONE;
			type->transition_state_index = NONE;
		}
	}
}

static void particle_system_next_particle_state_index(struct system_particle_datum *particle, struct particle_system_type *type_definition)
{
	short direction = particle->states_moving_forward ? 1 : -1;
	short state_index = particle->state_index;

	particle->transition_state_index = state_index + direction;

	if (particle->transition_state_index < 0 || particle->transition_state_index >= type_definition->particle_states.count)
	{
		unsigned long flags = type_definition->flags;

		if (TEST_FLAG(flags, _particle_system_type_loop_particle_states_bit) && type_definition->particle_states.count > 0)
		{
			if (TEST_FLAG(flags, _particle_system_type_ping_pong_particle_states_bit))
			{
				particle->transition_state_index = PIN(state_index - direction, 0, type_definition->particle_states.count - 1);
				particle->states_moving_forward = !particle->states_moving_forward;
			}
			else
			{
				particle->transition_state_index = 0;
			}
		}
		else
		{
			particle->state_index = NONE;
			particle->transition_state_index = NONE;
		}
	}
}

static void particle_system_update_default(struct particle_system_datum *system, real dtime)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);

	if (system->object_index == NONE && definition->system_update_point_physics.index != NONE)
	{
		point_physics_update(0, (struct point_physics_definition const *)tag_get(POINT_PHYSICS_DEFINITION_TAG, definition->system_update_point_physics.index), &system->location, NONE, &system->position, &system->velocity, NULL, NULL, NULL, 1.0f, dtime);
	}
}

static void particle_system_new_particle_default(struct particle_system_datum *system, short type_index, struct system_particle_datum *particle, struct object_marker *marker)
{
	particle->position = marker->matrix.position;
	particle->velocity = system->velocity;
}

static void particle_system_update_particle_default(struct particle_system_datum *system, short type_index, real dtime, struct system_particle_datum *particle)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->types, type_index, struct particle_system_type);
	struct particle_type *type = &system->types[type_index];
	struct particle_system_type_particle_state *state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, particle->state_index, struct particle_system_type_particle_state);
	struct particle_system_type_particle_state_interpolated_variables variables;
	struct point_physics_definition interpolated_physics;
	struct point_physics_definition const *physics;
	unsigned long physics_results;

	if (particle->transition_state_index == NONE)
	{
		variables.radius = state_definition->variables.radius * type->variables.particle_state_multipliers.radius * type_definition->variables.radius;
		physics = (struct point_physics_definition const *)tag_get(POINT_PHYSICS_DEFINITION_TAG, state_definition->point_physics.index);
	}
	else
	{
		struct particle_system_type_particle_state *transition_state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, particle->transition_state_index, struct particle_system_type_particle_state);
		real weight1 = particle->time_left_in_state / particle->state_length;
		real weight2;

		weight1 = PIN(weight1, 0.0f, 1.0f);
		weight2 = 1.0f - weight1;
		variables.radius = (weight1 * state_definition->variables.radius + weight2 * transition_state_definition->variables.radius) * type->variables.particle_state_multipliers.radius * type_definition->variables.radius;
		physics = point_physics_definition_interpolate(
			(struct point_physics_definition const *)tag_get(POINT_PHYSICS_DEFINITION_TAG, state_definition->point_physics.index),
			(struct point_physics_definition const *)tag_get(POINT_PHYSICS_DEFINITION_TAG, transition_state_definition->point_physics.index),
			weight1,
			&interpolated_physics);
	}

	physics_results = point_physics_update(0, physics, &particle->location, NONE, &particle->position, &particle->velocity, NULL, NULL, NULL, variables.radius, dtime);

	if ((TEST_FLAG(physics_results, _point_physics_in_air_bit) && TEST_FLAG(type_definition->flags, _particle_system_type_dies_in_air_bit)) ||
		(TEST_FLAG(physics_results, _point_physics_in_water_bit) && TEST_FLAG(type_definition->flags, _particle_system_type_dies_in_water_bit)) ||
		(TEST_FLAG(physics_results, _point_physics_collided_with_structure_bit) && TEST_FLAG(type_definition->flags, _particle_system_type_dies_on_ground_bit)))
	{
		particle->valid = FALSE;
	}
}

static void particle_system_update_explosion(struct particle_system_datum *system, real dtime)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);

	particle_system_update_default(system, dtime);
}

void particle_systems_dispose_from_old_map(void)
{
	if (particle_systems && particle_systems->valid)
	{
		long system_index;

		for (system_index = data_next_index(particle_systems, NONE); system_index != NONE; system_index = data_next_index(particle_systems, system_index))
		{
			particle_system_delete(system_index);
		}

		data_make_invalid(particle_systems);
		data_make_invalid(system_particles);
	}
}

static void particle_system_new_particles(struct particle_system_datum *system, short type_index, real dtime)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	struct particle_type *type = &system->types[type_index];
	struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->types, type_index, struct particle_system_type);
	boolean initializing = TEST_FLAG(system->flags, _particle_system_initializing_bit);
	struct particle_system_type_state *state_definition = initializing ? NULL : TAG_BLOCK_GET_ELEMENT(&type_definition->type_states, type->state_index, struct particle_system_type_state);
	short desired_count;

	if (initializing)
	{
		if (TEST_FLAG(type_definition->flags, _particle_system_type_initial_count_scales_bit))
		{
			desired_count = (short)(type_definition->initial_particle_count * system->scale + 0.5f);
		}
		else
		{
			desired_count = type_definition->initial_particle_count;
		}
	}
	else
	{
		real creation_count;
		short whole_count;

		creation_count = dtime * type->variables.particle_creation_rate;
		whole_count = (short)creation_count;
		desired_count = type->particle_count + whole_count;
		type->creation_fraction += creation_count - whole_count;

		if (type->creation_fraction > 1.0f)
		{
			type->creation_fraction -= 1.0f;
			desired_count++;
		}
	}

	if (type->particle_count < desired_count)
	{
		struct object_marker markers[MAXIMUM_NUMBER_OF_PARTICLE_SYSTEM_MARKERS];
		short marker_count;

		if (system->object_index != NONE)
		{
			struct object_datum *object = object_get(system->object_index);

			marker_count = object_get_marker_by_name(
				system->object_index,
				TAG_BLOCK_GET_ELEMENT(&object_definition_get(object->definition_index)->object.attachments, system->attachment_index, struct object_attachment_definition)->marker_name,
				markers,
				MAXIMUM_NUMBER_OF_PARTICLE_SYSTEM_MARKERS);
			object_get_location(system->object_index, &system->location);
		}
		else
		{
			markers[0].matrix.position = system->position;
			markers[0].matrix.forward = *global_zero_vector3d;
			marker_count = 1;
		}

		if (system->location.cluster_index != NONE)
		{
			short created_count;

			for (created_count = 0; type->particle_count < desired_count; created_count++)
			{
				long particle_index;
				struct system_particle_datum *particle;
				short creation_function_index;

				if (!marker_count || created_count >= MAXIMUM_NUMBER_OF_PARTICLES_CREATED_PER_UPDATE)
				{
					break;
				}

				particle_index = datum_new(system_particles);

				if (particle_index == NONE)
				{
					break;
				}

				particle = system_particle_get(particle_index);
				creation_function_index = initializing ? type_definition->initial_particle_creation_physics : state_definition->particle_creation_physics;

				match_assert(THIS_FILE, 476, particle);

				particle->valid = TRUE;
				particle->state_index = NONE;
				particle->transition_state_index = NONE;
				particle->states_moving_forward = TRUE;
				particle->animation_frame = -1.0f;
				particle->rotation = real_local_random_range(0.0f, _full_circle);

				match_assert(THIS_FILE, 488, creation_function_index>=0 && creation_function_index<NUMBER_OF_PARTICLE_SYSTEM_TYPE_CREATION_PHYSICS);

				particle_creation_functions[creation_function_index](system, type_index, particle, &markers[seed_random_range(get_global_local_random_seed_address(), 0, marker_count)]);
				scenario_location_from_point(&particle->location, &particle->position);

				if (particle->location.cluster_index != NONE)
				{
					particle->next_particle_index = type->first_particle_index;
					type->particle_count++;
					type->first_particle_index = particle_index;
				}
				else
				{
					datum_delete(system_particles, particle_index);
				}
			}
		}
	}

	if ((real)type->particle_count < type->variables.minimum_particle_count)
	{
		type->time_left_in_state *= 0.3f;
	}
}

static void randomize_particle_variables(struct particle_system_type *type_definition, struct particle_system_type_particle_state_interpolated_randomized_variables *variables, short state_index)
{
	struct particle_system_type_particle_state *state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, state_index, struct particle_system_type_particle_state);
	real weight = real_local_random_range(0.0f, 1.0f);

	variables->animation_rate = real_local_random_range(state_definition->animation_rate_lower_bound, state_definition->animation_rate_upper_bound);
	variables->rotation_rate = real_local_random_range(state_definition->rotation_rate_lower_bound, state_definition->rotation_rate_upper_bound);
	variables->scale = real_local_random_range(state_definition->scale_lower_bound, state_definition->scale_upper_bound);
	variables->color.alpha = real_local_random_range(state_definition->color_lower_bound.alpha, state_definition->color_upper_bound.alpha);
	variables->color.rgb.red = (state_definition->color_upper_bound.rgb.red - state_definition->color_lower_bound.rgb.red) * weight + state_definition->color_lower_bound.rgb.red;
	variables->color.rgb.green = (state_definition->color_upper_bound.rgb.green - state_definition->color_lower_bound.rgb.green) * weight + state_definition->color_lower_bound.rgb.green;
	variables->color.rgb.blue = (state_definition->color_upper_bound.rgb.blue - state_definition->color_lower_bound.rgb.blue) * weight + state_definition->color_lower_bound.rgb.blue;
}

static void particle_system_update(real dtime, long system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);
	struct particle_system_definition *system_definition = particle_system_definition_get(system->definition_index);
	short valid_type_count = 0;
	short type_index;

	if (system->object_index != NONE)
	{
		struct object_datum *object = object_get(system->object_index);

		SET_FLAG(system->flags, _particle_system_active_bit, TEST_FLAG(object->object.flags, _object_connected_to_map_bit) && object_get_function_value(system->object_index, system->function_index, &system->scale));
		object_get_origin(system->object_index, &system->position);
		object_get_velocities(system->object_index, &system->velocity, NULL);
		system->velocity.i *= TICKS_PER_SECOND;
		system->velocity.j *= TICKS_PER_SECOND;
		system->velocity.k *= TICKS_PER_SECOND;
	}

	match_assert(THIS_FILE, 737, system_definition->system_update_physics>=0 && system_definition->system_update_physics<NUMBER_OF_PARTICLE_SYSTEM_UPDATE_PHYSICS);
	system_update_functions[system_definition->system_update_physics](system, dtime);

	for (type_index = 0; type_index < system_definition->types.count; type_index++)
	{
		struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(&system_definition->types, type_index, struct particle_system_type);
		struct particle_type *type = &system->types[type_index];

		if (!TEST_FLAG(type_definition->flags, _particle_system_type_disabled_bit))
		{
			type->time_left_in_state -= dtime;

			while (type->state_index != NONE)
			{
				struct particle_system_type_state *state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->type_states, type->state_index, struct particle_system_type_state);

				if (type->time_left_in_state < 0.0f)
				{
					if (type->transition_state_index == NONE)
					{
						particle_system_next_type_state_index(system, type, type_definition);
						type->state_length = real_local_random_range(state_definition->transition_time_lower_bound, state_definition->transition_time_upper_bound);
						type->time_left_in_state += type->state_length;
					}
					else
					{
						type->state_index = type->transition_state_index;
						type->transition_state_index = NONE;
						state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->type_states, type->state_index, struct particle_system_type_state);
						type->state_length = real_local_random_range(state_definition->duration_lower_bound, state_definition->duration_upper_bound);
						type->time_left_in_state += type->state_length;
					}
				}
				else
				{
					short variable_count = sizeof(type->variables) / sizeof(real);

					if (type->transition_state_index == NONE)
					{
						csmemcpy(&type->variables, &state_definition->variables, sizeof(type->variables));
					}
					else
					{
						real *variable = (real *)&type->variables;
						real const *current_variable = (real const *)&state_definition->variables;
						real const *target_variable = (real const *)&TAG_BLOCK_GET_ELEMENT(&type_definition->type_states, type->transition_state_index, struct particle_system_type_state)->variables;
						real weight1 = type->time_left_in_state / type->state_length;
						real weight2;
						short variable_index;

						weight1 = PIN(weight1, 0.0f, 1.0f);
						weight2 = 1.0f - weight1;

						for (variable_index = 0; variable_index < variable_count; variable_index++)
						{
							*variable = weight1 * *current_variable + weight2 * *target_variable;
							variable++;
							target_variable++;
							current_variable++;
						}
					}

					if (TEST_FLAG(type_definition->flags, _particle_system_type_tint_by_effect_color_bit))
					{
						type->variables.particle_state_randomized_multipliers.color.alpha *= system->color.alpha;
						type->variables.particle_state_randomized_multipliers.color.rgb.red *= system->color.rgb.red;
						type->variables.particle_state_randomized_multipliers.color.rgb.green *= system->color.rgb.green;
						type->variables.particle_state_randomized_multipliers.color.rgb.blue *= system->color.rgb.blue;
					}

					if (TEST_FLAG(type_definition->flags, _particle_system_type_minimum_count_scales_bit))
					{
						type->variables.minimum_particle_count *= system->scale;
					}

					if (TEST_FLAG(type_definition->flags, _particle_system_type_creation_rate_scales_bit))
					{
						type->variables.particle_creation_rate *= system->scale;
					}

					if (TEST_FLAG(type_definition->flags, _particle_system_type_scale_scales_bit))
					{
						type->variables.particle_state_randomized_multipliers.scale *= system->scale;
					}

					if (TEST_FLAG(type_definition->flags, _particle_system_type_animation_rate_scales_bit))
					{
						type->variables.particle_state_randomized_multipliers.animation_rate *= system->scale;
					}

					if (TEST_FLAG(type_definition->flags, _particle_system_type_rotation_rate_scales_bit))
					{
						type->variables.particle_state_randomized_multipliers.rotation_rate *= system->scale;
					}

					break;
				}
			}

			if (type->state_index != NONE)
			{
				struct system_particle_datum *last_particle = NULL;
				short particle_index;

				if (TEST_FLAG(system->flags, _particle_system_active_bit))
				{
					particle_system_new_particles(system, type_index, dtime);
				}

				particle_index = (short)type->first_particle_index;

				while (particle_index != NONE)
				{
					struct system_particle_datum *particle = system_particle_get(particle_index);

					particle->time_left_in_state -= dtime;

					if (particle->state_index == NONE && type_definition->particle_states.count > 0)
					{
						struct particle_system_type_particle_state *particle_state_definition;

						particle->state_index = 0;
						particle_state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, 0, struct particle_system_type_particle_state);
						particle->state_length = particle->time_left_in_state = real_local_random_range(particle_state_definition->duration_lower_bound, particle_state_definition->duration_upper_bound);
						randomize_particle_variables(type_definition, &particle->variables, particle->state_index);
					}

					if (!particle->valid)
					{
						particle->state_index = NONE;
					}

					while (particle->state_index != NONE)
					{
						struct particle_system_type_particle_state *particle_state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, particle->state_index, struct particle_system_type_particle_state);

						if (!(particle->time_left_in_state < 0.0f))
						{
							break;
						}

						if (particle->transition_state_index == NONE)
						{
							particle_system_next_particle_state_index(particle, type_definition);
							particle->state_length = real_local_random_range(particle_state_definition->transition_time_lower_bound, particle_state_definition->transition_time_upper_bound);
							particle->time_left_in_state += particle->state_length;
						}
						else
						{
							particle->state_index = particle->transition_state_index;
							particle->transition_state_index = NONE;
							particle_state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, particle->state_index, struct particle_system_type_particle_state);
							particle->state_length = real_local_random_range(particle_state_definition->duration_lower_bound, particle_state_definition->duration_upper_bound);
							particle->time_left_in_state += particle->state_length;
						}

						if (particle->transition_state_index != NONE)
						{
							randomize_particle_variables(type_definition, &particle->next_variables, particle->transition_state_index);
						}
						else
						{
							particle->variables = particle->next_variables;
						}
					}

					if (particle->state_index == NONE)
					{
						if (last_particle)
						{
							last_particle->next_particle_index = particle->next_particle_index;
						}
						else
						{
							type->first_particle_index = particle->next_particle_index;
						}

						datum_delete(system_particles, particle_index);
						particle_index = (short)particle->next_particle_index;
						type->particle_count--;
					}
					else
					{
						struct particle_system_type_state *type_state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->type_states, type->state_index, struct particle_system_type_state);

						if (particle->transition_state_index == NONE)
						{
							particle->rotation += particle->variables.rotation_rate * type->variables.particle_state_randomized_multipliers.rotation_rate * dtime;
							particle->animation_frame += particle->variables.animation_rate * type->variables.particle_state_randomized_multipliers.animation_rate * dtime;
						}
						else
						{
							struct particle_system_type_particle_state *particle_state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, particle->state_index, struct particle_system_type_particle_state);
							real weight1 = particle->time_left_in_state / particle->state_length;
							real weight2;

							weight1 = PIN(weight1, 0.0f, 1.0f);
							weight2 = 1.0f - weight1;
							particle->rotation += (weight1 * particle->variables.rotation_rate + weight2 * particle->next_variables.rotation_rate) * type->variables.particle_state_randomized_multipliers.rotation_rate * dtime;
							particle->animation_frame += (weight1 * particle->variables.animation_rate + weight2 * particle->next_variables.animation_rate) * type->variables.particle_state_randomized_multipliers.animation_rate * dtime;
						}

						match_assert(THIS_FILE, 943, type_state_definition->particle_update_physics>=0 && type_state_definition->particle_update_physics<NUMBER_OF_PARTICLE_SYSTEM_TYPE_UPDATE_PHYSICS);
						particle_update_functions[type_state_definition->particle_update_physics](system, type_index, dtime, particle);
						last_particle = particle;
						particle_index = (short)particle->next_particle_index;
					}
				}

				valid_type_count++;
			}
		}
	}

	SET_FLAG(system->flags, _particle_system_initializing_bit, FALSE);

	if (!valid_type_count && system->object_index == NONE)
	{
		particle_system_delete(system_index);
	}
}

static void particle_system_render(long system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	short type_index;

	for (type_index = 0; type_index < definition->types.count; type_index++)
	{
		struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->types, type_index, struct particle_system_type);
		struct particle_type *type = &system->types[type_index];

		if (type->state_index != NONE && !TEST_FLAG(type_definition->flags, _particle_system_type_disabled_bit))
		{
			struct build_sprite_data sprite_data;
			short particle_index = (short)type->first_particle_index;

			while (particle_index != NONE)
			{
				struct system_particle_datum *particle = system_particle_get(particle_index);

				if (particle->valid && render_location_visible(&particle->location))
				{
					struct particle_system_type_particle_state *state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, particle->state_index, struct particle_system_type_particle_state);
					struct particle_system_type_particle_state *transition_state_definition;
					real_point3d position;
					real_vector3d axis;
					real weight1;
					real weight2;
					real scale;
					real_argb_color color;
					struct shader_effect *shader = (struct shader_effect *)state_definition->shader;
					struct shader_effect *transition_shader = NULL;
					struct bitmap_group *bitmap_group;
					struct bitmap_group_sequence *sequence;
					short sequence_index;
					short sprite_index;

					matrix4x3_transform_point(&render.frustum.world_to_view, &particle->position, &position);
					matrix4x3_transform_normal(&render.frustum.world_to_view, &particle->axis, &axis);

					if (particle->transition_state_index == NONE)
					{
						transition_state_definition = NULL;
						scale = particle->variables.scale * type->variables.particle_state_randomized_multipliers.scale;
						color.alpha = particle->variables.color.alpha * type->variables.particle_state_randomized_multipliers.color.alpha;
						color.rgb.red = particle->variables.color.rgb.red * type->variables.particle_state_randomized_multipliers.color.rgb.red;
						color.rgb.green = particle->variables.color.rgb.green * type->variables.particle_state_randomized_multipliers.color.rgb.green;
						color.rgb.blue = particle->variables.color.rgb.blue * type->variables.particle_state_randomized_multipliers.color.rgb.blue;
						weight1 = 1.0f;
						weight2 = 0.0f;
					}
					else
					{
						transition_state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->particle_states, particle->transition_state_index, struct particle_system_type_particle_state);
						transition_shader = (struct shader_effect *)transition_state_definition->shader;
						weight1 = particle->time_left_in_state / particle->state_length;
						weight1 = PIN(weight1, 0.0f, 1.0f);
						weight2 = 1.0f - weight1;
						scale = (weight1 * particle->variables.scale + weight2 * particle->next_variables.scale) * type->variables.particle_state_randomized_multipliers.scale;
						color.alpha = (weight1 * particle->variables.color.alpha + weight2 * particle->next_variables.color.alpha) * type->variables.particle_state_randomized_multipliers.color.alpha;
						color.rgb.red = (weight1 * particle->variables.color.rgb.red + weight2 * particle->next_variables.color.rgb.red) * type->variables.particle_state_randomized_multipliers.color.rgb.red;
						color.rgb.green = (weight1 * particle->variables.color.rgb.green + weight2 * particle->next_variables.color.rgb.green) * type->variables.particle_state_randomized_multipliers.color.rgb.green;
						color.rgb.blue = (weight1 * particle->variables.color.rgb.blue + weight2 * particle->next_variables.color.rgb.blue) * type->variables.particle_state_randomized_multipliers.color.rgb.blue;

						if (shader && transition_shader &&
							shader->effect.framebuffer_blend_function == transition_shader->effect.framebuffer_blend_function &&
							*(word *)&shader->effect.unknown_6[0] == *(word *)&transition_shader->effect.unknown_6[0] &&
							state_definition->sequence_index == transition_state_definition->sequence_index)
						{
							weight1 = 1.0f;
							weight2 = 0.0f;
						}
					}

					bitmap_group = bitmap_group_get(state_definition->bitmaps.index);
					sequence_index = state_definition->sequence_index;

					if (type_definition->complex_sprite_render_mode == _particle_system_complex_sprite_render_mode_rotational)
					{
						sequence_index++;
					}

					sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, struct bitmap_group_sequence);

					if (particle->animation_frame == -1.0f)
					{
						particle->animation_frame = seed_random_range(get_global_local_random_seed_address(), 0, (short)sequence->sprites.count);
						sprite_index = (short)particle->animation_frame;
					}
					else
					{
						sprite_index = (short)particle->animation_frame % sequence->sprites.count;

						if (sprite_index < 0)
						{
							sprite_index += (short)sequence->sprites.count;
						}
					}

					if (weight1 > 0.01f)
					{
						real_argb_color lit_color = color;

						if (!shader->effect.framebuffer_blend_function)
						{
							lit_color.rgb.red *= system->lighting.red;
							lit_color.rgb.green *= system->lighting.green;
							lit_color.rgb.blue *= system->lighting.blue;
						}

						build_sprites_begin(&sprite_data, 2, state_definition->bitmaps.index, (struct shader_effect *)state_definition->shader, 0);

						if (type_definition->complex_sprite_render_mode == _particle_system_complex_sprite_render_mode_rotational)
						{
							unsigned long flags = FLAG(0);

							if (TEST_FLAG(type_definition->flags, _particle_system_type_rotational_sprites_animate_sideways_bit))
							{
								SET_FLAG(flags, 1, TRUE);
							}

							build_sprite_rotational(&sprite_data, flags, state_definition->sequence_index, sprite_index, &position, &axis, particle->rotation, scale, &lit_color, weight1);
						}
						else
						{
							build_sprite(&sprite_data, type_definition->sprite_render_mode, state_definition->sequence_index, sprite_index, &position, &axis, particle->rotation, scale, &lit_color, weight1, FLAG(0));
						}

						((struct shader_effect *)sprite_data.shader)->effect.secondary_map_radius = state_definition->variables.radius;
						build_sprites_end(&sprite_data);
					}

					if (weight2 > 0.01f)
					{
						real_argb_color lit_color = color;

						if (!shader->effect.framebuffer_blend_function)
						{
							lit_color.rgb.red *= system->lighting.red;
							lit_color.rgb.green *= system->lighting.green;
							lit_color.rgb.blue *= system->lighting.blue;
						}

						build_sprites_begin(&sprite_data, 2, transition_state_definition->bitmaps.index, transition_shader, 0);
						position.z += 0.001f;

						if (type_definition->complex_sprite_render_mode == _particle_system_complex_sprite_render_mode_rotational)
						{
							unsigned long flags = FLAG(0);

							if (TEST_FLAG(type_definition->flags, _particle_system_type_rotational_sprites_animate_sideways_bit))
							{
								SET_FLAG(flags, 1, TRUE);
							}

							build_sprite_rotational(&sprite_data, flags, transition_state_definition->sequence_index, sprite_index, &position, &axis, particle->rotation, scale, &lit_color, weight2);
						}
						else
						{
							build_sprite(&sprite_data, type_definition->sprite_render_mode, transition_state_definition->sequence_index, sprite_index, &position, &axis, particle->rotation, scale, &lit_color, weight2, FLAG(0));
						}

						((struct shader_effect *)sprite_data.shader)->effect.secondary_map_radius = state_definition->variables.radius;
						build_sprites_end(&sprite_data);
					}
				}

				particle_index = (short)particle->next_particle_index;
			}
		}
	}
}

static void particle_system_new_particle_explosion(struct particle_system_datum *system, short type_index, struct system_particle_datum *particle, struct object_marker *marker)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->types, type_index, struct particle_system_type);
	real xy_spread = *TAG_BLOCK_GET_ELEMENT(&type_definition->physics_constants, _explosion_type_definition_physics_constant_xy_spread, real);
	real z_spread = *TAG_BLOCK_GET_ELEMENT(&type_definition->physics_constants, _explosion_type_definition_physics_constant_z_spread, real);
	real intensity = *TAG_BLOCK_GET_ELEMENT(&type_definition->physics_constants, _explosion_type_definition_physics_constant_intensity, real);

	seed_random_direction3d(get_global_local_random_seed_address(), &particle->velocity);
	particle->velocity.i *= xy_spread;
	particle->velocity.j *= xy_spread;
	particle->velocity.k *= z_spread;

	if (system->grounded)
	{
		particle->velocity.k = (real)fabs(particle->velocity.k);
	}

	particle->position.x = particle->velocity.i + marker->matrix.position.x;
	particle->position.y = particle->velocity.j + marker->matrix.position.y;
	particle->position.z = marker->matrix.position.z + particle->velocity.k;
	particle->axis.i = particle->velocity.i;
	particle->axis.j = particle->velocity.j;
	particle->axis.k = 0.0f;
	particle->velocity.i = intensity * particle->velocity.i + system->velocity.i;
	particle->velocity.j = intensity * particle->velocity.j + system->velocity.j;
	particle->velocity.k = intensity * particle->velocity.k + system->velocity.k;
	rotate_vector_about_axis(&particle->axis, global_up3d, 1.0f, 0.0f);
}

static void particle_system_new_particle_jet(struct particle_system_datum *system, short type_index, struct system_particle_datum *particle, struct object_marker *marker)
{
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->types, type_index, struct particle_system_type);
	real velocity = *TAG_BLOCK_GET_ELEMENT(&type_definition->physics_constants, _jet_type_definition_physics_constant_velocity, real);
	real spread_fraction = *TAG_BLOCK_GET_ELEMENT(&type_definition->physics_constants, _jet_type_definition_physics_constant_spread_fraction, real);
	real rotates_up = *TAG_BLOCK_GET_ELEMENT(&type_definition->physics_constants, _jet_type_definition_physics_constant_rotates_up, real);
	real spread_velocity;
	real forward_velocity;
	real_vector3d spread;

	velocity *= seconds_per_tick;
	spread_velocity = spread_fraction * velocity;
	forward_velocity = (1.0f - spread_fraction) * velocity;
	seed_random_direction3d(get_global_local_random_seed_address(), &spread);
	particle->velocity.i = forward_velocity * marker->matrix.forward.i + spread_velocity * spread.i + system->velocity.i;
	particle->velocity.j = forward_velocity * marker->matrix.forward.j + spread_velocity * spread.j + system->velocity.j;
	particle->velocity.k = forward_velocity * marker->matrix.forward.k + spread_velocity * spread.k + system->velocity.k;
	particle->position = marker->matrix.position;

	if (rotates_up != 0.0f)
	{
		cross_product3d(&particle->velocity, global_up3d, &particle->axis);
	}
	else
	{
		cross_product3d(&marker->matrix.forward, &particle->velocity, &particle->axis);
	}
}

static boolean particle_system_initialize(long system_index)
{
	struct particle_system_datum *system = particle_system_get(system_index);
	struct particle_system_definition *definition = particle_system_definition_get(system->definition_index);
	boolean success = TRUE;
	short type_index;

	scenario_location_from_point(&system->location, &system->position);
	SET_FLAG(system->flags, _particle_system_initializing_bit, TRUE);

	for (type_index = 0; type_index < definition->types.count; type_index++)
	{
		struct particle_type *type = &system->types[type_index];
		struct particle_system_type *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->types, type_index, struct particle_system_type);

		if (type_definition->type_states.count)
		{
			type->state_index = 0;
			type->transition_state_index = NONE;
			type->states_moving_forward = TRUE;
			type->particle_count = 0;
			type->first_particle_index = NONE;

			if (type_definition->type_states.count > 0)
			{
				struct particle_system_type_state *state_definition = TAG_BLOCK_GET_ELEMENT(&type_definition->type_states, 0, struct particle_system_type_state);

				type->state_length = type->time_left_in_state = real_local_random_range(state_definition->duration_lower_bound, state_definition->duration_upper_bound);
			}
		}
		else
		{
			success = FALSE;
		}
	}

	if (success)
	{
		particle_system_update(0.001f, system_index);
	}

	return success;
}

void particle_systems_update(real dtime)
{
	long system_index;

	match_assert(THIS_FILE, 562, particle_systems && particle_systems->valid);

	for (system_index = data_next_index(particle_systems, NONE); system_index != NONE; system_index = data_next_index(particle_systems, system_index))
	{
		particle_system_update(dtime, system_index);
	}
}

void particle_systems_render(void)
{
	if (render_particle_systems_enabled)
	{
		long system_index;

		match_assert(THIS_FILE, 976, particle_systems && particle_systems->valid);

		for (system_index = data_next_index(particle_systems, NONE); system_index != NONE; system_index = data_next_index(particle_systems, system_index))
		{
			struct particle_system_datum *system = particle_system_get(system_index);

			if (system->location.cluster_index != NONE && scenario_location_potentially_visible_local(&system->location))
			{
				particle_system_render(system_index);
			}
		}
	}
}

long particle_system_new_unattached(long definition_index, real_point3d const *position, real_vector3d const *velocity, real_argb_color const *color, real scale)
{
	long system_index = datum_new(particle_systems);

	if (system_index != NONE)
	{
		struct particle_system_datum *system = particle_system_get(system_index);
		real_rgb_color diffuse_color;

		system->definition_index = definition_index;
		system->object_index = NONE;
		system->position = *position;
		system->velocity = *velocity;
		system->color = *color;
		system->scale = scale;
		SET_FLAG(system->flags, _particle_system_active_bit, TRUE);
		light_particle(&system->position, &system->lighting, &diffuse_color, FALSE);

		if (!particle_system_initialize(system_index))
		{
			datum_delete(particle_systems, system_index);
			system_index = NONE;
		}
	}

	return system_index;
}

long particle_system_new_attached(long definition_index, long object_index, short attachment_index)
{
	long system_index = datum_new(particle_systems);

	if (system_index != NONE)
	{
		struct object_marker marker;
		struct particle_system_datum *system = particle_system_get(system_index);
		struct object_datum *object = object_get(object_index);
		struct object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&object_definition_get(object->definition_index)->object.attachments, attachment_index, struct object_attachment_definition);

		system->definition_index = definition_index;
		system->object_index = object_index;
		system->attachment_index = attachment_index;
		system->function_index = attachment->primary_scale_function_reference - 1;

		if (attachment->change_color_reference)
		{
			system->color.rgb = object->object.outgoing_change_colors[attachment->change_color_reference];
			system->color.alpha = 1.0f;
		}
		else
		{
			system->color = *global_real_argb_white;
		}

		object_get_marker_by_name(object_index, attachment->marker_name, &marker, 1);
		system->position = marker.matrix.position;
		object_get_velocities(object_index, &system->velocity, NULL);
		system->velocity.i *= TICKS_PER_SECOND;
		system->velocity.j *= TICKS_PER_SECOND;
		system->velocity.k *= TICKS_PER_SECOND;
		system->lighting = *global_real_rgb_white;
		SET_FLAG(system->flags, _particle_system_active_bit, object_get_function_value(object_index, system->function_index, &system->scale));

		if (!particle_system_initialize(system_index))
		{
			datum_delete(particle_systems, system_index);
			system_index = NONE;
		}
	}

	return system_index;
}
