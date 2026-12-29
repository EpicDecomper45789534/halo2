/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "cseries/errors.h"
#include "effects/weather_particle_system_definitions.h"
#include "effects/weather_particle_systems.h"
#include "game/players.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/point_physics.h"
#include "physics/point_physics_definitions.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_sprite.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\effects\\weather_particle_systems.c"

enum
{
	MAXIMUM_WEATHER_PARTICLES = 512,
	MAXIMUM_NUMBER_OF_WEATHER_PARTICLE_TYPES = 8,
	MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_POLYHEDRA = 8,
	MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_PARTICLE_BOXES = 26,
	NUMBER_OF_WEATHER_CLIPPING_PLANES = 5
};

/* ---------- macros */

#define weather_particle_system_definition_get(index) ((struct weather_particle_system_definition *)tag_get(WEATHER_PARTICLE_SYSTEM_DEFINITION_TAG, index))
#define weather_particle_get(index) DATUM_GET(weather_particle_data, index, struct weather_particle_datum)

/* ---------- types */

struct weather_particle_datum
{
	short identifier;
	real_point3d position;
	real_vector3d velocity;
	real_vector3d acceleration;
	short sequence_index;
	real animation_time;
	real rotation;
	real_argb_color color;
	real radius;
	real rotation_rate;
	real animation_rate;
	long next_particle_index;
};

struct weather_particle_system_type
{
	real count_per_unit_volume;
	real box_width;
	short particle_count;
	long first_particle_index;
};

struct weather_particle_system
{
	long definition_index;
	real time;
	real time_delta;
	real intensity;
	struct location location;
	short weather_palette_index;
	boolean underwater;
	struct weather_particle_system_type types[MAXIMUM_NUMBER_OF_WEATHER_PARTICLE_TYPES];
};

/* ---------- prototypes */

static struct weather_particle_system *weather_particle_system_get(short local_player_index);
static struct weather_particle_system_type *weather_particle_system_get_type(struct weather_particle_system *system, short type_index);
static void weather_particle_system_type_delete_particle(struct weather_particle_system_type *system_type);
static void weather_particle_system_wrap_point(real_point3d const *point, real width, real_point3d *result);
static long weather_particle_system_new_particle(short local_player_index, short type_index);
static void weather_particle_system_box_offset_from_point3d(real_point3d const *point, real width, real_point3d *result);
static void weather_particle_update_physics(short local_player_index, short type_index, short particle_index);
static void weather_particle_system_build_clipping_planes(real_plane3d *planes, real width);
static void weather_particle_system_transform_clip_planes_to_box(real_plane3d const *planes, real_point3d const *origin, real *distances);
static short weather_polyhedra_find(short *polyhedron_indices, real radius);
static void weather_particle_system_update_particle_count(short local_player_index, short type_index, real intensity);
static void weather_particle_system_update(short local_player_index);
static void weather_particle_system_render(short local_player_index);

/* ---------- globals */

boolean weather = TRUE;

static short weather_particle_system_count;
static struct weather_particle_system weather_particle_systems[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];

struct data_array *weather_particle_data;

/* ---------- public code */

static struct weather_particle_system *weather_particle_system_get(short local_player_index)
{
	match_assert(THIS_FILE, 91, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	return &weather_particle_systems[local_player_index];
}

static struct weather_particle_system_type *weather_particle_system_get_type(struct weather_particle_system *system, short type_index)
{
	struct weather_particle_system_definition *definition = weather_particle_system_definition_get(system->definition_index);

	match_assert(THIS_FILE, 102, type_index>=0 && type_index<definition->particle_types.count);

	return &system->types[type_index];
}

void weather_particle_systems_initialize(void)
{
	weather_particle_data = data_new("weather particles", MAXIMUM_WEATHER_PARTICLES, sizeof(struct weather_particle_datum));

	if (!weather_particle_data)
	{
		error(_error_immediate, "couldn't allocate weather particle system globals.");
	}
}

void weather_particle_systems_initialize_for_new_map(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		weather_particle_system_get(local_player_index)->definition_index = NONE;
	}

	weather_particle_system_count = 0;
	data_make_valid(weather_particle_data);
}

void weather_particle_systems_dispose_from_old_map(void)
{
	if (weather_particle_data->valid)
	{
		data_make_invalid(weather_particle_data);
	}
}

void weather_particle_systems_dispose(void)
{
	if (weather_particle_data)
	{
		data_dispose(weather_particle_data);
		weather_particle_data = NULL;
	}
}

static void weather_particle_system_type_delete_particle(struct weather_particle_system_type *system_type)
{
	struct weather_particle_datum *particle = weather_particle_get(system_type->first_particle_index);
	long next_particle_index = particle->next_particle_index;

	datum_delete(weather_particle_data, system_type->first_particle_index);
	system_type->particle_count--;
	system_type->first_particle_index = next_particle_index;
}

static void weather_particle_system_wrap_point(real_point3d const *point, real width, real_point3d *result)
{
	result->x = (real)fmod(point->x, width) + (point->x < 0.0f ? width : 0.0f);
	result->y = (real)fmod(point->y, width) + (point->y < 0.0f ? width : 0.0f);
	result->z = (real)fmod(point->z, width) + (point->z < 0.0f ? width : 0.0f);
}

void weather_particle_system_new(short local_player_index, long definition_index, real intensity)
{
	struct weather_particle_system *system = weather_particle_system_get(local_player_index);
	struct weather_particle_system_definition *definition = weather_particle_system_definition_get(definition_index);
	short type_index;

	match_assert(THIS_FILE, 177, system->definition_index==NONE);

	system->intensity = intensity;
	system->definition_index = definition_index;
	system->time = 0.0f;
	system->time_delta = 0.0f;
	weather_particle_system_count++;

	for (type_index = 0; type_index < definition->particle_types.count; type_index++)
	{
		struct weather_particle_system_type *system_type = weather_particle_system_get_type(system, type_index);
		struct weather_particle_type_definition *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->particle_types, type_index, struct weather_particle_type_definition);

		system_type->first_particle_index = NONE;
		system_type->particle_count = 0;
		system_type->count_per_unit_volume = real_local_random_range(type_definition->particle_count_lower_bound, type_definition->particle_count_upper_bound);
		system_type->box_width = type_definition->distance_fadeout_end;
	}
}

void weather_particle_system_delete(short local_player_index)
{
	struct weather_particle_system *system = weather_particle_system_get(local_player_index);
	struct weather_particle_system_definition *definition = weather_particle_system_definition_get(system->definition_index);
	short type_index;

	for (type_index = 0; type_index < definition->particle_types.count; type_index++)
	{
		struct weather_particle_system_type *system_type = weather_particle_system_get_type(system, type_index);

		while (system_type->first_particle_index != NONE)
		{
			weather_particle_system_type_delete_particle(system_type);
		}
	}

	weather_particle_system_count--;
	system->definition_index = NONE;
}

static long weather_particle_system_new_particle(short local_player_index, short type_index)
{
	long particle_index = datum_new(weather_particle_data);

	if (particle_index != NONE)
	{
		struct weather_particle_system *system = weather_particle_system_get(local_player_index);
		struct weather_particle_system_definition *definition = weather_particle_system_definition_get(system->definition_index);
		struct weather_particle_system_type *system_type = weather_particle_system_get_type(system, type_index);
		struct weather_particle_type_definition *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->particle_types, type_index, struct weather_particle_type_definition);
		struct weather_particle_datum *particle = weather_particle_get(particle_index);
		struct bitmap_group *bitmap_group = bitmap_group_get(type_definition->bitmap.index);
		real acceleration;

		particle->position.x = real_local_random_range(0.0f, system_type->box_width);
		particle->position.y = real_local_random_range(0.0f, system_type->box_width);
		particle->position.z = real_local_random_range(0.0f, system_type->box_width);
particle->velocity.i = particle->velocity.j = particle->velocity.k = 0.0f;
		seed_random_direction3d(get_global_local_random_seed_address(), &particle->acceleration);
		acceleration = real_local_random_range(type_definition->acceleration_lower_bound, type_definition->acceleration_upper_bound);
		scale_vector3d(&particle->acceleration, acceleration, &particle->acceleration);
		particle->radius = real_local_random_range(type_definition->radius_lower_bound, type_definition->radius_upper_bound);
		particle->animation_rate = real_local_random_range(type_definition->animation_rate_lower_bound, type_definition->animation_rate_upper_bound);
		particle->rotation_rate = real_local_random_range(type_definition->rotation_rate_lower_bound, type_definition->rotation_rate_upper_bound);
		if (TEST_FLAG(type_definition->flags, _weather_particle_type_random_rotation_bit))
		{
			particle->rotation = real_local_random_range(0.0f, _full_circle);
		}
		else
		{
			particle->rotation = 0.0f;
		}
		particle->sequence_index = seed_random_range(get_global_local_random_seed_address(), 0, (short)bitmap_group->sequences.count);
		particle->animation_time = real_local_random_range(0.0f, (real)TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, particle->sequence_index, struct bitmap_group_sequence)->sprites.count);
		{
			real tint = real_local_random();

			rgb_colors_interpolate(&particle->color.rgb, type_definition->flags, &type_definition->color_lower_bound.rgb, &type_definition->color_upper_bound.rgb, tint);
		}
		particle->color.alpha = real_local_random_range(type_definition->color_lower_bound.alpha, type_definition->color_upper_bound.alpha);
		particle->next_particle_index = system_type->first_particle_index;
		system_type->particle_count++;
		system_type->first_particle_index = particle_index;
	}

	return particle_index;
}

static void weather_particle_system_box_offset_from_point3d(real_point3d const *point, real width, real_point3d *result)
{
	weather_particle_system_wrap_point(point, width, result);
	result->x = point->x - result->x;
	result->y = point->y - result->y;
	result->z = point->z - result->z;
}

static void weather_particle_update_physics(short local_player_index, short type_index, short particle_index)
{
	struct weather_particle_system *system = weather_particle_system_get(local_player_index);
	struct weather_particle_system_definition *definition = weather_particle_system_definition_get(system->definition_index);
	struct weather_particle_system_type *system_type = weather_particle_system_get_type(system, type_index);
	struct weather_particle_type_definition *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->particle_types, type_index, struct weather_particle_type_definition);
	struct weather_particle_datum *particle = weather_particle_get(particle_index);
	unsigned long seed;
	real_vector3d jitter;
	long flags;

	if (type_definition->acceleration_lower_bound != 0.0f || type_definition->acceleration_upper_bound != 0.0f)
	{
		real magnitude = normalize3d(&particle->acceleration);
		real remaining = 1.0f - type_definition->acceleration_turning_rate;
		real_vector3d direction;

		magnitude += real_local_random_range(-type_definition->acceleration_magnitude_rate, type_definition->acceleration_magnitude_rate);
		magnitude = PIN(magnitude, type_definition->acceleration_lower_bound, type_definition->acceleration_upper_bound);
		seed_random_direction3d(get_global_local_random_seed_address(), &direction);
		particle->acceleration.i = direction.i * type_definition->acceleration_turning_rate + remaining * particle->acceleration.i;
		particle->acceleration.j = direction.j * type_definition->acceleration_turning_rate + remaining * particle->acceleration.j;
		particle->acceleration.k = direction.k * type_definition->acceleration_turning_rate + remaining * particle->acceleration.k;
		scale_vector3d(&particle->acceleration, magnitude, &particle->acceleration);
		point_from_line3d((real_point3d *)&particle->velocity, &particle->acceleration, system->time_delta, (real_point3d *)&particle->velocity);
	}

	flags = system->underwater ? 7 : 5;
	seed = particle_index;
	point_physics_update(
		flags,
		(struct point_physics_definition const *)tag_get(POINT_PHYSICS_DEFINITION_TAG, type_definition->physics.index),
		&system->location,
		system->weather_palette_index,
		&particle->position,
		&particle->velocity,
		NULL,
		NULL,
		NULL,
		particle->radius,
		system->time_delta);

	point_from_line3d(&particle->position, seed_random_direction3d(&seed, &jitter), 0.001f, &particle->position);
	weather_particle_system_wrap_point(&particle->position, system_type->box_width, &particle->position);
}

static void weather_particle_system_build_clipping_planes(real_plane3d *planes, real width)
{
	real_point3d point;

	point_from_line3d(&render.camera.position, &render.camera.forward, width, &point);
	planes[4].n = render.camera.forward;
	planes[4].d = dot_product3d(&planes[4].n, (real_vector3d *)&point);
	planes[0] = render.frustum.world_planes[0];
	planes[1] = render.frustum.world_planes[1];
	planes[2] = render.frustum.world_planes[2];
	planes[3] = render.frustum.world_planes[3];
}

static void weather_particle_system_transform_clip_planes_to_box(real_plane3d const *planes, real_point3d const *origin, real *distances)
{
	short plane_index;

	for (plane_index = 0; plane_index < NUMBER_OF_WEATHER_CLIPPING_PLANES; plane_index++)
	{
		distances[plane_index] = dot_product3d(&planes[plane_index].n, (real_vector3d const *)origin);
	}
}

static short weather_polyhedra_find(short *polyhedron_indices, real radius)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	short polyhedron_count = 0;
	short polyhedron_index;

	for (polyhedron_index = 0; polyhedron_index < structure_bsp->weather_polyhedra.count; polyhedron_index++)
	{
		struct structure_weather_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&structure_bsp->weather_polyhedra, polyhedron_index, struct structure_weather_polyhedron);
		real_vector3d offset;
		real distance;

		vector_from_points3d(&render.camera.position, &polyhedron->bounding_sphere_center, &offset);
		distance = radius + polyhedron->bounding_sphere_radius;

		if (magnitude_squared3d(&offset) < distance * distance)
		{
			if (polyhedron_count < MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_POLYHEDRA)
			{
				polyhedron_indices[polyhedron_count++] = polyhedron_index;
			}
			else
			{
				error(_error_silent, "too many weather polyhedra visible.");
			}
		}
	}

	return polyhedron_count;
}

static void weather_particle_system_update_particle_count(short local_player_index, short type_index, real intensity)
{
	struct weather_particle_system *system = weather_particle_system_get(local_player_index);
	struct weather_particle_system_definition *definition = weather_particle_system_definition_get(system->definition_index);
	struct weather_particle_system_type *system_type = weather_particle_system_get_type(system, type_index);
	long desired_count = (long)(system_type->box_width * system_type->count_per_unit_volume * system_type->box_width * intensity * system_type->box_width / weather_particle_system_count);

	desired_count = desired_count < 0 ? 0 : desired_count;

	while (system_type->particle_count < desired_count)
	{
		if (weather_particle_system_new_particle(local_player_index, type_index) == NONE)
		{
			break;
		}
	}

	while (system_type->particle_count > desired_count)
	{
		weather_particle_system_type_delete_particle(system_type);
	}
}

static void weather_particle_system_update(short local_player_index)
{
	struct weather_particle_system *system = weather_particle_system_get(local_player_index);
	struct weather_particle_system_definition *definition = weather_particle_system_definition_get(system->definition_index);
	short type_index;

	system->time_delta = render.time_delta_since_tick_sec;
	system->time += system->time_delta;

	for (type_index = 0; type_index < definition->particle_types.count; type_index++)
	{
		struct weather_particle_system_type *system_type = weather_particle_system_get_type(system, type_index);
		struct weather_particle_type_definition *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->particle_types, type_index, struct weather_particle_type_definition);
		struct bitmap_group *bitmap_group = bitmap_group_get(type_definition->bitmap.index);
		real height = render.camera.position.z;
		real fade_in = system->intensity * PIN((height - type_definition->height_fadein_start) / (type_definition->height_fadein_end - type_definition->height_fadein_start), 0.0f, 1.0f);
		real fade_out = PIN((height - type_definition->height_fadeout_start) / (type_definition->height_fadeout_end - type_definition->height_fadeout_start), 0.0f, 1.0f);
		long particle_index;

		weather_particle_system_update_particle_count(local_player_index, type_index, (1.0f - fade_out) * fade_in);

		particle_index = system_type->first_particle_index;

		while (particle_index != NONE)
		{
			struct weather_particle_datum *particle = weather_particle_get(particle_index);

			particle->animation_time += particle->animation_rate * system->time_delta;
			particle->animation_time = (real)fmod(particle->animation_time, TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, particle->sequence_index, struct bitmap_group_sequence)->sprites.count);
			particle->rotation += (particle_index & 1 ? -1 : 1) * particle->rotation_rate * system->time_delta;
			weather_particle_update_physics(local_player_index, type_index, (short)particle_index);
			particle_index = particle->next_particle_index;
		}
	}
}

static void weather_particle_system_render(short local_player_index)
{
	struct weather_particle_system *system = weather_particle_system_get(local_player_index);
	struct weather_particle_system_definition *definition = weather_particle_system_definition_get(system->definition_index);
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	short type_index;

	weather_particle_system_update(local_player_index);

	for (type_index = 0; type_index < definition->particle_types.count; type_index++)
	{
		struct weather_particle_system_type *system_type = &system->types[type_index];
		struct weather_particle_type_definition *type_definition = TAG_BLOCK_GET_ELEMENT(&definition->particle_types, type_index, struct weather_particle_type_definition);

		if (system_type->particle_count)
		{
			short polyhedron_indices[MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_POLYHEDRA];
			short polyhedron_count = weather_polyhedra_find(polyhedron_indices, system_type->box_width);
			real box_width = system_type->box_width;
			real_plane3d planes[NUMBER_OF_WEATHER_CLIPPING_PLANES];
			real_point3d box_origins[MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_PARTICLE_BOXES];
			real box_distances[MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_PARTICLE_BOXES][NUMBER_OF_WEATHER_CLIPPING_PLANES];
			real_rectangle3d bounds;
			real offsets[3];
			short box_count;
			short x, y, z;
			struct build_sprite_data sprite_data;
			long particle_index;

			weather_particle_system_build_clipping_planes(planes, box_width);
			weather_particle_system_box_offset_from_point3d(&render.camera.position, system_type->box_width, &box_origins[0]);
			weather_particle_system_transform_clip_planes_to_box(planes, &box_origins[0], box_distances[0]);

			bounds.x0 = box_origins[0].x;
			bounds.x1 = box_origins[0].x + box_width;
			bounds.y0 = box_origins[0].y;
			bounds.y1 = box_origins[0].y + box_width;
			bounds.z0 = box_origins[0].z;
			bounds.z1 = box_origins[0].z + box_width;
			offsets[0] = -box_width;
			offsets[1] = 0.0f;
			offsets[2] = box_width;
			box_count = 1;

			for (x = 0; x < 3; x++)
			{
				for (y = 0; y < 3; y++)
				{
					for (z = 0; z < 3; z++)
					{
						if (x != 1 || y != 1 || z != 1)
						{
							real_rectangle3d box;

							box.x0 = bounds.x0 + offsets[x];
							box.x1 = bounds.x1 + offsets[x];
							box.y0 = bounds.y0 + offsets[y];
							box.y1 = bounds.y1 + offsets[y];
							box.z0 = bounds.z0 + offsets[z];
							box.z1 = bounds.z1 + offsets[z];

							if (render_frustum_cube_visible(&render.frustum, &box, TRUE))
							{
								match_assert(THIS_FILE, 673, box_count<MAXIMUM_NUMBER_OF_VISIBLE_WEATHER_PARTICLE_BOXES);
								box_origins[box_count].x = box.x0;
								box_origins[box_count].y = box.y0;
								box_origins[box_count].z = box.z0;
								weather_particle_system_transform_clip_planes_to_box(planes, &box_origins[box_count], box_distances[box_count]);
								box_count++;
							}
						}
					}
				}
			}

			build_sprites_begin(&sprite_data, system_type->particle_count, type_definition->bitmap.index, (struct shader_effect *)type_definition->shader, 0);

			particle_index = system_type->first_particle_index;

			while (particle_index != NONE)
			{
				struct weather_particle_datum *particle = weather_particle_get(particle_index);
				real particle_distances[NUMBER_OF_WEATHER_CLIPPING_PLANES];
				real_point3d const *box_origin = NULL;
				short plane_index;
				short box_index;

				for (plane_index = 0; plane_index < NUMBER_OF_WEATHER_CLIPPING_PLANES; plane_index++)
				{
					particle_distances[plane_index] = dot_product3d(&planes[plane_index].n, (real_vector3d *)&particle->position) - planes[plane_index].d;
				}

				for (box_index = 0; box_index < box_count; box_index++)
				{
					boolean visible = TRUE;

					for (plane_index = 0; plane_index < NUMBER_OF_WEATHER_CLIPPING_PLANES; plane_index++)
					{
						visible = visible && box_distances[box_index][plane_index] + particle_distances[plane_index] < 0.0f;
					}

					if (visible)
					{
						box_origin = &box_origins[box_index];
						break;
					}
				}

				if (box_origin)
				{
					real far_distance = MIN(type_definition->distance_fadeout_end, box_width);
					real_point3d position;
					real_vector3d offset;
					real distance;

					position.x = box_origin->x + particle->position.x;
					position.y = box_origin->y + particle->position.y;
					position.z = box_origin->z + particle->position.z;
					vector_from_points3d(&render.camera.position, &position, &offset);
					distance = dot_product3d(&offset, &render.camera.forward);

					if (distance > type_definition->distance_fadein_start && distance < far_distance)
					{
						real fade_in = PIN((distance - type_definition->distance_fadein_start) / (type_definition->distance_fadein_end - type_definition->distance_fadein_start), 0.0f, 1.0f);
						real remaining = 1.0f - PIN((distance - type_definition->distance_fadeout_start) / (far_distance - type_definition->distance_fadeout_start), 0.0f, 1.0f);
						short polyhedron_number;

						for (polyhedron_number = 0; polyhedron_number < polyhedron_count; polyhedron_number++)
						{
							struct structure_weather_polyhedron *polyhedron = TAG_BLOCK_GET_ELEMENT(&structure_bsp->weather_polyhedra, polyhedron_indices[polyhedron_number], struct structure_weather_polyhedron);
							short polyhedron_plane_index;

							for (polyhedron_plane_index = 0; polyhedron_plane_index < polyhedron->planes.count; polyhedron_plane_index++)
							{
								real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&polyhedron->planes, polyhedron_plane_index, real_plane3d);

								if (dot_product3d(&plane->n, (real_vector3d *)&position) - plane->d < 0.0f)
								{
									break;
								}
							}

							if (polyhedron_plane_index == polyhedron->planes.count)
							{
								break;
							}
						}

						if (polyhedron_number == polyhedron_count)
						{
							real_vector3d const *direction = type_definition->direction_source == 1 ? &particle->acceleration : &particle->velocity;
							short orientation = type_definition->direction_render_type;

							if (orientation && magnitude_squared3d(direction) == 0.0f)
							{
								direction = global_up3d;
							}

							build_sprite(
								&sprite_data,
								orientation,
								particle->sequence_index,
								(short)particle->animation_time,
								&position,
								direction,
								particle->rotation,
								(particle->radius + particle->radius) * type_definition->runtime_oo_width,
								&particle->color,
								remaining * fade_in,
								0);
						}
					}
				}

				particle_index = particle->next_particle_index;
			}

			build_sprites_end(&sprite_data);
		}
	}
}

void weather_particle_systems_render(void)
{
	if (render_particle_systems_enabled && weather)
	{
		if (render.local_player_index != NONE)
		{
			struct weather_particle_system *system = weather_particle_system_get(render.local_player_index);
			long definition_index = NONE;

			system->location.cluster_index = (short)render.cluster_index;
			system->location.leaf_index = render.leaf_index;
			system->underwater = scenario_location_underwater(&system->location, &render.camera.position, &system->weather_palette_index);

			if (system->weather_palette_index != NONE)
			{
				definition_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->weather_palette, system->weather_palette_index, struct structure_weather_palette_entry)->particle_system.index;
			}

			if (system->definition_index != definition_index)
			{
				if (system->definition_index != NONE)
				{
					weather_particle_system_delete(render.local_player_index);
				}

				if (definition_index != NONE)
				{
					weather_particle_system_new(render.local_player_index, definition_index, 1.0f);
				}
			}

			if (system->definition_index != NONE)
			{
				weather_particle_system_render(render.local_player_index);
			}
		}
	}
}
