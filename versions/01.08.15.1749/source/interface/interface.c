/*
INTERFACE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_profile.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "camera/director.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "effects/effects.h"
#include "effects/particles.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging.h"
#include "interface/interface.h"
#include "interface/meters.h"
#include "interface/terminal.h"
#include "items/weapon_definitions.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\interface.c"

/* ---------- constants */

#define COLOR_TABLE_DEFINITION_TAG 'colo'

enum
{
	MAXIMUM_PROFILE_GRAPH_VALUES = 64,
	MAXIMUM_PROFILE_GRAPH_SAMPLES = 512,
	MAXIMUM_PROFILE_FRAME_MESSAGES = 48,
	MAXIMUM_PROFILE_FRAME_MESSAGE_LENGTH = 256,
	NUMBER_OF_PROFILE_STALL_TYPES = 27
};

/* ---------- types */

struct color_table_color
{
	char name[32];
	real_argb_color real_color;
};

struct color_table
{
	struct tag_block colors; /* color_table_color */
};

struct profile_graph_value
{
	char name[256];
	char short_name[256];
	real_argb_color const **color;
	short value;
	short section_index;
	boolean hide_if_overlapped;
	boolean active;
};

/* ---------- prototypes */

static long interface_get_weapon_hud_index(real *flashlight_power);
#ifdef DEBUG
static void render_debug_profile_stall_tick(real x, real scale, short stall_type, real_rectangle2d const *bounds, real *offset);
static void render_debug_profile(void);
#endif
static void interface_splitscreen_render(void);

/* ---------- globals */

#ifdef DEBUG
short profile_game_value_count = 3;
struct profile_graph_value profile_game_values[MAXIMUM_PROFILE_GRAPH_VALUES] =
{
	{ "game", "game", &global_real_argb_yellow, NONE, NONE, FALSE, TRUE },
	{ "objects_update", "objects", &global_real_argb_green, NONE, NONE, FALSE, TRUE },
	{ "ai_update", "ai", &global_real_argb_blue, NONE, NONE, FALSE, TRUE }
};
short profile_frame_value_count = 1;
struct profile_graph_value profile_frame_values[MAXIMUM_PROFILE_GRAPH_VALUES] =
{
	{ "frame", "frame", &global_real_argb_white, NONE, NONE, FALSE, TRUE }
};
short profile_graph_value_count = 14;
struct profile_graph_value profile_graph_values[MAXIMUM_PROFILE_GRAPH_VALUES] =
{
	{ "stall", "stall", &global_real_argb_red, NONE, NONE, FALSE, TRUE },
	{ "texture", "texture", &global_real_argb_orange, NONE, NONE, FALSE, TRUE },
	{ "render0", "window0", &global_real_argb_blue, NONE, NONE, FALSE, TRUE },
	{ "render0_1", "window1", &global_real_argb_lightblue, NONE, NONE, TRUE, TRUE },
	{ "render0_2", "window2", &global_real_argb_cyan, NONE, NONE, TRUE, TRUE },
	{ "render0_3", "window3", &global_real_argb_purple, NONE, NONE, TRUE, TRUE },
	{ "render0_3np", "overlay", &global_real_argb_salmon, NONE, NONE, TRUE, TRUE },
	{ "render", "render", &global_real_argb_violet, NONE, NONE, TRUE, TRUE },
	{ "game_render", "game", &global_real_argb_yellow, NONE, NONE, TRUE, TRUE },
	{ "load", "load", &global_real_argb_magenta, NONE, NONE, TRUE, TRUE },
	{ "frame", "time", &global_real_argb_white, NONE, NONE, TRUE, TRUE },
	{ "gpu", "gpu", &global_real_argb_green, NONE, NONE, FALSE, TRUE },
	{ "pushbuffer", "pushbuffer", &global_real_argb_darkgreen, NONE, NONE, FALSE, TRUE },
	{ "dt", "dt", &global_real_argb_grey, NONE, NONE, FALSE, TRUE }
};
#endif

/* ---------- public code */

void interface_initialize(void)
{
	terminal_initialize();
	hud_initialize();
	draw_string_initialize();
	meters_initialize();
	first_person_weapons_initialize();
}

void interface_dispose_from_old_map(void)
{
	draw_string_dispose_from_old_map();
	hud_dispose_from_old_map();
	first_person_weapons_dispose_from_old_map();
}

void interface_dispose(void)
{
	draw_string_dispose();
	terminal_dispose();
	hud_dispose();
	first_person_weapons_dispose();
}

long interface_get_tag_index(short interface_tag_index)
{
	struct game_globals *game_globals;
	struct game_globals_interface_tag_references *interface_tag_references;

	match_assert(THIS_FILE, 107, interface_tag_index>=0 && interface_tag_index<NUMBER_OF_INTERFACE_TAGS);

	game_globals = scenario_get_game_globals();
	interface_tag_references = game_globals->interface_tag_references.count != 0 ?
		TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->interface_tag_references, 0, struct game_globals_interface_tag_references) :
		NULL;

	return interface_tag_references->interface_tag_references[interface_tag_index].index;
}

real_argb_color *interface_get_real_argb_color(short interface_color_table_index, short color_index, real_argb_color *color)
{
	long tag_index = interface_get_tag_index(interface_color_table_index);

	color->blue = 1.0f;
	color->green = 1.0f;
	color->red = 1.0f;
	color->alpha = 1.0f;

	if (tag_index != NONE)
	{
		struct color_table *color_table = (struct color_table *)tag_get(COLOR_TABLE_DEFINITION_TAG, tag_index);

		if (color_table->colors.count != 0)
		{
			color_index = color_index % color_table->colors.count;
			*color = TAG_BLOCK_GET_ELEMENT(&color_table->colors, color_index, struct color_table_color)->real_color;
		}
	}

	return color;
}

void interface_set_bitmap_text_draw_mode(short interface_font_index, short style, short justification, unsigned long flags, short color_table_index, short color_index)
{
	real_argb_color color;
	long font_index = interface_get_tag_index(interface_font_index);

	interface_get_real_argb_color(color_table_index, color_index, &color);
	draw_string_set_draw_mode(font_index, style, justification, flags, &color);
}

static long interface_get_weapon_hud_index(real *flashlight_power)
{
	long player_index = local_player_get_player_index(render.local_player_index);
	long weapon_hud_index = NONE;
	real flashlight = 0.0f;

	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);
		short perspective = director_get_perspective(render.local_player_index);

		if (hud_scripted_globals && hud_scripted_globals->show_hud && perspective != 3 && perspective != 2 && player->unit_index != NONE)
		{
			long weapon_index = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_index);

			if (weapon_index == NONE)
			{
				struct unit_datum *unit = unit_get(player->unit_index);

				if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
				{
					struct unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
					struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(parent_unit->definition_index)->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

					if (TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit))
					{
						weapon_index = unit_inventory_get_weapon(unit->object.parent_object_index,
							unit_get(unit->object.parent_object_index)->unit.current_weapon_index);
					}
				}
			}
			else
			{
				flashlight = unit_get(player->unit_index)->unit.integrated_night_vision_power;
			}

			if (weapon_index != NONE)
			{
				long hud_index = weapon_definition_get(((struct object_datum *)object_get_and_verify_type(weapon_index, _object_mask_weapon))->definition_index)->weapon.interface_definition.hud_interface.index;

				if (hud_index != NONE)
				{
					weapon_hud_index = hud_index;
				}
				else if (unit_get_weapon_count(player->unit_index) == 0)
				{
					weapon_hud_index = hud_globals->defaults.default_weapon_hud.index;
				}
			}
		}
	}

	*flashlight_power = flashlight;

	return weapon_hud_index;
}

void interface_draw_screen(void)
{
	if (render.local_player_index != NONE)
	{
		real flashlight_power;
		long weapon_hud_index = interface_get_weapon_hud_index(&flashlight_power);
		struct weapon_hud_interface_definition *weapon_hud;

		if (weapon_hud_index != NONE &&
			(weapon_hud = (struct weapon_hud_interface_definition *)tag_get(WEAPON_HUD_INTERFACE_DEFINITION_TAG, weapon_hud_index))->screen_effects.count > 0)
		{
			struct hud_screen_effect_definition *definition = TAG_BLOCK_GET_ELEMENT(&weapon_hud->screen_effects, 0, struct hud_screen_effect_definition);
			boolean zoomed = player_control_get_zoom_level(render.local_player_index) != NONE;
			struct rasterizer_screen_effect_parameters screen_effect;

			csmemset(&screen_effect, 0, sizeof(screen_effect));

			if (zoomed || !TEST_FLAG(definition->mask_flags, 0))
			{
				long bitmap_index = (short)main_get_window_count() <= 1 ? definition->mask_fullscreen.index : definition->mask_splitscreen.index;

				if (bitmap_index != NONE)
				{
					screen_effect.convolution_mask = TAG_BLOCK_GET_ELEMENT(&((struct bitmap_group *)tag_get(BITMAP_GROUP_TAG, bitmap_index))->bitmaps, 0, struct bitmap_data);
					screen_effect.filter_light_enhancement_uses_convolution_mask = TEST_FLAG(definition->light_enhancement_flags, 2);
					screen_effect.filter_desaturation_uses_convolution_mask = TEST_FLAG(definition->desaturation_flags, 3);
				}
			}

			if ((short)main_get_window_count() <= 1)
			{
				if (zoomed || !TEST_FLAG(definition->convolution_flags, 0))
				{
					real radius = 0.0f;

					if (definition->convolution_radius_in_bounds[0] != definition->convolution_radius_in_bounds[1])
					{
						real t = (render.camera.vertical_field_of_view - definition->convolution_radius_in_bounds[0]) /
							(definition->convolution_radius_in_bounds[1] - definition->convolution_radius_in_bounds[0]);

						scalars_interpolate(definition->convolution_radius_out_bounds[0], definition->convolution_radius_out_bounds[1], PIN(t, 0.0f, 1.0f), &radius);
					}
					else
					{
						radius = definition->convolution_radius_out_bounds[1];
					}

					if (radius > 0.0f)
					{
						screen_effect.convolution_radius = radius;
						screen_effect.convolution_type = 2;
					}
				}
			}

			if (zoomed || !TEST_FLAG(definition->light_enhancement_flags, 0))
			{
				real intensity = definition->light_enhancement_intensity;

				if (TEST_FLAG(definition->light_enhancement_flags, 1))
				{
					intensity *= PIN(flashlight_power, 0.0f, 1.0f);
				}
				intensity *= PIN(rasterizer_script_screen_effect_get_value(definition->light_enhancement_script_source), 0.0f, 1.0f);

				if (intensity > 0.0f)
				{
					screen_effect.filter_light_enhancement_intensity = intensity;
				}
			}

			if (zoomed || !TEST_FLAG(definition->desaturation_flags, 0))
			{
				real intensity = definition->desaturation_intensity;

				if (TEST_FLAG(definition->desaturation_flags, 1))
				{
					intensity *= PIN(flashlight_power, 0.0f, 1.0f);
				}
				intensity *= PIN(rasterizer_script_screen_effect_get_value(definition->desaturation_script_source), 0.0f, 1.0f);

				if (intensity > 0.0f)
				{
					screen_effect.filter_desaturation_intensity = intensity;
					screen_effect.filter_desaturation_is_additive = TEST_FLAG(definition->desaturation_flags, 2);
					screen_effect.filter_desaturation_tint = definition->desaturation_tint;
				}
			}

			rasterizer_screen_effect(&screen_effect);
		}
		else
		{
			rasterizer_screen_effect(NULL);
		}

		hud_draw_screen();
		game_engine_post_rasterize();
	}
}

#ifdef DEBUG
void profile_graph_toggle(char const *name)
{
	short index;

	for (index = 0; index < profile_graph_value_count; index++)
	{
		struct profile_graph_value *value = &profile_graph_values[index];

		if (!_stricmp(value->name, name) || !_stricmp(value->short_name, name))
		{
			value->active = !value->active;
		}
	}
}

static void render_debug_profile_stall_tick(real x, real scale, short stall_type, real_rectangle2d const *bounds, real *offset)
{
	real_argb_color const *color;
	real_point3d p0;
	real_point3d p1;

	switch (stall_type)
	{
	case 1:
		color = global_real_argb_blue;
		break;

	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
	case 13:
	case 14:
	case 15:
	case 16:
	case 17:
	case 18:
	case 19:
		color = global_real_argb_yellow;
		break;

	case 21:
		color = global_real_argb_green;
		break;

	case 26:
		color = global_real_argb_pink;
		break;

	default:
		color = global_real_argb_white;
		break;
	}

	p0.x = x * scale;
	p0.y = (bounds->y0 - (bounds->y1 - bounds->y0) * *offset) * scale;
	p0.z = -scale;
	{
		real next_offset = *offset + 0.03f;

		p1.x = x * scale;
		*offset = next_offset;
		p1.y = (bounds->y0 - (bounds->y1 - bounds->y0) * next_offset) * scale;
		p1.z = -scale;
		*offset = next_offset + 0.01f;
	}

	matrix4x3_transform_point(&render.frustum.view_to_world, &p0, &p0);
	matrix4x3_transform_point(&render.frustum.view_to_world, &p1, &p1);
	rasterizer_debug_immediate_line(&p0, &p1, &color->rgb, NULL);
}

static void render_debug_profile(void)
{
	if (profile_display)
	{
		{
			real_argb_color color;

			long font_tag_index = interface_get_tag_index(_interface_font_terminal);

			interface_get_real_argb_color(_interface_color_table_dialog, 0, &color);
			draw_string_set_draw_mode(font_tag_index, NONE, 0, 0, &color);
		}

		{
			char buffer[8192];

			{
				struct objects_information objects_information;
				system_memory_information memory_information;
				struct effects_information effects_information;

				objects_information_get(&objects_information);
				system_memory_information_get(&memory_information);
				effects_information_get(&effects_information);

				csstrcpy(buffer, "");
				sprintf(buffer + csstrlen(buffer), "% 6.1fk free of % 6.1fk total|n",
					(long)memory_information.free_physical_memory / 1024.0f,
					(long)memory_information.total_physical_memory / 1024.0f);
				sprintf(buffer + csstrlen(buffer), "% 5d active of % 5d objects (% 3.1f%% used)|n",
					objects_information.active_object_count,
					objects_information.object_count,
					objects_information.used_memory * 100.0f);
				sprintf(buffer + csstrlen(buffer), "% 5d active of % 5d effects (%5d locations)|n",
					effects_information.active_effect_count,
					effects_information.effect_count,
					effects_information.location_count);
				sprintf(buffer + csstrlen(buffer), "% 5d particles|n", particle_data->actual_count);
				ai_profile_display(buffer);
				collision_log_display(buffer);
				rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);

			}

			{
				short tab_stops[4];

				tab_stops[0] = 300;
				tab_stops[1] = 380;
				tab_stops[2] = 460;
				tab_stops[3] = 540;
				sprintf(buffer, "|n|n|n|n|n|n");
				profile_dump(NULL, _profile_sort_total_time, _profile_dump_format_table, 10, buffer + csstrlen(buffer));
				draw_string_set_tab_stops(tab_stops, 4);
				rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
				draw_string_set_tab_stops(tab_stops, 0);

			}
		}

	}

	{
		real_rectangle2d projection_bounds;
		real_rectangle2d graph_bounds;
		real_rectangle2d screen_bounds;
		short index;

		if (profile_graph)
		{
			short width;
			short height;

			render_frustum_get_projection_bounds(&render.frustum, &projection_bounds);
			graph_bounds.x0 = projection_bounds.x0 - 0.1f;
			graph_bounds.x1 = projection_bounds.x1 + 0.1f;
			graph_bounds.y0 = projection_bounds.y1 + 0.1f;
			graph_bounds.y1 = projection_bounds.y0 - 0.1f;

			screen_bounds.x0 = rasterizer_globals.frame_bounds.x1 - (rasterizer_globals.frame_bounds.x1 - rasterizer_globals.frame_bounds.x0) * 0.1f;
			screen_bounds.x1 = rasterizer_globals.frame_bounds.x0 + (rasterizer_globals.frame_bounds.x1 - rasterizer_globals.frame_bounds.x0) * 0.1f;
			screen_bounds.y0 = rasterizer_globals.frame_bounds.y1 - (rasterizer_globals.frame_bounds.y1 - rasterizer_globals.frame_bounds.y0) * 0.1f;
			screen_bounds.y1 = rasterizer_globals.frame_bounds.y0 + (rasterizer_globals.frame_bounds.y1 - rasterizer_globals.frame_bounds.y0) * 0.1f;
		}

		if (profile_graph)
		{
			for (index = 0; index < profile_graph_value_count; index++)
			{
				struct profile_graph_value *value = &profile_graph_values[index];

				value->value = profile_find_frame_value(value->name, &value->section_index);
			}
		}

		if (profile_graph)
		{
			__int64 current_vblank_index = rasterizer_globals.flip_index;
			boolean first = TRUE;
			struct profile_frame_iterator iterator;
			__int64 vblank_index;

			{
				short drawingbuf_counts[MAXIMUM_PROFILE_GRAPH_VALUES];
				point2d drawingbuf[MAXIMUM_PROFILE_GRAPH_VALUES][MAXIMUM_PROFILE_GRAPH_SAMPLES];
				real current_values[MAXIMUM_PROFILE_GRAPH_VALUES];
				real previous_values[MAXIMUM_PROFILE_GRAPH_VALUES];
				point2d current_screen_points[MAXIMUM_PROFILE_GRAPH_VALUES];
				point2d previous_screen_points[MAXIMUM_PROFILE_GRAPH_VALUES];
				real_point3d current_world_points[MAXIMUM_PROFILE_GRAPH_VALUES];
				real_point3d previous_world_points[MAXIMUM_PROFILE_GRAPH_VALUES];

				{
					real_point3d axis_start;
					real_point3d axis_end;

					axis_start.x = graph_bounds.x0 * 0.1f;
					axis_start.y = graph_bounds.y0 * 0.1f;
					axis_start.z = -0.1f;
					axis_end.x = graph_bounds.x1 * 0.1f;
					axis_end.y = graph_bounds.y0 * 0.1f;
					axis_end.z = -0.1f;
					rasterizer_debug_immediate_line(&axis_start, &axis_end, &global_real_argb_white->rgb, NULL);
				}

				csmemset(drawingbuf_counts, 0, sizeof(drawingbuf_counts));
				rasterizer_debug_immediate_begin_screenspace();

				profile_frame_iterator_new(&iterator);
				while (profile_frame_iterator_next(&iterator, &vblank_index))
				{
					real seconds = (current_vblank_index - vblank_index) * (1.0f / 60.0f);

					if (seconds < 10.0f)
					{
						real screen_x = (screen_bounds.x1 - screen_bounds.x0) * seconds * 0.1f + screen_bounds.x0;
						real world_x = (graph_bounds.x1 - graph_bounds.x0) * seconds * 0.1f + graph_bounds.x0;

						for (index = 0; index < profile_graph_value_count; index++)
						{
							struct profile_graph_value *graph_value = &profile_graph_values[index];

							if (graph_value->value != NONE)
							{
								real value = profile_frame_get_value(&iterator, graph_value->value, graph_value->section_index);
								boolean overlapped = FALSE;
								point2d screen_point;
								real_point3d point;
								real_point3d world_point;

								if (value < 0.0f)
								{
									value = 0.0f;
								}
								else if (value > 100.0f)
								{
									value = 100.0f;
								}

								if (graph_value->hide_if_overlapped && index > 0 &&
									profile_graph_values[index - 1].active &&
									profile_graph_values[index - 1].value != NONE &&
									!first &&
									fabs(value - current_values[index - 1]) < 0.1f &&
									fabs(previous_values[index] - previous_values[index - 1]) < 0.1f)
								{
									overlapped = TRUE;
								}

								screen_point.x = (short)screen_x;
								screen_point.y = (short)((screen_bounds.y1 - screen_bounds.y0) * (value * 0.01f) + screen_bounds.y0);

								point.x = world_x * 0.1f;
								point.y = ((graph_bounds.y1 - graph_bounds.y0) * (value * 0.01f) + graph_bounds.y0) * 0.1f;
								point.z = -0.1f;
								matrix4x3_transform_point(&render.frustum.view_to_world, &point, &world_point);

								if (graph_value->active && !first && !overlapped)
								{
									if (drawingbuf_counts[index] == 0)
									{
										drawingbuf[index][0] = previous_screen_points[index];
										drawingbuf_counts[index] = 1;
									}
									match_assert(THIS_FILE, 704, drawingbuf_counts[index] < 512);
									drawingbuf[index][drawingbuf_counts[index]++] = screen_point;
								}
								else if (drawingbuf_counts[index] > 0)
								{
									rasterizer_debug_immediate_linestrip_screenspace(drawingbuf[index], drawingbuf_counts[index], &(*graph_value->color)->rgb);
									drawingbuf_counts[index] = 0;
								}

								current_values[index] = value;
								current_screen_points[index] = screen_point;
								current_world_points[index] = world_point;
							}
						}
					}

					csmemcpy(previous_values, current_values, sizeof(previous_values));
					csmemcpy(previous_screen_points, current_screen_points, sizeof(previous_screen_points));
					csmemcpy(previous_world_points, current_world_points, sizeof(previous_world_points));
					first = FALSE;
				}

				for (index = 0; index < profile_graph_value_count; index++)
				{
					if (drawingbuf_counts[index] > 0)
					{
						rasterizer_debug_immediate_linestrip_screenspace(drawingbuf[index], drawingbuf_counts[index], &(*profile_graph_values[index].color)->rgb);
						drawingbuf_counts[index] = 0;
					}
				}
				rasterizer_debug_immediate_end_screenspace();
			}

			rasterizer_debug_immediate_begin();
			profile_frame_iterator_new(&iterator);
			while (profile_frame_iterator_next(&iterator, &vblank_index))
			{
				real seconds = (current_vblank_index - vblank_index) * (1.0f / 60.0f);

				if (seconds < 10.0f)
				{
					real world_x = (graph_bounds.x1 - graph_bounds.x0) * seconds * 0.1f + graph_bounds.x0;
					char message_buffers[MAXIMUM_PROFILE_FRAME_MESSAGES][MAXIMUM_PROFILE_FRAME_MESSAGE_LENGTH];
					char *messages[MAXIMUM_PROFILE_FRAME_MESSAGES];
					real message_start_msec[MAXIMUM_PROFILE_GRAPH_VALUES];
					real message_end_msec[MAXIMUM_PROFILE_FRAME_MESSAGES];
					long message_count;
					short stall_type;
					real stall_msec;
					long stalls;

					for (index = 0; index < MAXIMUM_PROFILE_FRAME_MESSAGES; index++)
					{
						messages[index] = message_buffers[index];
					}

					message_count = 0;
					profile_frame_get_messages(&iterator, &message_count, MAXIMUM_PROFILE_FRAME_MESSAGES, messages, message_start_msec, message_end_msec);

					stall_type = 0;
					stall_msec = 0.0f;
					stalls = profile_frame_get_stalls(&iterator, &stall_type, &stall_msec);
					if (stalls)
					{
						real offset = 0.01f;

						if (stalls & (1 << stall_type))
						{
							render_debug_profile_stall_tick(world_x, 0.1f, stall_type, &graph_bounds, &offset);
							stalls &= ~(1 << stall_type);
						}

						for (index = 0; index < NUMBER_OF_PROFILE_STALL_TYPES; index++)
						{
							if (stalls & (1 << index))
							{
								render_debug_profile_stall_tick(world_x, 0.1f, index, &graph_bounds, &offset);
							}
						}
					}
				}
			}
			rasterizer_debug_immediate_end();
		}
	}
}

#endif

static void interface_splitscreen_render(void)
{
	if (!game_engine_force_single_screen() && !cinematic_in_progress())
	{
		short window_count = local_player_count();

		if (window_count > 1)
		{
			rectangle2d bar;

			bar.y0 = 239;
			bar.x0 = 0;
			bar.y1 = 241;
			bar.x1 = 640;
			draw_quad(&bar, 0xFF000000);

			if (window_count > 2)
			{
				bar.x1 = 321;
				bar.y1 = 480;
				bar.x0 = 319;
				if (window_count == 3)
				{
					bar.y0 = 240;
					draw_quad(&bar, 0xFF000000);
				}
				else
				{
					bar.y0 = 0;
					match_assert(THIS_FILE, 459, window_count==4);
					draw_quad(&bar, 0xFF000000);
				}
			}
		}
	}
}

void interface_initialize_for_new_map(void)
{
	hud_initialize_for_new_map();
	draw_string_initialize_for_new_map();
	first_person_weapons_initialize_for_new_map();
	draw_string_set_draw_mode(interface_get_tag_index(_interface_font_terminal), NONE, 0, 0, global_real_argb_white);
}

argb_color *interface_get_rgb_color(short interface_color_table_index, short color_index, argb_color *color)
{
	real_argb_color real_color;

	interface_get_real_argb_color(interface_color_table_index, color_index, &real_color);

	color->n[0] = (unsigned short)(65535.0f * real_color.alpha);
	color->n[1] = (unsigned short)(65535.0f * real_color.red);
	color->n[2] = (unsigned short)(65535.0f * real_color.green);
	color->n[3] = (unsigned short)(65535.0f * real_color.blue);

	return color;
}

void interface_draw_fullscreen_overlays(void)
{
	cinematic_render();
	interface_splitscreen_render();
	hud_render_timer();
	terminal_draw();
#ifdef DEBUG
	render_debug_profile();
#endif
}

void interface_draw_bitmap(struct bitmap_data const *bitmap, point2d const *point, real_rectangle2d const *clip, real scale, real theta, real fade)
{
	real_rectangle2d default_clip = { 0.0f, 1.0f, 0.0f, 1.0f };
	struct dynamic_screen_vertex vertices[4];
	struct rasterizer_dynamic_screen_geometry_parameters parameters;
	real sine_theta = (real)sin(theta);
	real cosine_theta = (real)cos(theta);
	pixel32 color32;
	short vertex_index;

	if (clip == NULL)
	{
		clip = &default_clip;
	}

	color32 = ((pixel32)(long)(fade * 255.0f) << 24) | 0xFFFFFF;

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		real u = ((vertex_index + 1) & 2) != 0 ? clip->x1 : clip->x0;
		real v = vertex_index > 1 ? clip->y1 : clip->y0;
		real x = ((real)bitmap->width * u - (real)bitmap->registration_point.x) * scale;
		real y = ((real)bitmap->height * v - (real)bitmap->registration_point.y) * scale;

		vertices[vertex_index].position.x = (real)point->x + x * cosine_theta - y * sine_theta;
		vertices[vertex_index].position.y = (real)point->y + x * sine_theta + y * cosine_theta;
		vertices[vertex_index].texcoord.x = u;
		vertices[vertex_index].texcoord.y = v;
		vertices[vertex_index].color = color32;
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.meter_parameters = NULL;
	parameters.point_sampled = FALSE;
	parameters.framebuffer_blend_function = 7;
	parameters.map[0] = (struct bitmap_data *)bitmap;
	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}

void interface_draw_bitmap_modulated(struct bitmap_data const *bitmap, point2d const *point, real_rectangle2d const *clip, real scale, real theta, real_argb_color const *modulated_color, short shader_type)
{
	real_rectangle2d default_clip = { 0.0f, (real)bitmap->width, 0.0f, (real)bitmap->height };
	struct dynamic_screen_vertex vertices[4];
	struct rasterizer_dynamic_screen_geometry_parameters parameters;
	real sine_theta = (real)sin(theta);
	real cosine_theta = (real)cos(theta);
	pixel32 color32;
	short vertex_index;

	if (clip == NULL)
	{
		clip = &default_clip;
	}

	color32 = ((pixel32)(long)(modulated_color->alpha * 255.0f) << 24)
		| ((pixel32)(long)(modulated_color->red * 255.0f) << 16)
		| ((pixel32)(long)(modulated_color->green * 255.0f) << 8)
		| (pixel32)(long)(modulated_color->blue * 255.0f);

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		real u = ((vertex_index + 1) & 2) != 0 ? clip->x1 : clip->x0;
		real v = vertex_index > 1 ? clip->y1 : clip->y0;
		real x = (u - (real)bitmap->registration_point.x) * scale;
		real y = (v - (real)bitmap->registration_point.y) * scale;

		vertices[vertex_index].position.x = (real)point->x + x * cosine_theta - y * sine_theta;
		vertices[vertex_index].position.y = (real)point->y + x * sine_theta + y * cosine_theta;
		vertices[vertex_index].texcoord.x = u;
		vertices[vertex_index].texcoord.y = v;
		vertices[vertex_index].color = color32;
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.meter_parameters = NULL;
	parameters.point_sampled = FALSE;
	parameters.framebuffer_blend_function = shader_type;
	parameters.map[0] = (struct bitmap_data *)bitmap;
	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}

void interface_draw_bitmap_modulated_p32(struct bitmap_data const *bitmap, point2d const *point, real_rectangle2d const *clip, real scale, real theta, unsigned long modulated_color, short shader_type)
{
	real_rectangle2d default_clip = { 0.0f, (real)bitmap->width, 0.0f, (real)bitmap->height };
	struct dynamic_screen_vertex vertices[4];
	struct rasterizer_dynamic_screen_geometry_parameters parameters;
	real sine_theta = (real)sin(theta);
	real cosine_theta = (real)cos(theta);
	short vertex_index;

	if (clip == NULL)
	{
		clip = &default_clip;
	}

	for (vertex_index = 0; vertex_index < 4; vertex_index++)
	{
		real u = ((vertex_index + 1) & 2) != 0 ? clip->x1 : clip->x0;
		real v = vertex_index > 1 ? clip->y1 : clip->y0;
		real x = (u - (real)bitmap->registration_point.x) * scale;
		real y = (v - (real)bitmap->registration_point.y) * scale;

		vertices[vertex_index].position.x = (real)point->x + x * cosine_theta - y * sine_theta;
		vertices[vertex_index].position.y = (real)point->y + x * sine_theta + y * cosine_theta;
		vertices[vertex_index].texcoord.x = u;
		vertices[vertex_index].texcoord.y = v;
		vertices[vertex_index].color = modulated_color;
	}

	csmemset(&parameters, 0, sizeof(parameters));
	parameters.map_texture_scale[0].i = parameters.map_texture_scale[0].j = 1.0f;
	parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
	parameters.meter_parameters = NULL;
	parameters.point_sampled = FALSE;
	parameters.framebuffer_blend_function = shader_type;
	parameters.map[0] = (struct bitmap_data *)bitmap;
	rasterizer_psuedo_dynamic_screen_quad_draw(&parameters, vertices);
}
