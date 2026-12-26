/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "ai/ai.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "cutscene/cinematics.h"
#include "editor/editor_stubs.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/hud_definitions.h"
#include "interface/ui_widget.h"
#include "items/projectiles.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/text_group.h"

#include <math.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cutscene\\cinematics.c"

enum
{
	NUMBER_OF_QUAD_VERTICES = 4
};

/* ---------- globals */

struct cinematic_globals_definition *cinematic_globals = NULL;

extern real_argb_color *global_rasterizer_model_ambient_reflection_tint;

/* ---------- code */

void cinematic_initialize(void)
{
	cinematic_globals = (struct cinematic_globals_definition *)game_state_malloc("cinematic globals", NULL, sizeof(struct cinematic_globals_definition));
	match_assert(THIS_FILE, 24, cinematic_globals);
}

void cinematic_dispose(void)
{
}

void cinematic_initialize_for_new_map(void)
{
	csmemset(cinematic_globals, 0, sizeof(struct cinematic_globals_definition));
	csmemset(cinematic_globals->active_titles, NONE, sizeof(cinematic_globals->active_titles));
}

void cinematic_dispose_from_old_map(void)
{
	cinematic_globals->letter_box = FALSE;
	cinematic_globals->cinematic_in_progress = FALSE;
}

void cinematic_start(void)
{
	player_input_enable(FALSE);
	ai_globals_dialogue_triggers_enabled(FALSE);
	cinematic_globals->letter_box = TRUE;
	cinematic_globals->letter_box_last_game_time = game_time_get();
	cinematic_globals->cinematic_in_progress = TRUE;
	projectiles_delete_all();
}

boolean cinematic_can_be_skipped(void)
{
	return cinematic_globals->cinematic_skip_in_progress;
}

void cinematic_skip_start(void)
{
	cinematic_globals->cinematic_skip_in_progress = TRUE;
}

void cinematic_skip_stop(void)
{
	cinematic_globals->cinematic_skip_in_progress = FALSE;
}

void cinematic_show_letterbox(boolean show)
{
	cinematic_globals->letter_box = show;

	if (show)
	{
		cinematic_globals->letter_box_last_game_time = game_time_get();
	}
}

void draw_quad(rectangle2d *rect, pixel32 color)
{
	struct scenario *scenario = global_scenario_get();
	struct game_globals *game_globals = scenario_get_game_globals();
	struct game_globals_rasterizer_data *rasterizer_game_globals = game_globals->rasterizer_data.count
		? TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, struct game_globals_rasterizer_data)
		: NULL;
	struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&((struct bitmap_group *)tag_get('bitm', rasterizer_game_globals->default_textures[0].index))->bitmaps, 1, struct bitmap_data);

	rasterizer_profile_lock_begin(8);

	{
		struct rasterizer_dynamic_screen_geometry_parameters parameters;
		struct dynamic_screen_vertex vertices[NUMBER_OF_QUAD_VERTICES];
		real_point2d points[NUMBER_OF_QUAD_VERTICES] =
		{
			{ rect->x0, rect->y0 },
			{ rect->x1, rect->y0 },
			{ rect->x1, rect->y1 },
			{ rect->x0, rect->y1 }
		};
		long vertex_index;

		for (vertex_index = 0; vertex_index < NUMBER_OF_QUAD_VERTICES; vertex_index++)
		{
			vertices[vertex_index].color = color;
			vertices[vertex_index].texcoord.x = 0.0f;
			vertices[vertex_index].texcoord.y = 0.0f;
			vertices[vertex_index].position = points[vertex_index];
		}

		csmemset(&parameters, 0, sizeof(parameters));
		parameters.framebuffer_blend_function = 0;
		parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
		parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
		parameters.meter_parameters = NULL;
		parameters.point_sampled = FALSE;
		parameters.map[0] = bitmap;
		rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
	}

	rasterizer_profile_lock_end();
}

void cinematic_force_title(short index)
{
	cinematic_globals->active_titles[0].title_index = index;
	cinematic_globals->active_titles[0].title_timer = 0;
}

void cinematic_suppress_bsp_object_creation(boolean suppress)
{
	cinematic_globals->cinematic_suppress_bsp_object_creation = suppress;
}

void cinematic_stop(void)
{
	cinematic_globals->letter_box = FALSE;
	player_input_enable(TRUE);
	ai_globals_dialogue_triggers_enabled(TRUE);
	cinematic_globals->cinematic_in_progress = FALSE;
	rasterizer_screen_effects_initialize_for_new_map();

	if (global_rasterizer_model_ambient_reflection_tint)
	{
		csmemset(global_rasterizer_model_ambient_reflection_tint, 0, sizeof(real_argb_color));
	}

	rasterizer_set_near_clip_distance(0.0f);
	display_errors_deferred_until_cinematic_stop();
}

boolean cinematic_in_progress(void)
{
	return cinematic_globals->cinematic_in_progress;
}

void cinematic_set_title_delayed(short index, real delay)
{
	short active_title_index;

	for (active_title_index = 0;
		active_title_index < MAXIMUM_ACTIVE_CINEMATIC_TITLES && cinematic_globals->active_titles[active_title_index].title_index != NONE;
		active_title_index++)
	{
	}

	if (active_title_index < MAXIMUM_ACTIVE_CINEMATIC_TITLES)
	{
		cinematic_globals->active_titles[active_title_index].title_index = index;
		cinematic_globals->active_titles[active_title_index].title_timer = (short)-fast_ftol(delay * TICKS_PER_SECOND);
	}
	else
	{
		error(_error_silent, "no free chapter title slots to display title '%s'",
			TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_chapter_titles, index, struct scenario_cutscene_title)->name);
	}
}

void cinematic_render(void)
{
	short active_title_index;

	if ((cinematic_globals->letter_box || cinematic_globals->letter_box_amount > 0.0f) && !ui_widgets_active())
	{
		real const time_step = 1.0f / TICKS_PER_SECOND;
		long game_time = game_time_get();
		long elapsed_ticks = game_time - cinematic_globals->letter_box_last_game_time;

		cinematic_globals->letter_box_last_game_time = game_time;

		if (cinematic_globals->letter_box)
		{
			cinematic_globals->letter_box_amount += elapsed_ticks * time_step;
			cinematic_globals->letter_box_amount = MIN(cinematic_globals->letter_box_amount, 1.0f);
		}
		else
		{
			cinematic_globals->letter_box_amount -= elapsed_ticks * time_step;
			cinematic_globals->letter_box_amount = MAX(cinematic_globals->letter_box_amount, 0.0f);
		}

		if (cinematic_globals->letter_box_amount > 0.0f)
		{
			rectangle2d bounds;
			real letter_box_scale = 0.125f * cinematic_globals->letter_box_amount;
			real height = render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0;

			bounds.x0 = (short)fast_ftol(render.camera.viewport_bounds.x0);
			bounds.x1 = (short)fast_ftol(render.camera.viewport_bounds.x1);
			bounds.y0 = (short)fast_ftol(render.camera.viewport_bounds.y0);
			bounds.y1 = (short)fast_ftol(render.camera.viewport_bounds.y0 + height * letter_box_scale);
			draw_quad(&bounds, 0xFF000000);

			bounds.x0 = (short)fast_ftol(render.camera.viewport_bounds.x0);
			bounds.x1 = (short)fast_ftol(render.camera.viewport_bounds.x1);
			bounds.y0 = (short)fast_ftol(render.camera.viewport_bounds.y1 - height * letter_box_scale);
			bounds.y1 = (short)fast_ftol(render.camera.viewport_bounds.y1);
			draw_quad(&bounds, 0xFF000000);
		}
	}

	for (active_title_index = 0; active_title_index < MAXIMUM_ACTIVE_CINEMATIC_TITLES; active_title_index++)
	{
		struct cinematic_title_datum *title_datum = &cinematic_globals->active_titles[active_title_index];

		if (title_datum->title_index != NONE)
		{
			long font_index = hud_globals->messaging.single_player_font.index;

			if (font_index != NONE)
			{
				struct scenario_cutscene_title *title = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_chapter_titles, title_datum->title_index, struct scenario_cutscene_title);
				long string_list_index = global_scenario_get()->ingame_help_text.index;

				if (string_list_index != NONE)
				{
					struct unicode_string_list_group_header *string_list = (struct unicode_string_list_group_header *)tag_get('ustr', string_list_index);

					if (title->text_index >= 0 && title->text_index < string_list->string_references.count)
					{
						rectangle2d *bounds = &title->bounds;
						real fade = 1.0f;
						real_argb_color text_color;
						pixel32 alpha;

						if (bounds->x1 == bounds->x0 || bounds->y1 == bounds->y0)
						{
							bounds = &hud_globals->defaults.default_title_bounds;
						}

						if (!game_in_editor())
						{
							if (title_datum->title_timer < title->fade_in_time)
							{
								fade = title_datum->title_timer / title->fade_in_time;
							}
							else if (title_datum->title_timer > title->up_time)
							{
								fade = 1.0f - (title_datum->title_timer - title->up_time) / title->fade_out_time;
							}

							fade = PIN(fade, 0.0f, 1.0f);
						}

						pixel32_to_real_argb_color(title->foreground_color, &text_color);
						text_color.alpha *= fade;

						if (fabs(text_color.red - 1.0f) < _real_epsilon && fabs(text_color.green - 1.0f) < _real_epsilon && fabs(text_color.blue - 1.0f) < _real_epsilon)
						{
							text_color.red = MIN(text_color.red, 0.8f);
							text_color.green = MIN(text_color.green, 0.8f);
							text_color.blue = MIN(text_color.blue, 0.8f);
						}

						draw_string_set_draw_mode(font_index, title->style - 1, title->justification, title->text_flags, &text_color);
						alpha = PIN(fast_ftol((byte)(title->shadow_color >> 24) * fade), 0, UNSIGNED_CHAR_MAX);
						rasterizer_text_set_shadow_color((alpha << 24) | (title->shadow_color & 0xFFFFFF));
						rasterizer_draw_unicode_string(bounds, NULL, NULL, 0, unicode_string_list_get_string(string_list_index, title->text_index));
						rasterizer_text_set_shadow_color(0);

						title_datum->title_timer += game_time_get_paused() ? 0 : game_time_get_elapsed();

						if (!game_in_editor() && title_datum->title_timer >= title->up_time + title->fade_out_time)
						{
							title_datum->title_index = NONE;
							title_datum->title_timer = NONE;
						}
					}
				}
			}
		}
	}
}

void cinematic_set_title(short index)
{
	cinematic_set_title_delayed(index, 0.0f);
}
