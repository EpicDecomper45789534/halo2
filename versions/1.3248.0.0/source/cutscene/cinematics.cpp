#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "camera/camera_scripting.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/controllers.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/new_hud.h"
#include "interface/user_interface.h"
#include "interface/user_interface_controller.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "main/console.h"
#include "main/loading.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_settings.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_light_suppression.h"
#include "render/render_lights.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "toolbox/stop_watch.h"
#include "units/biped_definitions.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cutscene\\cinematics.cpp"

enum
{
	k_maximum_active_cinematic_titles = 4,
	k_time_code_status_line_count = 1,
	k_quad_vertex_count = 4
};

enum e_letter_box_style
{
	_letter_box_16x9 = 0,
	_letter_box_academy,
	_letter_box_anamorphic_scope,
	k_number_of_letter_box_styles
};

static real const k_subtitle_fade_time = 1.5f;

/* only the game fits the subtitles to the size of the window */
#define SCALE_SUBTITLE(x) (x * new_hud_screen_scale)
#define SUBTITLE_SCALE new_hud_screen_scale

/* ---------- types */

struct s_cinematic_title_datum
{
	short title_index;
	short title_timer;
};

struct s_subtitle
{
	string_id string;
	real current_duration;
};

struct s_cinematic_globals_definition
{
	real letter_box_amount;
	byte unknown04[4];
	bool letter_box;
	bool unknown09;
	bool cinematic_in_progress;
	bool cinematic_skip_in_progress;
	bool cinematic_suppress_bsp_object_creation;
	s_cinematic_title_datum active_titles[k_maximum_active_cinematic_titles];
	s_subtitle subtitle;
	short letter_box_type;
	bool cinematic_is_outro;
};

static_assert(sizeof(s_cinematic_globals_definition) == 0x2C);

/* ---------- prototypes */

void cinematic_set_unknown_display_option(bool enabled);

/* ---------- globals */

bool g_enable_time_code;
s_cinematic_globals_definition *cinematic_globals;
long g_letter_box_style;
s_status_line g_time_code_status_line[k_time_code_status_line_count];
c_stop_watch_template<c_game_time_stop_watch_traits> g_time_code_stopwatch(0, true);

/* ---------- code */

/* the tools of 2007 play no cinematics and show no subtitles */

void cinematic_show_letterbox(bool show)
{
	cinematic_globals->letter_box = show;
	cinematic_set_unknown_display_option(!show);
}

void cinematic_show_letterbox_immediate(bool show)
{
	cinematic_globals->letter_box = show;
	cinematic_globals->letter_box_amount = show ? 1.0f : 0.0f;
	cinematic_set_unknown_display_option(!show);
}

void cinematic_set_title_delayed(short index, real delay)
{
	short active_title_index;

	for (active_title_index = 0; active_title_index < k_maximum_active_cinematic_titles && cinematic_globals->active_titles[active_title_index].title_index != NONE; active_title_index++)
	{
	}

	if (active_title_index < k_maximum_active_cinematic_titles)
	{
		cinematic_globals->active_titles[active_title_index].title_index = index;
		cinematic_globals->active_titles[active_title_index].title_timer = -game_seconds_to_ticks_round(delay);
	}
	else
	{
		error(_error_silent, "no free chapter title slots to display title '%s'",
			string_id_get_string_const(TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 562, global_scenario_get())->cutscene_chapter_titles, index, s_scenario_cutscene_title)->name));
	}
}

void cinematic_force_title(short index)
{
	cinematic_globals->active_titles[0].title_index = index;
	cinematic_globals->active_titles[0].title_timer = 0;
}

void cinematic_move_attached_objects(long object_index, string_id from_marker_label, string_id to_marker_label, string_id child_marker_label)
{
	if (object_index != NONE)
	{
		object_marker from_marker;

		if (object_get_markers_by_string_id(object_index, from_marker_label, &from_marker, 1) == 1)
		{
			object_datum const *object = object_get(object_index);
			long child_object_index = object->object.first_child_object_index;

			object_marker_begin();

			while (child_object_index != NONE)
			{
				object_datum const *child_object = object_get(child_object_index);
				long next_child_object_index = child_object->object.next_object_index;

				if (object_mark(child_object_index) && child_object->object.parent_node_index == from_marker.node_index)
				{
					object_detach(child_object_index);
					object_attach_to_marker(object_index, to_marker_label, child_object_index, child_marker_label);
				}

				child_object_index = next_child_object_index;
			}

			object_marker_end();
		}
	}
}

bool cinematic_in_progress(void)
{
	bool result = false;

	if (cinematic_globals)
	{
		result = cinematic_globals->cinematic_in_progress;
	}

	return result;
}

/* the name is ours */
bool campaign_cinematic_in_progress(void)
{
	bool result = false;

	if (game_in_progress() && game_is_campaign())
	{
		result = cinematic_in_progress();
	}

	return result;
}

void scripted_time_code_start(bool start)
{
	if (start)
	{
		g_time_code_stopwatch.start();
	}
	else
	{
		g_time_code_stopwatch.hold();
	}
}

void scripted_time_code_reset(void)
{
	if (g_time_code_stopwatch.paused())
	{
		g_time_code_stopwatch.stop();
	}
	else
	{
		g_time_code_stopwatch.reset();
	}
}

real cinematic_get_vertical_field_of_view(real horizontal)
{
	real width = (real)(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0);
	real height = (real)(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0);
	real aspect_ratio = 16.0f / 9.0f;

	if (width > 0.0f && height > 0.0f)
	{
		aspect_ratio = CLAMP(width / height, 0.2f, 5.0f);
	}

	real half_tangent = tangent(0.5f * horizontal);
	if (aspect_ratio > 16.0f / 9.0f)
	{
		half_tangent /= 16.0f / 9.0f;
	}
	else
	{
		half_tangent /= aspect_ratio;
	}
	return 2.0f * arctangent(half_tangent, 1.0f);
}

#undef memset
extern bool g_cinematic_map_flag;

void cinematic_initialize(void)
{
	cinematic_globals = (s_cinematic_globals_definition *)game_state_malloc("cinematic globals", NULL, sizeof(s_cinematic_globals_definition));
	match_malloc_assert(THIS_FILE, 208, cinematic_globals);
	memset(cinematic_globals, 0, sizeof(s_cinematic_globals_definition));

	status_lines_initialize(g_time_code_status_line, &g_enable_time_code, k_time_code_status_line_count);
}

void cinematic_dispose(void)
{
}

void cinematic_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 227, cinematic_globals);

	memset(cinematic_globals, 0, sizeof(s_cinematic_globals_definition));
	memset(cinematic_globals->active_titles, NONE, sizeof(cinematic_globals->active_titles));

	if (!game_in_editor() && hs_running_game_scripts() && game_is_campaign())
	{
		cinematic_globals->letter_box = true;
		cinematic_globals->letter_box_amount = 1.0f;
	}

	scripted_time_code_reset();
	g_cinematic_map_flag = false;
}

void cinematic_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 252, cinematic_globals);

	if (game_in_editor() || !hs_running_game_scripts() || !game_is_campaign())
	{
		cinematic_show_letterbox(false);
	}

	cinematic_globals->cinematic_in_progress = false;
	cinematic_globals->cinematic_is_outro = false;
	enable_render_light_suppressor();
}
