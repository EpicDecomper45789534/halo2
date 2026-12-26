/* ---------- headers */

#include <math.h>
#include <stdlib.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "objects/widgets/antenna.h"
#include "objects/widgets/antenna_definitions.h"
#include "physics/point_physics.h"
#include "physics/point_physics_definitions.h"
#include "render/render_sprite.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define ANTENNA_VERTEX_RADIUS 0.02f
#define ANTENNA_RENDER_CATCH_UP_DT 0.05f

enum
{
	MAXIMUM_ANTENNAS_PER_MAP = 12,
	ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD = 5
};

/* ---------- macros */

#define point_physics_definition_get(index) ((struct point_physics_definition *)tag_get(POINT_PHYSICS_DEFINITION_TAG, index))
#define antenna_get(index) (DATUM_GET(antenna_data, index, struct antenna_datum))
#define antenna_definition_get(index) ((struct antenna_definition *)tag_get(ANTENNA_DEFINITION_TAG, index))

/* ---------- types */

struct antenna_vertex_datum
{
	real_point3d p;
	real_vector3d v;
	real sprite_scale;
	short sprite_index;
	word pad;
};

struct antenna_datum
{
	short identifier;
	word pad;
	boolean initialized;
	boolean error;
	short updates_since_last_render;
	long definition_index;
	long object_index;
	real_point3d last_attachment_location;
	struct antenna_vertex_datum vertices[MAXIMUM_NUMBER_OF_ANTENNA_VERTICES + 1];
};

/* ---------- prototypes */

static void antenna_update_attachment(struct antenna_datum *antenna, struct antenna_definition *definition, struct location *attachment_location, real_point3d *attachment_point, real_vector3d *attachment_vector);
static void antenna_render_proper(struct antenna_datum *antenna, struct antenna_definition *definition);
static void antenna_update(struct antenna_datum *antenna, struct antenna_definition *definition, real dt);

/* ---------- globals */

struct data_array *antenna_data;

extern struct shader_effect global_shader_effect_alpha_blended;

/* ---------- public code */

void antennas_initialize(
	void)
{
	antenna_data = game_state_data_new("antenna", MAXIMUM_ANTENNAS_PER_MAP, sizeof(struct antenna_datum));
	if (!antenna_data)
	{
		error(_error_immediate, "couldn't allocate antenna globals");
	}
}

void antennas_initialize_for_new_map(
	void)
{
	data_make_valid(antenna_data);
}

void antennas_dispose_from_old_map(
	void)
{
	data_make_invalid(antenna_data);
}

void antennas_dispose(
	void)
{
	if (antenna_data)
	{
		antenna_data = NULL;
	}
}

long antenna_new(
	long definition_index)
{
	long antenna_index = NONE;

	if (definition_index != NONE)
	{
		struct antenna_definition *definition = antenna_definition_get(definition_index);

		antenna_index = datum_new(antenna_data);
		if (antenna_index != NONE)
		{
			struct antenna_datum *antenna = antenna_get(antenna_index);
			real_point3d last_point;
			short x;

			antenna->initialized = FALSE;
			antenna->error = definition->vertices.count < 2;
			antenna->definition_index = definition_index;
			antenna->object_index = NONE;
			antenna->updates_since_last_render = 0;
			antenna->last_attachment_location.x = antenna->last_attachment_location.y = antenna->last_attachment_location.z = 0.0f;
			last_point = antenna->last_attachment_location;

			for (x = 0; x < definition->vertices.count; x++)
			{
				struct antenna_vertex_datum *vertex = &antenna->vertices[x];
				struct antenna_vertex *vertex_definition = TAG_BLOCK_GET_ELEMENT(&definition->vertices, x, struct antenna_vertex);

				vertex->p = last_point;
				vertex->v.i = vertex->v.j = vertex->v.k = 0.0f;
				vertex->sprite_index = 0;
				vertex->sprite_scale = 0.0f;

				if (definition->texture.index != NONE)
				{
					struct bitmap_group *bitmap_group = bitmap_group_get(definition->texture.index);

					if (vertex_definition->sequence_index >= 0 && vertex_definition->sequence_index < bitmap_group->sequences.count)
					{
						struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, vertex_definition->sequence_index, struct bitmap_group_sequence);

						if (sequence->sprites.count)
						{
							struct bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, 0, struct bitmap_group_sprite);
							struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(definition->texture.index, sprite->bitmap_index);

							if (bitmap)
							{
								vertex->sprite_scale = vertex_definition->length_to_next / (bitmap->width * (sprite->bounds.x1 - sprite->bounds.x0) - bitmap_group->sprite_spacing * 2.0f - 1.0f);
							}
						}
					}
				}

				last_point.x += vertex_definition->vector_to_next.i;
				last_point.y += vertex_definition->vector_to_next.j;
				last_point.z += vertex_definition->vector_to_next.k;
			}

			{
				struct antenna_vertex_datum *vertex = &antenna->vertices[x];

				vertex->p = last_point;
				vertex->v.i = vertex->v.j = vertex->v.k = 0.0f;
			}
		}
	}

	return antenna_index;
}

void antenna_delete(
	long antenna_index)
{
	datum_delete(antenna_data, antenna_index);
}

static void antenna_update_attachment(
	struct antenna_datum *antenna,
	struct antenna_definition *definition,
	struct location *attachment_location,
	real_point3d *attachment_point,
	real_vector3d *attachment_vector)
{
	struct object_marker marker;
	real_vector3d attachment_displacement;

	object_get_marker_by_name(antenna->object_index, definition->attachment_marker, &marker, 1);
	*attachment_point = marker.matrix.position;
	*attachment_vector = marker.matrix.forward;
	scenario_location_from_point(attachment_location, &marker.matrix.position);

	attachment_displacement.i = attachment_point->x - antenna->last_attachment_location.x;
	attachment_displacement.j = attachment_point->y - antenna->last_attachment_location.y;
	attachment_displacement.k = attachment_point->z - antenna->last_attachment_location.z;

	if (abs(attachment_displacement.i) > 1.0f ||
		abs(attachment_displacement.j) > 1.0f ||
		abs(attachment_displacement.k) > 1.0f)
	{
		short x;

		for (x = 0; x < definition->vertices.count + 1; x++)
		{
			struct antenna_vertex_datum *vertex = &antenna->vertices[x];

			vertex->p.x += attachment_displacement.i;
			vertex->p.y += attachment_displacement.j;
			vertex->p.z += attachment_displacement.k;
		}
	}

	antenna->last_attachment_location = *attachment_point;
}

static void antenna_render_proper(
	struct antenna_datum *antenna,
	struct antenna_definition *definition)
{
	if (definition->vertices.count)
	{
		struct build_sprite_data build_sprite_data;
		real fade;
		short x;

		fade = (100.0f - definition->cutoff_pixels) / (definition->falloff_pixels - definition->cutoff_pixels);
		if (fade < 0.0f)
		{
			fade = 0.0f;
		}
		else if (fade > 1.0f)
		{
			fade = 1.0f;
		}

		build_sprites_begin(&build_sprite_data, (short)definition->vertices.count, definition->texture.index, &global_shader_effect_alpha_blended, 0);

		for (x = 0; x < definition->vertices.count; x++)
		{
			struct antenna_vertex_datum *vertex = &antenna->vertices[x];
			struct antenna_vertex *vertex_definition = TAG_BLOCK_GET_ELEMENT(&definition->vertices, x, struct antenna_vertex);
			real_vector3d difference;
			real_argb_color color;

			vector_from_points3d(&vertex->p, &antenna->vertices[x + 1].p, &difference);
			color = vertex_definition->color;

			if (vertex->sprite_scale != 0.0f && fade > 0.0f)
			{
				build_sprite(&build_sprite_data, 1, vertex_definition->sequence_index, 0, &vertex->p, &difference, 0.0f, vertex->sprite_scale, &color, fade, 0);
			}
		}

		build_sprites_end(&build_sprite_data);
	}
}

static void antenna_update(
	struct antenna_datum *antenna,
	struct antenna_definition *definition,
	real dt)
{
	real_point3d next_desired_point;
	real_vector3d vector_to_next_point;
	real_point3d new_position_of_previous_point;
	real_vector3d attachment_vector;
	real_point3d attachment_point;
	struct location attachment_location;
	short x;

	antenna_update_attachment(antenna, definition, &attachment_location, &attachment_point, &attachment_vector);

	if (!antenna->error && dt > 0.0f)
	{
		for (x = 0; x < definition->vertices.count + 1; x++)
		{
			struct antenna_vertex_datum *vertex = &antenna->vertices[x];
			struct antenna_vertex *vertex_definition = TAG_BLOCK_GET_ELEMENT(&definition->vertices, x == definition->vertices.count ? definition->vertices.count - 1 : x, struct antenna_vertex);
			real spring_coefficient = vertex_definition->spring_coefficient * definition->spring_coefficient;
			real oo_dt = 1.0f / dt;
			real_point3d new_position;

			vertex->sprite_index++;

			if (x == 0)
			{
				new_position = attachment_point;
				vector_to_next_point = attachment_vector;
			}
			else
			{
				real_vector3d to_new;
				real_point3d p_parent;
				real scale;

				new_position = vertex->p;
				point_physics_update(0, point_physics_definition_get(definition->physics.index), &attachment_location, NONE, &new_position, &vertex->v, NULL, NULL, NULL, ANTENNA_VERTEX_RADIUS, dt);

				to_new.i = new_position.x - new_position_of_previous_point.x;
				to_new.j = new_position.y - new_position_of_previous_point.y;
				to_new.k = new_position.z - new_position_of_previous_point.z;
				scale = vertex_definition->length_to_next / magnitude3d(&to_new);
				p_parent.x = scale * to_new.i + new_position_of_previous_point.x;
				p_parent.y = scale * to_new.j + new_position_of_previous_point.y;
				p_parent.z = scale * to_new.k + new_position_of_previous_point.z;
				new_position.x = (1.0f - spring_coefficient) * p_parent.x + spring_coefficient * next_desired_point.x;
				new_position.y = (1.0f - spring_coefficient) * p_parent.y + spring_coefficient * next_desired_point.y;
				new_position.z = (1.0f - spring_coefficient) * p_parent.z + spring_coefficient * next_desired_point.z;
				vector_to_next_point.i = new_position.x - new_position_of_previous_point.x;
				vector_to_next_point.j = new_position.y - new_position_of_previous_point.y;
				vector_to_next_point.k = new_position.z - new_position_of_previous_point.z;
			}

			{
				real_vector3d up;
				real_vector3d rotation_axis;
				real_vector3d rotated_vector_to_next;
				real theta;

				up.i = 0.0f;
				up.j = 0.0f;
				up.k = 1.0f;
				cross_product3d(&up, &vector_to_next_point, &rotation_axis);
				if (normalize3d(&rotation_axis) == 0.0f)
				{
					rotation_axis = *global_left3d;
				}

				rotated_vector_to_next = vertex_definition->vector_to_next;
				theta = angle_between_vectors3d(&up, &vector_to_next_point);
				rotate_vector_about_axis(&rotated_vector_to_next, &rotation_axis, sine(theta), cosine(theta));
				next_desired_point.x = new_position.x + rotated_vector_to_next.i;
				next_desired_point.y = new_position.y + rotated_vector_to_next.j;
				next_desired_point.z = new_position.z + rotated_vector_to_next.k;
			}

			new_position_of_previous_point = new_position;
			vertex->v.i = (new_position.x - vertex->p.x) * oo_dt;
			vertex->v.j = (new_position.y - vertex->p.y) * oo_dt;
			vertex->v.k = (new_position.z - vertex->p.z) * oo_dt;
			vertex->p = new_position;
		}
	}
}

void antenna_render(
	long object_index,
	long antenna_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation)
{
	struct object_datum *object = object_get(object_index);
	struct antenna_datum *antenna = antenna_get(antenna_index);
	struct antenna_definition *definition = antenna_definition_get(antenna->definition_index);

	if (!antenna->error)
	{
		antenna->object_index = object_index;

		if (antenna->updates_since_last_render > ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD)
		{
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
		}

		antenna->updates_since_last_render = 0;
		antenna_render_proper(antenna, definition);
	}
}

void antennas_update(
	real dt)
{
	long antenna_index;

	for (antenna_index = data_next_index(antenna_data, NONE); antenna_index != NONE; antenna_index = data_next_index(antenna_data, antenna_index))
	{
		struct antenna_datum *antenna = antenna_get(antenna_index);
		struct antenna_definition *definition = antenna_definition_get(antenna->definition_index);

		if (!antenna->error)
		{
			antenna->updates_since_last_render++;

			if (antenna->object_index != NONE && antenna->updates_since_last_render < ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD)
			{
				antenna_update(antenna, definition, MIN(dt, 2.0f / 30.0f));
			}
		}
	}
}
