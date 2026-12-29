/*
UI_WIDGET.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "bink/bink_playback.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "bungie_net/common/thread_win32.h"
#include "cache/xbox_texture_cache.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/attract_mode.h"
#include "interface/event_manager.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/interface.h"
#include "interface/player_ui.h"
#include "interface/progress_bar.h"
#include "interface/ui_widget.h"
#include "interface/ui_widget_event_handler_functions.h"
#include "interface/ui_widget_game_data_input_functions.h"
#include "interface/ui_widget_text_search_and_replace_functions.h"
#include "interface/virtual_keyboard.h"
#include "main/main.h"
#include "memory/stack_memory_pool.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_server_manager.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_text.h"
#include "saved_games/player_profile.h"
#include "saved_games/playlist_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "text/draw_string.h"
#include "text/text_group.h"
#include "text/unicode.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\ui_widget.c"

enum
{
	WIDGET_MEMORY_POOL_SIZE = 0x4000,
	MAXIMUM_WIDGET_MEMORY_POOL_BLOCKS = 4096
};

enum
{
	_widget_event_game_started_dpad_first = 8,
	NUMBER_OF_DPAD_BUTTONS = 4,
	DPAD_REPEAT_MILLISECONDS = 250
};

enum
{
	_widget_event_left_analog_stick_up = 16,
	_widget_event_left_analog_stick_down,
	_widget_event_left_analog_stick_left,
	_widget_event_left_analog_stick_right,
	_widget_event_right_analog_stick_up,
	_widget_event_right_analog_stick_down,
	_widget_event_right_analog_stick_left,
	_widget_event_right_analog_stick_right,
	_widget_event_created,
	_widget_event_deleted
};

enum
{
	_widget_pass_unhandled_events_to_focused_child_bit = 0,
	_widget_pause_game_time_bit,
	_widget_flash_background_bitmap_bit,
	_widget_dpad_up_down_tabs_thru_children_bit,
	_widget_dpad_left_right_tabs_thru_children_bit,
	_widget_dpad_up_down_tabs_thru_list_items_bit,
	_widget_dpad_left_right_tabs_thru_list_items_bit,
	_widget_dont_focus_a_specific_child_widget_bit,
	_widget_pass_unhandled_events_to_all_children_bit,
	_widget_render_regardless_of_controller_index_bit,
	_widget_pass_handled_events_to_all_children_bit,
	_widget_return_to_main_menu_if_no_history_bit,
	_widget_always_use_tag_controller_index_bit,
	_widget_always_use_nifty_render_fx_bit,
	_widget_dont_push_history_bit
};

enum
{
	_event_handler_close_current_widget_bit = 0,
	_event_handler_close_other_widget_bit,
	_event_handler_close_all_widgets_bit,
	_event_handler_open_widget_bit,
	_event_handler_unused_bit,
	_event_handler_reload_self_bit,
	_event_handler_give_focus_to_widget_bit,
	_event_handler_run_function_bit,
	_event_handler_replace_self_with_widget_bit,
	_event_handler_go_back_to_previous_widget_bit,
	_event_handler_run_scenario_script_bit,
	_event_handler_try_to_branch_on_failure_bit
};

enum
{
	_list_items_generated_by_code_bit = 0,
	_list_items_generated_from_string_list_tag_bit
};

enum
{
	_text_box_flashing_bit = 2
};

enum
{
	_child_widget_use_custom_controller_index_bit = 0
};

enum
{
	_conditional_widget_load_if_event_handler_function_fails_bit = 0
};

enum
{
	_audio_feedback_none = 0,
	_audio_feedback_cursor,
	_audio_feedback_forward,
	_audio_feedback_back,
	_audio_feedback_flag_failure
};

enum
{
	NUM_ICONS = 18,
	NUMBER_OF_SPINNER_LIST_ITEMS_SHOWN = 3
};

/* ---------- macros */

#ifdef DEBUG
#define POOL_DEBUG_ARGUMENTS(line) , THIS_FILE, line
#else
#define POOL_DEBUG_ARGUMENTS(line)
#endif

#define ui_widget_definition_get(index) ((struct ui_widget_definition *)tag_get(UI_WIDGET_DEFINITION_TAG, index))
#define text_box_widget_parameters(widget) ((struct text_box_parameters *)(widget)->parameters)
#define list_parameters(widget) ((struct list_parameters *)(widget)->parameters)
#define WIDGET_IS_LIST(widget) ((widget)->widget_type == _widget_type_spinner_list || (widget)->widget_type == _widget_type_column_list)
#define TAG_BLOCK_ELEMENT(block, type) ((type *)(block)->address)

/* ---------- types */

struct text_box_parameters
{
	wchar_t *text;
	short string_list_index;
};

struct list_parameters
{
	short current_item_index;
	short previous_item_index;
	void *items;
	unsigned short number_of_items;
	struct widget_instance *extended_description_widget;
	wchar_t *item_text;
};

struct deferred_error
{
	short error_index;
	short local_player_index;
	boolean modal;
	boolean pause_game_time;
};

struct widget_globals
{
	struct widget_instance *active_widgets[MAXIMUM_GAMEPADS];
	struct widget_stack_node *widget_stack[MAXIMUM_GAMEPADS];
	rectangle2d window_bounds[MAXIMUM_GAMEPADS];
	unsigned long current_time;
	short main_menu_error_index;
	struct deferred_error deferred_error;
	boolean initialized;
	boolean game_paused;
	boolean generating_list_items;
	boolean debug_show_path;
};

/* ---------- prototypes */

static void *pool_alloc(long size);
static void pool_free(void *pointer);
static void push_widget(struct widget_stack_node **top, struct widget_stack_node_data *data);
static void pop_widget(struct widget_stack_node **top, struct widget_stack_node_data *data);
static void dispose_widget_stack(struct widget_stack_node **top);
static void ui_widget_add_child(struct widget_instance *widget, struct widget_instance *child);
static void ui_widget_delete_children_recursive(struct widget_instance *widget);
static struct widget_instance *widget_instance_find_by_tag_index_recursive(struct widget_instance *widget, long tag_index);
static real widget_instance_get_cumulative_alpha_modifier(struct widget_instance *widget);
static boolean widget_instance_can_receive_events(struct widget_instance *widget);
static boolean widget_instance_can_handle_events(struct widget_instance *widget);
static boolean widget_instance_text_box_is_focused(struct widget_instance *widget);
static short get_icon_type(wchar_t const *string);
static void render_state_bitmap(rectangle2d *bounds, rectangle2d *cursor_bounds, pixel32 color, struct icon_hud_element_definition const *icon);
static void render_state_text(rectangle2d *bounds, rectangle2d *cursor_bounds, wchar_t const *text);
static boolean string_has_icons_to_draw(wchar_t const *string);
static boolean should_flip_sticks_for_local_player(short local_player_index);
static void widget_instance_update_animation_parameters(struct widget_instance *widget, struct ui_widget_definition *definition);
void widget_instance_reload_recursive(struct widget_instance *widget);
void ui_widget_reload_by_tag(long tag_index);
static void widget_instance_give_focus_directly(struct widget_instance *widget, struct widget_instance *target);
static void widget_instance_set_focused_child_by_index(struct widget_instance *widget, long focused_child_parent_tag_index, short focused_child_index);
static void play_sound_tag(long definition_index);
static long search_and_replace(wchar_t const *search, wchar_t const *replace, wchar_t **in_buffer);
static void spinner_list_update(struct widget_instance *widget, struct ui_widget_definition *definition);
static void column_list_update(struct widget_instance *widget, struct ui_widget_definition *definition);
static struct widget_instance *widget_instance_get_tail_child_widget(struct widget_instance *widget);
static void widget_instance_tab_to_next_valid_widget(struct widget_instance *widget);
static void widget_instance_tab_to_previous_valid_widget(struct widget_instance *widget);
__inline unsigned long modulate_pixel32_by_real_alpha(unsigned long argb, real alpha);
static boolean ui_widget_load_children_recursive(struct widget_instance *widget, struct ui_widget_definition *definition);
static struct widget_instance *widget_instance_find_by_tag_index(long tag_index);
static void widget_instance_render_text_box(struct widget_instance *widget, struct ui_widget_definition *definition, rectangle2d *clip_rect, point2d offset, boolean focus);
static void widget_instance_render_spinner_list(struct widget_instance *widget, struct ui_widget_definition *definition, rectangle2d *clip_rect, point2d offset, boolean focus);
static void widget_instance_give_focus_by_tag(struct widget_instance *widget, long tag_index, short local_player_index);
static void widget_instance_go_back_to_previous(struct widget_instance *widget);
static void event_handler_dispatch(struct widget_instance *widget, struct ui_widget_definition *definition, struct event_record *event, struct event_handler_reference *event_handler, boolean *calling_widget_deleted);
static void widget_instance_render_recursive(struct widget_instance *widget, rectangle2d *clip_rect, point2d offset, boolean focus);
static void widget_instance_render_column_list(struct widget_instance *widget, struct ui_widget_definition *definition, rectangle2d *clip_rect, point2d offset, boolean focus);
static void widget_instance_initialize(struct widget_instance *widget, struct widget_instance *parent, long ui_widget_definition_index, short local_player_index, short widget_stack_index, struct ui_widget_definition *definition);
static void widget_instance_process_one_event_recursive(struct widget_instance *widget, struct ui_widget_definition *definition, struct event_record *event);
static boolean ui_check_for_pause_game(void);
static struct widget_instance *ui_widget_launch_widget(struct widget_instance *widget, long new_widget_tag_index);

__inline int event_controller_index_compatible_with_widget(struct event_record *event, struct widget_instance *widget);

/* ---------- globals */

static struct
{
	struct stack_memory_pool pool;
	struct memory_block *blocks[MAXIMUM_WIDGET_MEMORY_POOL_BLOCKS - 1];
} widget_memory_pool_storage = { { "widget_memory_pool", NULL, 0, MAXIMUM_WIDGET_MEMORY_POOL_BLOCKS } };

struct stack_memory_pool *widget_memory_pool = &widget_memory_pool_storage.pool;

real const _one_over_255 = 1.0f / 255.0f;
real const SECONDS_PER_MILLISECOND = 0.001f;

short local_player_index_for_draw_string_and_hack_in_icons;
real_argb_color ui_plasma_effect_color;

static boolean const button_icon_is_wide[NUM_ICONS] =
{
	FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, TRUE, TRUE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, TRUE, TRUE, TRUE, TRUE
};

static wchar_t *button_icon_names[] =
{
	L"a-button",
	L"b-button",
	L"x-button",
	L"y-button",
	L"black-button",
	L"white-button",
	L"left-trigger",
	L"right-trigger",
	L"dpad-up",
	L"dpad-down",
	L"dpad-left",
	L"dpad-right",
	L"start-button",
	L"back-button",
	L"left-thumb",
	L"right-thumb",
	L"left-stick",
	L"right-stick",
	L"action",
	L"throw-grenade",
	L"primary-trigger",
	L"integrated-light",
	L"jump",
	L"use-equipment",
	L"rotate-weapons",
	L"rotate-grenades",
	L"crouch",
	L"zoom",
	L"accept",
	L"back",
	L"move",
	L"look",
	L"custom-1",
	L"custom-2",
	L"custom-3",
	L"custom-4",
	L"custom-5",
	L"custom-6",
	L"custom-7",
	L"custom-8"
};

static char button_icon_indices[] =
{
	2, 6, 7, 5, 0, 4, 3, 1, 11, 10, 0, 1, 16, 17
};

static real_rgb_color ui_white_color = { 0.8f, 0.8f, 0.8f };

static wchar_t string_buffer[1024];
static struct widget_globals widget_globals;
static boolean main_menu_is_active_flag;
static unsigned long dpad_event_times[MAXIMUM_GAMEPADS][NUMBER_OF_DPAD_BUTTONS];

/* ---------- code */

static void *pool_alloc(
	long size)
{
	return match_malloc(THIS_FILE, 85, size);
}

static void pool_free(
	void *pointer)
{
	match_free(THIS_FILE, 86, pointer);
}

__inline int event_controller_index_compatible_with_widget(
	struct event_record *event,
	struct widget_instance *widget)
{
	return widget->local_player_index == NONE || widget->local_player_index == event->controller_index;
}

void ui_widgets_initialize(
	void)
{
	boolean success = TRUE;
	void *memory = pool_alloc(WIDGET_MEMORY_POOL_SIZE);

	if (memory)
	{
		widget_memory_pool->base_address = memory;
		widget_memory_pool->pool_size = WIDGET_MEMORY_POOL_SIZE;
	}
	else
	{
		success = FALSE;
	}
	stack_memory_pool_reset(widget_memory_pool);

	csmemset(&widget_globals, 0, sizeof(widget_globals));
	widget_globals.main_menu_error_index = NONE;
	widget_globals.deferred_error.error_index = NONE;
	widget_globals.initialized = success;
}

void ui_widget_debug_show_path(
	boolean show)
{
	widget_globals.debug_show_path = show;
}

short widget_instance_count_children(
	struct widget_instance const *widget)
{
	short count = 0;

	if (widget)
	{
		struct widget_instance *child;

		for (child = widget->children; child; child = child->next)
		{
			count++;
		}
	}

	return count;
}

struct widget_instance *widget_instance_get_nth_child(
	struct widget_instance *widget,
	int child_index)
{
	struct widget_instance *child;
	int n;

	match_assert(THIS_FILE, 644, widget);

	child = widget->children;
	for (n = 0; n < child_index; n++)
	{
		if (!child)
		{
			break;
		}
		child = child->next;
	}

	return child;
}

void *(ui_widget_realloc)(
	void *pointer,
	word size
	MEMORY_DEBUG_PARAMETERS)
{
	return pool_resize_pointer(widget_memory_pool, pointer, size MEMORY_DEBUG_ARGUMENTS);
}

void widget_free(
	void *pointer)
{
	dispose_pointer(widget_memory_pool, pointer);
}

boolean ui_widgets_active(
	void)
{
	boolean result = FALSE;

	if (widget_globals.initialized)
	{
		int i;

		for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		{
			if (widget_globals.active_widgets[i])
			{
				result = TRUE;
				break;
			}
		}
	}

	return result;
}

boolean ui_widgets_active_for_local_player(
	short local_player_index)
{
	boolean result = FALSE;

	match_vassert(THIS_FILE, 704, local_player_index >= 0 && local_player_index < MAXIMUM_GAMEPADS, "expected a valid local_player_index");

	if (widget_globals.initialized)
	{
		int i;

		for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		{
			if (widget_globals.active_widgets[i] && widget_globals.active_widgets[i]->local_player_index == local_player_index)
			{
				result = TRUE;
				break;
			}
		}
	}

	return result;
}

void draw_bitmap_in_rect(
	struct bitmap_data *bitmap,
	rectangle2d *rect,
	rectangle2d *bitmap_rect,
	rectangle2d *clip_rect,
	unsigned long color,
	struct rasterizer_dynamic_screen_geometry_parameters *multitexture_params)
{
	long triangle_buffer_index = rasterizer_dynamic_triangles_new(2);
	long vertex_buffer_index = rasterizer_dynamic_vertices_new(8, 4);

	if (bitmap && rect && triangle_buffer_index != NONE && vertex_buffer_index != NONE)
	{
		struct rasterizer_triangle *triangles = rasterizer_dynamic_triangles_lock(triangle_buffer_index);
		struct dynamic_screen_vertex *vertices = rasterizer_dynamic_vertices_lock(vertex_buffer_index);
		rectangle2d temp;

		if (!bitmap_rect)
		{
			temp.x1 = bitmap->width;
			temp.x0 = 0;
			temp.y0 = 0;
			temp.y1 = bitmap->height;
			bitmap_rect = &temp;
		}

		if (triangles && vertices)
		{
			struct rasterizer_dynamic_screen_geometry_parameters parameters;
			real_point2d points[4];
			short used_width;
			short used_height;
			real u;
			real v;
			short i;

			used_width = rect->x1 - rect->x0;
			used_height = rect->y1 - rect->y0;
			set_real_point2d(&points[0], rect->x0, rect->y0);
			set_real_point2d(&points[1], rect->x0, rect->y0 + used_height);
			set_real_point2d(&points[2], rect->x0 + used_width, rect->y0);
			set_real_point2d(&points[3], rect->x0 + used_width, rect->y0 + used_height);

			if (clip_rect)
			{
				if (clip_rect->x0 > rect->x0)
				{
					points[0].x = points[1].x = clip_rect->x0;
				}
				if (clip_rect->x1 < rect->x1)
				{
					points[2].x = points[3].x = clip_rect->x1;
				}
				if (clip_rect->y0 > rect->y0)
				{
					points[0].y = points[2].y = clip_rect->y0;
				}
				if (clip_rect->y1 < rect->y1)
				{
					points[1].y = points[3].y = clip_rect->y1;
				}
			}

			u = (real)(short)(bitmap_rect->x1 - bitmap_rect->x0) / MAX(1.0f, bitmap->width);
			u = MIN(u, 1.0f);
			v = (real)(short)(bitmap_rect->y1 - bitmap_rect->y0) / MAX(1.0f, bitmap->height);
			v = MIN(v, 1.0f);

			triangles[0].vertex_indices[0] = 0;
			triangles[0].vertex_indices[1] = 2;
			triangles[0].vertex_indices[2] = 1;
			triangles[1].vertex_indices[0] = 1;
			triangles[1].vertex_indices[1] = 2;
			triangles[1].vertex_indices[2] = 3;

			for (i = 0; i < 4; i++)
			{
				vertices[i].color = color;
				vertices[i].texcoord.x = (i & 2) ? u : 0.0f;
				vertices[i].texcoord.y = (i & 1) ? v : 0.0f;
				vertices[i].position = points[i];
			}

			rasterizer_dynamic_triangles_unlock(triangle_buffer_index);
			rasterizer_dynamic_vertices_unlock(vertex_buffer_index);

			csmemset(&parameters, 0, sizeof(parameters));

			if (multitexture_params)
			{
				rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(&parameters, multitexture_params);
			}

			parameters.map_texture_scale[0].i = 1.0f;
			parameters.map_texture_scale[0].j = 1.0f;
			parameters.map_scale[0].i = 1.0f;
			parameters.map_scale[0].j = 1.0f;
			parameters.map[0] = bitmap;
			parameters.meter_parameters = NULL;
			parameters.point_sampled = FALSE;
			parameters.framebuffer_blend_function = 0;
			rasterizer_dynamic_screen_geometry_draw(&parameters, triangle_buffer_index, vertex_buffer_index, 2);
			rasterizer_dynamic_triangles_delete(triangle_buffer_index);
			rasterizer_dynamic_vertices_delete(vertex_buffer_index);
		}
	}
}

struct widget_instance *widget_instance_get_topmost_parent(
	struct widget_instance *widget)
{
	while (widget->parent)
	{
		widget = widget->parent;
	}

	return widget;
}

int widget_instance_get_child_index_from_parent(
	struct widget_instance *widget)
{
	int result = NONE;

	if (widget->parent)
	{
		struct widget_instance *child = widget->parent->children;
		int child_index = 0;

		while (child)
		{
			if (child == widget)
			{
				result = child_index;
				break;
			}
			child = child->next;
			child_index++;
		}
	}

	return result;
}

void widget_instance_set_visibility_recursive(
	struct widget_instance *widget,
	boolean visible)
{
	struct widget_instance *child;

	match_assert(THIS_FILE, 1197, widget);

	widget->visible = visible;
	for (child = widget->children; child; child = child->next)
	{
		widget_instance_set_visibility_recursive(child, visible);
	}
}

void main_menu_active(
	boolean active)
{
	main_menu_is_active_flag = active;
}

boolean main_menu_is_active(
	void)
{
	return main_menu_is_active_flag;
}

boolean main_menu_screen_is_active(
	void)
{
	if (main_menu_is_active_flag == TRUE && widget_globals.active_widgets[0] &&
		!csstrcmp(widget_globals.active_widgets[0]->name, "the_main_menu"))
	{
		return TRUE;
	}

	return FALSE;
}

void ui_set_next_level(
	short level)
{
	switch (level)
	{
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
		main_set_map_name(main_get_solo_level_name(level));
		break;
	case NONE:
		error(_error_silent, "congratulations, you won the game!");
		game_end_credits_start();
		break;
	default:
		error(_error_silent, "unknown level");
		main_goto_main_menu();
		break;
	}
}

void display_error_when_main_menu_loaded(
	short error_index)
{
	if (widget_globals.main_menu_error_index == NONE)
	{
		widget_globals.main_menu_error_index = error_index;
	}
	else
	{
		error(_error_silent, "there is already an error message queued for display at the main menu; ignoring this one");
	}
}

void display_error_deferred(
	short error_index,
	short local_player_index,
	boolean modal,
	boolean pause_game_time)
{
	if (widget_globals.deferred_error.error_index == NONE)
	{
		widget_globals.deferred_error.error_index = error_index;
		widget_globals.deferred_error.local_player_index = local_player_index;
		widget_globals.deferred_error.modal = modal;
		widget_globals.deferred_error.pause_game_time = pause_game_time;
	}
	else
	{
		error(_error_silent, "there is already a deferred error message; ignoring this one");
	}
}

static void push_widget(
	struct widget_stack_node **top,
	struct widget_stack_node_data *data)
{
	struct widget_stack_node *node = pool_new_pointer(widget_memory_pool, sizeof(struct widget_stack_node) POOL_DEBUG_ARGUMENTS(2469));

	match_assert(THIS_FILE, 1540, top && data);

	if (node)
	{
		node->data = *data;
		node->next = *top;
		*top = node;
	}
	else
	{
		match_vwarn(THIS_FILE, 1550, FALSE, "out of memory! the UI screen history will be hosed.");
	}
}

static void pop_widget(
	struct widget_stack_node **top,
	struct widget_stack_node_data *data)
{
	struct widget_stack_node *node;

	match_assert(THIS_FILE, 1562, top && data);

	node = *top;
	*data = node->data;
	*top = node->next;
	dispose_pointer(widget_memory_pool, node);
}

static void dispose_widget_stack(
	struct widget_stack_node **top)
{
	while (*top)
	{
		struct widget_stack_node *node = *top;

		*top = node->next;
		dispose_pointer(widget_memory_pool, node);
	}
}

static void ui_widget_add_child(
	struct widget_instance *widget,
	struct widget_instance *child)
{
	struct widget_instance *tail_child = NULL;
	struct widget_instance *current;

	current = widget->children;
	match_assert(THIS_FILE, 1725, (child->previous == NULL) && (child->next == NULL));

	for (; current; current = current->next)
	{
		tail_child = current;
	}

	if (tail_child)
	{
		match_assert(THIS_FILE, 1735, tail_child->next == NULL);
		tail_child->next = child;
		child->previous = tail_child;
	}
	else
	{
		widget->children = child;
	}
}

static void ui_widget_delete_children_recursive(
	struct widget_instance *widget)
{
	struct widget_instance *child = widget->children;

	while (child)
	{
		struct widget_instance *next = child->next;

		match_assert(THIS_FILE, 1756, child->previous == NULL);
		if (next)
		{
			match_assert(THIS_FILE, 1760, next->previous == child);
		}

		ui_widget_delete(child);
		if (next)
		{
			next->previous = NULL;
		}
		child = next;
	}
}

static struct widget_instance *widget_instance_find_by_tag_index_recursive(
	struct widget_instance *widget,
	long tag_index)
{
	struct widget_instance *result = NULL;

	if (widget->ui_widget_tag_index == tag_index)
	{
		return widget;
	}
	else
	{
		struct widget_instance *child;

		for (child = widget->children; child && !result; child = child->next)
		{
			if (child->ui_widget_tag_index == tag_index)
			{
				result = child;
			}
			else
			{
				result = widget_instance_find_by_tag_index_recursive(child, tag_index);
			}
		}
	}

	return result;
}

static real widget_instance_get_cumulative_alpha_modifier(
	struct widget_instance *widget)
{
	real result = widget->alpha_modifier;

	while (widget = widget->parent)
	{
		result *= widget->alpha_modifier;
	}

	return result;
}

static boolean widget_instance_can_receive_events(
	struct widget_instance *widget)
{
	if (widget->never_receive_events)
	{
		return FALSE;
	}

	if (widget->parent)
	{
		struct ui_widget_definition *definition = ui_widget_definition_get(widget->parent->ui_widget_tag_index);
		struct widget_instance *parent;
		boolean result = TRUE;

		for (parent = widget->parent; parent && result; parent = parent->parent)
		{
			struct ui_widget_definition *parent_definition = ui_widget_definition_get(parent->ui_widget_tag_index);

			result = TEST_FLAG(definition->flags, _widget_pass_unhandled_events_to_focused_child_bit) || WIDGET_IS_LIST(parent);
			definition = parent_definition;
		}

		return result;
	}

	return TRUE;
}

static boolean widget_instance_can_handle_events(
	struct widget_instance *widget)
{
	struct ui_widget_definition *definition = ui_widget_definition_get(widget->ui_widget_tag_index);

	boolean result = !widget->never_receive_events && (definition->event_handler_references.count > 0 || WIDGET_IS_LIST(widget));

	return result;
}

static boolean widget_instance_text_box_is_focused(
	struct widget_instance *widget)
{
	struct widget_instance *parent = widget->parent;
	if (parent)
	{
		boolean result = parent->focused_child == widget;

		if (!result)
		{
			do
			{
				struct widget_instance *grandparent = parent->parent;

				if (grandparent)
				{
					if (grandparent->focused_child != parent)
					{
						break;
					}
					result = WIDGET_IS_LIST(grandparent) ? TRUE : FALSE;
				}
				parent = grandparent;
			}
			while (parent);
		}

		return result;
	}

	return TRUE;
}

static short get_icon_type(
	wchar_t const *string)
{
	short i;

	for (i = 0; i < NUMBEROF(button_icon_names); i++)
	{
		if (!_wcsnicmp(string, button_icon_names[i], wcslen(button_icon_names[i])))
		{
			break;
		}
	}

	if (i == NUMBEROF(button_icon_names))
	{
		return NONE;
	}

	return i;
}

static void render_state_bitmap(
	rectangle2d *bounds,
	rectangle2d *cursor_bounds,
	pixel32 color,
	struct icon_hud_element_definition const *icon)
{
	struct scenario *scenario = global_scenario_get();
	struct game_globals *globals = scenario_get_game_globals();
	struct game_globals_interface_tag_references *interface_tags = globals->interface_tag_references.count
		? TAG_BLOCK_GET_ELEMENT(&globals->interface_tag_references, 0, struct game_globals_interface_tag_references)
		: NULL;
	long bitmap_group_index = interface_tags->interface_tag_references[14].index;
	struct bitmap_data const *bitmap = NULL;
	real_rectangle2d const *clip = NULL;
	unsigned long frame_index = 0;

	if (icon->frame_rate)
	{
		frame_index = system_milliseconds() * 30 / 1000 / icon->frame_rate;
	}

	hud_retrieve_bitmap_and_bounding_rect(bitmap_group_index, (word)icon->sequence_index, (short)frame_index, &bitmap, &clip);

	if (bitmap && _texture_cache_bitmap_get_hardware_format((struct bitmap_data *)bitmap, FALSE, TRUE))
	{
		real scale = hud_globals_get_scale(local_player_count() > 1);
		point2d corner;

		corner.x = (short)(icon->offset.x * scale + cursor_bounds->x0 + 1.0f);
		corner.y = (short)(cursor_bounds->y1 - icon->offset.y * scale - 2.0f);

		hud_draw_bitmap_direct(bitmap, 2, &corner, clip, scale, 0.0f, TEST_FLAG(icon->flags, 1) ? icon->color : color, FALSE);

		if (TEST_FLAG(icon->flags, 2))
		{
			cursor_bounds->x0 = corner.x + icon->width_offset;
		}
		else if (clip)
		{
			cursor_bounds->x0 = (short)((clip->x1 - clip->x0) * bitmap->width + icon->width_offset + corner.x);
		}
		else
		{
			cursor_bounds->x0 = bitmap->width + icon->width_offset + corner.x;
		}
	}
}

static void render_state_text(
	rectangle2d *bounds,
	rectangle2d *cursor_bounds,
	wchar_t const *text)
{
	rectangle2d message_bounds;
	short initial_indent = cursor_bounds->x0 - bounds->x0;

	if (initial_indent < 0)
	{
		error(_error_silent, "initial_indent<0 in render_state_text() and was about to explode");
	}

	initial_indent = FLOOR(initial_indent, 0);
	draw_string_set_indents(initial_indent, 0);
	draw_unicode_string_compute_bounds(bounds, text, &message_bounds, cursor_bounds);
	cursor_bounds->x0 -= 3;
	message_bounds.x0 = bounds->x0;
	rasterizer_draw_unicode_string(&message_bounds, NULL, NULL, 0, text);
	bounds->y0 = cursor_bounds->y0;
}

static boolean string_has_icons_to_draw(
	wchar_t const *string)
{
	match_assert(THIS_FILE, 2939, string);

	while (string)
	{
		string = wcschr(string, L'%');
		if (!string)
		{
			break;
		}
		string++;
		if (get_icon_type(string) != NONE)
		{
			return TRUE;
		}
	}

	return FALSE;
}

static boolean should_flip_sticks_for_local_player(
	short local_player_index)
{
	struct gamepad_input_preferences preferences;

	if (local_player_index == NONE)
	{
		local_player_index = local_player_get_next(NONE);
	}

	csmemset(&preferences, 0, sizeof(preferences));
	if (local_player_index != NONE)
	{
		input_abstraction_get_local_player_preferences(local_player_index, &preferences);
	}

	switch (preferences.joystick_controls)
	{
	case 1:
	case 3:
		return TRUE;
	}

	return FALSE;
}

short remap_sticks_for_local_player(
	short icon_index,
	short local_player_index)
{
	switch (icon_index)
	{
	case 16:
	case 30:
		match_assert(THIS_FILE, 4180, 16 == get_icon_type(L"left-stick"));
		match_assert(THIS_FILE, 4181, 30 == get_icon_type(L"move"));
		return should_flip_sticks_for_local_player(local_player_index) ? 17 : 16;
	case 17:
	case 31:
		match_assert(THIS_FILE, 4187, 17 == get_icon_type(L"right-stick"));
		match_assert(THIS_FILE, 4188, 31 == get_icon_type(L"look"));
		return should_flip_sticks_for_local_player(local_player_index) ? 16 : 17;
	}

	return icon_index;
}

static void widget_instance_update_animation_parameters(
	struct widget_instance *widget,
	struct ui_widget_definition *definition)
{
	short first_frame_index = FLOOR(widget->animation_data.first_frame_index, 0);
	short last_frame_index;

	widget->animation_data.first_frame_index = first_frame_index;
	last_frame_index = FLOOR(widget->animation_data.last_frame_index, 0);
	widget->animation_data.last_frame_index = last_frame_index;

	if (widget->animation_data.frames_per_second > 0 &&
		widget_globals.current_time - widget->animation_data.last_frame_milliseconds >= 1000 / widget->animation_data.frames_per_second)
	{
		widget->animation_data.current_frame_index++;
		if (widget->animation_data.current_frame_index > last_frame_index)
		{
			widget->animation_data.current_frame_index = first_frame_index;
		}
	}
}

void widget_instance_reload_recursive(
	struct widget_instance *widget)
{
}

void ui_widget_reload_by_tag(
	long tag_index)
{
}

static void widget_instance_give_focus_directly(
	struct widget_instance *widget,
	struct widget_instance *target)
{
	struct widget_instance *focused;

	widget = widget_instance_get_topmost_parent(widget);
	focused = widget->focused_child;

	if (target->never_receive_events == TRUE)
	{
		struct widget_instance *child;

		for (child = target->next; child; child = child->next)
		{
			if (widget_instance_can_handle_events(child))
			{
				break;
			}
		}
		if (!child && target->parent)
		{
			for (child = target->parent->children; child; child = child->next)
			{
				if (widget_instance_can_handle_events(child))
				{
					break;
				}
			}
			if (child == target->parent->focused_child)
			{
				for (child = target->previous; child; child = child->previous)
				{
					if (widget_instance_can_handle_events(child))
					{
						break;
					}
				}
			}
		}
		if (child)
		{
			target = child;
		}
	}

	if (focused)
	{
		if (target && focused->parent == target->parent && focused->parent)
		{
			target->parent->focused_child = target;
			return;
		}
		while (focused)
		{
			focused->parent->focused_child = NULL;
			focused = focused->focused_child;
		}
	}

	while (target->parent)
	{
		target->parent->focused_child = target;
		target = target->parent;
	}
}

static void widget_instance_set_focused_child_by_index(
	struct widget_instance *widget,
	long focused_child_parent_tag_index,
	short focused_child_index)
{
	if (focused_child_parent_tag_index != NONE)
	{
		struct widget_instance *parent = widget_instance_find_by_tag_index_recursive(widget, focused_child_parent_tag_index);

		if (parent)
		{
			if (focused_child_index >= 0)
			{
				struct widget_instance *child = parent->children;
				int child_index;

				for (child_index = 0; child; child = child->next, child_index++)
				{
					if (child->widget_type == _widget_type_spinner_list &&
						ui_widget_definition_get(child->ui_widget_tag_index)->child_widget_references.count > 1)
					{
						break;
					}
					if (child_index == focused_child_index)
					{
						struct widget_instance *list;

						widget_instance_give_focus_directly(widget, child);
						list = child->parent;
						if (list && WIDGET_IS_LIST(list))
						{
							list_parameters(list)->current_item_index = child_index;
						}
						break;
					}
				}
			}
			else if (widget_instance_can_receive_events(parent))
			{
				if (!(parent->widget_type == _widget_type_spinner_list &&
					ui_widget_definition_get(parent->ui_widget_tag_index)->child_widget_references.count > 1))
				{
					widget_instance_give_focus_directly(widget, parent);
				}
			}
		}
	}
}

static void play_sound_tag(
	long definition_index)
{
	struct sound_location sound_location = { 0 };
	struct location location = { 0 };

	sound_location.forward.k = 1.0f;
	unattached_impulse_sound_new(definition_index, &sound_location, &location, 1.0f);
}

static long search_and_replace(
	wchar_t const *search,
	wchar_t const *replace,
	wchar_t **in_buffer)
{
	long num_occurrences = 0;
	long diff;

	if (in_buffer)
	{
		wchar_t *buffer = *in_buffer;

		if (buffer)
		{
			long search_length = ustrlen(search);
			long replace_length = ustrlen(replace);
			long buffer_length = ustrlen(buffer) + 1;

			if (replace_length <= search_length)
			{
				wchar_t *temp;

				diff = search_length - replace_length;
				for (temp = ustrstr(buffer, search); temp; temp = ustrstr(buffer, search))
				{
					num_occurrences++;
					csmemcpy(temp, replace, replace_length * sizeof(wchar_t));
					if (diff > 0)
					{
						csmemmove(temp + replace_length, temp + search_length,
							(buffer_length - ((temp - buffer) + replace_length)) * sizeof(wchar_t));
						buffer_length -= diff;
					}
				}
			}
			else
			{
				wchar_t *temp;

				diff = replace_length - search_length;
				for (temp = ustrstr(buffer, search); temp; temp = ustrstr(temp + search_length, search))
				{
					num_occurrences++;
				}

				if (num_occurrences > 0)
				{
					buffer = pool_resize_pointer(widget_memory_pool, buffer, (buffer_length + num_occurrences * diff) * sizeof(wchar_t) POOL_DEBUG_ARGUMENTS(4931));
					if (!buffer)
					{
						return NONE;
					}

					for (temp = ustrstr(buffer, search); temp; temp = ustrstr(buffer, search))
					{
						csmemmove(temp + replace_length, temp + search_length,
							(buffer_length - ((temp - buffer) + search_length)) * sizeof(wchar_t));
						csmemcpy(temp, replace, replace_length * sizeof(wchar_t));
						buffer_length += diff;
					}
					*in_buffer = buffer;
				}
			}
		}
	}

	return num_occurrences;
}

static void spinner_list_update(
	struct widget_instance *widget,
	struct ui_widget_definition *definition)
{
	struct widget_instance *child;

	for (child = widget->children; child; child = child->next)
	{
		child->animation_data.current_frame_index = 0;
		if (child == widget->focused_child && child->animation_data.number_of_sprite_frames == 2)
		{
			child->animation_data.current_frame_index = 1;
		}
	}
}

static void column_list_update(
	struct widget_instance *widget,
	struct ui_widget_definition *definition)
{
	struct widget_instance *child;

	for (child = widget->children; child; child = child->next)
	{
		if (child == widget->focused_child)
		{
			if (child->animation_data.number_of_sprite_frames == 2)
			{
				child->animation_data.current_frame_index = 1;
			}
		}
		else if (child->animation_data.number_of_sprite_frames == 2)
		{
			child->animation_data.current_frame_index = 0;
		}
	}
}

static struct widget_instance *widget_instance_get_tail_child_widget(
	struct widget_instance *widget)
{
	struct widget_instance *child = widget->children;

	if (child)
	{
		while (child->next)
		{
			child = child->next;
		}
	}

	return child;
}

static void widget_instance_tab_to_next_valid_widget(
	struct widget_instance *widget)
{
	struct widget_instance *child = widget->focused_child && widget->focused_child->next
		? widget->focused_child->next
		: widget->children;

	while (child && child != widget->focused_child)
	{
		struct ui_widget_definition *definition = ui_widget_definition_get(child->ui_widget_tag_index);

		if (definition->event_handler_references.count > 0 ||
			TEST_FLAG(definition->flags, _widget_pass_unhandled_events_to_focused_child_bit) ||
			WIDGET_IS_LIST(widget))
		{
			widget->focused_child = child;
			break;
		}

		child = child->next;
		if (!child)
		{
			child = widget->children;
		}
	}
}

static void widget_instance_tab_to_previous_valid_widget(
	struct widget_instance *widget)
{
	struct widget_instance *child;

	if (widget->focused_child)
	{
		child = widget->focused_child->previous
			? widget->focused_child->previous
			: widget_instance_get_tail_child_widget(widget);
	}
	else
	{
		child = widget->children->previous ? widget->children->previous : widget->focused_child;
	}

	while (child && child != widget->focused_child)
	{
		struct ui_widget_definition *definition = ui_widget_definition_get(child->ui_widget_tag_index);

		if (definition->event_handler_references.count > 0 ||
			TEST_FLAG(definition->flags, _widget_pass_unhandled_events_to_focused_child_bit) ||
			WIDGET_IS_LIST(widget))
		{
			widget->focused_child = child;
			break;
		}

		child = child->previous;
		if (!child)
		{
			child = widget_instance_get_tail_child_widget(widget);
		}
	}
}

real_rgb_color get_ui_rgb_white(
	void)
{
	real_rgb_color result = *global_real_rgb_white;

	result.red = ui_white_color.red;
	result.green = ui_white_color.green;
	result.blue = ui_white_color.blue;

	return result;
}

real_argb_color get_ui_argb_white(
	void)
{
	real_argb_color result = *global_real_argb_white;

	result.rgb.red = ui_white_color.red;
	result.rgb.green = ui_white_color.green;
	result.rgb.blue = ui_white_color.blue;

	return result;
}

__inline unsigned long modulate_pixel32_by_real_alpha(
	unsigned long argb,
	real alpha)
{
	return (argb & 0xffffff) | (fast_ftol((argb >> 24) * alpha) << 24);
}

void ui_widget_delete(
	struct widget_instance *widget)
{
	if (widget)
	{
		struct ui_widget_definition *definition;
		int i;

		match_assert(THIS_FILE, 354, widget && widget_globals.initialized);

		if (widget->local_player_index != NONE)
		{
			player_control_inhibit_buttons(widget->local_player_index, 3, TRUE);
		}

		definition = ui_widget_definition_get(widget->ui_widget_tag_index);
		for (i = 0; i < definition->event_handler_references.count; i++)
		{
			struct event_handler_reference *event_handler = TAG_BLOCK_ELEMENT(&definition->event_handler_references, struct event_handler_reference) + i;

			if (event_handler->event_type == _widget_event_deleted &&
				!ui_widget_event_handler_function_invoke(widget, NULL, event_handler->function))
			{
				error(_error_silent, "_widget_event_deleted event handler failed for widget '%s'", widget->name);
			}
		}

		if (widget->pause_game_time == TRUE && widget_globals.game_paused && game_time_get_paused())
		{
			game_time_set_paused(FALSE);
		}

		ui_widget_delete_children_recursive(widget);

		if (widget->previous)
		{
			widget->previous->next = widget->next;
		}
		if (widget->next)
		{
			widget->next->previous = widget->previous;
		}
		if (widget->parent && widget->parent->children == widget)
		{
			widget->parent->children = widget->next;
		}

		switch (widget->widget_type)
		{
		case _widget_type_text_box:
			if (text_box_widget_parameters(widget)->text)
			{
				widget_free(text_box_widget_parameters(widget)->text);
			}
			break;
		case _widget_type_spinner_list:
		case _widget_type_column_list:
			if (list_parameters(widget)->items)
			{
				error(_error_silent, "###WARNING: possible memory leak disposing of a list widget (%s)",
					definition->name ? definition->name : "<unknown>");
			}
			if (list_parameters(widget)->item_text)
			{
				widget_free(list_parameters(widget)->item_text);
			}
			if (list_parameters(widget)->extended_description_widget)
			{
				ui_widget_delete(list_parameters(widget)->extended_description_widget);
			}
			break;
		}

		widget_free(widget);

		for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		{
			if (widget_globals.active_widgets[i] == widget)
			{
				widget_globals.active_widgets[i] = NULL;
				break;
			}
		}
	}
}

void ui_widgets_close_all(
	void)
{
	int i;

	for (i = 0; i < MAXIMUM_GAMEPADS; i++)
	{
		if (widget_globals.active_widgets[i])
		{
			ui_widget_delete(widget_globals.active_widgets[i]);
		}
		if (widget_globals.widget_stack[i])
		{
			dispose_widget_stack(&widget_globals.widget_stack[i]);
		}
	}
}

void ui_widgets_close_all_for_local_player(
	short local_player_index)
{
	int i;

	match_vassert(THIS_FILE, 748, local_player_index >= 0 && local_player_index < MAXIMUM_GAMEPADS, "expected a valid local_player_index");

	for (i = 0; i < MAXIMUM_GAMEPADS; i++)
	{
		if (widget_globals.active_widgets[i] && widget_globals.active_widgets[i]->local_player_index == local_player_index)
		{
			ui_widget_delete(widget_globals.active_widgets[i]);
			if (widget_globals.widget_stack[i])
			{
				dispose_widget_stack(&widget_globals.widget_stack[i]);
			}
		}
	}
}

void ui_widgets_delete_history(
	void)
{
	int i;

	for (i = 0; i < MAXIMUM_GAMEPADS; i++)
	{
		if (widget_globals.widget_stack[i])
		{
			dispose_widget_stack(&widget_globals.widget_stack[i]);
		}
	}
}

void ui_widgets_pop_stack(
	short local_player_index)
{
	struct widget_stack_node_data data;

	if (local_player_index == NONE)
	{
		local_player_index = 0;
	}
	else
	{
		match_assert(THIS_FILE, 1188, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));
	}

	if (widget_globals.widget_stack[local_player_index])
	{
		pop_widget(&widget_globals.widget_stack[local_player_index], &data);
	}
}

void ui_play_audio_feedback_sound(
	short sound)
{
	switch (sound)
	{
	case _audio_feedback_cursor:
		play_sound_tag(tag_loaded('snd!', "sound\\sfx\\ui\\cursor"));
		break;
	case _audio_feedback_forward:
		play_sound_tag(tag_loaded('snd!', "sound\\sfx\\ui\\forward"));
		break;
	case _audio_feedback_back:
		play_sound_tag(tag_loaded('snd!', "sound\\sfx\\ui\\back"));
		break;
	case _audio_feedback_flag_failure:
		play_sound_tag(tag_loaded('snd!', "sound\\sfx\\ui\\flag_failure"));
		break;
	}
}

static boolean ui_widget_load_children_recursive(
	struct widget_instance *widget,
	struct ui_widget_definition *definition)
{
	boolean success = TRUE;
	int child_index;

	if (TEST_FLAG(definition->list_flags, _list_items_generated_from_string_list_tag_bit))
	{
		struct unicode_string_list_group_header *string_list;
		int i;

		match_vassert(THIS_FILE, 1598, widget->widget_type == _widget_type_spinner_list,
			"_list_items_generated_from_string_list_tag flag should only be set for 1-wide spinner list widgets");
		match_vassert(THIS_FILE, 1600, definition->child_widget_references.count == 0,
			"no child widget references are needed to define list items when generating a list from a string list tag");
		match_vassert(THIS_FILE, 1602, definition->text_label_unicode_string_list_tag.index != NONE,
			"_list_items_generated_from_string_list_tag flag was set but no string list tag was specified");

		string_list = tag_get(UNICODE_STRING_LIST_TAG, definition->text_label_unicode_string_list_tag.index);
		widget_globals.generating_list_items = TRUE;
		for (i = 0; i < string_list->string_references.count; i++)
		{
			struct widget_instance *child = ui_widget_load_by_name_or_tag(NULL, widget->ui_widget_tag_index, widget,
				widget->local_player_index, NONE, NONE, NONE);

			if (child)
			{
				ui_widget_add_child(widget, child);
				list_parameters(widget)->number_of_items++;
			}
			else
			{
				success = FALSE;
				break;
			}
		}
		widget_globals.generating_list_items = FALSE;
	}

	for (child_index = 0; child_index < definition->child_widget_references.count; child_index++)
	{
		struct child_widget_reference *child_reference = TAG_BLOCK_ELEMENT(&definition->child_widget_references, struct child_widget_reference) + child_index;
		short controller_index = widget->local_player_index;

		if (TEST_FLAG(child_reference->flags, _child_widget_use_custom_controller_index_bit))
		{
			if (child_reference->custom_controller_index >= 0 && child_reference->custom_controller_index < MAXIMUM_GAMEPADS)
			{
				controller_index = child_reference->custom_controller_index;
			}
			else
			{
				error(_error_silent, "invalid controller index specified for child widget (#%d)", child_reference->custom_controller_index);
			}
		}

		if (child_reference->ui_widget_tag.index != NONE)
		{
			struct widget_instance *child = ui_widget_load_by_name_or_tag(NULL, child_reference->ui_widget_tag.index, widget,
				controller_index, NONE, NONE, NONE);

			if (child)
			{
				child->horizontal_offset = child_reference->horizontal_offset + widget->horizontal_offset;
				child->vertical_offset = child_reference->vertical_offset + widget->vertical_offset;
				ui_widget_add_child(widget, child);
			}
			else
			{
				success = FALSE;
				break;
			}
		}
	}

	if (widget->widget_type == _widget_type_column_list && definition->extended_description_widget_tag.index != NONE)
	{
		list_parameters(widget)->extended_description_widget = ui_widget_load_by_name_or_tag(NULL,
			definition->extended_description_widget_tag.index, widget, widget->local_player_index, NONE, NONE, NONE);
		if (list_parameters(widget)->extended_description_widget)
		{
			if (list_parameters(widget)->extended_description_widget->previous)
			{
				list_parameters(widget)->extended_description_widget->previous->next = NULL;
			}
			list_parameters(widget)->extended_description_widget->previous = NULL;
			list_parameters(widget)->extended_description_widget->parent = NULL;
		}
	}

	if (!TEST_FLAG(definition->flags, _widget_dont_focus_a_specific_child_widget_bit))
	{
		boolean focus_a_child = FALSE;

		if (WIDGET_IS_LIST(widget))
		{
			list_parameters(widget)->current_item_index = 0;
			list_parameters(widget)->previous_item_index = 0;
			focus_a_child = TRUE;
		}
		else if (TEST_FLAG(definition->flags, _widget_pass_unhandled_events_to_focused_child_bit))
		{
			focus_a_child = TRUE;
		}
		if (focus_a_child)
		{
			struct widget_instance *child;

			for (child = widget->children; child; child = child->next)
			{
				if (WIDGET_IS_LIST(widget) || widget_instance_can_handle_events(child))
				{
					widget->focused_child = child;
					break;
				}
			}
		}
	}

	return success;
}

static struct widget_instance *widget_instance_find_by_tag_index(
	long tag_index)
{
	struct widget_instance *result = NULL;
	int i;

	for (i = 0; i < MAXIMUM_GAMEPADS && !result; i++)
	{
		if (widget_globals.active_widgets[i])
		{
			result = widget_instance_find_by_tag_index_recursive(widget_globals.active_widgets[i], tag_index);
		}
	}

	return result;
}

void draw_string_and_hack_in_icons(
	rectangle2d *bounds,
	rectangle2d const *clip,
	point2d *cursor_reference,
	short height_adjust,
	wchar_t const *instring,
	boolean override_icon_color)
{
	wchar_t *string = string_buffer;
	rectangle2d cursor_bounds = *bounds;

	wcscpy(string_buffer, instring);

	do
	{
		wchar_t *next = wcschr(string, L'%');

		if (next)
		{
			short icon_type;

			*next = L'\0';
			next++;
			render_state_text(bounds, &cursor_bounds, string);
			string = next;
			icon_type = get_icon_type(string);

			if (icon_type == NONE)
			{
				render_state_text(bounds, &cursor_bounds, L"%");
			}
			else
			{
				short icon_index = NONE;

				string += wcslen(button_icon_names[icon_type]);
				icon_type = remap_sticks_for_local_player(icon_type, local_player_index_for_draw_string_and_hack_in_icons);

				if (icon_type > 17)
				{
					if (icon_type <= 31)
					{
						if (icon_type <= 28)
						{
							struct gamepad_input_preferences preferences;

							input_abstraction_get_local_player_preferences(local_player_index_for_draw_string_and_hack_in_icons, &preferences);
							icon_index = preferences.control_to_gamepad_button_mapping[button_icon_indices[icon_type - 18]];
						}
						else
						{
							icon_index = button_icon_indices[icon_type - 18];
							switch (icon_type)
							{
							case 28:
								icon_index = 12;
								break;
							case 29:
								icon_index = 13;
								break;
							case 30:
								icon_index = 16;
								break;
							case 31:
								icon_index = 17;
								break;
							}
						}
					}
					else
					{
						match_assert(THIS_FILE, 3020, FALSE);
					}
				}
				else
				{
					icon_index = icon_type;
				}

				{
					struct icon_hud_element_definition *icon = TAG_BLOCK_GET_ELEMENT(&hud_globals->messaging.button_icons, icon_index, struct icon_hud_element_definition);
					byte old_flags = icon->flags;
					short old_width = icon->width_offset;
					real_argb_color icon_color;
					real_argb_color text_color;
					long alpha;
					pixel32 color;

					pixel32_to_real_argb_color(icon->color, &icon_color);
					SET_FLAG(icon->flags, 1, FALSE);
					match_assert(THIS_FILE, 3041, icon_index>=0 && icon_index<NUM_ICONS);
					if (button_icon_is_wide[icon_index])
					{
						SET_FLAG(icon->flags, 2, FALSE);
						icon->width_offset = -5;
					}

					draw_string_get_color(&text_color);
					alpha = (long)(text_color.alpha * 255.0f) << 24;
					if (!icon->color || override_icon_color)
					{
						icon_color = text_color;
					}
					icon_color.red *= text_color.alpha;
					icon_color.green *= text_color.alpha;
					icon_color.blue *= text_color.alpha;
					color = (real_argb_color_to_pixel32(&icon_color) & 0xffffff) | alpha;

					render_state_bitmap(bounds, &cursor_bounds, color, icon);
					bounds->x0++;

					icon->flags = old_flags;
					icon->width_offset = old_width;
				}
			}
		}
		else
		{
			if (string)
			{
				render_state_text(bounds, &cursor_bounds, string);
			}
			break;
		}
	}
	while (string);

	draw_string_set_indents(0, 0);
}

static void widget_instance_render_text_box(
	struct widget_instance *widget,
	struct ui_widget_definition *definition,
	rectangle2d *clip_rect,
	point2d offset,
	boolean focus)
{
	wchar_t **text;

	if (definition->text_label_unicode_string_list_tag.index != NONE)
	{
		short string_index = text_box_widget_parameters(widget)->string_list_index;
		wchar_t *tag_text;
		long length;

		if (string_index == NONE)
		{
			string_index = definition->string_list_index;
		}
		tag_text = unicode_string_list_get_string(definition->text_label_unicode_string_list_tag.index, string_index);
		length = ustrlen(tag_text);
		text_box_widget_parameters(widget)->text = pool_resize_pointer(widget_memory_pool, text_box_widget_parameters(widget)->text,
			length * sizeof(wchar_t) + sizeof(wchar_t) POOL_DEBUG_ARGUMENTS(4358));
		if (text_box_widget_parameters(widget)->text)
		{
			csmemcpy(text_box_widget_parameters(widget)->text, tag_text, length * sizeof(wchar_t));
			text_box_widget_parameters(widget)->text[length] = 0;
		}
		else
		{
			text_box_widget_parameters(widget)->text = L"<out of memory>";
		}
	}

	text = &text_box_widget_parameters(widget)->text;
	if (*text && (*text)[0])
	{
		int i;
		long font_index;
		short justification;

		for (i = 0; i < definition->search_and_replace_references.count; i++)
		{
			struct search_and_replace_reference *reference = TAG_BLOCK_ELEMENT(&definition->search_and_replace_references, struct search_and_replace_reference) + i;

			if (reference && reference->search_string[0])
			{
				wchar_t search_string[32];

				search_and_replace(ascii_to_wide(reference->search_string, search_string, sizeof(search_string)),
					ui_widget_search_and_replace_invoke(widget, reference->replace_function),
					text);
			}
		}

		font_index = definition->font_tag.index;
		if (font_index == NONE)
		{
			error(_error_silent, "failed to render text box widget because the font tag was invalid");
			return;
		}

		justification = definition->justification;
		if (justification >= 0 && justification < NUMBER_OF_TEXT_JUSTIFICATIONS)
		{
			if (widget->visible)
			{
				real alpha = widget_instance_get_cumulative_alpha_modifier(widget);
				rectangle2d bounds = definition->bounds;
				rectangle2d clip = clip_rect ? *clip_rect : definition->bounds;
				real_argb_color text_color;

				bounds.y1 += offset.y;
				bounds.x1 += offset.x;
				bounds.x0 += offset.x;
				bounds.y0 += offset.y;
				bounds.x0 += definition->hoffset;
				bounds.y0 += definition->voffset;

				if (focus)
				{
					text_color = get_ui_argb_white();
					text_color.alpha = definition->text_color.alpha;
				}
				else
				{
					text_color = definition->text_color;
					if (1.0f == text_color.red && 1.0f == text_color.green && 1.0f == text_color.blue)
					{
						text_color = get_ui_argb_white();
						text_color.alpha = definition->text_color.alpha;
					}
				}
				text_color.alpha *= alpha;

				if (TEST_FLAG(definition->text_box_flags, _text_box_flashing_bit))
				{
					text_color.alpha *= (real)(((real)cos(widget_globals.current_time * SECONDS_PER_MILLISECOND * 3.0f) + 1.5f) * 0.4f);
				}

				draw_string_set_draw_mode(font_index, NONE, justification, 0, &text_color);

				if (string_has_icons_to_draw(*text))
				{
					draw_string_and_hack_in_icons(&bounds, &clip, NULL, 0, *text, FALSE);
				}
				else
				{
					rasterizer_draw_unicode_string(&bounds, &clip, NULL, 0, *text);
				}
			}
		}
		else
		{
			error(_error_silent, "failed to render text box widget because the justification was invalid");
		}
	}
}

static void widget_instance_render_spinner_list(
	struct widget_instance *widget,
	struct ui_widget_definition *definition,
	rectangle2d *clip_rect,
	point2d offset,
	boolean focus)
{
	real alpha = widget_instance_get_cumulative_alpha_modifier(widget);
	int header_frame = 0;
	int footer_frame = 0;

	if (widget->visible)
	{
		struct bitmap_data *bitmap;
		struct rasterizer_dynamic_screen_geometry_parameters parameters;
		rectangle2d bounds;

		if (definition->child_widget_references.count == 0 ||
			(definition->child_widget_references.count == NUMBER_OF_SPINNER_LIST_ITEMS_SHOWN && widget->focused_child != widget->children->next))
		{
			if (list_parameters(widget)->current_item_index == 0 &&
				list_parameters(widget)->previous_item_index == list_parameters(widget)->number_of_items - 1)
			{
				footer_frame = 1;
			}
			else if (list_parameters(widget)->current_item_index == list_parameters(widget)->number_of_items - 1 &&
				list_parameters(widget)->previous_item_index == 0)
			{
				header_frame = 1;
			}
			else if (list_parameters(widget)->current_item_index > list_parameters(widget)->previous_item_index)
			{
				footer_frame = 1;
			}
			else if (list_parameters(widget)->current_item_index < list_parameters(widget)->previous_item_index)
			{
				header_frame = 1;
			}
		}

		bitmap = bitmap_group_get_bitmap_from_sequence(definition->list_header_bitmap.index, 0, header_frame);
		if (bitmap)
		{
			pixel32 color = modulate_pixel32_by_real_alpha(0xffffffff, alpha);

			csmemset(&parameters, 0, sizeof(parameters));
			bounds = definition->list_header_bounds;
			bounds.x0 += offset.x;
			bounds.y0 += offset.y;
			bounds.x1 += offset.x;
			bounds.y1 += offset.y;
			draw_bitmap_in_rect(bitmap, &bounds, &bounds, clip_rect, color, &parameters);
		}

		bitmap = bitmap_group_get_bitmap_from_sequence(definition->list_footer_bitmap.index, 0, footer_frame);
		if (bitmap)
		{
			pixel32 color = modulate_pixel32_by_real_alpha(0xffffffff, alpha);

			csmemset(&parameters, 0, sizeof(parameters));
			bounds = definition->list_footer_bounds;
			bounds.x0 += offset.x;
			bounds.y0 += offset.y;
			bounds.x1 += offset.x;
			bounds.y1 += offset.y;
			draw_bitmap_in_rect(bitmap, &bounds, &bounds, clip_rect, color, &parameters);
		}

		if (definition->child_widget_references.count == 0)
		{
			wchar_t *text;

			if (definition->text_label_unicode_string_list_tag.index != NONE)
			{
				wchar_t *tag_text = unicode_string_list_get_string(definition->text_label_unicode_string_list_tag.index,
					(int)list_parameters(widget)->current_item_index);
				long length = ustrlen(tag_text) * sizeof(wchar_t);

				text = pool_new_pointer(widget_memory_pool, length + sizeof(wchar_t) POOL_DEBUG_ARGUMENTS(4547));
				if (text)
				{
					int i;

					csmemcpy(text, tag_text, length);
					*(wchar_t *)((byte *)text + length) = 0;
					for (i = 0; i < definition->search_and_replace_references.count; i++)
					{
						struct search_and_replace_reference *reference = TAG_BLOCK_ELEMENT(&definition->search_and_replace_references, struct search_and_replace_reference) + i;

						if (reference && reference->search_string[0])
						{
							wchar_t search_string[32];

							search_and_replace(ascii_to_wide(reference->search_string, search_string, sizeof(search_string)),
								ui_widget_search_and_replace_invoke(widget, reference->replace_function), &text);
						}
					}
				}
			}
			else
			{
				text = list_parameters(widget)->item_text;
			}

			if (text)
			{
				if (definition->font_tag.index != NONE)
				{
					short justification = definition->justification;

					if (justification >= 0 && justification < NUMBER_OF_TEXT_JUSTIFICATIONS)
					{
						real cumulative_alpha = widget_instance_get_cumulative_alpha_modifier(widget);
						rectangle2d clip = clip_rect ? *clip_rect : definition->bounds;
						real_argb_color text_color;

						bounds = definition->bounds;
						bounds.x1 += offset.x;
						bounds.y1 += offset.y;
						bounds.x0 += offset.x;
						bounds.y0 += offset.y;

						if (focus)
						{
							text_color.alpha = definition->text_color.alpha;
							text_color.rgb = get_ui_rgb_white();
						}
						else
						{
							text_color = definition->text_color;
						}
						text_color.alpha *= cumulative_alpha;

						if (TEST_FLAG(definition->text_box_flags, _text_box_flashing_bit))
						{
							text_color.alpha *= (real)(((real)sin(widget_globals.current_time * SECONDS_PER_MILLISECOND * 3.0f) + 1.0f) * 0.5f);
						}

						draw_string_set_draw_mode(definition->font_tag.index, NONE, definition->justification, 0, &text_color);
						rasterizer_draw_unicode_string(&bounds, &clip, NULL, 0, text);
					}
					else
					{
						error(_error_silent, "failed to render spinner list item because the justification was invalid");
					}
				}
				else
				{
					error(_error_silent, "failed to render spinner list item because the font tag was invalid");
				}

				if (definition->text_label_unicode_string_list_tag.index != NONE)
				{
					widget_free(text);
				}
			}
		}

		list_parameters(widget)->previous_item_index = list_parameters(widget)->current_item_index;
	}
}

static void widget_instance_give_focus_by_tag(
	struct widget_instance *widget,
	long tag_index,
	short local_player_index)
{
	struct widget_instance *target;

	widget = widget_instance_get_topmost_parent(widget);
	target = widget_instance_find_by_tag_index_recursive(widget, tag_index);
	if (target)
	{
		widget_instance_give_focus_directly(widget, target);
	}
	else
	{
		error(_error_silent, "failed to find event focus target widget");
	}
}

static void widget_instance_go_back_to_previous(
	struct widget_instance *widget)
{
	struct widget_stack_node_data data;
	short widget_stack_index = widget->local_player_index == NONE ? 0 : widget->local_player_index;
	long previous_widget_tag;

	if (widget_globals.widget_stack[widget_stack_index])
	{
		pop_widget(&widget_globals.widget_stack[widget_stack_index], &data);
		previous_widget_tag = data.previous_widget_tag;
	}
	else
	{
		previous_widget_tag = NONE;
	}

	ui_widget_delete(widget_instance_get_topmost_parent(widget));

	if (previous_widget_tag != NONE)
	{
		struct widget_instance *new_widget = ui_widget_load_by_name_or_tag(NULL, previous_widget_tag, NULL,
			NONE, NONE, NONE, NONE);

		if (new_widget)
		{
			widget_instance_set_focused_child_by_index(new_widget, data.focused_child_parent_widget_tag, data.focused_child_index);
		}
	}
}

void ui_widgets_dispose(
	void)
{
	ui_widgets_close_all();

	if (widget_memory_pool->base_address)
	{
		pool_free(widget_memory_pool->base_address);
	}
	widget_memory_pool->base_address = NULL;
	widget_memory_pool->pool_size = 0;

	csmemset(&widget_globals, 0, sizeof(widget_globals));
}

boolean widget_event_function_list_widget_goto_next_item(
	struct widget_instance *widget,
	struct event_record *event)
{
	struct ui_widget_definition *definition;
	struct widget_instance *child;
	int item_index;

	match_assert(THIS_FILE, 778, widget);

	definition = ui_widget_definition_get(widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 781, WIDGET_IS_LIST(widget), "calling a list widget function on a non-list widget");

	if (list_parameters(widget)->items && list_parameters(widget)->number_of_items > 0)
	{
		item_index = list_parameters(widget)->current_item_index + 1;
		if (item_index >= list_parameters(widget)->number_of_items)
		{
			item_index = 0;
		}

		if (widget->widget_type == _widget_type_column_list)
		{
			child = widget_instance_get_nth_child(widget, item_index);
			if (!child)
			{
				error(_error_silent, "failed to set focus to the #%d list item of a column list widget", item_index);
				return FALSE;
			}
			goto give_focus;
		}
		else if (widget->widget_type == _widget_type_spinner_list)
		{
			if (definition->child_widget_references.count > 1)
			{
				match_vassert(THIS_FILE, 816, definition->child_widget_references.count == NUMBER_OF_SPINNER_LIST_ITEMS_SHOWN,
					"spinner lists must be either 1- or 3-wide... sorry");
				if (widget->focused_child == widget->children || widget->focused_child == widget->children->next)
				{
					child = widget->focused_child->next;
					if (child)
					{
						widget_instance_give_focus_directly(widget, child);
					}
				}
			}
			list_parameters(widget)->current_item_index = item_index;
		}
		return TRUE;
	}

	if (widget->widget_type == _widget_type_spinner_list)
	{
		match_vassert(THIS_FILE, 836, definition->child_widget_references.count <= 1,
			"spinner lists with more that 1 visible item need to have code-generated lists associated with them... sorry.");
	}

	if (widget->widget_type == _widget_type_spinner_list &&
		TEST_FLAG(definition->list_flags, _list_items_generated_from_string_list_tag_bit) &&
		definition->child_widget_references.count == 0)
	{
		list_parameters(widget)->current_item_index++;
		if (list_parameters(widget)->current_item_index == list_parameters(widget)->number_of_items)
		{
			list_parameters(widget)->current_item_index = 0;
		}
		return TRUE;
	}

	child = NULL;
	if (widget->focused_child)
	{
		item_index = list_parameters(widget)->current_item_index + 1;
		child = widget->focused_child->next;
		if (item_index == list_parameters(widget)->number_of_items)
		{
			child = NULL;
		}
	}
	if (!child)
	{
		child = widget->children;
		item_index = 0;
	}

give_focus:
	if (child)
	{
		widget_instance_give_focus_by_tag(widget, child->ui_widget_tag_index, widget->local_player_index);
		list_parameters(widget)->current_item_index = item_index;
		return TRUE;
	}

	error(_error_silent, "failed to set focus to the next list item of a column widget");

	return FALSE;
}

boolean widget_event_function_list_widget_goto_previous_item(
	struct widget_instance *widget,
	struct event_record *event)
{
	struct ui_widget_definition *definition;
	struct widget_instance *child;
	int item_index;

	match_assert(THIS_FILE, 888, widget);

	definition = ui_widget_definition_get(widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 891, WIDGET_IS_LIST(widget), "calling a list widget function on a non-list widget");

	if (list_parameters(widget)->items && list_parameters(widget)->number_of_items > 0)
	{
		item_index = list_parameters(widget)->current_item_index - 1;
		if (item_index < 0)
		{
			item_index = list_parameters(widget)->number_of_items - 1;
		}

		if (widget->widget_type == _widget_type_column_list)
		{
			child = widget_instance_get_nth_child(widget, item_index);
			if (child)
			{
				widget_instance_give_focus_by_tag(widget, child->ui_widget_tag_index, widget->local_player_index);
			}
			else
			{
				error(_error_silent, "failed to set focus to the #%d list item of a column list widget", item_index);
				return FALSE;
			}
			list_parameters(widget)->current_item_index = item_index;
		}
		else if (widget->widget_type == _widget_type_spinner_list)
		{
			if (definition->child_widget_references.count > 1)
			{
				match_vassert(THIS_FILE, 925, definition->child_widget_references.count == NUMBER_OF_SPINNER_LIST_ITEMS_SHOWN,
					"spinner lists must be either 1- or 3-wide... sorry");
				if (widget->focused_child != widget->children)
				{
					match_assert(THIS_FILE, 934, widget->focused_child);
					if (widget->focused_child->previous)
					{
						widget_instance_give_focus_directly(widget, widget->focused_child->previous);
						list_parameters(widget)->current_item_index = item_index;
						return TRUE;
					}
				}
			}
			list_parameters(widget)->current_item_index = item_index;
		}
		return TRUE;
	}

	if (widget->widget_type == _widget_type_spinner_list)
	{
		match_vassert(THIS_FILE, 1404, definition->child_widget_references.count <= 1,
			"spinner lists with more that 1 visible item need to have code-generated lists associated with them... sorry.");
	}

	if (widget->widget_type == _widget_type_spinner_list &&
		TEST_FLAG(definition->list_flags, _list_items_generated_from_string_list_tag_bit) &&
		definition->child_widget_references.count == 0)
	{
		list_parameters(widget)->current_item_index--;
		if (list_parameters(widget)->current_item_index < 0)
		{
			list_parameters(widget)->current_item_index = list_parameters(widget)->number_of_items - 1;
		}
		return TRUE;
	}

	child = NULL;
	if (widget->focused_child)
	{
		item_index = list_parameters(widget)->current_item_index - 1;
		child = widget->focused_child->previous;
	}
	if (!child)
	{
		child = widget->children;
		item_index = 0;
		while (child->next)
		{
			child = child->next;
			item_index++;
		}
	}

	widget_instance_give_focus_by_tag(widget, child->ui_widget_tag_index, widget->local_player_index);
	list_parameters(widget)->current_item_index = item_index;

	return TRUE;
}

static void event_handler_dispatch(
	struct widget_instance *widget,
	struct ui_widget_definition *definition,
	struct event_record *event,
	struct event_handler_reference *event_handler,
	boolean *calling_widget_deleted)
{
	boolean widget_deleted = FALSE;
	boolean close_widget = FALSE;
	boolean close_all_widgets = FALSE;

	if (TEST_FLAG(event_handler->flags, _event_handler_run_scenario_script_bit) && event_handler->script_command[0])
	{
		if (!hs_compile_and_evaluate(event_handler->script_command))
		{
			error(_error_silent, "failed to run ui widget event script '%s'", event_handler->script_command);
		}
	}

	if (TEST_FLAG(event_handler->flags, _event_handler_run_function_bit) &&
		!ui_widget_event_handler_function_invoke(widget, event, event_handler->function))
	{
		error(_error_silent, "event handler function failed for widget '%s'", widget->name);
	}
	else
	{
		if (TEST_FLAG(event_handler->flags, _event_handler_give_focus_to_widget_bit) && event_handler->ui_widget_tag.index != NONE)
		{
			struct widget_instance *topmost_parent = widget_instance_get_topmost_parent(widget);
			struct widget_instance *target = widget_instance_find_by_tag_index_recursive(topmost_parent, event_handler->ui_widget_tag.index);

			if (target)
			{
				widget_instance_give_focus_directly(topmost_parent, target);
			}
			else
			{
				error(_error_silent, "failed to find event focus target widget");
			}
		}

		if (TEST_FLAG(event_handler->flags, _event_handler_close_current_widget_bit))
		{
			close_widget = TRUE;
		}

		if (TEST_FLAG(event_handler->flags, _event_handler_close_other_widget_bit) && event_handler->ui_widget_tag.index != NONE)
		{
			struct widget_instance *other_widget = widget_instance_find_by_tag_index(event_handler->ui_widget_tag.index);

			if (other_widget)
			{
				if (other_widget == widget)
				{
					close_widget = TRUE;
				}
				else
				{
					ui_widget_delete(other_widget);
				}
			}
		}

		if (TEST_FLAG(event_handler->flags, _event_handler_close_all_widgets_bit))
		{
			close_all_widgets = TRUE;
		}

		if (TEST_FLAG(event_handler->flags, _event_handler_open_widget_bit) && event_handler->ui_widget_tag.index != NONE)
		{
			struct widget_instance *topmost_parent = widget_instance_get_topmost_parent(widget);

			if (!ui_widget_load_by_name_or_tag(NULL, event_handler->ui_widget_tag.index, NULL, NONE,
				topmost_parent->ui_widget_tag_index,
				widget->parent ? widget->parent->ui_widget_tag_index : NONE,
				widget_instance_get_child_index_from_parent(widget)))
			{
				error(_error_silent, "event handler failed to spawn widget");
			}
			else
			{
				widget_deleted = TRUE;
			}
		}

		if (TEST_FLAG(event_handler->flags, _event_handler_replace_self_with_widget_bit) && !widget_deleted &&
			event_handler->ui_widget_tag.index != NONE)
		{
			struct widget_instance *new_widget = ui_widget_load_by_name_or_tag(NULL, event_handler->ui_widget_tag.index, widget,
				widget->local_player_index, NONE, NONE, NONE);

			if (new_widget)
			{
				struct widget_instance *parent = widget->parent;
				struct widget_instance *next = widget->next;
				struct widget_instance *previous = widget->previous;
				int i;

				if (new_widget->previous)
				{
					new_widget->previous->next = NULL;
				}
				new_widget->previous = NULL;
				new_widget->parent = NULL;
				new_widget->horizontal_offset += widget->horizontal_offset;
				new_widget->vertical_offset += widget->vertical_offset;
				if (parent)
				{
					new_widget->parent = parent;
					if (parent->children == widget)
					{
						parent->children = new_widget;
					}
					if (parent->focused_child == widget)
					{
						parent->focused_child = new_widget;
					}
				}
				if (next)
				{
					match_assert(THIS_FILE, 2598, next->previous == widget);
					next->previous = new_widget;
				}
				new_widget->next = next;
				if (previous)
				{
					match_assert(THIS_FILE, 2605, previous->next == widget);
					previous->next = new_widget;
				}
				new_widget->previous = previous;

				for (i = 0; i < MAXIMUM_GAMEPADS; i++)
				{
					if (widget_globals.active_widgets[i] == new_widget)
					{
						widget_globals.active_widgets[i] = NULL;
						break;
					}
				}

				widget->previous = NULL;
				widget->next = NULL;
				widget->parent = NULL;
				close_widget = TRUE;
			}
		}

		if (TEST_FLAG(event_handler->flags, _event_handler_go_back_to_previous_widget_bit))
		{
			widget_instance_go_back_to_previous(widget);
			widget_deleted = TRUE;
		}

		if (event_handler->sound_effect_tag.index != NONE)
		{
			play_sound_tag(event_handler->sound_effect_tag.index);
		}

		if (close_all_widgets)
		{
			int i;

			for (i = 0; i < MAXIMUM_GAMEPADS; i++)
			{
				if (widget_globals.active_widgets[i])
				{
					ui_widget_delete(widget_globals.active_widgets[i]);
				}
				while (widget_globals.widget_stack[i])
				{
					struct widget_stack_node_data data;

					pop_widget(&widget_globals.widget_stack[i], &data);
				}
			}
			widget_deleted = TRUE;
		}
		else if (close_widget)
		{
			ui_widget_delete(widget);
			widget_deleted = TRUE;
		}
	}

	*calling_widget_deleted = widget_deleted;
}

static void widget_instance_render_recursive(
	struct widget_instance *widget,
	rectangle2d *clip_rect,
	point2d offset,
	boolean focus)
{
	struct ui_widget_definition *definition = ui_widget_definition_get(widget->ui_widget_tag_index);
	real alpha = widget_instance_get_cumulative_alpha_modifier(widget);
	int i;

	offset.x += widget->horizontal_offset;
	offset.y += widget->vertical_offset;

	for (i = 0; i < definition->game_data_input_references.count; i++)
	{
		ui_widget_game_data_function_invoke(widget,
			TAG_BLOCK_ELEMENT(&definition->game_data_input_references, struct game_data_input_reference)[i].function);
	}

	if (widget->visible)
	{
		struct bitmap_data *bitmap = bitmap_group_get_bitmap_from_sequence(definition->background_bitmap.index, 0,
			widget->animation_data.current_frame_index);

		if (bitmap)
		{
			struct rasterizer_dynamic_screen_geometry_parameters parameters = { 0 };
			real bitmap_alpha = alpha;
			rectangle2d bounds = definition->bounds;
			rectangle2d local_clip;
			rectangle2d *clip = clip_rect;
			pixel32 color;
			struct bitmap_group *group = bitmap_group_get(definition->background_bitmap.index);

			TAG_BLOCK_GET_ELEMENT(&group->sequences, 0, struct bitmap_group_sequence);

			bounds.x0 += offset.x;
			bounds.x1 += offset.x;
			bounds.y0 += offset.y;
			bounds.y1 += offset.y;

			if (clip_rect)
			{
				local_clip = *clip_rect;
				local_clip.x0 += offset.x;
				local_clip.y0 += offset.y;
				local_clip.x1 += offset.x;
				local_clip.y1 += offset.y;
				clip = &local_clip;
			}

			if (TEST_FLAG(definition->flags, _widget_flash_background_bitmap_bit))
			{
				bitmap_alpha = ((real)cos(widget_globals.current_time * SECONDS_PER_MILLISECOND * 3.0f) + 1.0f) * 0.5f * alpha;
			}

			color = modulate_pixel32_by_real_alpha(0xffffffff, bitmap_alpha);
			draw_bitmap_in_rect(bitmap, &bounds, &bounds, clip, color, &parameters);
		}

		{
			boolean render_children = TRUE;

			switch (widget->widget_type)
			{
			case _widget_type_column_list:
				widget_instance_render_column_list(widget, definition, clip_rect, offset, focus);
				render_children = !TEST_FLAG(definition->list_flags, _list_items_generated_by_code_bit);
				break;
			case _widget_type_spinner_list:
				widget_instance_render_spinner_list(widget, definition, clip_rect, offset, focus);
				if (TEST_FLAG(definition->list_flags, _list_items_generated_from_string_list_tag_bit) &&
					definition->child_widget_references.count == 0)
				{
					render_children = FALSE;
				}
				break;
			case _widget_type_text_box:
				widget_instance_render_text_box(widget, definition, clip_rect, offset, widget_instance_text_box_is_focused(widget));
				break;
			}

			if (render_children)
			{
				struct widget_instance *child;

				for (child = widget->children; child; child = child->next)
				{
					widget_instance_render_recursive(child, clip_rect, offset, child == widget->focused_child);
				}
			}
		}
	}
}

static void widget_instance_render_column_list(
	struct widget_instance *widget,
	struct ui_widget_definition *definition,
	rectangle2d *clip_rect,
	point2d offset,
	boolean focus)
{
	if (list_parameters(widget)->extended_description_widget)
	{
		widget_instance_render_recursive(list_parameters(widget)->extended_description_widget, clip_rect, offset, FALSE);
	}

	if (TEST_FLAG(definition->list_flags, _list_items_generated_by_code_bit))
	{
		struct widget_instance *child;
		int i;

		for (child = widget->children, i = 0; child && i < list_parameters(widget)->number_of_items; child = child->next, i++)
		{
			widget_instance_render_recursive(child, clip_rect, offset, focus);
		}
	}

	list_parameters(widget)->previous_item_index = list_parameters(widget)->current_item_index;
}

void render_ui_widgets(
	short local_player_index,
	rectangle2d const *window_bounds)
{
	rectangle2d local_window_bounds;
	int i;

	match_assert(THIS_FILE, 553, window_bounds != NULL);

	local_player_index_for_draw_string_and_hack_in_icons = local_player_index;

	if (!bink_playback_ui_rendering_inhibited())
	{
		if (!virtual_keyboard_active())
		{
			local_player_index = PIN(local_player_index, 0, 3);
			widget_globals.window_bounds[local_player_index] = *window_bounds;

			for (i = 0; i < MAXIMUM_GAMEPADS; i++)
			{
				struct widget_instance *widget = widget_globals.active_widgets[i];

				if (widget && (widget->local_player_index == local_player_index || (widget->local_player_index == NONE && i == 0) ||
				widget->render_regardless_of_controller_index))
				{
					point2d offset;

					local_window_bounds.y0 = 0;
					local_window_bounds.x0 = 0;
					local_window_bounds.x1 = window_bounds->x1 - window_bounds->x0;
					local_window_bounds.y1 = window_bounds->y1 - window_bounds->y0;
					offset.x = 0;
					offset.y = 0;
					widget_instance_render_recursive(widget_globals.active_widgets[i], &local_window_bounds, offset, TRUE);

					if (widget_globals.debug_show_path)
					{
						real_argb_color color;

						local_window_bounds.x0 += 32;
						local_window_bounds.x1 += 32;
						local_window_bounds.y0 += 32;
						local_window_bounds.y1 += 32;
						color.alpha = 1.0f;
						color.red = 1.0f;
						color.green = 1.0f;
						color.blue = 1.0f;
						draw_string_set_draw_mode(tag_loaded('font', "ui\\small_ui"), NONE, 0, 0, &color);
						rasterizer_draw_string(&local_window_bounds, NULL, NULL, 0,
							tag_get_name(widget_globals.active_widgets[i]->ui_widget_tag_index));
					}
				}
			}
		}
		else
		{
			virtual_keyboard_render();
		}
	}
}

static void widget_instance_initialize(
	struct widget_instance *widget,
	struct widget_instance *parent,
	long ui_widget_definition_index,
	short local_player_index,
	short widget_stack_index,
	struct ui_widget_definition *definition)
{
	int i;

	csmemset(widget, 0, sizeof(struct widget_instance));

	if (TEST_FLAG(definition->list_flags, _list_items_generated_from_string_list_tag_bit) && parent &&
		ui_widget_definition_index == parent->ui_widget_tag_index)
	{
		widget->widget_type = _widget_type_text_box;
	}

	widget->ui_widget_tag_index = ui_widget_definition_index;
	widget->local_player_index = local_player_index;
	widget->name = definition->name;
	widget->widget_type = definition->type;
	widget->visible = TRUE;
	widget->render_regardless_of_controller_index = TEST_FLAG(definition->flags, _widget_render_regardless_of_controller_index_bit) != 0;
	widget->pause_game_time = TEST_FLAG(definition->flags, _widget_pause_game_time_bit) != 0;
	widget->creation_time = system_milliseconds();
	widget->milliseconds_to_auto_close = MAX(definition->millisecond_to_auto_close, 0);
	widget->auto_close_fade_time = MAX(definition->millisecond_auto_close_fade_time, 0);
	widget->alpha_modifier = 1.0f;
	widget->parent = parent;

	switch (widget->widget_type)
	{
	case _widget_type_text_box:
		text_box_widget_parameters(widget)->string_list_index = NONE;
		break;
	}

	if (definition->animation_references.count > 0)
	{
		struct animation_reference *animation = TAG_BLOCK_GET_ELEMENT(&definition->animation_references, 0, struct animation_reference);

		widget->animation_data.first_frame_index = widget->animation_data.current_frame_index = FLOOR(animation->first_frame_index, 0);
		widget->animation_data.last_frame_index = FLOOR(animation->last_frame_index, 0);
		widget->animation_data.frames_per_second = animation->frames_per_second;
		widget->animation_data.flags = FLOOR(animation->flags, 0);
	}

	if (definition->background_bitmap.index != NONE)
	{
		struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(definition->background_bitmap.index)->sequences, 0, struct bitmap_group_sequence);

		widget->animation_data.number_of_sprite_frames = sequence->bitmap_count;
	}

	if (!widget_globals.generating_list_items)
	{
		if (!ui_widget_load_children_recursive(widget, definition))
		{
			error(_error_silent, "failed to load widget children");
		}
	}

	for (i = 0; i < definition->event_handler_references.count; i++)
	{
		struct event_handler_reference *event_handler = TAG_BLOCK_ELEMENT(&definition->event_handler_references, struct event_handler_reference) + i;

		if (event_handler->event_type == _widget_event_created)
		{
			boolean widgets_were_deleted;

			event_handler_dispatch(widget, definition, NULL, event_handler, &widgets_were_deleted);
		}
	}

	if (!widget->focused_child)
	{
		struct widget_instance *child;

		for (child = widget->children; child; child = child->next)
		{
			if (widget_instance_can_handle_events(child))
			{
				widget_instance_give_focus_directly(widget, child);
			}
		}
	}

	if (widget->pause_game_time == TRUE && !game_time_get_paused())
	{
		game_time_set_paused(TRUE);
		widget_globals.game_paused = TRUE;
	}
}

static void widget_instance_process_one_event_recursive(
	struct widget_instance *widget,
	struct ui_widget_definition *definition,
	struct event_record *event)
{
	boolean event_handled = FALSE;
	boolean widget_deleted = FALSE;
	boolean widget_can_process_event = event_controller_index_compatible_with_widget(event, widget);

	if (widget_can_process_event && !widget_deleted && event->type == _event_type_button && event->data.button.frames == 1)
	{
		boolean go_back = FALSE;
		int i;

		if (event->data.button.code == _gamepad_binary_button_back)
		{
			for (i = 0; i < definition->event_handler_references.count; i++)
			{
				if (TAG_BLOCK_ELEMENT(&definition->event_handler_references, struct event_handler_reference)[i].event_type == _gamepad_binary_button_back)
				{
					break;
				}
			}
			if (i >= definition->event_handler_references.count)
			{
				go_back = TRUE;
			}
		}
		else if (event->data.button.code == _gamepad_analog_button_b)
		{
			for (i = 0; i < definition->event_handler_references.count; i++)
			{
				if (TAG_BLOCK_ELEMENT(&definition->event_handler_references, struct event_handler_reference)[i].event_type == _gamepad_analog_button_b)
				{
					break;
				}
			}
			if (i >= definition->event_handler_references.count)
			{
				go_back = TRUE;
			}
		}
		if (go_back)
		{
			widget_instance_go_back_to_previous(widget);
			widget_deleted = TRUE;
			event_handled = TRUE;
			goto dispatch_handlers;
		}
	}

	if (!widget_deleted)
	{
		if (widget->milliseconds_to_auto_close > 0)
		{
			if (widget_globals.current_time - widget->creation_time >= widget->milliseconds_to_auto_close + widget->auto_close_fade_time)
			{
				ui_widget_delete(widget);
				widget_deleted = TRUE;
				goto dispatch_handlers;
			}
			else if (widget->auto_close_fade_time > 0)
			{
				long faded_time = widget_globals.current_time - widget->creation_time - widget->milliseconds_to_auto_close;

				if (faded_time > 0)
				{
					widget->alpha_modifier = 1.0f - (real)faded_time / (real)widget->auto_close_fade_time;
				}
			}
		}

		widget_instance_update_animation_parameters(widget, definition);

		if (widget->widget_type == _widget_type_spinner_list)
		{
			spinner_list_update(widget, definition);
		}
		else if (widget->widget_type == _widget_type_column_list)
		{
			column_list_update(widget, definition);
		}

		if (widget_can_process_event)
		{
			if (TEST_FLAG(definition->flags, _widget_dpad_up_down_tabs_thru_children_bit) && widget->focused_child && !widget_deleted)
			{
				if (event->type == _event_type_button && event->data.button.frames == 1)
				{
					switch (event->data.button.code)
					{
					case _gamepad_binary_button_dpad_up:
						widget_instance_tab_to_previous_valid_widget(widget);
						event_handled = TRUE;
						break;
					case _gamepad_binary_button_dpad_down:
						widget_instance_tab_to_next_valid_widget(widget);
						event_handled = TRUE;
						break;
					}
				}
				else if (event->type == _event_type_left_analog_stick)
				{
					switch (event->data.stick.y)
					{
					case SHORT_MIN:
						widget_instance_tab_to_next_valid_widget(widget);
						event_handled = TRUE;
						break;
					case SHORT_MAX:
						widget_instance_tab_to_previous_valid_widget(widget);
						event_handled = TRUE;
						break;
					}
				}
			}

			if (!event_handled && TEST_FLAG(definition->flags, _widget_dpad_left_right_tabs_thru_children_bit) && widget->focused_child && !widget_deleted)
			{
				if (event->type == _event_type_button && event->data.button.frames == 1)
				{
					switch (event->data.button.code)
					{
					case _gamepad_binary_button_dpad_left:
						widget_instance_tab_to_previous_valid_widget(widget);
						event_handled = TRUE;
						break;
					case _gamepad_binary_button_dpad_right:
						widget_instance_tab_to_next_valid_widget(widget);
						event_handled = TRUE;
						break;
					}
				}
				else if (event->type == _event_type_left_analog_stick)
				{
					switch (event->data.stick.x)
					{
					case SHORT_MIN:
						widget_instance_tab_to_previous_valid_widget(widget);
						event_handled = TRUE;
						break;
					case SHORT_MAX:
						widget_instance_tab_to_next_valid_widget(widget);
						event_handled = TRUE;
						break;
					}
				}
			}

			if (TEST_FLAG(definition->flags, _widget_dpad_up_down_tabs_thru_list_items_bit) && WIDGET_IS_LIST(widget) && !event_handled && !widget_deleted)
			{
				if (event->type == _event_type_button && event->data.button.frames == 1)
				{
					switch (event->data.button.code)
					{
					case _gamepad_binary_button_dpad_up:
						widget_event_function_list_widget_goto_previous_item(widget, event);
						event_handled = TRUE;
						break;
					case _gamepad_binary_button_dpad_down:
						widget_event_function_list_widget_goto_next_item(widget, event);
						event_handled = TRUE;
						break;
					}
				}
				else if (event->type == _event_type_left_analog_stick)
				{
					switch (event->data.stick.y)
					{
					case SHORT_MIN:
						widget_event_function_list_widget_goto_next_item(widget, event);
						event_handled = TRUE;
						break;
					case SHORT_MAX:
						widget_event_function_list_widget_goto_previous_item(widget, event);
						event_handled = TRUE;
						break;
					}
				}
			}

			if (TEST_FLAG(definition->flags, _widget_dpad_left_right_tabs_thru_list_items_bit) && WIDGET_IS_LIST(widget) && !event_handled && !widget_deleted)
			{
				if (event->type == _event_type_button && event->data.button.frames == 1)
				{
					switch (event->data.button.code)
					{
					case _gamepad_binary_button_dpad_left:
						widget_event_function_list_widget_goto_previous_item(widget, event);
						event_handled = TRUE;
						break;
					case _gamepad_binary_button_dpad_right:
						widget_event_function_list_widget_goto_next_item(widget, event);
						event_handled = TRUE;
						break;
					}
				}
				else if (event->type == _event_type_left_analog_stick)
				{
					switch (event->data.stick.x)
					{
					case SHORT_MIN:
						widget_event_function_list_widget_goto_previous_item(widget, event);
						event_handled = TRUE;
						break;
					case SHORT_MAX:
						widget_event_function_list_widget_goto_next_item(widget, event);
						event_handled = TRUE;
						break;
					}
				}
			}
		}
	}

dispatch_handlers:
	if (widget_can_process_event)
	{
		int i;

		for (i = 0; i < definition->event_handler_references.count && !widget_deleted; i++)
		{
			struct event_handler_reference *event_handler = TAG_BLOCK_ELEMENT(&definition->event_handler_references, struct event_handler_reference) + i;

			boolean dispatch = FALSE;

			switch (event->type)
			{
			case _event_type_button:
				dispatch = event_handler->event_type == event->data.button.code && event->data.button.frames == 1;
				break;
			case _event_type_right_analog_stick:
				switch (event_handler->event_type)
				{
				case _widget_event_right_analog_stick_up:
					dispatch = event->data.stick.y == SHORT_MAX;
					break;
				case _widget_event_right_analog_stick_down:
					dispatch = event->data.stick.y == SHORT_MIN;
					break;
				case _widget_event_right_analog_stick_left:
					dispatch = event->data.stick.x == SHORT_MIN;
					break;
				case _widget_event_right_analog_stick_right:
					dispatch = event->data.stick.x == SHORT_MAX;
					break;
				}
				break;
			case _event_type_left_analog_stick:
				switch (event_handler->event_type)
				{
				case _widget_event_left_analog_stick_up:
					dispatch = event->data.stick.y == SHORT_MAX;
					break;
				case _widget_event_left_analog_stick_down:
					dispatch = event->data.stick.y == SHORT_MIN;
					break;
				case _widget_event_left_analog_stick_left:
					dispatch = event->data.stick.x == SHORT_MIN;
					break;
				case _widget_event_left_analog_stick_right:
					dispatch = event->data.stick.x == SHORT_MAX;
					break;
				}
				break;
			}

			if (dispatch)
			{
				event_handled = TRUE;
				event_handler_dispatch(widget, definition, event, event_handler, &widget_deleted);
			}
		}
	}

	match_vwarn(THIS_FILE, 2395, !TEST_FLAG(definition->flags, _widget_pass_handled_events_to_all_children_bit) ||
		TEST_FLAG(definition->flags, _widget_pass_unhandled_events_to_focused_child_bit),
		"if the _widget_pass_handled_events_to_all_children_bit flag is checked, _widget_pass_unhandled_events_to_children_bit must also be checked for it to work");

	if ((TEST_FLAG(definition->flags, _widget_pass_handled_events_to_all_children_bit) || !event_handled) &&
		(TEST_FLAG(definition->flags, _widget_pass_unhandled_events_to_focused_child_bit) ||
			TEST_FLAG(definition->flags, _widget_pass_unhandled_events_to_all_children_bit)) &&
		!widget_deleted)
	{
		if (TEST_FLAG(definition->flags, _widget_pass_unhandled_events_to_all_children_bit))
		{
			struct widget_instance *child;

			for (child = widget->children; child; child = child->next)
			{
				if (event_controller_index_compatible_with_widget(event, child))
				{
					widget_instance_process_one_event_recursive(child, ui_widget_definition_get(child->ui_widget_tag_index), event);
				}
			}
		}
		else
		{
			struct widget_instance *child = widget->focused_child;

			if (child && event_controller_index_compatible_with_widget(event, child))
			{
				widget_instance_process_one_event_recursive(child, ui_widget_definition_get(child->ui_widget_tag_index), event);
			}
		}
	}

	if (widget_deleted == TRUE && TEST_FLAG(definition->flags, _widget_return_to_main_menu_if_no_history_bit))
	{
		int i;

		for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		{
			if (widget_globals.active_widgets[i])
			{
				break;
			}
		}
		if (i == MAXIMUM_GAMEPADS)
		{
			main_goto_main_menu();
		}
	}
}

struct widget_instance *ui_widget_load_by_name_or_tag(
	char *name,
	long tag_index,
	struct widget_instance *parent,
	short local_player_index,
	long topmost_tag_index,
	long focused_child_parent_tag_index,
	short focused_child_index)
{
	struct widget_instance *widget = NULL;
	short widget_stack = local_player_index == NONE ? 0 : local_player_index;

	match_assert(THIS_FILE, 284, widget_globals.initialized);
	match_assert(THIS_FILE, 285, (name != NULL) || (tag_index != NONE));
	match_assert(THIS_FILE, 379, (widget_stack>=0) && (widget_stack<MAXIMUM_GAMEPADS));

	if (tag_index == NONE)
	{
		tag_index = tag_loaded(UI_WIDGET_DEFINITION_TAG, name);
	}

	if (tag_index != NONE)
	{
		struct ui_widget_definition *definition = ui_widget_definition_get(tag_index);

		widget = pool_new_pointer(widget_memory_pool, sizeof(struct widget_instance) POOL_DEBUG_ARGUMENTS(395));
		if (widget)
		{
			if (!parent)
			{
				short previous_local_player_index;

				if (widget_globals.active_widgets[widget_stack])
				{
					previous_local_player_index = widget_globals.active_widgets[widget_stack]->local_player_index;
					ui_widget_delete(widget_globals.active_widgets[widget_stack]);
				}
				else
				{
					previous_local_player_index = NONE;
				}
				widget_globals.active_widgets[widget_stack] = widget;

				if (topmost_tag_index != NONE &&
					!TEST_FLAG(ui_widget_definition_get(topmost_tag_index)->flags, _widget_dont_push_history_bit))
				{
					struct widget_stack_node_data data;

					data.previous_widget_tag = topmost_tag_index;
					data.focused_child_parent_widget_tag = focused_child_parent_tag_index;
					data.focused_child_index = focused_child_index;
					data.local_player_index = previous_local_player_index;
					push_widget(&widget_globals.widget_stack[widget_stack], &data);
				}
			}

			if (local_player_index == NONE)
			{
				switch (definition->controller_index)
				{
				case 0:
					local_player_index = 0;
					break;
				case 1:
					local_player_index = 1;
					break;
				case 2:
					local_player_index = 2;
					break;
				case 3:
					local_player_index = 3;
					break;
				case 4:
					local_player_index = NONE;
					break;
				}
			}

			widget_instance_initialize(widget, parent, tag_index, local_player_index, widget_stack, definition);
		}
		else
		{
			error(_error_silent, "failed to create new widget; out of memory!");
		}
	}
	else
	{
		error(_error_silent, "ui_widget_definition tag '%s'/%d not loaded", name, tag_index);
	}

	return widget;
}

void network_game_reset_to_pregame_ui(
	void)
{
	ui_widgets_close_all();

	if (network_game_is_splitscreen_local())
	{
		if (network_game_is_quickstart_local())
		{
			if (!ui_widget_load_by_name_or_tag("ui\\shell\\main_menu\\multiplayer_type_select\\split_screen\\pregame\\splitscreen_pregame_wrapper_normal",
				NONE, NULL, NONE, NONE, NONE, NONE))
			{
				error(_error_silent, "failed to load pregame screen after quickstart match");
			}
		}
		else
		{
			if (!ui_widget_load_by_name_or_tag("ui\\shell\\main_menu\\multiplayer_type_select\\split_screen\\splitscreen_map_select_postgame_wrapper",
				NONE, NULL, NONE, NONE, NONE, NONE))
			{
				error(_error_silent, "failed to load map select postgame screen");
			}
		}
	}
	else if (global_network_game_server_get())
	{
		network_game_server_pause_countdown(global_network_game_server_get(), TRUE);
		if (!ui_widget_load_by_name_or_tag("ui\\shell\\main_menu\\multiplayer_type_select\\connected\\connected_map_select_postgame_wrapper",
			NONE, NULL, NONE, NONE, NONE, NONE))
		{
			error(_error_silent, "failed to load map select postgame screen");
		}
	}
	else
	{
		if (!ui_widget_load_by_name_or_tag("ui\\shell\\main_menu\\multiplayer_type_select\\connected\\pregame\\connected_pregame_screen",
			NONE, NULL, NONE, NONE, NONE, NONE))
		{
			error(_error_silent, "failed to load networked pregame status screen");
		}
	}
}

void display_error(
	short error_index,
	short local_player_index,
	boolean modal,
	boolean pause_game_time)
{
	short index;
	char const *name;
	struct widget_instance *widget;
	struct widget_instance *active_widget;
	rectangle2d *bounds;

	if (local_player_index != NONE)
	{
		for (index = local_player_get_next(NONE); index != NONE; index = local_player_get_next(index))
		{
			if (index == local_player_index)
			{
				break;
			}
		}
	}
	else
	{
		index = NONE;
	}

	if (index == NONE)
	{
		index = 0;
		local_player_index = NONE;
	}

	bounds = &widget_globals.window_bounds[index];
	if (bounds->y1 - bounds->y0 < 480)
	{
		if (bounds->x1 - bounds->x0 < 640)
		{
			name = modal ? "ui\\shell\\error\\error_modal_qtrscreen" : "ui\\shell\\error\\error_nonmodal_qtrscreen";
		}
		else
		{
			name = modal ? "ui\\shell\\error\\error_modal_halfscreen" : "ui\\shell\\error\\error_nonmodal_halfscreen";
		}
	}
	else
	{
		name = modal ? "ui\\shell\\error\\error_modal_fullscreen" : "ui\\shell\\error\\error_nonmodal_fullscreen";
	}

	active_widget = widget_globals.active_widgets[index];
	widget = ui_widget_load_by_name_or_tag((char *)name, NONE, NULL, local_player_index,
		active_widget ? active_widget->ui_widget_tag_index : NONE, NONE, NONE);
	if (widget)
	{
		struct widget_instance *child;

		match_vassert(THIS_FILE, 1395, widget->children && widget->children->children, "error screen widget tag not layed out as expected");
		child = widget->children->children;
		match_vassert(THIS_FILE, 1397, child->widget_type == _widget_type_text_box, "expected a text box widget in the error widget");

		text_box_widget_parameters(child)->string_list_index = PIN(error_index, 0, 24);
		if (!widget->pause_game_time && (widget->pause_game_time = pause_game_time) == TRUE)
		{
			if (!game_time_get_paused())
			{
				game_time_set_paused(TRUE);
				widget_globals.game_paused = TRUE;
			}
		}
	}
	else
	{
		error(_error_silent, "failed to display error message");
	}
}

void display_scenario_help(
	short string_index)
{
	match_assert(THIS_FILE, 1481, string_index>=0);

	if (global_scenario_index != NONE)
	{
		char name[256];
		char *help_screen;
		struct widget_instance *widget;
		short local_player_index;

		csstrncpy(name, tag_get_name(global_scenario_index), 255);
		name[255] = 0;
		strlwr(name);

		if (strstr(name, "a10"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_a10";
		}
		else if (strstr(name, "a30"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_a30";
		}
		else if (strstr(name, "a50"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_a50";
		}
		else if (strstr(name, "b30"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_b30";
		}
		else if (strstr(name, "b40"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_b40";
		}
		else if (strstr(name, "c10"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_c10";
		}
		else if (strstr(name, "c20"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_c20";
		}
		else if (strstr(name, "c40"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_c40";
		}
		else if (strstr(name, "d20"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_d20";
		}
		else if (strstr(name, "d40"))
		{
			help_screen = "ui\\shell\\solo_game\\player_help\\player_help_screen_d40";
		}
		else
		{
			error(_error_silent, "can't display scenario help; unknown scenario is active '%s'", name);
			return;
		}

		local_player_index = player_ui_get_single_player_local_player_controller(0);
		widget = ui_widget_load_by_name_or_tag(help_screen, NONE, NULL, local_player_index, NONE, NONE, NONE);
		if (widget)
		{
			struct widget_instance *child;

			for (child = widget->children; child; child = child->next)
			{
				if (child->widget_type == _widget_type_text_box)
				{
					break;
				}
			}
			match_vassert(THIS_FILE, 1511, child, "expected text box widget in player help screen");
			text_box_widget_parameters(child)->string_list_index = string_index;
		}
		else
		{
			error(_error_silent, "failed to load in-game help dialog");
		}
	}
	else
	{
		error(_error_silent, "can't display scenario help because no scenario is loaded");
	}
}

static boolean ui_check_for_pause_game(
	void)
{
	boolean result = FALSE;
	boolean multiplayer = network_game_is_active();

	if (game_in_progress() && game_connection() != 3 && !main_menu_is_active_flag)
	{
		short i;

		for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		{
			if (input_has_gamepad(i) && local_player_exists(i) &&
				input_get_gamepad_state(i)->button_frames[_gamepad_binary_button_start] == 1)
			{
				result = TRUE;

				if (multiplayer)
				{
					short player_index;

					for (player_index = local_player_get_next(NONE); player_index != NONE; player_index = local_player_get_next(player_index))
					{
						if (player_index == i)
						{
							break;
						}
					}

					if (player_index == i)
					{
						if (!ui_widgets_active_for_local_player(i))
						{
							rectangle2d *bounds = &widget_globals.window_bounds[i];
							char const *name;

							if (bounds->y1 - bounds->y0 > 240)
							{
								name = "ui\\shell\\multiplayer_game\\pause_game\\1p_pause_game";
							}
							else
							{
								name = bounds->x1 - bounds->x0 > 320
									? "ui\\shell\\multiplayer_game\\pause_game\\2p_pause_game"
									: "ui\\shell\\multiplayer_game\\pause_game\\4p_pause_game";
							}

							if (!ui_widget_load_by_name_or_tag((char *)name, NONE, NULL, i, NONE, NONE, NONE))
							{
								error(_error_silent, "failed to load multiplayer pause game window");
							}
						}
						else
						{
							ui_widgets_close_all_for_local_player(i);
						}
					}
				}
				else
				{
					switch (player_ui_get_single_player_local_player_from_controller(i))
					{
					case 0:
						if (!ui_widgets_active())
						{
							if (widget_globals.window_bounds[0].y1 - widget_globals.window_bounds[0].y0 > 240)
							{
								if (!ui_widget_load_by_name_or_tag("ui\\shell\\solo_game\\pause_game\\pause_game", NONE, NULL, i, NONE, NONE, NONE))
								{
									error(_error_silent, "failed to load full screen pause game window");
								}
							}
							else
							{
								if (!ui_widget_load_by_name_or_tag("ui\\shell\\solo_game\\pause_game\\pause_game_split_screen", NONE, NULL, i, NONE, NONE, NONE))
								{
									error(_error_silent, "failed to load split screen pause game window");
								}
							}
						}
						else
						{
							ui_widgets_close_all();
						}
						break;
					case 1:
						if (widget_globals.window_bounds[0].y1 - widget_globals.window_bounds[0].y0 <= 240)
						{
							if (!ui_widgets_active())
							{
								if (!ui_widget_load_by_name_or_tag("ui\\shell\\solo_game\\pause_game\\pause_game_split_screen", NONE, NULL, i, NONE, NONE, NONE))
								{
									error(_error_silent, "failed to load split screen pause game window");
								}
							}
							else
							{
								ui_widgets_close_all();
							}
						}
						break;
					default:
						error(_error_silent, "the ui seems to be confused... assuming you are playing full-screen single player?");
						if (!ui_widgets_active())
						{
							if (!ui_widget_load_by_name_or_tag("ui\\shell\\solo_game\\pause_game\\pause_game", NONE, NULL, i, NONE, NONE, NONE))
							{
								error(_error_silent, "failed to load full screen pause game window");
							}
						}
						else
						{
							ui_widgets_close_all();
						}
						break;
					}
				}
				break;
			}
		}
	}

	return result;
}

static struct widget_instance *ui_widget_launch_widget(
	struct widget_instance *widget,
	long new_widget_tag_index)
{
	struct ui_widget_definition *definition = ui_widget_definition_get(new_widget_tag_index);
	struct widget_instance *new_widget;
	short local_player_index;
	struct widget_instance *topmost_parent;
	long parent_tag_index;
	short child_index;

	if (TEST_FLAG(definition->flags, _widget_always_use_tag_controller_index_bit))
	{
		switch (definition->controller_index)
		{
		case 0:
			local_player_index = 0;
			break;
		case 1:
			local_player_index = 1;
			break;
		case 2:
			local_player_index = 2;
			break;
		case 3:
			local_player_index = 3;
			break;
		case 4:
			local_player_index = NONE;
			break;
		default:
			match_vassert(THIS_FILE, 4059, FALSE, "invalid widget controller index specified");
			break;
		}
	}
	else
	{
		switch (definition->controller_index)
		{
		case 0:
			local_player_index = 0;
			break;
		case 1:
			local_player_index = 1;
			break;
		case 2:
			local_player_index = 2;
			break;
		case 3:
			local_player_index = 3;
			break;
		case 4:
			local_player_index = widget->local_player_index;
			break;
		default:
			match_vassert(THIS_FILE, 4071, FALSE, "invalid widget controller index specified");
			break;
		}
	}

	topmost_parent = widget_instance_get_topmost_parent(widget);
	parent_tag_index = widget->parent ? widget->parent->ui_widget_tag_index : NONE;
	child_index = widget_instance_get_child_index_from_parent(widget);

	new_widget = ui_widget_load_by_name_or_tag(NULL, new_widget_tag_index, NULL, local_player_index,
		topmost_parent->ui_widget_tag_index, parent_tag_index, child_index);
	if (!new_widget)
	{
		error(_error_silent, "event handler failed to spawn widget");
	}

	return new_widget;
}

void process_ui_widgets(
	void)
{
	boolean widget_processed = FALSE;
	boolean ignore_events = FALSE;
	int i;

	match_assert(THIS_FILE, 464, widget_globals.initialized);

	if (virtual_keyboard_active())
	{
		virtual_keyboard_process();
		event_manager_flush();
		return;
	}
	if (attract_mode_should_start())
	{
		attract_mode_start();
		return;
	}
	if (widget_globals.deferred_error.error_index != NONE)
	{
		display_error(widget_globals.deferred_error.error_index, widget_globals.deferred_error.local_player_index,
			widget_globals.deferred_error.modal, widget_globals.deferred_error.pause_game_time);
		widget_globals.deferred_error.error_index = NONE;
		return;
	}

	widget_globals.current_time = system_milliseconds();

	if (game_in_progress())
	{
		ignore_events = ui_check_for_pause_game();
	}

	for (i = 0; i < MAXIMUM_GAMEPADS; i++)
	{
		struct widget_instance *widget = widget_globals.active_widgets[i];

		if (widget)
		{
			struct ui_widget_definition *definition = ui_widget_definition_get(widget->ui_widget_tag_index);
			struct event_record event = { 0 };
			short local_player_index = widget->local_player_index;

			if (get_next_event(&event, widget->local_player_index))
			{
				do
				{
					if (!ignore_events)
					{
						widget_instance_process_one_event_recursive(widget, definition, &event);
					}
					widget = widget_globals.active_widgets[i];
				}
				while (widget && get_next_event(&event, widget->local_player_index));
			}
			else if (!ignore_events)
			{
				event.controller_index = widget->local_player_index;
				widget_instance_process_one_event_recursive(widget, definition, &event);
			}

			widget_processed = TRUE;
			if (!widget_globals.active_widgets[i] && widget_globals.widget_stack[i])
			{
				struct widget_stack_node_data data;

				pop_widget(&widget_globals.widget_stack[i], &data);
				if (data.previous_widget_tag != NONE)
				{
					struct widget_instance *new_widget = ui_widget_load_by_name_or_tag(NULL, data.previous_widget_tag, NULL,
						local_player_index, NONE, NONE, NONE);

					if (new_widget)
					{
						widget_instance_set_focused_child_by_index(new_widget, data.focused_child_parent_widget_tag, data.focused_child_index);
					}
				}
			}
		}
	}

	if (widget_processed)
	{
		event_manager_flush();
	}
}

void main_screen_shell_load(
	void)
{
	static boolean first_time = TRUE;

	if (first_time == TRUE)
	{
		char *command_line = shell_get_command_line();

		if (!command_line || !strstr(command_line, "xdemo"))
		{
			if (!ui_widget_load_by_name_or_tag("ui\\shell\\main_menu\\bink_backdrop", NONE, NULL, NONE, NONE, NONE, NONE))
			{
				error(_error_silent, "failed to load main screen shell window");
			}
			bink_playback_start("d:\\bink\\intro.bik", 0x26);
			first_time = FALSE;
			if (bink_playback_active())
			{
				return;
			}
		}
	}

	ui_widgets_close_all();
	if (!ui_widget_load_by_name_or_tag("ui\\shell\\main_menu\\main_menu", NONE, NULL, NONE, NONE, NONE, NONE))
	{
		error(_error_silent, "failed to load main screen shell window");
	}
	if (!virtual_keyboard_initialize())
	{
		error(_error_silent, "failed to initialize the virtual keyboard");
	}
	attract_mode_reset_timer();
	if (widget_globals.main_menu_error_index != NONE)
	{
		display_error(widget_globals.main_menu_error_index, NONE, TRUE, TRUE);
		widget_globals.main_menu_error_index = NONE;
	}
}

