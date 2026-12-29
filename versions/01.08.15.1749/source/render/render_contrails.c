/*
RENDER_CONTRAILS.C
*/

/* ---------- headers */

#include <math.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "effects/contrail_definitions.h"
#include "effects/contrails.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_profile.h"
#include "render/render.h"
#include "render/render_contrails.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\render_contrails.c"

enum
{
	_contrail_texture_repeats_u_bit = 6,
	_contrail_texture_repeats_v_bit
};

enum
{
	_contrail_state_width_bit = 4,
	_contrail_state_color_bit
};

enum
{
	_contrail_render_type_vertical = 0,
	_contrail_render_type_horizontal,
	_contrail_render_type_media,
	_contrail_render_type_ground,
	_contrail_render_type_viewer
};

enum
{
	_contrail_first_point_unfaded_bit = 0,
	_contrail_last_point_unfaded_bit
};

enum
{
	_contrail_fades_slowly_bit = 6
};

enum
{
	_contrail_fade_mode_none = 0,
	_contrail_fade_mode_fade_when_perpendicular,
	_contrail_fade_mode_fade_when_parallel
};

/* ---------- structures */

struct contrail_vertex
{
	real_point3d position;
	real_point2d texcoord;
	unsigned long color;
};

/* ---------- prototypes */

static void render_contrail(struct contrail_datum *contrail, struct contrail_definition *definition, short instance_index);
static void render_contrails(unsigned long render_type_flags);

/* ---------- private code */

static __inline real contrail_scale(
	real density,
	real value,
	unsigned long scale_flags,
	short bit_index)
{
	if (TEST_FLAG(scale_flags, bit_index))
	{
		value *= density;
	}

	return value;
}

/* ---------- public code */

real contrail_fade(
	struct contrail_definition *definition,
	short fade_mode,
	real_point3d const *world_point,
	real_vector3d const *world_normal)
{
	real fade = 1.0f;

	if (fade_mode!=_contrail_fade_mode_none)
	{
		real_vector3d camera_vector;

		vector_from_points3d(world_point, &render.camera.position, &camera_vector);
		fade = (real)fabs(dot_product3d(&camera_vector, world_normal)/magnitude3d(&camera_vector));

		if (TEST_FLAG(definition->flags, _contrail_fades_slowly_bit))
		{
			fade = transition_function_evaluate(_transition_function_very_early, fade);
		}

		if (fade_mode==_contrail_fade_mode_fade_when_parallel)
		{
			fade = 1.0f-fade;
		}
	}

	return fade;
}

/* ---------- private code */

static void render_contrail(
	struct contrail_datum *contrail,
	struct contrail_definition *definition,
	short instance_index)
{
	struct bitmap_data *bitmap = bitmap_group_get_bitmap_from_sequence(definition->bitmap.index, contrail->sequence_index, contrail->frame_index);

	rasterizer_profile_lock_begin(15);

	if (_texture_cache_bitmap_get_hardware_format(bitmap, FALSE, TRUE))
	{
		short segment_count = contrail->contrail_point_counts[instance_index]-1;
		short triangle_count = 2*segment_count;
		short vertex_count = triangle_count+2;
		long triangle_buffer_index = rasterizer_dynamic_triangles_new(triangle_count);
		long vertex_buffer_index = rasterizer_dynamic_vertices_new(6, vertex_count);

		if (triangle_buffer_index!=NONE && vertex_buffer_index!=NONE)
		{
			struct rasterizer_triangle *triangles = rasterizer_dynamic_triangles_lock(triangle_buffer_index);
			struct contrail_vertex *vertices = (struct contrail_vertex *)rasterizer_dynamic_vertices_lock(vertex_buffer_index);
			real_point3d centroid = *global_origin3d;
			struct shader_effect *shader = (struct shader_effect *)definition->shader;
			boolean compute_normals = shader->effect.framebuffer_fade_mode!=_contrail_fade_mode_none;
			real u, du, v0, v1;
			struct contrail_point_datum *last_point;
			long point_index;
			short segment_index;
			real scale;

			match_assert(THIS_FILE, 131, triangles && vertices);

			u = contrail->texture_offset_u;
			du = -contrail_scale(contrail->density, definition->texture_repeats_u, definition->scale_flags, _contrail_texture_repeats_u_bit);
			v0 = contrail->texture_offset_v;
			v1 = contrail_scale(contrail->density, definition->texture_repeats_v, definition->scale_flags, _contrail_texture_repeats_v_bit)+v0;

			last_point = NULL;
			point_index = contrail->first_contrail_point_indices[instance_index];
			while (point_index!=NONE)
			{
				struct contrail_point_datum *point = contrail_point_get(point_index);
				struct contrail_point_state *state = TAG_BLOCK_GET_ELEMENT(&definition->states, point->state_index, struct contrail_point_state);
				real color_scale = contrail_scale(point->density, 1.0f, state->scale_flags, _contrail_state_color_bit);
				real width = contrail_scale(point->density, state->width, state->scale_flags, _contrail_state_width_bit);
				real_argb_color rgbcolor;
				real_vector3d normal;

				rgbcolor.alpha = (state->color_upper_bound.alpha-state->color_lower_bound.alpha)*color_scale+state->color_lower_bound.alpha;
				rgbcolor.red = (state->color_upper_bound.red-state->color_lower_bound.red)*color_scale+state->color_lower_bound.red;
				rgbcolor.green = (state->color_upper_bound.green-state->color_lower_bound.green)*color_scale+state->color_lower_bound.green;
				rgbcolor.blue = (state->color_upper_bound.blue-state->color_lower_bound.blue)*color_scale+state->color_lower_bound.blue;

				if (TEST_FLAG(point->flags, _contrail_point_transitioning_bit))
				{
					struct contrail_point_state *next_state = TAG_BLOCK_GET_ELEMENT(&definition->states, point->state_index+1, struct contrail_point_state);
					real t = point->time / point->delta;
					real next_color_scale = contrail_scale(point->density, 1.0f, next_state->scale_flags, _contrail_state_color_bit);
					real next_width = contrail_scale(point->density, next_state->width, next_state->scale_flags, _contrail_state_width_bit);
					real_argb_color next_color;

					next_color.alpha = (next_state->color_upper_bound.alpha-next_state->color_lower_bound.alpha)*next_color_scale+next_state->color_lower_bound.alpha;
					next_color.red = (next_state->color_upper_bound.red-next_state->color_lower_bound.red)*next_color_scale+next_state->color_lower_bound.red;
					next_color.green = (next_state->color_upper_bound.green-next_state->color_lower_bound.green)*next_color_scale+next_state->color_lower_bound.green;
					next_color.blue = (next_state->color_upper_bound.blue-next_state->color_lower_bound.blue)*next_color_scale+next_state->color_lower_bound.blue;
					width = (next_width-width)*t+width;
					rgbcolor.alpha = (next_color.alpha-rgbcolor.alpha)*t+rgbcolor.alpha;
					rgbcolor.red = (next_color.red-rgbcolor.red)*t+rgbcolor.red;
					rgbcolor.green = (next_color.green-rgbcolor.green)*t+rgbcolor.green;
					rgbcolor.blue = (next_color.blue-rgbcolor.blue)*t+rgbcolor.blue;
				}

				if (contrail->object_index!=NONE)
				{
					struct object_datum *object = object_get(contrail->object_index);
					struct object_definition *object_definition = object_definition_get(object->definition_index);
					short change_color_index = TAG_BLOCK_GET_ELEMENT(&object_definition->object.attachments, contrail->attachment_index, struct object_attachment_definition)->change_color_reference-1;

					if (change_color_index!=NONE)
					{
						real_rgb_color const *change_color = &object->object.outgoing_change_colors[change_color_index];

						rgbcolor.red *= change_color->red;
						rgbcolor.green *= change_color->green;
						rgbcolor.blue *= change_color->blue;
					}
				}

				width *= 0.5f;
				vertices[0].texcoord.x = u;
				vertices[0].texcoord.y = v1;
				vertices[1].texcoord.x = u;
				vertices[1].texcoord.y = v0;

				centroid.x += point->position.x;
				centroid.y += point->position.y;
				centroid.z += point->position.z;

				switch (definition->render_type)
				{
				case _contrail_render_type_vertical:
					vertices[0].position.x = point->position.x;
					vertices[0].position.y = point->position.y;
					vertices[0].position.z = point->position.z-width;
					vertices[1].position.x = point->position.x;
					vertices[1].position.y = point->position.y;
					vertices[1].position.z = width+point->position.z;

					if (compute_normals)
					{
						if (last_point)
						{
							normal.i = last_point->position.y-point->position.y;
							normal.j = point->position.x-last_point->position.x;
						}
						else
						{
							struct contrail_point_datum *next_point = contrail_point_get(point->next_contrail_point_index);

							normal.i = point->position.y-next_point->position.y;
							normal.j = next_point->position.x-point->position.x;
						}

						normal.k = 0.0f;
						normalize3d(&normal);
					}
					break;

				case _contrail_render_type_horizontal:
				case _contrail_render_type_media:
				{
					real_vector2d vector;

					if (last_point)
					{
						vector.i = last_point->position.y-point->position.y;
						vector.j = point->position.x-last_point->position.x;
					}
					else
					{
						struct contrail_point_datum *next_point = contrail_point_get(point->next_contrail_point_index);

						vector.i = point->position.y-next_point->position.y;
						vector.j = next_point->position.x-point->position.x;
					}

					normalize2d(&vector);
					vertices[0].position.x = point->position.x-width*vector.i;
					vertices[0].position.y = point->position.y-width*vector.j;
					vertices[0].position.z = point->position.z;
					vertices[1].position.x = width*vector.i+point->position.x;
					vertices[1].position.y = width*vector.j+point->position.y;
					vertices[1].position.z = point->position.z;

					if (compute_normals)
					{
						normal = *global_up3d;
					}
					break;
				}

				case _contrail_render_type_ground:
					break;

				case _contrail_render_type_viewer:
				{
					real_vector3d camera_vector;
					real_vector3d point_vector;
					real_vector3d vector;

					if (last_point)
					{
						camera_vector.i = render.camera.position.x-last_point->position.x;
						camera_vector.j = render.camera.position.y-last_point->position.y;
						camera_vector.k = render.camera.position.z-last_point->position.z;
						point_vector.i = point->position.x-last_point->position.x;
						point_vector.j = point->position.y-last_point->position.y;
						point_vector.k = point->position.z-last_point->position.z;
					}
					else
					{
						struct contrail_point_datum *next_point = contrail_point_get(point->next_contrail_point_index);

						camera_vector.i = render.camera.position.x-point->position.x;
						camera_vector.j = render.camera.position.y-point->position.y;
						camera_vector.k = render.camera.position.z-point->position.z;
						point_vector.i = next_point->position.x-point->position.x;
						point_vector.j = next_point->position.y-point->position.y;
						point_vector.k = next_point->position.z-point->position.z;
					}

					cross_product3d(&camera_vector, &point_vector, &vector);
					normalize3d(&vector);
					vertices[0].position.x = point->position.x-width*vector.i;
					vertices[0].position.y = point->position.y-width*vector.j;
					vertices[0].position.z = point->position.z-width*vector.k;
					vertices[1].position.x = width*vector.i+point->position.x;
					vertices[1].position.y = width*vector.j+point->position.y;
					vertices[1].position.z = width*vector.k+point->position.z;

					if (compute_normals)
					{
						cross_product3d(&point_vector, &vector, &normal);
						normalize3d(&normal);
					}
					break;
				}

				default:
					error(_error_silent, "contrail %s uses an unsupported render type.", tag_get_name(contrail->definition_index));
					return;
				}

				rgbcolor.alpha *= contrail_fade(definition, shader->effect.framebuffer_fade_mode, &point->position, &normal);
				rgbcolor.alpha = PIN(rgbcolor.alpha, 0.0f, 1.0f);
				vertices[0].color = vertices[1].color = real_argb_color_to_pixel32(&rgbcolor);

				vertices += 2;
				u += du;
				last_point = point;
				point_index = point->next_contrail_point_index;
			}

			vertices -= vertex_count;

			if (!TEST_FLAG(definition->flags, _contrail_first_point_unfaded_bit))
			{
				vertices[0].color &= 0x00FFFFFF;
				vertices[1].color &= 0x00FFFFFF;
			}

			if (!TEST_FLAG(definition->flags, _contrail_last_point_unfaded_bit))
			{
				vertices[vertex_count-1].color &= 0x00FFFFFF;
				vertices[vertex_count-2].color &= 0x00FFFFFF;
			}

			for (segment_index = 0; segment_index<segment_count; segment_index++)
			{
				word vertex_index = 2*segment_index;

				triangles->vertex_indices[0] = vertex_index;
				triangles->vertex_indices[1] = vertex_index+1;
				triangles->vertex_indices[2] = vertex_index+2;
				triangles++;
				triangles->vertex_indices[0] = vertex_index+2;
				triangles->vertex_indices[1] = vertex_index+1;
				triangles->vertex_indices[2] = vertex_index+3;
				triangles++;
			}

			scale = 1.0f/(real)contrail->contrail_point_counts[instance_index];
			centroid.x *= scale;
			centroid.y *= scale;
			centroid.z *= scale;

			rasterizer_dynamic_triangles_unlock(triangle_buffer_index);
			rasterizer_dynamic_vertices_unlock(vertex_buffer_index);
			rasterizer_dynamic_unlit_geometry_draw((struct shader const *)shader, bitmap, NULL,
				triangle_buffer_index, vertex_buffer_index, triangle_count, &centroid, 0);
			rasterizer_dynamic_triangles_delete(triangle_buffer_index);
			rasterizer_dynamic_vertices_delete(vertex_buffer_index);
		}
	}

	rasterizer_profile_lock_end();

	return;
}

static void render_contrails(
	unsigned long render_type_flags)
{
#ifdef DEBUG
	if (render_contrails_enabled)
#endif
	{
		long contrail_index;

		for (contrail_index = data_next_index(contrail_data, NONE);
			contrail_index!=NONE;
			contrail_index = data_next_index(contrail_data, contrail_index))
		{
			struct contrail_datum *contrail = contrail_get(contrail_index);
			struct contrail_definition *definition = (struct contrail_definition *)tag_get(CONTRAIL_DEFINITION_TAG, contrail->definition_index);
			short instance_index;

			for (instance_index = 0; instance_index<MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
			{
				if (TEST_FLAG(render_type_flags, definition->render_type) && contrail->contrail_point_counts[instance_index]>=2)
				{
					render_contrail(contrail, definition, instance_index);
				}
			}
		}
	}

	return;
}

/* ---------- public code */

void render_contrails_ground_mapped(
	void)
{
	render_contrails(FLAG(_contrail_render_type_ground));

	return;
}

void render_contrails_media_mapped(
	void)
{
	render_contrails(FLAG(_contrail_render_type_media));

	return;
}

void render_contrails_normal(
	void)
{
	render_contrails(~(FLAG(_contrail_render_type_media)|FLAG(_contrail_render_type_ground)));

	return;
}
