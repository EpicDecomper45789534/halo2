#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <math.h> /* only for the number of its declarations: it decides the registers in some functions */
#include "render/render_lod_new.h"

#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "models/model_definitions.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_memory.h"
#include "render/render.h"
#include "render/render_objects.h"
#include "render/render_prt.h"
#include "render/shader_extern_info.h"
#include "units/units.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_lod_new.cpp"

enum
{
	k_render_frame_designator_window_shift = 30,
	k_render_frame_designator_frame_mask = MASK(k_render_frame_designator_window_shift),

	k_missing_geometry_warning_delay_in_frames = 256
};

/* What render_object_get_render_model_from_index says about a model. */
enum
{
	_render_model_first_person_scale_hack_bit = 0
};

/* ---------- prototypes */

bool render_lod_distances_valid(real const *max_distances);
char render_lod_new_get_last_level_of_detail_rendered(long object_index);
void render_lod_new_set_last_level_of_detail_rendered(long object_index, char level_of_detail);

/* ---------- globals */

static bool g_warn_about_missing_geometry = true;
static long g_missing_geometry_warning_delay = 0;

/* ---------- public code */

long render_lod_new_get_section_shader_override(
	render_lod_info *info,
	short index)
{
	match_assert(THIS_FILE, 406, index>=0 && index<k_number_of_render_object_effects);

	return info->effect_shader_indices[index];
}

void render_lod_new_compute_alpha_and_shadow_alpha(
	long object_index,
	real lod_distance,
	byte *desired_model_alpha,
	byte *desired_shadow_alpha)
{
	object_datum const *object = object_get(object_index);
	bool highest_level_of_detail = object->object.flags.test(_object_cinematic_lod_bit);

	highest_level_of_detail |= render.force_highest_level_of_detail;
	match_assert(THIS_FILE, 422, desired_model_alpha!=NULL && desired_shadow_alpha!=NULL);

	*desired_model_alpha = 0;
	*desired_shadow_alpha = 0;

	if (highest_level_of_detail)
	{
		*desired_model_alpha = BYTE_MAX;
		*desired_shadow_alpha = BYTE_MAX;
	}
	else
	{
		object_definition const *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 436, object_definition);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition const *model = model_definition_get(object_definition->object.model.index);
			s_model_level_of_detail const *level_of_detail = &model->level_of_detail;
			long ultimate_parent_object_index = object_get_ultimate_parent(object_index);
			real distance = lod_distance;

			if (ultimate_parent_object_index != object_index)
			{
				object_datum const *parent_object = object_get(ultimate_parent_object_index);
				::object_definition const *parent_object_definition = object_definition_get(parent_object->definition_index);

				if (parent_object_definition->object.model.index != NONE)
				{
					s_model_definition const *parent_model_definition = model_definition_get(parent_object_definition->object.model.index);

					level_of_detail = &parent_model_definition->level_of_detail;
				}
			}

			/* The original has an empty condition here, and never uses the distance. */
			if (ultimate_parent_object_index != object_index)
			{
			}

			{
				real shadow_alpha = 1.0f;
				real model_alpha = 1.0f;
				real minimum_shadow_alpha = 0.095f;
				real fade_range = object->object.bounding_sphere_radius * 7.0f;
				real transition_range = fade_range;
				real shadow_fade_begin_distance;
				long shadow_fade_level_of_detail = _geometry_detail_super_high - level_of_detail->shadow_fade_distance;

				if (shadow_fade_level_of_detail > 0)
				{
					shadow_fade_begin_distance = level_of_detail->cutoff_distances[PIN(shadow_fade_level_of_detail, 0, _geometry_detail_super_high)];
				}
				else
				{
					shadow_fade_begin_distance = k_real_max;
				}

				if (lod_distance >= shadow_fade_begin_distance + transition_range)
				{
					shadow_alpha = 0.0f;
				}
				else if (lod_distance > shadow_fade_begin_distance)
				{
					shadow_alpha = 1.0f - (lod_distance - shadow_fade_begin_distance) / transition_range;
					shadow_alpha = PIN(shadow_alpha, 0.0f, 1.0f);
				}

				if (shadow_alpha <= minimum_shadow_alpha)
				{
					shadow_alpha = 0.0f;
				}

				if (level_of_detail->disappear_distance > 0.0f)
				{
					if (lod_distance >= level_of_detail->disappear_distance)
					{
						model_alpha = 0.0f;
					}
					else if (lod_distance > level_of_detail->begin_fade_distance)
					{
						model_alpha = 1.0f - (lod_distance - level_of_detail->begin_fade_distance) / (level_of_detail->disappear_distance - level_of_detail->begin_fade_distance);
					}
				}

				*desired_model_alpha = (byte)(model_alpha * 255.0f);
				*desired_shadow_alpha = (byte)(shadow_alpha * 255.0f);
			}
		}
	}

	match_assert(THIS_FILE, 516, *desired_model_alpha>=0 && *desired_model_alpha<=BYTE_MAX);
	match_assert(THIS_FILE, 517, *desired_shadow_alpha>=0 && *desired_shadow_alpha<=BYTE_MAX);
}

/* ---------- private code */

bool render_lod_distances_valid(
	real const *max_distances)
{
	bool valid = false;

	match_assert(THIS_FILE, 1013, max_distances);
	if (max_distances[0] > 0.0f
		&& max_distances[1] <= max_distances[0]
		&& max_distances[2] <= max_distances[1]
		&& max_distances[3] <= max_distances[2]
		&& max_distances[4] <= max_distances[3]
		&& max_distances[5] == 0.0f)
	{
		valid = true;
	}

	return valid;
}

char render_lod_new_get_last_level_of_detail_rendered(
	long object_index)
{
	char level_of_detail = NONE;

	if (render_globals.player_window_index >= 0 && render_globals.player_window_index < MAXIMUM_PLAYER_WINDOWS)
	{
		level_of_detail = match_assert_return(THIS_FILE, 1150, render_object_get_render_state_last_level_of_detail(object_index))[render_globals.player_window_index];
	}

	return level_of_detail;
}

void render_lod_new_set_last_level_of_detail_rendered(
	long object_index,
	char level_of_detail)
{
	if (render_globals.player_window_index >= 0 && render_globals.player_window_index < MAXIMUM_PLAYER_WINDOWS)
	{
		match_assert_return(THIS_FILE, 1161, render_object_get_render_state_last_level_of_detail(object_index))[render_globals.player_window_index] = level_of_detail;
	}
}
