/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "objects/widgets/lightning.h"
#include "objects/widgets/lightning_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_profile.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\widgets\\lightning.c"

enum
{
	MAXIMUM_LIGHTNING_PER_MAP = 256,
	MAXIMUM_POINTS_PER_LIGHTNING = 4097
};

enum
{
	_rasterizer_lock_lightning = 12
};

/* ---------- types */

struct lightning_datum
{
	short identifier;
	word flags;
	long definition_index;
};

struct intermediate_lightning_point
{
	real_point3d position;
	real thickness;
	real_argb_color color;
	boolean valid;
};

struct lightning_vertex
{
	real_point3d position;
	real_point2d texcoord;
	pixel32 color;
};

/* ---------- prototypes */

static void lightning_offset_marker_position(real_point3d *position, real_matrix4x3 const *matrix, real_vector3d const *random_position_bounds);

/* ---------- globals */

static struct
{
	struct data_array *lightning_data;
} lightning_globals;

extern struct shader global_shader_effect_additive;

/* ---------- public code */

void lightnings_initialize(
	void)
{
	lightning_globals.lightning_data = game_state_data_new("lightnings", MAXIMUM_LIGHTNING_PER_MAP, sizeof(struct lightning_datum));
	match_assert(THIS_FILE, 50, lightning_globals.lightning_data);
}

void lightnings_dispose(
	void)
{
	return;
}

void lightnings_initialize_for_new_map(
	void)
{
	if (lightning_globals.lightning_data)
	{
		data_make_valid(lightning_globals.lightning_data);
	}
}

void lightnings_dispose_from_old_map(
	void)
{
	if (lightning_globals.lightning_data)
	{
		data_make_invalid(lightning_globals.lightning_data);
	}
}

long lightning_new(
	long definition_index)
{
	long lightning_index = datum_new(lightning_globals.lightning_data);

	if (lightning_index != NONE)
	{
		struct lightning_datum *lightning = (struct lightning_datum *)datum_get(lightning_globals.lightning_data, lightning_index);

		lightning->definition_index = definition_index;
	}

	return lightning_index;
}

void lightning_delete(
	long lightning_index)
{
	if (lightning_index != NONE)
	{
		datum_delete(lightning_globals.lightning_data, lightning_index);
	}
}

void lightning_render(
	long object_index,
	long lightning_index)
{
	return;
}

static void lightning_offset_marker_position(
	real_point3d *position,
	real_matrix4x3 const *matrix,
	real_vector3d const *random_position_bounds)
{
	real_vector3d offset;

	match_assert(THIS_FILE, 116, position);
	match_assert(THIS_FILE, 117, matrix);
	match_assert(THIS_FILE, 118, random_position_bounds);

	{
		real k = real_local_random();
		real j = real_local_random();
		real i = real_local_random();

		set_real_vector3d(&offset,
			(i * 2.0f - 1.0f) * random_position_bounds->i,
			(j * 2.0f - 1.0f) * random_position_bounds->j,
			(k * 2.0f - 1.0f) * random_position_bounds->k);
	}

	matrix4x3_transform_vector(matrix, &offset, &offset);

	position->x += offset.i;
	position->y += offset.j;
	position->z += offset.k;
}

void lightning_submit(
	long object_index,
	long lightning_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation)
{
	if (object_index != NONE && lightning_index != NONE)
	{
		struct lightning_datum *lightning = DATUM_GET(lightning_globals.lightning_data, lightning_index, struct lightning_datum);
		struct lightning_definition const *definition = (struct lightning_definition const *)tag_get(LIGHTNING_DEFINITION_TAG, lightning->definition_index);
		struct object_marker marker;

		if (definition->markers.count > 0 &&
			object_get_marker_by_name(object_index, TAG_BLOCK_GET_ELEMENT(&definition->markers, 0, struct lightning_marker_definition)->attachment_marker, &marker, 1) > 0)
		{
			struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(definition->map.index)->bitmaps, 0, struct bitmap_data);

			if (_texture_cache_bitmap_get_hardware_format(bitmap, FALSE, TRUE))
			{
				struct intermediate_lightning_point points[MAXIMUM_POINTS_PER_LIGHTNING];
				short i;

				for (i = 0; i < definition->count; i++)
				{
					short point_count = 0;
					real external_displacement_scale = 1.0f;
					boolean first_marker = TRUE;
					short marker_index;

					if (animation && animation->values && definition->jitter_scale_source >= 1 && definition->jitter_scale_source <= 4)
					{
						external_displacement_scale = animation->values[definition->jitter_scale_source - 1];
					}

					for (marker_index = 0; marker_index < definition->markers.count; marker_index++)
					{
						struct lightning_marker_definition const *marker_definition = TAG_BLOCK_GET_ELEMENT(&definition->markers, marker_index, struct lightning_marker_definition);

						if (first_marker)
						{
							csmemset(points, 0, sizeof(points));
							point_count = 0;
							object_get_marker_by_name(object_index, marker_definition->attachment_marker, &marker, 1);
							points[0].position = marker.matrix.position;
							lightning_offset_marker_position(&points[0].position, &marker.matrix, &marker_definition->random_position_bounds);
							points[0].thickness = marker_definition->thickness;
							points[0].color = marker_definition->tint;
							points[0].valid = TRUE;
							first_marker = FALSE;
						}

						if (!TEST_FLAG(marker_definition->flags, _lightning_marker_not_connected_to_next_marker_bit) &&
							marker_index != definition->markers.count - 1)
						{
							struct lightning_marker_definition const *next_marker_definition = TAG_BLOCK_GET_ELEMENT(&definition->markers, marker_index + 1, struct lightning_marker_definition);
							short octave_count = marker_definition->octaves_to_next_marker;
							short segment_point_count = FLAG(octave_count);
							real displacement_scale = 1.0f;
							real_vector3d up;
							short level;

							match_assert(THIS_FILE, 376, !points[point_count+segment_point_count].valid);

							object_get_marker_by_name(object_index, next_marker_definition->attachment_marker, &marker, 1);
							points[point_count + segment_point_count].position = marker.matrix.position;
							lightning_offset_marker_position(&points[point_count + segment_point_count].position, &marker.matrix, &next_marker_definition->random_position_bounds);
							points[point_count + segment_point_count].thickness = next_marker_definition->thickness;
							points[point_count + segment_point_count].color = next_marker_definition->tint;
							points[point_count + segment_point_count].valid = TRUE;

							vector_from_points3d(&points[point_count].position, &points[point_count + segment_point_count].position, &up);
							cross_product3d(&up, &render.camera.forward, &up);

							if (normalize3d(&up) == 0.0f)
							{
								up = *(real_vector3d const *)global_z_axis3d;
							}

							for (level = octave_count - 1; level >= 0; level--)
							{
								short segment_point_start_index = FLAG(level);
								short segment_point_step = 2 * segment_point_start_index;
								short segment_point_index;

								match_assert(THIS_FILE, 401, segment_point_start_index>0);

								for (segment_point_index = segment_point_start_index; segment_point_index < segment_point_count; segment_point_index += segment_point_step)
								{
									struct intermediate_lightning_point *previous_point = &points[point_count + segment_point_index - segment_point_start_index];
									struct intermediate_lightning_point *next_point = &points[point_count + segment_point_index + segment_point_start_index];
									struct intermediate_lightning_point *point = &points[point_count + segment_point_index];
									real t = (real)segment_point_index / (real)segment_point_count;
									real width = ((next_marker_definition->random_jitter_offset - marker_definition->random_jitter_offset) * t + marker_definition->random_jitter_offset) * displacement_scale * external_displacement_scale;
									real offset;
									real_vector3d displacement;

									match_assert(THIS_FILE, 419, !points[point_count+segment_point_index].valid);

									offset = real_local_random_range(-1.0f, 1.0f) * width;
									scale_vector3d(&up, offset, &displacement);

									set_real_point3d(&point->position,
										(previous_point->position.x + next_point->position.x) * 0.5f + displacement.i,
										(previous_point->position.y + next_point->position.y) * 0.5f + displacement.j,
										(previous_point->position.z + next_point->position.z) * 0.5f + displacement.k);
									point->thickness = (previous_point->thickness + next_point->thickness) * 0.5f;
									point->color.alpha = (previous_point->color.alpha + next_point->color.alpha) * 0.5f;
									point->color.red = (previous_point->color.red + next_point->color.red) * 0.5f;
									point->color.green = (previous_point->color.green + next_point->color.green) * 0.5f;
									point->color.blue = (previous_point->color.blue + next_point->color.blue) * 0.5f;
									point->valid = TRUE;
								}

								displacement_scale *= 0.5f;
							}

							point_count += FLAG(marker_definition->octaves_to_next_marker);
						}
						else
						{
							rasterizer_profile_lock_begin(_rasterizer_lock_lightning);

							if (point_count > 2)
							{
								long dynamic_vertex_buffer_index;

								point_count++;
								dynamic_vertex_buffer_index = rasterizer_dynamic_vertices_new(_rasterizer_vertex_type_dynamic_unlit, 2 * point_count);

								if (dynamic_vertex_buffer_index != NONE)
								{
									struct lightning_vertex *vertices = (struct lightning_vertex *)rasterizer_dynamic_vertices_lock(dynamic_vertex_buffer_index);
									real one_over_point_count = 1.0f / (real)point_count;
									real texture_offset = real_local_random();
									real external_thickness_scale = 1.0f;
									real_rgb_color const *external_color = global_real_rgb_white;
									real external_brightness_scale = 1.0f;
									real_rectangle3d bounds;
									real_point3d centroid;
									struct shader const *shader;
									short vertex_index;

									match_assert(THIS_FILE, 233, vertices);

									if (animation)
									{
										if (animation->values && definition->thickness_scale_source >= 1 && definition->thickness_scale_source <= 4)
										{
											external_thickness_scale = animation->values[definition->thickness_scale_source - 1];
										}

										if (animation->colors && definition->tint_modulation_source >= 1 && definition->tint_modulation_source <= 4)
										{
											external_color = &animation->colors[definition->tint_modulation_source - 1];
										}

										if (animation->values && definition->brightness_scale_source >= 1 && definition->brightness_scale_source <= 4)
										{
											external_brightness_scale = animation->values[definition->brightness_scale_source - 1];
										}
									}

									for (vertex_index = 0; vertex_index < point_count; vertex_index++)
									{
										struct intermediate_lightning_point const *previous_point = vertex_index > 0 ? &points[vertex_index - 1] : &points[vertex_index];
										struct intermediate_lightning_point const *next_point = vertex_index < point_count - 1 ? &points[vertex_index + 1] : &points[vertex_index];
										real thickness = external_thickness_scale * points[vertex_index].thickness;
										real u = (real)vertex_index * one_over_point_count;
										real_vector3d up;
										real_argb_color color;
										pixel32 pixel;

										match_assert(THIS_FILE, 274, points[vertex_index].valid);

										vector_from_points3d(&previous_point->position, &next_point->position, &up);
										cross_product3d(&up, &render.camera.forward, &up);
										fast_normalize3d(&up);

										color.alpha = external_brightness_scale * points[vertex_index].color.alpha;
										color.red = points[vertex_index].color.red * external_color->red;
										color.green = points[vertex_index].color.green * external_color->green;
										color.blue = points[vertex_index].color.blue * external_color->blue;
										pixel = real_argb_color_to_pixel32(&color);

										point_from_line3d(&points[vertex_index].position, &up, thickness, &vertices->position);
										vertices->texcoord.x = u + texture_offset;
										vertices->texcoord.y = 0.0f;
										vertices->color = pixel;
										vertices++;

										point_from_line3d(&points[vertex_index].position, &up, -thickness, &vertices->position);
										vertices->texcoord.x = u + texture_offset;
										vertices->texcoord.y = 1.0f;
										vertices->color = pixel;
										vertices++;

										if (vertex_index == 0)
										{
											bounds.x0 = bounds.x1 = points[vertex_index].position.x;
											bounds.y0 = bounds.y1 = points[vertex_index].position.y;
											bounds.z0 = bounds.z1 = points[vertex_index].position.z;
										}
										else
										{
											bounds.x0 = MIN(points[vertex_index].position.x, bounds.x0);
											bounds.y0 = MIN(points[vertex_index].position.y, bounds.y0);
											bounds.z0 = MIN(points[vertex_index].position.z, bounds.z0);
											bounds.x1 = MAX(points[vertex_index].position.x, bounds.x1);
											bounds.y1 = MAX(points[vertex_index].position.y, bounds.y1);
											bounds.z1 = MAX(points[vertex_index].position.z, bounds.z1);
										}
									}

									centroid.x = (bounds.x0 + bounds.x1) * 0.5f;
									centroid.y = (bounds.y0 + bounds.y1) * 0.5f;
									centroid.z = (bounds.z0 + bounds.z1) * 0.5f;

									shader = definition->shaders.count > 0 ?
										(struct shader const *)tag_block_get_element_with_size(&definition->shaders, 0, 0xb4) :
										&global_shader_effect_additive;

									rasterizer_dynamic_vertices_unlock(dynamic_vertex_buffer_index);
									rasterizer_dynamic_unlit_geometry_draw(shader, bitmap, animation, -2 * point_count, dynamic_vertex_buffer_index, 2 * point_count - 2, &centroid, 0);
									rasterizer_dynamic_vertices_delete(dynamic_vertex_buffer_index);
								}
							}

							first_marker = TRUE;
							rasterizer_profile_lock_end();
						}
					}
				}
			}
		}
	}
}
