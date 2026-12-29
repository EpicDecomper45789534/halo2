/* ---------- headers */

#include <math.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps_inlines.h"
#include "effects/lens_flare_definitions.h"
#include "main/main.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_lights.c"

enum
{
	MAXIMUM_LIGHTS_PER_MAP = 896,
	MAXIMUM_QUEUED_LENS_FLARES = 8,
	MAXIMUM_RENDERED_LENS_FLARES = 1024,
	MAXIMUM_WINDOWS = 4
};

/* lens_flare_definition.occlusion_offset_direction */
enum
{
	_lens_flare_occlusion_offset_toward_viewer = 0,
	_lens_flare_occlusion_offset_marker_forward,
	_lens_flare_occlusion_offset_none
};

/* lens_flare_definition.corona_rotation_function */
enum
{
	_corona_rotation_function_none = 0,
	_corona_rotation_function_marker_and_camera,
	_corona_rotation_function_marker_direction,
	_corona_rotation_function_marker_and_position,
	_corona_rotation_function_position
};

/* ---------- types */

struct light_occlusion_data
{
	short identifier;
	byte results[MAXIMUM_QUEUED_LENS_FLARES][MAXIMUM_WINDOWS];
};

/* ---------- prototypes */

static struct rasterizer_lens_flare_submit_parameters *lens_flare_parameters_get(short lens_flare_index);
static byte *lens_flare_occlusion_test_results_get(struct rasterizer_lens_flare_submit_parameters const *lens_flare_parameters);

/* ---------- globals */

struct rasterizer_lights rasterizer_lights;

static byte local_structure_occlusion_results[MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE + MAXIMUM_QUEUED_LENS_FLARES][MAXIMUM_WINDOWS];
static struct light_occlusion_data local_light_occlusion_data[MAXIMUM_LIGHTS_PER_MAP];
static struct rasterizer_lens_flare_submit_parameters local_lens_flares[MAXIMUM_RENDERED_LENS_FLARES];
static long local_lens_flare_count;
static boolean local_lens_flare_overflow_reported;

/* ---------- code */

boolean screenshot_in_progress(void)
{
	return global_screenshot_count > 1 || global_screenshot_count == 1 && global_screenshot_size > 1;
}

static struct rasterizer_lens_flare_submit_parameters *lens_flare_parameters_get(
	short lens_flare_index)
{
	match_assert(THIS_FILE, 67, lens_flare_index>=0 && lens_flare_index<local_lens_flare_count);

	return &local_lens_flares[lens_flare_index];
}

static byte *lens_flare_occlusion_test_results_get(
	struct rasterizer_lens_flare_submit_parameters const *lens_flare_parameters)
{
	match_assert(THIS_FILE, 76, lens_flare_parameters);

	if (lens_flare_parameters->light_index & 0x8000)
	{
		long window_index = lens_flare_parameters->compressed_window_index & _lens_flare_window_index_mask;
		long structure_lens_flare_index = ((lens_flare_parameters->light_index & 0x7fff) << 16) | lens_flare_parameters->lens_flare_index;

		match_assert(THIS_FILE, 87, window_index>=0 && window_index<MAXIMUM_WINDOWS);
		match_assert(THIS_FILE, 88, structure_lens_flare_index>=0 && structure_lens_flare_index<(MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE+MAXIMUM_QUEUED_LENS_FLARES));

		return &local_structure_occlusion_results[structure_lens_flare_index][window_index];
	}

	match_assert(THIS_FILE, 94, lens_flare_parameters->light_index>=0 && lens_flare_parameters->light_index<MAXIMUM_LIGHTS_PER_MAP);

	return &local_light_occlusion_data[lens_flare_parameters->light_index].results[lens_flare_parameters->lens_flare_index][lens_flare_parameters->compressed_window_index & _lens_flare_window_index_mask];
}

void rasterizer_lights_reset_for_new_map(
	void)
{
	/* one element more than the array has */
	csmemset(local_light_occlusion_data, 0, (MAXIMUM_LIGHTS_PER_MAP + 1) * sizeof(local_light_occlusion_data[0]));
	csmemset(local_structure_occlusion_results, 0, sizeof(local_structure_occlusion_results));
	local_lens_flare_count = 0;
}

void rasterizer_lights_begin_for_new_frame(
	void)
{
	rasterizer_profile_begin(0x18);

	if (rasterizer_debug_options.draw_lens_flares && !screenshot_in_progress())
	{
		short lens_flare_index;

		for (lens_flare_index = 0; lens_flare_index < local_lens_flare_count; lens_flare_index++)
		{
			struct rasterizer_lens_flare_submit_parameters *lens_flare = lens_flare_parameters_get(lens_flare_index);
			byte *results = lens_flare_occlusion_test_results_get(lens_flare);
			byte value = 0;

			if (lens_flare->internal__occlusion_pixels > 0)
			{
				long fraction = (rasterizer_widget_get_occlusion_test_result(lens_flare_index) * 255 +
					(lens_flare->internal__occlusion_pixels >> 1)) / lens_flare->internal__occlusion_pixels;

				value = (byte)(fraction < 255 ? fraction : 255);
			}

			if (value == 0)
			{
				*results = 0;
			}
			else if (value > *results)
			{
				*results = (*results * 3 + value) / 4;
			}
			else if (value < *results)
			{
				*results = (*results + value) / 2;
			}
		}

		local_lens_flare_count = 0;
	}

	rasterizer_profile_end(0x18);
}

void rasterizer_lights_begin(
	void)
{
	rasterizer_lights.light_count = 0;
}

long rasterizer_light_submit(
	struct rasterizer_light_submit_parameters const *parameters)
{
	long light_index = NONE;

	match_assert(THIS_FILE, 240, parameters);
	match_assert(THIS_FILE, 241, parameters->color.red >=0.0f && parameters->color.red <=1.0f);
	match_assert(THIS_FILE, 242, parameters->color.green>=0.0f && parameters->color.green<=1.0f);
	match_assert(THIS_FILE, 243, parameters->color.blue >=0.0f && parameters->color.blue <=1.0f);

	if (rasterizer_lights.light_count < MAXIMUM_RASTERIZER_LIGHTS)
	{
		light_index = rasterizer_lights.light_count++;
		rasterizer_lights.lights[light_index] = *parameters;

		if (rasterizer_debug_options.statistics_mode == 2)
		{
			rasterizer_frame_statistics.light_count++;
		}
	}
	else
	{
		error(_error_silent, "### ERROR too many lights submitted to window");
	}

	return light_index;
}

void rasterizer_lights_end(
	void)
{
}

static real lens_flare_evaluate_corona_rotation_function(
	struct rasterizer_lens_flare_submit_parameters const *lens_flare_parameters,
	short function)
{
	real y = 1.0f;
	real x = 0.0f;
	real angle = 0.0f;
	real_vector3d direction;
	real_vector3d vector;
	real_vector3d local_vector;

	match_assert(THIS_FILE, 118, lens_flare_parameters);

	direction = uncompress_int32_to_real_vector3d(lens_flare_parameters->compressed_direction);

	switch (function)
	{
	case _corona_rotation_function_none:
		break;
	case _corona_rotation_function_marker_and_camera:
		cross_product3d(&direction, &global_window_parameters.frustum.view_to_world.forward, &vector);
		cross_product3d(&vector, &direction, &vector);
		local_vector = global_window_parameters.camera.forward;
		x = dot_product3d(&vector, &local_vector);
		y = -dot_product3d(&direction, &local_vector);
		break;
	case _corona_rotation_function_marker_direction:
		local_vector.i = -direction.i;
		local_vector.j = -direction.j;
		local_vector.k = -direction.k;
		x = dot_product3d(&global_window_parameters.frustum.view_to_world.forward, &local_vector);
		y = -dot_product3d(&global_window_parameters.frustum.view_to_world.up, &local_vector);
		break;
	case _corona_rotation_function_marker_and_position:
		cross_product3d(&direction, &global_window_parameters.frustum.view_to_world.forward, &vector);
		cross_product3d(&vector, &direction, &vector);
		vector_from_points3d(&global_window_parameters.camera.position, &lens_flare_parameters->position, &local_vector);
		x = dot_product3d(&vector, &local_vector);
		y = -dot_product3d(&direction, &local_vector);
		break;
	case _corona_rotation_function_position:
		vector_from_points3d(&global_window_parameters.camera.position, &lens_flare_parameters->position, &local_vector);
		x = dot_product3d(&global_window_parameters.frustum.view_to_world.forward, &local_vector);
		y = -dot_product3d(&global_window_parameters.frustum.view_to_world.up, &local_vector);
		break;
	default:
		match_vassert(THIS_FILE, 151, FALSE, "### ERROR unsupported lens flare corona rotation function");
		break;
	}

	if (function != _corona_rotation_function_none && x != 0.0f)
	{
		angle = (real)atan2(x, y) * (1.0f / (2.0f * _pi));
	}

	return angle;
}

void rasterizer_lens_flare_submit(
	struct rasterizer_lens_flare_submit_parameters const *parameters)
{
	match_assert(THIS_FILE, 266, parameters);
	match_assert(THIS_FILE, 267, parameters->definition);
	match_assert(THIS_FILE, 268, (parameters->compressed_window_index&_lens_flare_window_index_mask)==global_window_parameters.window_index);

	if (rasterizer_debug_options.draw_lens_flares && !screenshot_in_progress() && global_window_parameters.rasterizer_target == 0)
	{
		if (local_lens_flare_count < MAXIMUM_RENDERED_LENS_FLARES)
		{
			real_vector3d to_lens_flare;

			vector_from_points3d(&global_window_parameters.camera.position, &parameters->position, &to_lens_flare);

			if ((parameters->definition->far_fade_distance == 0.0f ||
				dot_product3d(&global_window_parameters.camera.forward, &to_lens_flare) < parameters->definition->far_fade_distance) &&
				(parameters->compressed_light_color & 0xFF000000) > 0)
			{
				short lens_flare_index = (short)local_lens_flare_count++;
				struct rasterizer_lens_flare_submit_parameters *lens_flare = lens_flare_parameters_get(lens_flare_index);

				csmemcpy(lens_flare, parameters, sizeof(struct rasterizer_lens_flare_submit_parameters));

				if (parameters->light_identifier == NONE)
				{
					if (parameters->light_index == NONE)
					{
						lens_flare->light_index = (short)0x8000;

						match_assert(THIS_FILE, 310, parameters->lens_flare_index>=0 && parameters->lens_flare_index<MAXIMUM_QUEUED_LENS_FLARES);
					}
					else
					{
						long structure_lens_flare_index = (parameters->light_index << 16) | parameters->lens_flare_index;

						match_assert(THIS_FILE, 321, structure_lens_flare_index>=0 && structure_lens_flare_index<MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE);

						lens_flare->lens_flare_index = (short)(structure_lens_flare_index + MAXIMUM_QUEUED_LENS_FLARES);
						lens_flare->light_index = (short)((structure_lens_flare_index >> 16) | 0x8000);
					}
				}
				else
				{
					struct light_occlusion_data *light = &local_light_occlusion_data[lens_flare->light_index];

					match_assert(THIS_FILE, 338, parameters->light_index>=0 && parameters->light_index<MAXIMUM_LIGHTS_PER_MAP);

					if (parameters->light_identifier != light->identifier)
					{
						csmemset(light->results, 0, sizeof(light->results));
						light->identifier = lens_flare->light_identifier;
					}
				}

				if (rasterizer_debug_options.statistics_mode == 2)
				{
					rasterizer_frame_statistics.lens_flare_count++;
				}
			}
		}
		else if (!local_lens_flare_overflow_reported)
		{
			error(_error_silent, "### ERROR too many lens flares submitted to frame");
			local_lens_flare_overflow_reported = TRUE;
		}
	}
}

void rasterizer_lens_flare_submit_for_cluster(
	short cluster_index)
{
	if (rasterizer_debug_options.draw_lens_flares && !screenshot_in_progress())
	{
		struct structure_bsp *structure_bsp = global_structure_bsp_get();
		struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);
		long i;

		for (i = 0; i < cluster->lens_flare_marker_count; i++)
		{
			long marker_index = cluster->first_lens_flare_marker_index + i;
			struct structure_lens_flare_marker *marker = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flare_markers, marker_index, struct structure_lens_flare_marker);
			struct structure_lens_flare *lens_flare = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flares, (byte)marker->lens_flare_index, struct structure_lens_flare);
			struct rasterizer_lens_flare_submit_parameters parameters;
			real_vector3d forward;
			real_vector3d up;

			forward.i = marker->direction[0] * (1.0f / 127.0f);
			forward.j = marker->direction[1] * (1.0f / 127.0f);
			forward.k = marker->direction[2] * (1.0f / 127.0f);

			perpendicular3d(&forward, &up);
			normalize3d(&forward);
			normalize3d(&up);

			parameters.compressed_direction = compress_real_vector3d_to_int32_clamp(&forward);
			parameters.compressed_up = compress_real_vector3d_to_int32_clamp(&up);
			parameters.definition = (struct lens_flare_definition *)tag_get(LENS_FLARE_DEFINITION_TAG, lens_flare->lens_flare.index);
			parameters.position = marker->position;
			parameters.compressed_light_color = 0xFFFFFFFF;
			parameters.light_identifier = NONE;
			parameters.light_index = (short)(marker_index >> 16);
			parameters.lens_flare_index = (short)marker_index;
			parameters.compressed_window_index = (byte)render.window_index;
			parameters.compressed_light_scale = 0;

			rasterizer_lens_flare_submit(&parameters);
		}
	}
}

void rasterizer_lens_flares_submit_occlusion_tests(
	void)
{
	rasterizer_profile_begin(0x17);

	if (rasterizer_debug_options.draw_lens_flares && !screenshot_in_progress() &&
		global_window_parameters.rasterizer_target == 0 && local_lens_flare_count > 0)
	{
		short lens_flare_index;

		rasterizer_widget_begin(_rasterizer_widget_type_occlusion_test, 1);

		for (lens_flare_index = 0; lens_flare_index < local_lens_flare_count; lens_flare_index++)
		{
			struct rasterizer_lens_flare_submit_parameters *lens_flare = lens_flare_parameters_get(lens_flare_index);
			struct lens_flare_definition const *definition = lens_flare->definition;
			real_vector3d direction = uncompress_int32_to_real_vector3d(lens_flare->compressed_direction);

			if ((lens_flare->compressed_window_index & _lens_flare_window_index_mask) == global_window_parameters.window_index)
			{
				real radius = definition->occlusion_radius;
				real_point3d point;

				switch (definition->occlusion_offset_direction)
				{
				case _lens_flare_occlusion_offset_toward_viewer:
					point_from_line3d(&lens_flare->position, &global_window_parameters.camera.forward, -definition->occlusion_radius, &point);
					break;
				case _lens_flare_occlusion_offset_marker_forward:
					point_from_line3d(&lens_flare->position, &direction, definition->occlusion_radius * 1.414213562f, &point);
					break;
				case _lens_flare_occlusion_offset_none:
					point = lens_flare->position;
					break;
				default:
					match_vassert(THIS_FILE, 482, FALSE, "### ERROR unsupported lens flare occlusion offset direction");
					break;
				}

				lens_flare->internal__occlusion_pixels = rasterizer_widget_submit_occlusion_test(&point, radius, lens_flare_index);
			}
		}

		rasterizer_widget_end();
	}

	rasterizer_profile_end(0x17);
}

void rasterizer_lens_flares_draw(
	void)
{
	rasterizer_profile_begin(0x19);

	if (rasterizer_debug_options.draw_lens_flares && global_window_parameters.rasterizer_target == 0 && local_lens_flare_count > 0)
	{
		short lens_flare_index;

		rasterizer_widget_begin(_rasterizer_widget_type_sprite, 0);

		for (lens_flare_index = 0; lens_flare_index < local_lens_flare_count; lens_flare_index++)
		{
			struct rasterizer_lens_flare_submit_parameters *lens_flare = lens_flare_parameters_get(lens_flare_index);
			byte *results = lens_flare_occlusion_test_results_get(lens_flare);
			real_vector3d direction = uncompress_int32_to_real_vector3d(lens_flare->compressed_direction);

			if ((lens_flare->compressed_window_index & _lens_flare_window_index_mask) == global_window_parameters.window_index)
			{
				struct lens_flare_definition const *definition = lens_flare->definition;

				if (lens_flare->internal__occlusion_pixels > 0 &&
					(byte)(lens_flare->compressed_light_color >> 24) > 0 &&
					definition->reflections.count > 0)
				{
					real_point3d position = lens_flare->position;
					real_vector3d to_lens_flare;
					real_vector3d reflection_vector;
					real occlusion;
					real depth;
					real intensity;
					real distance_fade;
					real rotation;
					real screen_angle;
					real scale;
					real offset;
					real brightness_factors[4];

					vector_from_points3d(&global_window_parameters.camera.position, &position, &to_lens_flare);
					occlusion = *results * (1.0f / 255.0f);
					depth = dot_product3d(&to_lens_flare, &global_window_parameters.camera.forward);
					reflection_vector.i = global_window_parameters.camera.forward.i * depth - to_lens_flare.i;
					reflection_vector.j = global_window_parameters.camera.forward.j * depth - to_lens_flare.j;
					reflection_vector.k = global_window_parameters.camera.forward.k * depth - to_lens_flare.k;
					reflection_vector.i += reflection_vector.i;
					reflection_vector.j += reflection_vector.j;
					reflection_vector.k += reflection_vector.k;

					if (definition->far_fade_distance > 0.0f)
					{
						distance_fade = PIN((depth - definition->far_fade_distance) / (definition->near_fade_distance - definition->far_fade_distance), 0.0f, 1.0f);
					}
					else
					{
						distance_fade = 1.0f;
					}

					intensity = uncompress_int8_to_real((byte)(lens_flare->compressed_light_color >> 24)) * occlusion * distance_fade;
					rotation = lens_flare_evaluate_corona_rotation_function(lens_flare, definition->corona_rotation_function) *
						definition->corona_rotation_function_scale;
					screen_angle = (real)atan2(
						dot_product3d(&to_lens_flare, &global_window_parameters.frustum.view_to_world.forward),
						dot_product3d(&to_lens_flare, &global_window_parameters.frustum.view_to_world.left)) * (180.0f / _pi);
					scale = 1.0f / (definition->runtime_cosine_falloff_angle - definition->runtime_cosine_cutoff_angle);
					offset = -(scale * definition->runtime_cosine_cutoff_angle);
					normalize3d(&to_lens_flare);

					brightness_factors[0] = 1.0f;
					brightness_factors[1] = PIN(offset - scale * dot_product3d(&global_window_parameters.camera.forward, &direction), 0.0f, 1.0f);
					brightness_factors[2] = PIN(offset - scale * dot_product3d(&to_lens_flare, &direction), 0.0f, 1.0f);
					brightness_factors[3] = PIN(scale * dot_product3d(&global_window_parameters.camera.forward, &to_lens_flare) + offset, 0.0f, 1.0f);

					if (intensity > 0.0f)
					{
						real light_scale = uncompress_int8_to_real(lens_flare->compressed_light_scale);
						short reflection_index;

						for (reflection_index = 0; reflection_index < definition->reflections.count; reflection_index++)
						{
							struct lens_flare_reflection const *reflection = TAG_BLOCK_GET_ELEMENT(&definition->reflections, reflection_index, struct lens_flare_reflection);
							real brightness;

							brightness = ((reflection->brightness_upper_bound - reflection->brightness_lower_bound) * light_scale + reflection->brightness_lower_bound) *
								brightness_factors[reflection->brightness_scaled_by] * intensity;

							if (reflection_index == 0)
							{
								intensity = brightness;
							}

							if (brightness > 0.0f)
							{
								real radius = (reflection->radius_upper_bound - reflection->radius_lower_bound) * light_scale + reflection->radius_lower_bound;
								pixel32 color;
								real tint_factor;
								real sprite_rotation;
								real_vector2d sprite_scale;
								real_point3d sprite_position;

								if (reflection->tint_color.alpha == 0.0f && reflection->tint_color.red == 0.0f &&
									reflection->tint_color.green == 0.0f && reflection->tint_color.blue == 0.0f)
								{
									color = (lens_flare->compressed_light_color & 0x00FFFFFF) | (compress_real_to_int8(brightness) << 24);
									tint_factor = 1.0f;
								}
								else
								{
									real_argb_color tint;

									tint.alpha = brightness;
									tint.rgb = reflection->tint_color.rgb;

									if (reflection->animation_function > 1)
									{
										real_argb_color animation_color;
										real fraction;

										match_assert(THIS_FILE, 651, reflection->animation_period!=0.0f);

										fraction = periodic_function_evaluate(reflection->animation_function,
											(global_frame_parameters.game_time_sec + reflection->animation_phase) / reflection->animation_period);
										rgb_colors_interpolate(&animation_color.rgb, reflection->animation_interpolation_flags & 3,
											&reflection->animation_color_lower_bound.rgb, &reflection->animation_color_upper_bound.rgb, fraction);
										scalars_interpolate(reflection->animation_color_lower_bound.alpha, reflection->animation_color_upper_bound.alpha,
											fraction, &animation_color.alpha);

										match_assert(THIS_FILE, 667, animation_color.alpha>=0.0f && animation_color.alpha<=1.0f);
										match_assert(THIS_FILE, 667, animation_color.red >=0.0f && animation_color.red <=1.0f);
										match_assert(THIS_FILE, 667, animation_color.green>=0.0f && animation_color.green<=1.0f);
										match_assert(THIS_FILE, 670, animation_color.blue >=0.0f && animation_color.blue <=1.0f);

										tint.alpha *= animation_color.alpha;
										tint.red *= animation_color.red;
										tint.green *= animation_color.green;
										tint.blue *= animation_color.blue;
									}

									color = real_argb_color_to_pixel32(&tint);
									tint_factor = reflection->tint_color.alpha;
								}

								if (reflection_index == 0)
								{
									sprite_rotation = rotation + reflection->rotation_offset;
									sprite_scale.i = definition->horizontal_scale;
									sprite_scale.j = definition->vertical_scale;
								}
								else
								{
									sprite_rotation = reflection->rotation_offset;
									sprite_scale.i = 1.0f;
									sprite_scale.j = 1.0f;
								}

								if (TEST_FLAG(reflection->flags, _lens_flare_reflection_align_rotation_with_screen_center_bit))
								{
									sprite_rotation += screen_angle;
								}
								if (TEST_FLAG(reflection->flags, _lens_flare_reflection_radius_scaled_by_occlusion_bit))
								{
									radius *= (occlusion + 1.0f) * 0.5f;
								}
								if (TEST_FLAG(reflection->flags, _lens_flare_reflection_radius_scaled_by_distance_bit))
								{
									radius *= depth;
								}

								sprite_position.x = reflection_vector.i * reflection->position + position.x;
								sprite_position.y = reflection_vector.j * reflection->position + position.y;
								sprite_position.z = reflection_vector.k * reflection->position + position.z;

								if (rasterizer_widget_set_texture(0, definition->bitmap.index, reflection->bitmap_index))
								{
									break;
								}

								rasterizer_widget_set_tint_factor(tint_factor);
								rasterizer_set_stencil_mode(
									TEST_FLAG(reflection->flags, _lens_flare_reflection_occluded_by_solid_objects_bit) &&
									lens_flare->compressed_window_index & _lens_flare_first_person_bit ? 2 : 0);
								rasterizer_widget_draw_sprite3d(&sprite_position, radius, &sprite_scale,
									sprite_rotation * (_pi / 180.0f), color);
							}
						}
					}
				}
			}
		}

		rasterizer_set_stencil_mode(0);
		rasterizer_widget_end();

		if (rasterizer_debug_options.lens_flare_sun_glow_enabled)
		{
			for (lens_flare_index = 0; lens_flare_index < local_lens_flare_count; lens_flare_index++)
			{
				struct rasterizer_lens_flare_submit_parameters *lens_flare = lens_flare_parameters_get(lens_flare_index);

				if (lens_flare->internal__occlusion_pixels > 0 &&
					(lens_flare->compressed_window_index & _lens_flare_window_index_mask) == global_window_parameters.window_index &&
					(lens_flare->definition->occlusion_radius == 50.0f ||
					TEST_FLAG(lens_flare->definition->flags, _lens_flare_is_sun_bit)))
				{
					rasterizer_sun_glow_draw(lens_flare);
				}
			}
		}
	}

	rasterizer_profile_end(0x19);
}
