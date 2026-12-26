/* ---------- headers */

#include "cseries/cseries.h"
#include <math.h>
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "objects/widgets/light_volume_definitions.h"
#include "objects/widgets/light_volumes.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\widgets\\light_volumes.c"

enum
{
	MAXIMUM_LIGHT_VOLUMES_PER_MAP = 256
};

/* ---------- types */

struct light_volume_datum
{
	short identifier;
	word flags;
	long definition_index;
};

/* ---------- prototypes */

static struct light_volume_frame *light_volume_interpolate_frames(struct light_volume_definition const *definition, long object_index);
static real pow1(real value, real exponent);
static void light_volume_render(long object_index, long light_volume_index);

/* ---------- globals */

static struct
{
	struct data_array *light_volume_data;
} light_volume_globals;

/* ---------- public code */

void light_volumes_initialize(
	void)
{
	light_volume_globals.light_volume_data = game_state_data_new("light volumes", MAXIMUM_LIGHT_VOLUMES_PER_MAP, sizeof(struct light_volume_datum));
	match_assert(THIS_FILE, 44, light_volume_globals.light_volume_data);
}

void light_volumes_dispose(
	void)
{
	return;
}

void light_volumes_initialize_for_new_map(
	void)
{
	if (light_volume_globals.light_volume_data)
	{
		data_make_valid(light_volume_globals.light_volume_data);
	}
}

void light_volumes_dispose_from_old_map(
	void)
{
	if (light_volume_globals.light_volume_data)
	{
		data_make_invalid(light_volume_globals.light_volume_data);
	}
}

long light_volume_new(
	long definition_index)
{
	long light_volume_index = datum_new(light_volume_globals.light_volume_data);

	if (light_volume_index != NONE)
	{
		struct light_volume_datum *light_volume = (struct light_volume_datum *)datum_get(light_volume_globals.light_volume_data, light_volume_index);

		light_volume->definition_index = definition_index;
	}

	return light_volume_index;
}

void light_volume_delete(
	long light_volume_index)
{
	if (light_volume_index != NONE)
	{
		datum_delete(light_volume_globals.light_volume_data, light_volume_index);
	}
}

static struct light_volume_frame *light_volume_interpolate_frames(
	struct light_volume_definition const *definition,
	long object_index)
{
	static struct light_volume_frame frame;
	struct light_volume_frame *result;

	match_assert(THIS_FILE, 110, definition);

	result = TAG_BLOCK_GET_ELEMENT(&definition->frames, 0, struct light_volume_frame);

	if (definition->frames.count > 1)
	{
		struct light_volume_frame const *frame0 = TAG_BLOCK_GET_ELEMENT(&definition->frames, 0, struct light_volume_frame);
		struct light_volume_frame const *frame1 = TAG_BLOCK_GET_ELEMENT(&definition->frames, 0, struct light_volume_frame);
		real value;

		if (object_get_function_value(object_index, definition->frame_animation_source - 1, &value))
		{
			real one_minus_value = 1.0f - value;

			result = &frame;
			frame.offset_from_marker = one_minus_value * frame0->offset_from_marker + value * frame1->offset_from_marker;
			frame.offset_exponent = one_minus_value * frame0->offset_exponent + value * frame1->offset_exponent;
			frame.length = one_minus_value * frame0->length + value * frame1->length;
			frame.radius_hither = one_minus_value * frame0->radius_hither + value * frame1->radius_hither;
			frame.radius_yon = one_minus_value * frame0->radius_yon + value * frame1->radius_yon;
			frame.radius_exponent = one_minus_value * frame0->radius_exponent + value * frame1->radius_exponent;
			frame.color_hither.alpha = one_minus_value * frame0->color_hither.alpha + value * frame1->color_hither.alpha;
			frame.color_hither.red = one_minus_value * frame0->color_hither.red + value * frame1->color_hither.red;
			frame.color_hither.green = one_minus_value * frame0->color_hither.green + value * frame1->color_hither.green;
			frame.color_hither.blue = one_minus_value * frame0->color_hither.blue + value * frame1->color_hither.blue;
			frame.color_yon.alpha = one_minus_value * frame0->color_yon.alpha + value * frame1->color_yon.alpha;
			frame.color_yon.red = one_minus_value * frame0->color_yon.red + value * frame1->color_yon.red;
			frame.color_yon.green = one_minus_value * frame0->color_yon.green + value * frame1->color_yon.green;
			frame.color_yon.blue = one_minus_value * frame0->color_yon.blue + value * frame1->color_yon.blue;
			frame.color_exponent = one_minus_value * frame0->color_exponent + value * frame1->color_exponent;
			frame.brightness_exponent = one_minus_value * frame0->brightness_exponent + value * frame1->brightness_exponent;
		}
	}
	else
	{
		result = TAG_BLOCK_GET_ELEMENT(&definition->frames, 0, struct light_volume_frame);
	}

	return result;
}

static real pow1(
	real value,
	real exponent)
{
	if (exponent != 1.0f)
	{
		value = (real)pow(value, exponent);
	}

	return value;
}

static void light_volume_render(
	long object_index,
	long light_volume_index)
{
	if (object_index != NONE && light_volume_index != NONE)
	{
		struct light_volume_datum *light_volume = DATUM_GET(light_volume_globals.light_volume_data, light_volume_index, struct light_volume_datum);
		struct light_volume_definition *definition = (struct light_volume_definition *)tag_get(LIGHT_VOLUME_DEFINITION_TAG, light_volume->definition_index);

		if (definition->count > 0 && definition->frames.count > 0)
		{
			struct light_volume_frame *frame = light_volume_interpolate_frames(definition, object_index);
			struct object_marker marker;
			real_vector3d vector;
			real cosine;
			real brightness;

			object_get_marker_by_name(object_index, definition->attachment_marker, &marker, 1);

			brightness = 1.0f;
			vector_from_points3d(&render.camera.position, &marker.matrix.position, &vector);
			cosine = ABS(dot_product3d(&render.camera.forward, &marker.matrix.forward));

			if (definition->far_fade_distance > 0.0f)
			{
				brightness *= PIN((dot_product3d(&render.camera.forward, &vector) - definition->far_fade_distance) / (definition->near_fade_distance - definition->far_fade_distance), 0.0f, 1.0f);
			}

			brightness = PIN((1.0f - cosine) * definition->perpendicular_brightness_scale + cosine * definition->parallel_brightness_scale, 0.0f, 1.0f) * brightness;

			{
				real external_scale = 1.0f;

				if (object_get_function_value(object_index, definition->brightness_scale_source - 1, &external_scale))
				{
					brightness *= external_scale;
				}
			}

			if (brightness > 0.0f &&
				(frame->color_hither.alpha > 0.0f || frame->color_yon.alpha > 0.0f) &&
				(frame->radius_hither > 0.0f || frame->radius_yon > 0.0f))
			{
				short i;
				short count = definition->count;

				rasterizer_widget_begin(5, 1);
				rasterizer_widget_set_texture(0, definition->map.index, definition->sequence_index);

				for (i = 0; i < count; i++)
				{
					real t = pow1((real)i / (real)(count - 1), frame->offset_exponent);
					real radius_fraction;
					real radius;
					real color_fraction;
					real brightness_fraction;
					real_point3d position;
					real_argb_color color;

					radius_fraction = pow1(t, frame->radius_exponent);
					radius = (1.0f - radius_fraction) * frame->radius_hither + radius_fraction * frame->radius_yon;
					color_fraction = pow1(t, frame->color_exponent);
					brightness_fraction = pow1(t, frame->brightness_exponent);
					point_from_line3d(&marker.matrix.position, &marker.matrix.forward, t * frame->length + frame->offset_from_marker, &position);
					rgb_colors_interpolate(&color.rgb, definition->flags & 3, &frame->color_hither.rgb, &frame->color_yon.rgb, color_fraction);
					color.alpha = (1.0f - brightness_fraction) * frame->color_hither.alpha + frame->color_yon.alpha * brightness_fraction;
					color.alpha *= brightness;

					rasterizer_widget_draw_sprite3d(&position, radius, NULL, 0.0f, real_argb_color_to_pixel32(&color));
				}

				rasterizer_widget_end();
			}
		}
	}
}

void light_volume_submit(
	long object_index,
	long light_volume_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation)
{
	if (object_index != NONE && light_volume_index != NONE)
	{
		struct light_volume_datum *light_volume = DATUM_GET(light_volume_globals.light_volume_data, light_volume_index, struct light_volume_datum);
		struct light_volume_definition *definition = (struct light_volume_definition *)tag_get(LIGHT_VOLUME_DEFINITION_TAG, light_volume->definition_index);

		if (definition->count > 0 && definition->frames.count > 0 &&
			(!definition->brightness_scale_source || !animation || animation->values[definition->brightness_scale_source - 1] > 0.0f))
		{
			struct object_marker marker;
			real_vector3d vector;

			object_get_marker_by_name(object_index, definition->attachment_marker, &marker, 1);
			vector_from_points3d(&render.camera.position, &marker.matrix.position, &vector);

			if (definition->far_fade_distance == 0.0f || dot_product3d(&render.camera.forward, &vector) < definition->far_fade_distance)
			{
				rasterizer_widget_submit(object_index, light_volume_index, &marker.matrix.position, light_volume_render);
			}
		}
	}
}
