/*
HUD_MESSAGING.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "cseries/errors.h"
#include "cutscene/cinematics.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/input_abstraction.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_messaging.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/interface.h"
#include "interface/ui_widget.h"
#include "items/item_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "rasterizer/rasterizer_text.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\hud_messaging.c"

enum
{
	MAXIMUM_TEXT_MESSAGES = 4,
	MAXIMUM_MESSAGE_LENGTH = 63,
	HUD_CUSTOM_MESSAGE_LENGTH = 255,
	MAXIMUM_STATE_TEXT_PANELS = 8,
	NUMBER_OF_HUD_CUSTOM_ICONS = 8
};

/* icons named by a state message element */
enum
{
	_hud_icon_specific_button_end = 17,
	_hud_icon_remapped_button_start = 18,
	_hud_icon_accept = 28,
	_hud_icon_remapped_button_end = 31,
	_hud_icon_misc_start = 32,
	_hud_icon_left_stick = 16,
	_hud_icon_right_stick = 17
};

/* icon_hud_element_definition.flags */
enum
{
	_hud_icon_use_text_bit = 0,
	_hud_icon_use_color_bit,
	_hud_icon_absolute_width_bit
};

/* ---------- types */

struct hud_message
{
	long time;
	unsigned short msg[MAXIMUM_MESSAGE_LENGTH];
	boolean valid;
	byte magic_number;
	long item_definition_index;
	short quantity;
	char message_offset;
};

union state_info
{
	struct icon_hud_element_definition const *icon;
	struct
	{
		short string_index;
		boolean uses_scenario_names;
	} text;
};

struct hud_state_message
{
	unsigned short message_buffer[HUD_CUSTOM_MESSAGE_LENGTH + 1];
	union state_info unknown_200;
	union state_info info[MAXIMUM_STATE_TEXT_PANELS];
	struct hud_state_message_definition *state_message;
	boolean valid;
	byte is_text_flags;
	byte pad[2];
};

struct hud_messaging_datum
{
	struct hud_message messages[MAXIMUM_TEXT_MESSAGES];
	struct hud_state_message state_message;
	short first_message;
	boolean leave_first_line_blank;
	boolean custom_message;
};

struct hud_objective_message
{
	struct hud_state_message_definition *message;
	short uptime;
	short pad;
};

struct hud_timer_data_definition
{
	long reference_time;
	short ticks;
	short flash_cutoff;
	point2d position;
	short corner;
	boolean paused;
	boolean enabled;
};

struct hud_messaging_globals_definition
{
	struct hud_messaging_datum message_data[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	long flash_start_time;
	boolean use_flash;
	byte magic_number;
	byte pad[6];
	struct hud_state_message_definition *help_message;
	struct hud_objective_message objective;
	struct hud_timer_data_definition timer;
};

/* ---------- prototypes */

static struct hud_message *find_free_hud_message(struct hud_messaging_datum *datum, long item_definition_index, char message_offset);
static void render_state_text(rectangle2d *bounds, rectangle2d *cursor_bounds, unsigned short const *text, boolean custom);
static void render_state_bitmap(rectangle2d *bounds, rectangle2d *cursor_bounds, unsigned long color, struct icon_hud_element_definition const *icon);
static int __cdecl compare_messages(void const *lhs, void const *rhs);

/* ---------- globals */

long time_code_time = NONE;
long time_code_stop_time = NONE;

struct hud_messaging_parameters_definition *hud_msg_def;

static struct hud_messaging_globals_definition *hud_messaging_globals;

static long split_screen_offset = 17;

static char button_mappings[] =
{
	_button_action_reload,
	_button_throw_grenade,
	_button_fire,
	_button_flashlight,
	_button_jump,
	_button_melee_attack,
	_button_switch_weapon,
	_button_switch_grenade,
	_button_scope_zoom,
	_button_crouch,
	_button_jump,
	_button_switch_grenade,
	_hud_icon_left_stick,
	_hud_icon_right_stick
};

/* ---------- code */

static void render_state_text(rectangle2d *bounds, rectangle2d *cursor_bounds, unsigned short const *text, boolean custom)
{
	rectangle2d message_bounds;

	draw_string_set_indents(cursor_bounds->x0 - bounds->x0, 0);
	draw_unicode_string_compute_bounds(bounds, text, &message_bounds, cursor_bounds);
	cursor_bounds->x0 -= 3;
	message_bounds.x0 = bounds->x0;

	if (custom && game_engine_running())
	{
		draw_string_and_hack_in_icons(&message_bounds, NULL, NULL, 0, text, TRUE);
	}
	else
	{
		rasterizer_draw_unicode_string(&message_bounds, NULL, NULL, 0, text);
	}

	bounds->y0 = cursor_bounds->y0;

	return;
}

static __forceinline void render_state_string(rectangle2d *bounds, rectangle2d *cursor_bounds, unsigned short const *text)
{
	rectangle2d message_bounds;

	draw_string_set_indents(cursor_bounds->x0 - bounds->x0, 0);
	draw_unicode_string_compute_bounds(bounds, text, &message_bounds, cursor_bounds);
	cursor_bounds->x0 -= 3;
	message_bounds.x0 = bounds->x0;
	rasterizer_draw_unicode_string(&message_bounds, NULL, NULL, 0, text);
	bounds->y0 = cursor_bounds->y0;

	return;
}

static void render_state_bitmap(rectangle2d *bounds, rectangle2d *cursor_bounds, unsigned long color, struct icon_hud_element_definition const *icon)
{
	long icon_group_index = hud_globals->messaging.messaging_icons.index;
	struct bitmap_data const *bitmap = NULL;
	real_rectangle2d const *clip = NULL;
	short frame_index = (short)(icon->frame_rate ? game_time_get() / icon->frame_rate : 0);

	hud_retrieve_bitmap_and_bounding_rect(icon_group_index, icon->sequence_index, frame_index, &bitmap, &clip);

	if (bitmap && _texture_cache_bitmap_get_hardware_format((struct bitmap_data *)bitmap, FALSE, TRUE))
	{
		point2d corner;
		real scale = local_player_count() > 1 ? 0.75f : 1.0f;

		corner.x = (short)(icon->offset.x * scale + cursor_bounds->x0);
		corner.y = (short)(cursor_bounds->y1 - icon->offset.y * scale);
		hud_draw_bitmap_direct(
			bitmap,
			2,
			&corner,
			clip,
			scale,
			0.0f,
			TEST_FLAG(icon->flags, _hud_icon_use_color_bit) ? icon->color : color,
			FALSE);

		if (TEST_FLAG(icon->flags, _hud_icon_absolute_width_bit))
		{
			cursor_bounds->x0 = (short)(icon->width_offset * scale + corner.x);
		}
		else if (clip)
		{
			cursor_bounds->x0 = (short)(((clip->x1 - clip->x0) * bitmap->width + icon->width_offset) * scale + corner.x);
		}
		else
		{
			cursor_bounds->x0 = (short)((bitmap->width + icon->width_offset) * scale + corner.x);
		}
	}

	return;
}

void hud_messaging_initialize(void)
{
	hud_messaging_globals = game_state_malloc("hud messaging", NULL, sizeof(*hud_messaging_globals));

	return;
}

void hud_messaging_initialize_for_new_map(void)
{
	hud_msg_def = &hud_globals->messaging;
	csmemset(hud_messaging_globals, 0, sizeof(*hud_messaging_globals));

	return;
}

void hud_messaging_dispose_from_old_map(void)
{
	return;
}

void hud_messaging_dispose(void)
{
	return;
}

void scripted_hud_set_state_message(short message_index)
{
	struct scenario *scenario = global_scenario_get();

	if (hud_scripted_globals->show_hud_help_text && scenario->hud_messages.index != NONE)
	{
		struct hud_state_messages *messages = tag_get(HUD_STATE_MESSAGES_TAG, scenario->hud_messages.index);

		hud_messaging_globals->help_message = TAG_BLOCK_GET_ELEMENT(&messages->messages, message_index, struct hud_state_message_definition);
	}

	return;
}

void scripted_hud_set_flashing_state(boolean flash)
{
	if (flash && !hud_messaging_globals->use_flash)
	{
		hud_messaging_globals->flash_start_time = game_time_get();
	}

	hud_messaging_globals->use_flash = flash;

	return;
}

void scripted_hud_restart_flashing(void)
{
	if (hud_messaging_globals->use_flash)
	{
		hud_messaging_globals->flash_start_time = game_time_get();
	}
	else
	{
		error(_error_silent, "trying to restart help text flashing when flashing is disabled");
	}

	return;
}

void scripted_hud_set_objective(short message_index)
{
	struct scenario *scenario = global_scenario_get();

	if (scenario->hud_messages.index != NONE)
	{
		struct hud_state_messages *messages = tag_get(HUD_STATE_MESSAGES_TAG, scenario->hud_messages.index);
		struct hud_state_message_definition *message = TAG_BLOCK_GET_ELEMENT(&messages->messages, message_index, struct hud_state_message_definition);
		struct hud_state_message_element *element = TAG_BLOCK_GET_ELEMENT(&messages->elements, message->element_start_index, struct hud_state_message_element);

		if (message->element_count == 1 && element->type == _hud_message_type_text)
		{
			struct hud_color_definition *objective_color = &hud_globals->messaging.objective_color;

			hud_messaging_globals->objective.message = message;
			hud_messaging_globals->objective.uptime = objective_color->objective.up_ticks + objective_color->objective.fade_ticks;
		}
		else
		{
			error(_error_silent, "objective text MUST only be text, no icons");
		}
	}

	return;
}

void scripted_hud_set_timer_time(short minutes, short seconds)
{
	hud_messaging_globals->timer.ticks = (short)((SECONDS_PER_MINUTE * minutes + seconds) * TICKS_PER_SECOND);
	hud_messaging_globals->timer.paused = FALSE;
	hud_messaging_globals->timer.enabled = TRUE;
	hud_messaging_globals->timer.reference_time = game_time_get();
	hud_messaging_globals->timer.corner = (short)PIN(hud_messaging_globals->timer.corner, 0, 4);

	return;
}

void scripted_hud_set_timer_warning_cutoff(short minutes, short seconds)
{
	hud_messaging_globals->timer.flash_cutoff = (short)((SECONDS_PER_MINUTE * minutes + seconds) * TICKS_PER_SECOND);

	return;
}

void scripted_hud_set_timer_position(short x, short y, short corner)
{
	hud_messaging_globals->timer.position.x = x;
	hud_messaging_globals->timer.position.y = y;
	hud_messaging_globals->timer.corner = (short)PIN(corner, 0, 4);

	return;
}

void scripted_hud_show_timer(boolean enabled)
{
	hud_messaging_globals->timer.enabled = enabled;

	return;
}

void scripted_hud_pause_timer(boolean paused)
{
	struct hud_timer_data_definition *timer = &hud_messaging_globals->timer;

	timer->paused = paused;

	if (timer->ticks > 0)
	{
		if (paused)
		{
			timer->ticks += (short)timer->reference_time - (short)game_time_get();
		}
		else
		{
			timer->ticks += (short)game_time_get() - (short)timer->reference_time;
		}
	}

	return;
}

short scripted_hud_get_timer_ticks(void)
{
	struct hud_timer_data_definition *timer = &hud_messaging_globals->timer;
	short ticks = 0;

	if (timer->enabled)
	{
		ticks = (short)(timer->ticks == NONE ? NONE : (timer->paused ? timer->ticks : timer->ticks - (game_time_get() - timer->reference_time)));
	}

	return ticks;
}

void scripted_hud_time_code_show(boolean show)
{
	if (show)
	{
		time_code_time = game_time_get();
		time_code_stop_time = time_code_time;
	}
	else
	{
		time_code_time = NONE;
	}

	return;
}

void scripted_hud_time_code_start(boolean start)
{
	if (start)
	{
		time_code_time += game_time_get() - time_code_stop_time;
		time_code_stop_time = NONE;
	}
	else
	{
		time_code_stop_time = game_time_get();
	}

	return;
}

void scripted_hud_time_code_reset(void)
{
	time_code_time = game_time_get();

	if (time_code_stop_time != NONE)
	{
		time_code_stop_time = time_code_time;
	}

	return;
}

void hud_render_timer(void)
{
	struct hud_timer_data_definition *timer = &hud_messaging_globals->timer;

	if (timer->enabled)
	{
		struct hud_absolute_placement_definition absolute_placement = { timer->corner };
		struct number_hud_element_definition numbers;
		long current_time = game_time_get();
		short flags = 0;
		short x_offset = 0;
		short ticks_left = scripted_hud_get_timer_ticks();
		real scale = 2.0f;

		numbers.digits = 2;
		numbers.fractional_digits = 4;
		numbers.number_flags = 1;
		numbers.placement.offset = timer->position;
		numbers.placement.scale.i = 1.0f;
		numbers.placement.scale.j = 1.0f;

		{
			long hud_number_index = interface_get_tag_index(_interface_hud_digits);

			if (hud_number_index != NONE)
			{
				struct hud_number_definition *hud_number = tag_get(HUD_NUMBER_DEFINITION_TAG, hud_number_index);

				x_offset = (short)(hud_number->screen_width * scale);
			}
		}

		switch (timer->corner)
		{
		case 0:
		case 2:
			break;
		case 1:
		case 3:
			numbers.placement.offset.x += 5 * x_offset;
			x_offset = -x_offset;
			break;
		case 4:
			numbers.placement.offset.x -= 3 * x_offset;
			break;
		default:
			match_unreachable(THIS_FILE, 504);
			break;
		}

		if (ticks_left > 0)
		{
			numbers.colors = hud_globals->timer_definition.color;

			if (ticks_left <= timer->flash_cutoff)
			{
				flags = 1;

				if (timer->ticks > timer->flash_cutoff)
				{
					timer->ticks = timer->flash_cutoff;
					timer->reference_time = current_time + (timer->flash_cutoff - ticks_left);
				}
			}
		}
		else
		{
			timer->ticks = NONE;
			numbers.colors = hud_globals->timer_definition.time_up_color;
			flags = 1;

			if (timer->reference_time == NONE)
			{
				timer->reference_time = game_time_get();
			}
		}

		{
			short ticks_remaining = MAX(ticks_left, 0);
			real seconds_elapsed = ticks_remaining * SECONDS_PER_TICK;
			short minutes = (short)(seconds_elapsed / SECONDS_PER_MINUTE);

			hud_draw_numbers(render.local_player_index, &absolute_placement, &numbers, minutes, NONE, flags, timer->reference_time, scale);
			numbers.placement.offset.x += x_offset * 2.5;
			hud_draw_numbers(render.local_player_index, &absolute_placement, &numbers, (short)((ticks_remaining / TICKS_PER_SECOND) % SECONDS_PER_MINUTE), NONE, flags, timer->reference_time, scale);
			numbers.placement.offset.x += x_offset * 2.5;
			hud_draw_numbers(render.local_player_index, &absolute_placement, &numbers, (short)((ticks_remaining % TICKS_PER_MINUTE) * 100 / TICKS_PER_SECOND), NONE, flags, timer->reference_time, scale);
		}
	}

#ifdef DEBUG
	if (time_code_time != NONE)
	{
		sprintf(temporary, "%d", (time_code_stop_time != NONE ? time_code_stop_time : game_time_get()) - time_code_time);
		render_debug_string(TRUE, temporary);
	}
#endif

	return;
}

void hud_set_state_message(short local_player_index, short message_index)
{
	if (!hud_scripted_globals->show_hud_help_text && hud_globals->messaging.hud_messages.index != NONE)
	{
		struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[local_player_index];

		if (message_index != NONE)
		{
			struct hud_state_messages *messages = tag_get(HUD_STATE_MESSAGES_TAG, hud_globals->messaging.hud_messages.index);

			if (message_index < messages->messages.count)
			{
				datum->state_message.state_message = TAG_BLOCK_GET_ELEMENT(&messages->messages, message_index, struct hud_state_message_definition);
				datum->state_message.is_text_flags = 0;
			}
			else
			{
				message_index = NONE;
			}
		}

		datum->state_message.valid = message_index != NONE;
	}

	return;
}

void hud_set_state_message_icon(short local_player_index, short custom_icon_index, struct icon_hud_element_definition const *icon)
{
	struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[local_player_index];

	if (datum->state_message.valid && !hud_scripted_globals->show_hud_help_text && datum->state_message.state_message)
	{
		datum->state_message.info[custom_icon_index].icon = icon;
		SET_FLAG(datum->state_message.is_text_flags, custom_icon_index, FALSE);
	}

	return;
}

void hud_set_state_message_text(short local_player_index, short custom_icon_index, short icon_string_index, boolean uses_scenario_names)
{
	struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[local_player_index];

	if (datum->state_message.valid && !hud_scripted_globals->show_hud_help_text && datum->state_message.state_message)
	{
		datum->state_message.info[custom_icon_index].text.string_index = icon_string_index;
		datum->state_message.info[custom_icon_index].text.uses_scenario_names = uses_scenario_names;
		SET_FLAG(datum->state_message.is_text_flags, custom_icon_index, TRUE);
	}

	return;
}

void hud_enable_custom_state_message(short local_player_index, boolean enabled)
{
	struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[local_player_index];

	datum->leave_first_line_blank |= datum->state_message.valid != enabled;
	datum->state_message.valid = enabled;
	datum->state_message.state_message = NULL;

	if (enabled)
	{
		datum->state_message.state_message = NULL;
		ustrncpy(datum->state_message.message_buffer, L"", HUD_CUSTOM_MESSAGE_LENGTH);
	}

	datum->custom_message = enabled;

	return;
}

void hud_set_state_text(short local_player_index, unsigned short const *message)
{
	struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[local_player_index];

	ustrncpy(datum->state_message.message_buffer, message, HUD_CUSTOM_MESSAGE_LENGTH);
	datum->state_message.message_buffer[HUD_CUSTOM_MESSAGE_LENGTH] = 0;

	return;
}

unsigned short *hud_messaging_get_objective(void)
{
	unsigned short *result = NULL;

	if (hud_messaging_globals->objective.message)
	{
		struct hud_state_messages *messages = tag_get(HUD_STATE_MESSAGES_TAG, global_scenario_get()->hud_messages.index);
		struct hud_state_message_definition *message = hud_messaging_globals->objective.message;
		struct hud_state_message_element *element = TAG_BLOCK_GET_ELEMENT(&messages->elements, message->element_start_index, struct hud_state_message_element);

		match_assert(THIS_FILE, 673, message->element_count==1);
		match_assert(THIS_FILE, 674, element->type==_hud_message_type_text);
		result = TAG_DATA_GET_POINTER(&messages->text_data, message->text_start_index * sizeof(unsigned short), element->data * sizeof(unsigned short), unsigned short);
	}

	return result;
}

static struct hud_message *find_free_hud_message(struct hud_messaging_datum *datum, long item_definition_index, char message_offset)
{
	short message_index;
	struct hud_message *result = NULL;
	long oldest_time = LONG_MAX;
	short oldest_message_index = 0;

	for (message_index = 0; message_index < NUMBEROF(datum->messages); message_index++)
	{
		struct hud_message *message = &datum->messages[message_index];

		if ((item_definition_index != NONE && item_definition_index == message->item_definition_index && message_offset == message->message_offset) || !message->valid)
		{
			result = message;

			if (item_definition_index == NONE || item_definition_index == message->item_definition_index)
			{
				break;
			}
		}
		else if (oldest_time > message->time)
		{
			oldest_time = message->time;
			oldest_message_index = message_index;
		}
	}

	if (!result)
	{
		result = &datum->messages[oldest_message_index];
	}

	return result;
}

static int __cdecl compare_messages(void const *lhs, void const *rhs)
{
	struct hud_message const *a = lhs;
	struct hud_message const *b = rhs;
	int result = b->time - a->time;

	if (!result)
	{
		result = b->item_definition_index - a->item_definition_index;

		if (!result)
		{
			result = b->magic_number - a->magic_number;
		}
	}

	return result;
}

void scripted_hud_messages_clear(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[local_player_index];
		short message_index;

		for (message_index = 0; message_index < MAXIMUM_TEXT_MESSAGES; message_index++)
		{
			datum->messages[message_index].valid = FALSE;
		}
	}

	return;
}

long hud_get_font_index(void)
{
	if (local_player_count() > 1 && hud_msg_def->multi_player_font.index != NONE)
	{
		return hud_msg_def->multi_player_font.index;
	}

	return hud_msg_def->single_player_font.index;
}

real_argb_color hud_get_text_color(void)
{
	return hud_msg_def->state_color;
}

void hud_messaging_globals_update(void)
{
	hud_messaging_globals->magic_number = 0;

	return;
}

void hud_print_message(short local_player_index, unsigned short const *text)
{
	if (local_player_index != NONE)
	{
		struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[local_player_index];
		struct hud_message *message = find_free_hud_message(datum, NONE, 0);

		ustrncpy(message->msg, text, MAXIMUM_MESSAGE_LENGTH);
		message->item_definition_index = NONE;
		message->time = game_time_get();
		message->valid = TRUE;
		message->magic_number = hud_messaging_globals->magic_number++;
		datum->leave_first_line_blank = FALSE;
	}

	return;
}

void hud_add_item_message(short local_player_index, long item_definition_index, short quantity, char message_offset)
{
	if (local_player_index != NONE)
	{
		struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[local_player_index];
		struct hud_message *message = find_free_hud_message(datum, item_definition_index, message_offset);

		if (!message->valid)
		{
			message->quantity = 0;
		}

		message->quantity += quantity;
		message->item_definition_index = item_definition_index;
		message->message_offset = message_offset;
		message->time = game_time_get();
		message->valid = TRUE;
		message->magic_number = hud_messaging_globals->magic_number++;
		datum->leave_first_line_blank = FALSE;
	}

	return;
}

void hud_broadcast_team_message(long victim_player_index, unsigned short const *message)
{
	if (game_engine_running())
	{
		short local_player_index;

		for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
		{
			long player_index = local_player_get_player_index(local_player_index);

			if (player_index != NONE)
			{
				if (player_get(player_index)->team_index == player_get(victim_player_index)->team_index)
				{
					hud_print_message(local_player_index, message);
				}
			}
		}
	}

	return;
}

void hud_messaging_update(short local_player_index)
{
	if (!cinematic_in_progress() && local_player_index != NONE && game_engine_hud_draw_messages(local_player_get_player_index(local_player_index)))
	{
		long font_index = hud_get_font_index();
		boolean split_screen = local_player_count() > 1;
		point2d upper_left;
		short y;
		short line_height;

		hud_calculate_point(local_player_index, &hud_msg_def->absolute_placement, &hud_msg_def->placement, NULL, local_player_count() > 1, 0.0f, &upper_left);
		y = upper_left.y;

		{
			struct font_header *font = tag_get(FONT_TAG, font_index);

			line_height = font->ascending_height + font->leading_height;

			if (split_screen)
			{
				y -= split_screen_offset;
			}
			else
			{
				line_height += font->descending_height;
			}
		}

		{
			struct hud_messaging_datum *datum = &hud_messaging_globals->message_data[render.local_player_index];
			short line_max = (short)(MAXIMUM_TEXT_MESSAGES - (local_player_count() > 1 ? 1 : 0));
			boolean show_objective = hud_messaging_globals->objective.message && hud_messaging_globals->objective.uptime;
			boolean show_help = hud_scripted_globals->show_hud_help_text && hud_messaging_globals->help_message;
			boolean show_state_message = datum->state_message.valid && (datum->state_message.state_message || datum->state_message.message_buffer[0]);
			short line_index;

			if (show_objective || show_help || show_state_message)
			{
				struct hud_state_message *state = &datum->state_message;
				struct gamepad_input_preferences input_preferences;
				real_argb_color text_color;
				unsigned long color;
				rectangle2d bounds;
				rectangle2d cursor_bounds;

				input_abstraction_get_local_player_preferences(local_player_index, &input_preferences);

				if (show_objective)
				{
					struct hud_color_definition *objective_color = &hud_globals->messaging.objective_color;

					pixel32_to_real_argb_color(
						get_flash_color(objective_color, game_time_get() + (hud_messaging_globals->objective.uptime - objective_color->objective.up_ticks - objective_color->objective.fade_ticks)),
						&text_color);
					text_color.alpha *= MIN((real)hud_messaging_globals->objective.uptime / objective_color->objective.fade_ticks, 1.0f);
					color = real_argb_color_to_pixel32(&text_color);
				}
				else if (show_help)
				{
					if (hud_messaging_globals->use_flash)
					{
						color = get_flash_color(&hud_globals->messaging.color, hud_messaging_globals->flash_start_time);
					}
					else if (!TEST_FLAG(hud_globals->messaging.color.flash_flags, 0))
					{
						color = hud_globals->messaging.color.color;
					}
					else
					{
						color = hud_globals->messaging.color.flash_color;
					}

					pixel32_to_real_argb_color(color, &text_color);
				}
				else
				{
					text_color = hud_msg_def->state_color;
					color = real_argb_color_to_pixel32(&text_color);
				}

				bounds.x1 = render.camera.window_bounds.x1 - render.camera.viewport_bounds.x0;
				bounds.x0 = upper_left.x;
				bounds.y0 = y;
				bounds.y1 = y + (hud_scripted_globals->show_hud_help_text ? 5 * line_height : line_height);
				cursor_bounds = bounds;
				draw_string_set_draw_mode(font_index, NONE, 0, 0, &text_color);

				if (show_objective || show_help || datum->state_message.state_message)
				{
					struct hud_state_messages *message_group;
					struct hud_state_message_definition *message;
					unsigned short text_offset;
					short index;

					if (show_objective)
					{
						match_assert(THIS_FILE, 1054, hud_messaging_globals->objective.message && hud_messaging_globals->objective.uptime);
						hud_messaging_globals->objective.uptime = (short)MAX(hud_messaging_globals->objective.uptime - game_time_get_elapsed(), 0);
						message_group = tag_get(HUD_STATE_MESSAGES_TAG, global_scenario_get()->hud_messages.index);
						message = hud_messaging_globals->objective.message;
					}
					else if (show_help)
					{
						message_group = tag_get(HUD_STATE_MESSAGES_TAG, global_scenario_get()->hud_messages.index);
						message = hud_messaging_globals->help_message;
					}
					else
					{
						match_assert(THIS_FILE, 1066, show_state_message);
						message_group = tag_get(HUD_STATE_MESSAGES_TAG, hud_globals->messaging.hud_messages.index);
						message = datum->state_message.state_message;
					}

					text_offset = message->text_start_index;

					for (index = 0; index < message->element_count; index++)
					{
						struct hud_state_message_element *element = TAG_BLOCK_GET_ELEMENT(&message_group->elements, message->element_start_index + index, struct hud_state_message_element);

						switch (element->type)
						{
						case _hud_message_type_text:
							render_state_string(&bounds, &cursor_bounds,
								TAG_DATA_GET_POINTER(&message_group->text_data, text_offset * sizeof(unsigned short), element->data * sizeof(unsigned short), unsigned short));
							text_offset += element->data;
							break;
						case _hud_message_type_icon:
							{
								short icon_index = NONE;

								if (element->data > _hud_icon_specific_button_end)
								{
									if (element->data <= _hud_icon_remapped_button_end)
									{
										if (element->data <= _hud_icon_accept)
										{
											icon_index = input_preferences.control_to_gamepad_button_mapping[button_mappings[element->data - _hud_icon_remapped_button_start]];
										}
										else
										{
											icon_index = button_mappings[element->data - _hud_icon_remapped_button_start];
										}
									}
									else if (!hud_scripted_globals->show_hud_help_text)
									{
										short custom_index = element->data - _hud_icon_misc_start;

										match_assert(THIS_FILE, 1109, custom_index<NUMBER_OF_HUD_CUSTOM_ICONS);

										if (TEST_FLAG(state->is_text_flags, custom_index))
										{
											unsigned short const *string;

											icon_index = state->info[custom_index].text.string_index;

											if (icon_index != NONE)
											{
												if (state->info[custom_index].text.uses_scenario_names)
												{
													match_assert(THIS_FILE, 1118, global_scenario_get()->custom_object_names.index!=NONE);
													string = unicode_string_list_get_string(global_scenario_get()->custom_object_names.index, icon_index);
												}
												else
												{
													string = unicode_string_list_get_string(hud_globals->messaging.alternate_icon_text.index, icon_index);
												}
											}
											else
											{
												string = L"<unknown>";
											}

											render_state_text(&bounds, &cursor_bounds, string, FALSE);
										}
										else if (state->info[custom_index].icon)
										{
											render_state_bitmap(&bounds, &cursor_bounds, color, state->info[custom_index].icon);
										}
										else
										{
											error(_error_silent, "help message using old code. get latest code and tags.");
										}

										break;
									}
									else
									{
										error(_error_silent, "help text cannot use custom icons");
									}
								}
								else
								{
									icon_index = element->data;
								}

								if (icon_index < hud_globals->messaging.button_icons.count)
								{
									struct icon_hud_element_definition *icon;

									icon_index = remap_sticks_for_local_player(icon_index, local_player_index);
									icon = TAG_BLOCK_GET_ELEMENT(&hud_globals->messaging.button_icons, icon_index, struct icon_hud_element_definition);

									if (TEST_FLAG(icon->flags, _hud_icon_use_text_bit))
									{
										if (TEST_FLAG(icon->flags, _hud_icon_use_color_bit))
										{
											real_argb_color custom_color;

											pixel32_to_real_argb_color(color, &custom_color);
											draw_string_set_draw_mode(font_index, NONE, 0, 0, &custom_color);
										}

										render_state_string(&bounds, &cursor_bounds, unicode_string_list_get_string(hud_globals->messaging.alternate_icon_text.index, (unsigned short)icon->text_index));
										draw_string_set_draw_mode(font_index, NONE, 0, 0, &text_color);
									}
									else
									{
										render_state_bitmap(&bounds, &cursor_bounds, color, icon);
									}
								}
								else
								{
									render_state_string(&bounds, &cursor_bounds, L"<no button icon>");
								}
							}
							break;
						default:
							match_unreachable(THIS_FILE, 1189);
							break;
						}
					}
				}
				else if (datum->state_message.message_buffer[0])
				{
					render_state_text(&bounds, &cursor_bounds, datum->state_message.message_buffer, TRUE);
				}

				draw_string_set_indents(0, 0);
				y = cursor_bounds.y1;
			}

			if (!show_objective && !show_help && (datum->state_message.valid || datum->leave_first_line_blank))
			{
				if (split_screen)
				{
					y = (short)(upper_left.y - split_screen_offset + line_height * hud_msg_def->spacing);
				}
				else
				{
					y = (short)(line_height * hud_msg_def->spacing + upper_left.y);
				}

				line_max--;
			}

			qsort(datum->messages, NUMBEROF(datum->messages), sizeof(datum->messages[0]), compare_messages);

			for (line_index = 0; line_index < line_max; line_index++)
			{
				struct hud_message *message = &datum->messages[line_index];

				if (message->valid)
				{
					long current_time = game_time_get();
					real_argb_color color = hud_msg_def->text_color;
					rectangle2d bounds;

					if ((real)(current_time - message->time) > hud_msg_def->up_time * TICKS_PER_SECOND)
					{
						real linear_alpha = 1.0f - ((current_time - message->time) - hud_msg_def->up_time * TICKS_PER_SECOND) / (hud_msg_def->fade_time * TICKS_PER_SECOND);

						color.alpha *= (real)pow(PIN(linear_alpha, 0.0f, 1.0f), 1.9f);
					}

					bounds = render.camera.window_bounds;
					bounds.x1 = render.camera.window_bounds.x1 - render.camera.viewport_bounds.x0;
					bounds.x0 = upper_left.x;
					bounds.y1 = y + line_height;
					bounds.y0 = y;
					y = (short)(line_height * hud_msg_def->spacing + y);
					draw_string_set_draw_mode(font_index, NONE, 0, 0, &color);

					if (message->item_definition_index != NONE)
					{
						char offset = (char)(message->message_offset == NONE ? message->quantity > 1 : message->message_offset);
						struct item_definition *definition = item_definition_get(message->item_definition_index);
						unsigned short *string = hud_get_item_string((short)(definition->item.hud_message_index + offset));

						if ((message->message_offset == NONE && offset) || message->quantity)
						{
							short value_scale = (short)MAX(definition->item.hud_message_value_scale, 1);
							unsigned short buffer[256];

							usprintf(buffer, string, message->quantity / value_scale);
							rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, buffer);
						}
						else
						{
							rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, string);
						}
					}
					else
					{
						rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, message->msg);
					}

					message->valid = (real)(current_time - message->time) < (hud_msg_def->up_time + hud_msg_def->fade_time) * TICKS_PER_SECOND;

					if (!message->valid)
					{
						message->time = NONE;
					}
				}
				else
				{
					break;
				}
			}
		}
	}

	return;
}
