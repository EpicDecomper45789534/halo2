/*
RENDER_SPRITE.C
*/

/* ---------- headers */

#include <math.h>
#include <stdio.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_profile.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_sprite.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\render_sprite.c"

enum
{
	_build_sprites_valid_bit = 2
};

enum
{
	_build_sprite_normal = 0,
	_build_sprite_parallel,
	_build_sprite_perpendicular,
	NUMBER_OF_BUILD_SPRITE_ORIENTATIONS
};

enum
{
	_build_sprite_rotational_viewer_space_bit = 0,
	_build_sprite_rotational_sideways_rotation_animates_bit
};

enum
{
	_build_sprite_viewer_space_bit = 0,
	_build_sprite_u_mirror_bit,
	_build_sprite_v_mirror_bit
};

enum
{
	_sprite_shader_fade_mode_none = 0,
	_sprite_shader_fade_mode_fade_when_perpendicular,
	_sprite_shader_fade_mode_fade_when_parallel
};

/* ---------- structures */

struct build_sprite_screen_vertex
{
	real_point2d position;
	real_point2d texcoord;
	unsigned long color;
};

struct build_sprite_vertex
{
	real_point3d position;
	real_point2d texcoord;
	unsigned long color;
};

/* ---------- prototypes */

static void build_sprite_transform_origin_and_direction(struct build_sprite_data const *data, unsigned long flags,
	real_point3d const *untransformed_origin, real_vector3d const *untransformed_direction,
	real_point3d *transformed_origin, real_vector3d *transformed_direction);
static void build_sprite_compute_scale(struct build_sprite_data const *data, short mode, unsigned long flags,
	real_point3d const *origin, struct bitmap_data const *bitmap, real *scale);
static short build_sprite_get_group(struct build_sprite_data *data, struct bitmap_data *bitmap);
static void build_sprite_compute_basis(struct build_sprite_data const *data, short mode, unsigned long flags,
	real_point3d const *origin, real_vector3d const *direction, real_matrix4x3 *basis);

/* ---------- globals */

real const one_over_full_circle = 1.0f/(2.0f*_pi);

boolean debug_sprites;

static struct
{
	real screen_coverage;
	short big_sprite_count;
	real unknown_8;
	real_vector3d viewer_space_world_up;
	real_vector3d viewer_space_world_forward;
} build_sprite_globals;

TAG_ENUM(global_sprite_render_orientations_enum, NUMBER_OF_BUILD_SPRITE_ORIENTATIONS)
{
	"screen facing",
	"parallel to direction",
	"perpendicular to direction"
};

/* ---------- private code */

static void build_sprite_transform_origin_and_direction(
	struct build_sprite_data const *data,
	unsigned long flags,
	real_point3d const *untransformed_origin,
	real_vector3d const *untransformed_direction,
	real_point3d *transformed_origin,
	real_vector3d *transformed_direction)
{
	match_assert(THIS_FILE, 74, data);
	match_assert(THIS_FILE, 75, untransformed_origin);
	match_assert(THIS_FILE, 76, transformed_origin);
	match_assert(THIS_FILE, 77, transformed_direction);

	if (TEST_FLAG(data->flags, _build_sprites_screen_space_bit))
	{
		render_camera_screen_to_view(&render.camera, &render.frustum, (real_point2d const *)untransformed_origin, (real_vector3d *)transformed_origin);
		match_assert(THIS_FILE, 84, !untransformed_direction);
	}
	else if (TEST_FLAG(flags, _build_sprite_viewer_space_bit))
	{
		*transformed_origin = *untransformed_origin;
		if (untransformed_direction)
		{
			*transformed_direction = *untransformed_direction;
		}
	}
	else
	{
		matrix4x3_transform_point(&render.frustum.world_to_view, untransformed_origin, transformed_origin);
		if (untransformed_direction)
		{
			matrix4x3_transform_normal(&render.frustum.world_to_view, untransformed_direction, transformed_direction);
		}
	}

	return;
}

static void build_sprite_compute_scale(
	struct build_sprite_data const *data,
	short mode,
	unsigned long flags,
	real_point3d const *origin,
	struct bitmap_data const *bitmap,
	real *scale)
{
	if (TEST_FLAG(data->flags, _build_sprites_screen_space_bit))
	{
		if (*scale==0.0f)
		{
			*scale = 1.0f;
		}
	}
	else if (mode==_build_sprite_normal && *scale==0.0f)
	{
		*scale = -(origin->z/render.frustum.projection_world_to_screen.i);
	}

	*scale = bitmap->width**scale;

	return;
}

/* ---------- public code */

void build_sprite_prepare_for_window(
	void)
{
#ifdef DEBUG
	if (debug_sprites)
	{
		char printbuffer[512];

		sprintf(printbuffer, "   coverage: %.1f big sprites: %d", build_sprite_globals.screen_coverage, build_sprite_globals.big_sprite_count);
		render_debug_string(FALSE, printbuffer);
	}
#endif

	build_sprite_globals.screen_coverage = 0.0f;
	build_sprite_globals.big_sprite_count = 0;
	matrix4x3_transform_normal(&render.frustum.world_to_view, global_up3d, &build_sprite_globals.viewer_space_world_up);
	matrix4x3_transform_normal(&render.frustum.world_to_view, global_left3d, &build_sprite_globals.viewer_space_world_forward);

	return;
}

/* ---------- private code */

static short build_sprite_get_group(
	struct build_sprite_data *data,
	struct bitmap_data *bitmap)
{
	short group_index;

	for (group_index = 0; group_index<data->group_count; group_index++)
	{
		if (data->groups[group_index].bitmap==bitmap)
		{
			break;
		}
	}

	match_vassert(THIS_FILE, 275, group_index<data->group_count || data->group_count<MAXIMUM_BUILD_SPRITE_GROUPS,
		csprintf(temporary, "a build_sprites_begin call can accomodate at most %d bitmaps", MAXIMUM_BUILD_SPRITE_GROUPS));

	if (group_index<data->group_count || data->group_count<MAXIMUM_BUILD_SPRITE_GROUPS)
	{
		if (group_index>=data->group_count)
		{
			struct build_sprite_group *group = &data->groups[group_index];

			data->group_count++;
			group->bitmap = bitmap;

			if (_texture_cache_bitmap_get_hardware_format(bitmap, FALSE, TRUE))
			{
				rasterizer_profile_lock_begin(16);

				group->vertex_buffer_index = rasterizer_dynamic_vertices_new(
					TEST_FLAG(data->flags, _build_sprites_screen_space_bit) ? 8 : 6,
					4*data->maximum_sprite_count);

				if (group->vertex_buffer_index!=NONE)
				{
					group->vertices = rasterizer_dynamic_vertices_lock(group->vertex_buffer_index);
					match_assert(THIS_FILE, 294, group->vertices);
				}
				else
				{
					static boolean warned;

					if (!warned)
					{
						error(_error_silent, "build_sprite failed to allocate dynamic vertices");
						warned = TRUE;
					}
					group->vertices = NULL;
				}

				rasterizer_profile_lock_end();
			}
			else
			{
				group->vertices = NULL;
			}

			group->sprite_count = 0;
		}
	}
	else
	{
		group_index = NONE;
	}

	if (group_index!=NONE && !data->groups[group_index].vertices)
	{
		group_index = NONE;
	}

	return group_index;
}

/* ---------- public code */

void build_sprites_begin(
	struct build_sprite_data *data,
	short maximum_sprite_count,
	long bitmap_group_index,
	struct shader_effect *shader,
	unsigned long flags)
{
	match_assert(THIS_FILE, 335, shader);
	match_assert(THIS_FILE, 336, !TEST_FLAG(flags, _build_sprites_valid_bit));

	data->bitmap_group_index = bitmap_group_index;
	data->group_count = 0;
	data->sprite_count = 0;
	data->maximum_sprite_count = maximum_sprite_count;
	data->flags = flags;
	data->shader = shader;
	data->centroid = *global_origin3d;
	SET_FLAG(data->flags, _build_sprites_valid_bit, TRUE);

	return;
}

void build_sprites_end(
	struct build_sprite_data *data)
{
	real one_over_sprite_count = 1.0f/data->sprite_count;
	short group_index;

	match_assert(THIS_FILE, 358, TEST_FLAG(data->flags, _build_sprites_valid_bit));

	data->centroid.x *= one_over_sprite_count;
	data->centroid.y *= one_over_sprite_count;
	data->centroid.z *= one_over_sprite_count;
	matrix4x3_transform_point(&render.frustum.view_to_world, &data->centroid, &data->centroid);

	for (group_index = 0; group_index<data->group_count; group_index++)
	{
		struct build_sprite_group *group = &data->groups[group_index];

		if (group->sprite_count)
		{
			rasterizer_dynamic_vertices_unlock(group->vertex_buffer_index);

			if (TEST_FLAG(data->flags, _build_sprites_screen_space_bit))
			{
				match_vassert(THIS_FILE, 377, FALSE, "### ERROR sprites rendered with screen geometry -- tell Bernie!!");
				rasterizer_dynamic_screen_geometry_draw(NULL, -4, group->vertex_buffer_index, group->sprite_count*2);
			}
			else
			{
				unsigned long geometry_flags = FLAG(5);

				SET_FLAG(geometry_flags, 7, TEST_FLAG(data->flags, _build_sprites_first_person_bit));

				rasterizer_dynamic_unlit_geometry_draw((struct shader const *)data->shader, group->bitmap, NULL, -4,
					group->vertex_buffer_index, group->sprite_count*2, &data->centroid, geometry_flags);
			}

			rasterizer_dynamic_vertices_delete(group->vertex_buffer_index);
		}
	}

	SET_FLAG(data->flags, _build_sprites_valid_bit, FALSE);

	return;
}

/* ---------- private code */

static void build_sprite_compute_basis(
	struct build_sprite_data const *data,
	short mode,
	unsigned long flags,
	real_point3d const *origin,
	real_vector3d const *direction,
	real_matrix4x3 *basis)
{
	match_assert(THIS_FILE, 116, data);
	match_assert(THIS_FILE, 117, origin);
	match_assert(THIS_FILE, 118, basis);

	if (TEST_FLAG(data->flags, _build_sprites_screen_space_bit))
	{
		match_vassert(THIS_FILE, 122, mode==_build_sprite_normal, "build_sprite only supports normal sprites in screen space.");
	}
	else
	{
		if (mode==_build_sprite_normal)
		{
			basis->forward.i = 1.0f;
			basis->forward.j = 0.0f;
			basis->forward.k = 0.0f;
			basis->left.i = 0.0f;
			basis->left.j = 1.0f;
			basis->left.k = 0.0f;
		}
		else if (mode==_build_sprite_parallel)
		{
			basis->forward = *direction;
			normalize3d(&basis->forward);
			cross_product3d((real_vector3d const *)origin, &basis->forward, &basis->left);
			normalize3d(&basis->left);
		}
		else if (mode==_build_sprite_perpendicular)
		{
			real_vector3d const *second_direction = &build_sprite_globals.viewer_space_world_up;
			real direction_dot_second = dot_product3d(direction, second_direction);

			if (direction_dot_second*direction_dot_second>magnitude_squared3d(direction)*0.99f)
			{
				second_direction = &build_sprite_globals.viewer_space_world_forward;
			}

			cross_product3d(direction, second_direction, &basis->forward);
			normalize3d(&basis->forward);
			basis->left = basis->forward;
			basis->up = *direction;
			normalize3d(&basis->up);
			rotate_vector_about_axis(&basis->left, &basis->up, -1.0f, 0.0f);
		}
		else
		{
			match_vassert(THIS_FILE, 172, FALSE, NULL);
		}
	}

	return;
}

/* ---------- public code */

real build_sprite_compute_vertex_fade(
	short fade_mode,
	real_point3d const *viewer_point,
	real_vector3d const *viewer_normal)
{
	real fade = 1.0f;

	if (fade_mode!=_sprite_shader_fade_mode_none)
	{
		fade = (real)fabs(dot_product3d((real_vector3d const *)viewer_point, viewer_normal)/magnitude3d((real_vector3d const *)viewer_point));

		if (fade_mode==_sprite_shader_fade_mode_fade_when_parallel)
		{
			fade = 1.0f-fade;
		}
	}

	return fade;
}

void build_sprite(
	struct build_sprite_data *data,
	short sprite_orientation,
	short sequence_index,
	short sprite_index,
	real_point3d const *position,
	real_vector3d const *direction,
	real rotation,
	real scale,
	real_argb_color const *color,
	real fade,
	unsigned long flags)
{
	struct bitmap_group *bitmap_group = bitmap_group_get(data->bitmap_group_index);

	match_assert(THIS_FILE, 418, position);
	match_assert(THIS_FILE, 419, sprite_orientation==_build_sprite_normal || (direction && magnitude_squared3d(direction)));

	if (!color)
	{
		color = global_real_argb_white;
	}

	if (data->sprite_count<data->maximum_sprite_count)
	{
		if (sequence_index>=0 && sequence_index<bitmap_group->sequences.count)
		{
			struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, struct bitmap_group_sequence);

			if (sequence->first_bitmap_index!=NONE && sprite_index>=0 && sprite_index<sequence->sprites.count)
			{
				struct bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, struct bitmap_group_sprite);
				struct bitmap_data *bitmap;
				short group_index;

				match_vassert(THIS_FILE, 435, sprite->bitmap_index!=NONE,
					csprintf(temporary, "the bitmap group %s sequence %d sprite %d references bitmap -1 (tell matt).",
						tag_get_name(data->bitmap_group_index), sequence_index, sprite_index));

				bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, struct bitmap_data);
				group_index = build_sprite_get_group(data, bitmap);

				if (group_index!=NONE)
				{
					struct build_sprite_group *group = &data->groups[group_index];

					if (group->sprite_count<data->maximum_sprite_count)
					{
						short first_vertex = 4*group->sprite_count;
						real_rectangle3d bounds = *global_null_rectangle3d;
						real rotation_sine = 0.0f;
						real rotation_cosine = 1.0f;
						real_point3d origin;
						real_vector3d axis;
						real_matrix4x3 basis;
						struct shader_effect *shader;
						unsigned long color_pixel;
						byte pixel_alpha;
						short vertex_index;

						if (rotation!=0.0f)
						{
							rotation_sine = sine(rotation);
							rotation_cosine = cosine(rotation);
						}

						build_sprite_transform_origin_and_direction(data, flags, position, direction, &origin, &axis);
						build_sprite_compute_basis(data, sprite_orientation, flags, &origin, &axis, &basis);
						build_sprite_compute_scale(data, sprite_orientation, flags, &origin, bitmap, &scale);

						shader = data->shader;
						if (shader && shader->effect.framebuffer_fade_mode!=_sprite_shader_fade_mode_none && sprite_orientation!=_build_sprite_normal)
						{
							cross_product3d(&basis.forward, &basis.left, &basis.up);
							fade *= build_sprite_compute_vertex_fade(shader->effect.framebuffer_fade_mode, &origin, &basis.up);
						}

						color_pixel = real_argb_color_to_pixel32(color);

						shader = data->shader;
						if (shader && shader->effect.framebuffer_blend_function!=0 && !TEST_FLAG(shader->effect.flags, 1))
						{
							pixel_alpha = (byte)(fade*255.0f);
						}
						else
						{
							pixel_alpha = (byte)((color_pixel>>24)*fade);
						}

						color_pixel = (color_pixel&0x00FFFFFF)|((unsigned long)pixel_alpha<<24);

						for (vertex_index = 0; vertex_index<4; vertex_index++)
						{
							real u = ((vertex_index^(vertex_index>>1))&1) ? sprite->bounds.x1 : sprite->bounds.x0;
							real v = TEST_FLAG(vertex_index, 1) ? sprite->bounds.y0 : sprite->bounds.y1;
							real delta_x = u-(sprite->bounds.x0+sprite->registration_point.x);
							real delta_y = sprite->registration_point.y+sprite->bounds.y0-v;
							real x_sin = delta_x*rotation_sine;

							delta_x = delta_x*rotation_cosine-delta_y*rotation_sine;
							delta_y = delta_y*rotation_cosine+x_sin;

							if (TEST_FLAG(flags, _build_sprite_u_mirror_bit))
							{
								delta_x = -delta_x;
							}
							if (TEST_FLAG(flags, _build_sprite_v_mirror_bit))
							{
								delta_y = -delta_y;
							}

							if (TEST_FLAG(data->flags, _build_sprites_screen_space_bit))
							{
								struct build_sprite_screen_vertex *vertex = &((struct build_sprite_screen_vertex *)group->vertices)[first_vertex];

								vertex->position.x = delta_x*scale+origin.x;
								vertex->position.y = delta_y*scale+origin.y;
								vertex->texcoord.x = u;
								vertex->texcoord.y = v;
								vertex->color = color_pixel;
							}
							else
							{
								struct build_sprite_vertex *vertex = &((struct build_sprite_vertex *)group->vertices)[first_vertex];
								real_point3d point;

								point.x = (basis.forward.i*delta_x+basis.left.i*delta_y)*scale+origin.x;
								point.y = (basis.forward.j*delta_x+basis.left.j*delta_y)*scale+origin.y;
								point.z = (basis.forward.k*delta_x+basis.left.k*delta_y)*scale+origin.z;
								real_rectangle3d_enclose_point(&bounds, &point);

								vertex->texcoord.x = u;
								vertex->position = point;
								vertex->texcoord.y = v;
								vertex->color = color_pixel;
							}

							first_vertex++;
						}

						data->centroid.x += origin.x;
						data->centroid.y += origin.y;
						data->centroid.z += origin.z;
						group->sprite_count++;
						data->sprite_count++;

						if (!TEST_FLAG(data->flags, _build_sprites_screen_space_bit))
						{
							real coverage = render_frustum_cube_view_fraction(&render.frustum, &bounds);

							build_sprite_globals.screen_coverage += coverage;

							if (coverage>0.5f && build_sprite_globals.big_sprite_count++>10)
							{
								group->sprite_count--;
								data->sprite_count--;

								if (debug_sprites)
								{
									struct build_sprite_vertex *vertices = (struct build_sprite_vertex *)group->vertices;
									real_point3d points[4];

									matrix4x3_transform_point(&render.frustum.view_to_world, &vertices[first_vertex-4].position, &points[0]);
									matrix4x3_transform_point(&render.frustum.view_to_world, &vertices[first_vertex-3].position, &points[1]);
									matrix4x3_transform_point(&render.frustum.view_to_world, &vertices[first_vertex-2].position, &points[2]);
									matrix4x3_transform_point(&render.frustum.view_to_world, &vertices[first_vertex-1].position, &points[3]);
									rasterizer_debug_line(&points[0], &points[1], global_real_argb_white);
									rasterizer_debug_line(&points[0], &points[2], global_real_argb_white);
									rasterizer_debug_line(&points[2], &points[3], global_real_argb_white);
									rasterizer_debug_line(&points[3], &points[1], global_real_argb_white);
								}
							}
						}
					}
				}
			}
		}
	}
	else
	{
		error(_error_silent, "build_sprite sprite count exceeded.");
	}

	return;
}

void build_sprite_rotational(
	struct build_sprite_data *data,
	unsigned long flags,
	short first_sequence_index,
	short sprite_index,
	real_point3d const *untransformed_origin,
	real_vector3d const *untransformed_axis_of_rotation,
	real rotation,
	real scale,
	real_argb_color const *color,
	real fade)
{
	real_point3d origin;
	real_vector3d axis_of_rotation;
	real pitch;
	real sideways_fraction;

	match_assert(THIS_FILE, 646, data);
	match_assert(THIS_FILE, 647, untransformed_origin);
	match_assert(THIS_FILE, 648, untransformed_axis_of_rotation);

	if (!color)
	{
		color = global_real_argb_white;
	}

	build_sprite_transform_origin_and_direction(data, flags&FLAG(_build_sprite_rotational_viewer_space_bit),
		untransformed_origin, untransformed_axis_of_rotation, &origin, &axis_of_rotation);
	pitch = angle_between_vectors3d((real_vector3d const *)&origin, &axis_of_rotation)-_pi/2.0f;
	sideways_fraction = pitch*pitch*(1.0f/((_pi/2.0f)*(_pi/2.0f)));
	sideways_fraction = PIN(sideways_fraction, 0.0f, 1.0f);

	if (sideways_fraction>0.05f)
	{
		unsigned long viewer_flags = FLAG(_build_sprite_viewer_space_bit);
		short sprite_count = (short)TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(data->bitmap_group_index)->sequences,
			first_sequence_index+1, struct bitmap_group_sequence)->sprites.count;
		short sprite;
		real out_rotation;

		if (TEST_FLAG(flags, _build_sprite_rotational_sideways_rotation_animates_bit))
		{
			sprite = (short)(sprite_index+fmod(sprite_count*one_over_full_circle*rotation+0.5f, sprite_count));
			out_rotation = 0.0f;

			if (pitch<0.0f)
			{
				sprite = sprite_count-sprite_index;
			}
		}
		else
		{
			sprite = sprite_index;
			out_rotation = rotation;

			if (pitch<0.0f)
			{
				SET_FLAG(viewer_flags, _build_sprite_u_mirror_bit, TRUE);
			}
		}

		build_sprite(data, _build_sprite_normal, first_sequence_index+1, sprite, &origin, NULL, out_rotation, scale, color,
			sideways_fraction*fade, viewer_flags);
	}

	if (1.0f-sideways_fraction>0.05f)
	{
		short sprite_count = (short)TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(data->bitmap_group_index)->sequences,
			first_sequence_index, struct bitmap_group_sequence)->sprites.count;

		build_sprite(data, _build_sprite_normal, first_sequence_index,
			(short)fmod(sprite_count*one_over_full_circle*rotation+0.5f, sprite_count), &origin, NULL,
			arctangent(axis_of_rotation.j, axis_of_rotation.i), scale, color, (1.0f-sideways_fraction)*fade,
			FLAG(_build_sprite_viewer_space_bit));
	}

	return;
}
