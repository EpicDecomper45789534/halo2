#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_dynamic_reflect.h"
#include "rasterizer/rasterizer_memory.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_lod_new.h"
#include "render/render_objects.h"
#include "render/render_sky.h"
#include "render/render_visibility.h"
#include "render/shader_extern_info.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_objects.cpp"

static real const k_dead_biped_shadow_fade_begin_seconds = 2.0f;
static real const k_dead_biped_shadow_fade_end_seconds = 3.0f;
static real const k_lighting_refresh_minimum_distance = 0.05f;

/* ---------- macros */

#define object_render_state_get(index) (DATUM_GET(cached_object_render_states, index, object_render_state))

/* ---------- prototypes */

void interpolate_pixel32(pixel32 *current, pixel32 *desired, real maximum_speed);
static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color *desired, real maximum_speed);

/* ---------- globals */

s_render_object_globals render_object_globals;
bool debug_objects;
bool debug_inactive_objects;
bool render_debug_fake_lightprobes;
bool render_debug_object_lighting;
bool render_debug_object_lighting_refresh;
s_data_array *cached_object_render_states;

/* ---------- code */

void render_objects_initialize(void)
{
	cached_object_render_states = data_new("cached object render states", k_maximum_cached_object_render_states, sizeof(object_render_state), 0, THIS_FILE, 96, g_gamestate_allocation);
	match_assert(THIS_FILE, 97, cached_object_render_states);
	render_object_globals.first_person_camera_object_index = NONE;
}

void render_objects_dispose_from_old_map(void)
{
	if (cached_object_render_states && cached_object_render_states->valid)
	{
		data_make_invalid(cached_object_render_states);
	}
}

void render_objects_reset_render_state(long game_state_proc_flags)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_all, 0);

	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		object->object.cached_render_state_index = NONE;
	}
}

bool render_object_first_person_globals_valid(void)
{
	return object_try_and_get(render_object_globals.first_person_camera_object_index) != NULL;
}

char *render_object_get_render_state_last_permutations(long object_index)
{
	char *last_permutations = NULL;
	long render_state_index;

	if (render_globals.player_window_index >= 0 && render_globals.player_window_index < k_number_of_player_windows)
	{
		render_state_index = object_get_cached_render_state(object_index);

		if (render_state_index != NONE)
		{
			object_render_state *render_state = object_render_state_get(render_state_index);

			last_permutations = render_state->last_rendered_permutation_indices[render_globals.player_window_index];
		}
	}

	return last_permutations;
}

char *render_object_get_render_state_last_level_of_detail(long object_index)
{
	char *last_level_of_detail = NULL;
	long render_state_index = object_get_cached_render_state(object_index);

	if (render_state_index != NONE)
	{
		object_render_state *render_state = object_render_state_get(render_state_index);

		last_level_of_detail = render_state->last_level_of_detail_rendered;
	}

	return last_level_of_detail;
}

shader_extern_info *render_object_get_render_state_info(long object_index)
{
	shader_extern_info *render_info = NULL;
	long render_state_index = object_get_cached_render_state(object_index);

	if (render_state_index != NONE)
	{
		object_render_state *render_state = object_render_state_get(render_state_index);

		render_info = &render_state->render_info;
	}

	return render_info;
}

bool render_object_should_be_visible(long object_index, bool *is_first_person_object)
{
	bool visible = false;
	bool first_person = false;

	if (object_is_hidden(object_index))
	{
	}
	else if (!editor_should_render_object(object_index))
	{
	}
	else
	{
		visible = true;
		first_person = object_index == render_object_globals.first_person_camera_object_index;
	}

	if (is_first_person_object)
	{
		*is_first_person_object = first_person;
	}

	return visible;
}

bool render_object_should_be_lit(long object_index, light_definition const *light, long light_index, long light_object_index, bool *is_first_person_object)
{
	bool should_be_lit = false;

	if (render_object_should_be_visible(object_index, is_first_person_object))
	{
		should_be_lit = true;
	}

	return should_be_lit;
}

bool render_object_should_cast_shadow(long object_index, light_definition const *light, long light_index, long light_object_index)
{
	bool should_cast_shadow = false;

	if (object_is_hidden(object_index))
	{
	}
	else if (!editor_should_render_object(object_index))
	{
	}
	else
	{
		should_cast_shadow = true;
	}

	return should_cast_shadow;
}

void render_debug_objects(void)
{
	if (debug_objects)
	{
		render_visible_objects_iterate(object_type_render_debug, 0);
	}
}

long object_get_cached_render_state(long object_index);

void interpolate_pixel32(pixel32 *current, pixel32 *desired, real maximum_speed)
{
	real_rgb_color current_color;
	real_rgb_color desired_color;

	pixel32_to_real_rgb_color(*current, &current_color);
	pixel32_to_real_rgb_color(*desired, &desired_color);
	interpolate_real_rgb_color(&current_color, &desired_color, maximum_speed);
	*current = real_rgb_color_to_pixel32(&current_color);
}

static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color *desired, real maximum_speed)
{
	interpolate_scalar(&current->red, desired->red, maximum_speed);
	interpolate_scalar(&current->green, desired->green, maximum_speed);
	interpolate_scalar(&current->blue, desired->blue, maximum_speed);
}

bool render_object_is_first_person(long object_index)
{
	bool is_first_person = false;

	if (object_index != NONE && render.user_index != NONE && director_get_perspective(render.user_index) == _director_perspective_first_person)
	{
		long test_object = object_get_ultimate_parent(object_index);

		if (object_get_type(test_object) == _object_type_biped)
		{
			unit_datum const *unit = unit_get(test_object);
			long player_index = player_index_from_user_index(render.user_index);

			if (player_index == unit->unit.player_index)
			{
				is_first_person = true;
			}
		}
	}

	return is_first_person;
}

void render_object_invalidate_render_state(long object_index)
{
	long render_state_index = object_get_cached_render_state(object_index);

	if (render_state_index != NONE)
	{
		object_render_state *render_state = object_render_state_get(render_state_index);

		render_state->lighting_valid = false;
	}
}
