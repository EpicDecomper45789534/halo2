/*
VIRTUAL_KEYBOARD.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "input/input.h"
#include "interface/event_manager.h"
#include "interface/ui_widget.h"
#include "interface/ui_widget_group.h"
#include "interface/virtual_keyboard.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\virtual_keyboard.c"

enum
{
	NUMBER_OF_VIRTUAL_KEYBOARD_ROWS = 5,
	NUMBER_OF_VIRTUAL_KEYBOARD_COLUMNS = 11,

	NUMBER_OF_CONFIGURABLE_VIRTUAL_KEYS = 36,
	_virtual_key_done = NUMBER_OF_CONFIGURABLE_VIRTUAL_KEYS,
	_virtual_key_shift,
	_virtual_key_caps_lock,
	_virtual_key_symbols,
	_virtual_key_backspace,
	_virtual_key_cursor_left,
	_virtual_key_cursor_right,
	_virtual_key_space,
	NUMBER_OF_VIRTUAL_KEYS,

	MAXIMUM_VIRTUAL_KEYBOARD_EDIT_TEXT_FIELD_CHARACTERS = 32,
	FIRST_VIRTUAL_KEYBOARD_CAPTION_STRING_INDEX = 8,
	NUMBER_OF_VIRTUAL_KEYBOARD_STRINGS = 11,

	VIRTUAL_KEYBOARD_REPEAT_MILLISECONDS = 250,
	UNKNOWN_CHARACTER = 0x7f
};

enum
{
	_virtual_keyboard_event_left = 0,
	_virtual_keyboard_event_right,
	_virtual_keyboard_event_up,
	_virtual_keyboard_event_down,
	_virtual_keyboard_event_select,
	_virtual_keyboard_event_cancel
};

/* ---------- structures */

struct virtual_keyboard_globals
{
	boolean active;
	boolean shift_active;
	boolean caps_active;
	boolean symbols_active;
	struct virtual_keyboard *keyboard;
	short row;
	short column;
	word buffer_size;
	short last_event;
	short last_key;
	word number_of_event_repeats;
	word caption_index;
	boolean buffer_saved;
	boolean first_key_replaces_buffer;
	wchar_t *text_buffer;
	wchar_t *insertion_point;
	unsigned long time_of_last_event;
	long caret_bitmap_tag;
	wchar_t original_buffer[MAXIMUM_VIRTUAL_KEYBOARD_EDIT_TEXT_FIELD_CHARACTERS];
};

/* ---------- prototypes */

static boolean virtual_keyboard_tab_left(void);
static boolean virtual_keyboard_tab_right(void);
static boolean virtual_keyboard_tab_up(void);
static boolean virtual_keyboard_tab_down(void);
static boolean virtual_keyboard_cancel(void);
static word virtual_keyboard_get_character(word keycode);
static word virtual_keyboard_get_current_character(void);
static void virtual_keyboard_render_internal(void);
static long virtual_keyboard_free_space_in_text_buffer(void);
static void virtual_keyboard_backspace(void);
static boolean virtual_keyboard_select(void);
static void virtual_keyboard_process_internal(void);

/* ---------- globals */

static char const virtual_keyboard_layout[NUMBER_OF_VIRTUAL_KEYBOARD_ROWS][NUMBER_OF_VIRTUAL_KEYBOARD_COLUMNS] =
{
	{ 36, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 },
	{ 37, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19 },
	{ 38, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29 },
	{ 30, 30, 31, 32, 33, 34, 35, 40, 40, 40, 40 },
	{ 43, 43, 43, 43, 43, 43, 43, 41, 41, 42, 42 }
};

static rectangle2d virtual_key_bounds[NUMBER_OF_VIRTUAL_KEYS] =
{
	{ 158, 208, 190, 240 },
	{ 158, 240, 190, 272 },
	{ 158, 272, 190, 304 },
	{ 158, 304, 190, 336 },
	{ 158, 336, 190, 368 },
	{ 158, 368, 190, 400 },
	{ 158, 400, 190, 432 },
	{ 158, 432, 190, 464 },
	{ 158, 464, 190, 496 },
	{ 158, 496, 190, 528 },
	{ 190, 208, 222, 240 },
	{ 190, 240, 222, 272 },
	{ 190, 272, 222, 304 },
	{ 190, 304, 222, 336 },
	{ 190, 336, 222, 368 },
	{ 190, 368, 222, 400 },
	{ 190, 400, 222, 432 },
	{ 190, 432, 222, 464 },
	{ 190, 464, 222, 496 },
	{ 190, 496, 222, 528 },
	{ 222, 208, 254, 240 },
	{ 222, 240, 254, 272 },
	{ 222, 272, 254, 304 },
	{ 222, 304, 254, 336 },
	{ 222, 336, 254, 368 },
	{ 222, 368, 254, 400 },
	{ 222, 400, 254, 432 },
	{ 222, 432, 254, 464 },
	{ 222, 464, 254, 496 },
	{ 222, 496, 254, 528 },
	{ 254, 208, 286, 240 },
	{ 254, 240, 286, 272 },
	{ 254, 272, 286, 304 },
	{ 254, 304, 286, 336 },
	{ 254, 336, 286, 368 },
	{ 254, 368, 286, 400 },
	{ 158, 112, 190, 208 },
	{ 190, 112, 222, 208 },
	{ 222, 112, 254, 208 },
	{ 254, 112, 286, 208 },
	{ 254, 400, 286, 528 },
	{ 286, 400, 318, 464 },
	{ 286, 464, 318, 528 },
	{ 286, 208, 318, 400 }
};

static struct virtual_keyboard_globals virtual_keyboard_globals;
static unsigned long last_repeat_time;

/* ---------- public code */

boolean virtual_keyboard_initialize(
	void)
{
	long keyboard_index;

	virtual_keyboard_globals.active = FALSE;
	virtual_keyboard_globals.shift_active = FALSE;
	virtual_keyboard_globals.caps_active = FALSE;
	virtual_keyboard_globals.symbols_active = FALSE;

	keyboard_index = tag_loaded(VIRTUAL_KEYBOARD_DEFINITION_TAG, "ui\\english");

	if (keyboard_index != NONE)
	{
		virtual_keyboard_globals.keyboard = tag_get(VIRTUAL_KEYBOARD_DEFINITION_TAG, keyboard_index);
		match_assert(THIS_FILE, 364, virtual_keyboard_globals.keyboard);

		virtual_keyboard_globals.row = 0;
		virtual_keyboard_globals.column = 0;
		virtual_keyboard_globals.buffer_size = 0;
		virtual_keyboard_globals.last_event = NONE;
		virtual_keyboard_globals.last_key = NONE;
		virtual_keyboard_globals.number_of_event_repeats = 0;
		virtual_keyboard_globals.text_buffer = NULL;
		virtual_keyboard_globals.insertion_point = NULL;
		virtual_keyboard_globals.time_of_last_event = 0;
	}
	else
	{
		error(_error_silent, "failed to load virtual keyboard for '%s' language", "<unknown>");
	}

	virtual_keyboard_globals.caret_bitmap_tag = tag_loaded(BITMAP_GROUP_TAG, "ui\\shell\\bitmaps\\white");

	if (virtual_keyboard_globals.caret_bitmap_tag == NONE)
	{
		error(_error_silent, "failed to load virtual keyboard caret bitmap '%s'", "ui\\shell\\bitmaps\\white");
	}

	return virtual_keyboard_globals.keyboard != NULL;
}

void virtual_keyboard_dispose(
	void)
{
	virtual_keyboard_globals.active = FALSE;
	virtual_keyboard_globals.shift_active = FALSE;
	virtual_keyboard_globals.caps_active = FALSE;
	virtual_keyboard_globals.symbols_active = FALSE;
	virtual_keyboard_globals.keyboard = NULL;
	virtual_keyboard_globals.row = 0;
	virtual_keyboard_globals.column = 0;
	virtual_keyboard_globals.buffer_size = 0;
	virtual_keyboard_globals.last_event = NONE;
	virtual_keyboard_globals.last_key = NONE;
	virtual_keyboard_globals.number_of_event_repeats = 0;
	virtual_keyboard_globals.text_buffer = NULL;
	virtual_keyboard_globals.insertion_point = NULL;
	virtual_keyboard_globals.time_of_last_event = 0;

	event_manager_flush();
}

boolean virtual_keyboard_launch(
	wchar_t *text_buffer,
	unsigned short buffer_size,
	short caption_index)
{
	match_assert(THIS_FILE, 418, text_buffer && buffer_size && !(buffer_size&1) && !virtual_keyboard_globals.active);
	match_assert(THIS_FILE, 419, (caption_index>=FIRST_VIRTUAL_KEYBOARD_CAPTION_STRING_INDEX) && (caption_index<NUMBER_OF_VIRTUAL_KEYBOARD_STRINGS));

	if (!virtual_keyboard_globals.active && virtual_keyboard_globals.keyboard)
	{
		event_manager_flush();

		virtual_keyboard_globals.row = 0;
		virtual_keyboard_globals.column = 0;
		virtual_keyboard_globals.active = TRUE;
		virtual_keyboard_globals.text_buffer = text_buffer;
		virtual_keyboard_globals.insertion_point = text_buffer + ustrlen(text_buffer);
		virtual_keyboard_globals.buffer_size = buffer_size;

		if (buffer_size >= MAXIMUM_VIRTUAL_KEYBOARD_EDIT_TEXT_FIELD_CHARACTERS * sizeof(wchar_t))
		{
			virtual_keyboard_globals.buffer_size = MAXIMUM_VIRTUAL_KEYBOARD_EDIT_TEXT_FIELD_CHARACTERS * sizeof(wchar_t);
		}

		virtual_keyboard_globals.last_event = NONE;
		virtual_keyboard_globals.time_of_last_event = system_milliseconds();
		virtual_keyboard_globals.caption_index = caption_index;
		virtual_keyboard_globals.shift_active = FALSE;
		virtual_keyboard_globals.caps_active = FALSE;
		virtual_keyboard_globals.symbols_active = FALSE;
		virtual_keyboard_globals.first_key_replaces_buffer = TRUE;
		ustrncpy(virtual_keyboard_globals.original_buffer, text_buffer, MAXIMUM_VIRTUAL_KEYBOARD_EDIT_TEXT_FIELD_CHARACTERS);
		virtual_keyboard_globals.original_buffer[MAXIMUM_VIRTUAL_KEYBOARD_EDIT_TEXT_FIELD_CHARACTERS - 1] = 0;
		virtual_keyboard_globals.buffer_saved = FALSE;

		ui_play_audio_feedback_sound(2);

		return TRUE;
	}

	return FALSE;
}

boolean virtual_keyboard_active(
	void)
{
	return virtual_keyboard_globals.active;
}

boolean virtual_keyboard_last_exit_saved_text(
	void)
{
	return virtual_keyboard_globals.buffer_saved;
}

void virtual_keyboard_close(
	void)
{
	virtual_keyboard_cancel();
}

void virtual_keyboard_render(
	void)
{
	if (virtual_keyboard_globals.active)
	{
		virtual_keyboard_render_internal();
	}
}

void virtual_keyboard_process(
	void)
{
	if (virtual_keyboard_globals.active)
	{
		virtual_keyboard_process_internal();
	}
}

/* ---------- private code */

static boolean virtual_keyboard_tab_left(
	void)
{
	char key = virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column];

	do
	{
		if (--virtual_keyboard_globals.column < 0)
		{
			virtual_keyboard_globals.column = NUMBER_OF_VIRTUAL_KEYBOARD_COLUMNS - 1;
		}
	}
	while (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] == key);

	ui_play_audio_feedback_sound(1);

	return TRUE;
}

static boolean virtual_keyboard_tab_right(
	void)
{
	char key = virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column];

	do
	{
		if (++virtual_keyboard_globals.column == NUMBER_OF_VIRTUAL_KEYBOARD_COLUMNS)
		{
			virtual_keyboard_globals.column = 0;
		}
	}
	while (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] == key);

	ui_play_audio_feedback_sound(1);

	return TRUE;
}

static boolean virtual_keyboard_tab_up(
	void)
{
	char key = virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column];

	do
	{
		if (--virtual_keyboard_globals.row < 0)
		{
			virtual_keyboard_globals.row = NUMBER_OF_VIRTUAL_KEYBOARD_ROWS - 1;
		}
	}
	while (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] == key);

	ui_play_audio_feedback_sound(1);

	return TRUE;
}

static boolean virtual_keyboard_tab_down(
	void)
{
	char key = virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column];

	do
	{
		if (++virtual_keyboard_globals.row == NUMBER_OF_VIRTUAL_KEYBOARD_ROWS)
		{
			virtual_keyboard_globals.row = 0;
		}
	}
	while (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] == key);

	ui_play_audio_feedback_sound(1);

	return TRUE;
}

static boolean virtual_keyboard_cancel(
	void)
{
	virtual_keyboard_globals.active = FALSE;

	if (virtual_keyboard_globals.text_buffer)
	{
		ustrncpy(virtual_keyboard_globals.text_buffer, virtual_keyboard_globals.original_buffer, virtual_keyboard_globals.buffer_size / sizeof(wchar_t));
		virtual_keyboard_globals.text_buffer[virtual_keyboard_globals.buffer_size / sizeof(wchar_t) - 1] = 0;
	}

	virtual_keyboard_globals.text_buffer = NULL;
	virtual_keyboard_globals.original_buffer[0] = 0;
	virtual_keyboard_globals.buffer_saved = FALSE;
	ui_play_audio_feedback_sound(3);

	return TRUE;
}

static word virtual_keyboard_get_character(
	word keycode)
{
	struct virtual_key *key;
	word character;

	match_assert(THIS_FILE, 987, virtual_keyboard_globals.keyboard != NULL);
	match_assert(THIS_FILE, 988, keycode < NUMBER_OF_CONFIGURABLE_VIRTUAL_KEYS);

	key = (struct virtual_key *)virtual_keyboard_globals.keyboard->virtual_keys.address + keycode;

	if (virtual_keyboard_globals.shift_active)
	{
		if (virtual_keyboard_globals.caps_active)
		{
			character = key->shift_caps_character;
		}
		else if (virtual_keyboard_globals.symbols_active)
		{
			character = key->shift_symbols_character;
		}
		else
		{
			character = key->shift_character;
		}
	}
	else if (virtual_keyboard_globals.caps_active)
	{
		if (virtual_keyboard_globals.symbols_active)
		{
			character = key->caps_symbols_character;
		}
		else
		{
			character = key->caps_character;
		}
	}
	else if (virtual_keyboard_globals.symbols_active)
	{
		character = key->symbols_character;
	}
	else
	{
		character = key->lowercase_character;
	}

	if (!character)
	{
		character = UNKNOWN_CHARACTER;
	}

	return character;
}

static word virtual_keyboard_get_current_character(
	void)
{
	return virtual_keyboard_get_character(virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column]);
}

static void virtual_keyboard_render_internal(
	void)
{
	real_argb_color text_color = { 1.0f, 0.9f, 0.9f, 0.9f };
	real_argb_color caption_color = text_color;
	struct font_header *keyboard_font_header;
	rectangle2d bounds;
	struct bitmap_data *bitmap;
	struct virtual_key *keys;
	short key_index;

	match_assert(THIS_FILE, 1036, (virtual_keyboard_globals.keyboard != NULL) && (virtual_keyboard_globals.keyboard->font_tag.index != NONE));

	keyboard_font_header = tag_get(FONT_TAG, virtual_keyboard_globals.keyboard->font_tag.index);
	match_assert(THIS_FILE, 1038, keyboard_font_header);

	if (virtual_keyboard_globals.keyboard->background_bitmap_tag.index != NONE)
	{
		bounds.y0 = 0;
		bounds.x0 = 0;
		bounds.y1 = 480;
		bounds.x1 = 640;

		bitmap = bitmap_group_get_bitmap_from_sequence(virtual_keyboard_globals.keyboard->background_bitmap_tag.index, 0, 0);
		match_assert(THIS_FILE, 1046, bitmap);
		draw_bitmap_in_rect(bitmap, &bounds, &bounds, NULL, NONE, NULL, FALSE);
	}

	draw_string_set_draw_mode(virtual_keyboard_globals.keyboard->font_tag.index, NONE, 0, 0, &caption_color);

	if (virtual_keyboard_globals.keyboard->special_key_labels_string_list_tag.index != NONE)
	{
		bounds.y0 = 78;
		bounds.x0 = 114;
		bounds.y1 = 110;
		bounds.x1 = 640;

		rasterizer_draw_unicode_string(&bounds, &bounds, NULL, 0,
			unicode_string_list_get_string(virtual_keyboard_globals.keyboard->special_key_labels_string_list_tag.index, virtual_keyboard_globals.caption_index));
	}

	draw_string_set_draw_mode(virtual_keyboard_globals.keyboard->font_tag.index, NONE, 2, 0, &text_color);

	bounds.y0 = 118;
	bounds.x0 = 220;
	bounds.y1 = 143;
	bounds.x1 = 420;

	if (virtual_keyboard_globals.first_key_replaces_buffer == TRUE)
	{
		bitmap = bitmap_group_get_bitmap_from_sequence(virtual_keyboard_globals.caret_bitmap_tag, 0, 0);

		if (bitmap)
		{
			rectangle2d text_bounds;
			rectangle2d cursor_bounds;

			draw_unicode_string_compute_bounds(&bounds, virtual_keyboard_globals.text_buffer, &text_bounds, &cursor_bounds);
			text_bounds.x0 -= 2;
			text_bounds.x1 += 2;
			draw_bitmap_in_rect(bitmap, &text_bounds, &bounds, NULL, 0x7f7f7f7f, NULL, FALSE);
		}
	}

	rasterizer_draw_unicode_string(&bounds, &bounds, NULL, 0, virtual_keyboard_globals.text_buffer);

	if (!virtual_keyboard_globals.first_key_replaces_buffer
		&& virtual_keyboard_globals.caret_bitmap_tag != NONE
		&& ((system_milliseconds() / 1000) & 1))
	{
		short line_height = keyboard_font_header->descending_height + keyboard_font_header->ascending_height;
		short insertion_offset = 0;
		short text_width = 0;
		wchar_t *character_pointer = virtual_keyboard_globals.text_buffer;

		bitmap = bitmap_group_get_bitmap_from_sequence(virtual_keyboard_globals.caret_bitmap_tag, 0, 0);

		if (bitmap)
		{
			rectangle2d caret_bounds;

			for (; character_pointer; character_pointer++)
			{
				struct font_character *character = font_get_character_by_ascii_code(keyboard_font_header, *character_pointer);

				if (!character)
				{
					break;
				}

				if (character_pointer < virtual_keyboard_globals.insertion_point)
				{
					insertion_offset += character->character_width;
				}

				text_width += character->character_width;
			}

			caret_bounds.y0 = 120;
			caret_bounds.x0 = insertion_offset - (text_width >> 1) + 320;
			caret_bounds.y1 = line_height + 120;
			caret_bounds.x1 = caret_bounds.x0 + 1;

			draw_bitmap_in_rect(bitmap, &caret_bounds, NULL, NULL, NONE, NULL, FALSE);
		}
	}

	draw_string_set_draw_mode(virtual_keyboard_globals.keyboard->font_tag.index, NONE, 2, 0, &text_color);

	keys = (struct virtual_key *)virtual_keyboard_globals.keyboard->virtual_keys.address;

	{
		wchar_t character_string[24] = { 0 };

		for (key_index = 0; key_index < NUMBER_OF_CONFIGURABLE_VIRTUAL_KEYS; key_index++)
		{
			long bitmap_index;
			rectangle2d key_bounds;

			character_string[0] = virtual_keyboard_get_character(key_index);

			if (font_get_character_by_ascii_code(keyboard_font_header, character_string[0])
				|| font_get_character_by_ascii_code(keyboard_font_header, character_string[0] = UNKNOWN_CHARACTER))
			{
				key_bounds = virtual_key_bounds[key_index];
				key_bounds.x0 += 2;
				key_bounds.x1 += 2;
				key_bounds.y0 += 5;
				key_bounds.y1 += 5;
				rasterizer_draw_unicode_string(&key_bounds, NULL, NULL, 0, character_string);
			}

			if (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] == key_index)
			{
				if (virtual_keyboard_globals.last_event == _virtual_keyboard_event_select)
				{
					bitmap_index = keys[key_index].active_background_bitmap_tag.index;
				}
				else
				{
					bitmap_index = keys[key_index].selected_background_bitmap_tag.index;
				}
			}
			else
			{
				bitmap_index = keys[key_index].unselected_background_bitmap_tag.index;
			}

			if (bitmap_index != NONE)
			{
				bitmap = bitmap_group_get_bitmap_from_sequence(bitmap_index, 0, 0);

				if (bitmap)
				{
					draw_bitmap_in_rect(bitmap, &virtual_key_bounds[key_index], NULL, NULL, NONE, NULL, FALSE);
				}
			}
		}
	}

	if (virtual_keyboard_globals.keyboard->special_key_labels_string_list_tag.index != NONE)
	{
		for (; key_index < NUMBER_OF_VIRTUAL_KEYS; key_index++)
		{
			wchar_t *label = unicode_string_list_get_string(virtual_keyboard_globals.keyboard->special_key_labels_string_list_tag.index,
				key_index - NUMBER_OF_CONFIGURABLE_VIRTUAL_KEYS);
			long bitmap_index;

			bitmap = NULL;

			switch (key_index)
			{
			case _virtual_key_done:
			case _virtual_key_backspace:
			case _virtual_key_cursor_left:
			case _virtual_key_cursor_right:
			case _virtual_key_space:
				if (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] == key_index)
				{
					if (virtual_keyboard_globals.last_event == _virtual_keyboard_event_select)
					{
						bitmap_index = keys[key_index].active_background_bitmap_tag.index;
					}
					else
					{
						bitmap_index = keys[key_index].selected_background_bitmap_tag.index;
					}
				}
				else
				{
					bitmap_index = keys[key_index].unselected_background_bitmap_tag.index;
				}
				break;

			case _virtual_key_shift:
				if (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] == key_index)
				{
					if (virtual_keyboard_globals.last_event == _virtual_keyboard_event_select)
					{
						bitmap_index = keys[key_index].active_background_bitmap_tag.index;
					}
					else
					{
						bitmap_index = keys[key_index].selected_background_bitmap_tag.index;
					}
				}
				else if (virtual_keyboard_globals.shift_active)
				{
					bitmap_index = keys[key_index].sticky_background_bitmap_tag.index;
				}
				else
				{
					bitmap_index = keys[key_index].unselected_background_bitmap_tag.index;
				}
				break;

			case _virtual_key_caps_lock:
				if (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] == key_index)
				{
					if (virtual_keyboard_globals.last_event == _virtual_keyboard_event_select)
					{
						bitmap_index = keys[key_index].active_background_bitmap_tag.index;
					}
					else
					{
						bitmap_index = keys[key_index].selected_background_bitmap_tag.index;
					}
				}
				else if (virtual_keyboard_globals.caps_active)
				{
					bitmap_index = keys[key_index].sticky_background_bitmap_tag.index;
				}
				else
				{
					bitmap_index = keys[key_index].unselected_background_bitmap_tag.index;
				}
				break;

			default:
				match_vassert(THIS_FILE, 1408, !"what key is this?", NULL);
				break;
			}

			if (bitmap_index != NONE)
			{
				bitmap = bitmap_group_get_bitmap_from_sequence(bitmap_index, 0, 0);
			}

			if (label)
			{
				bounds = virtual_key_bounds[key_index];
				bounds.x0 += 2;
				bounds.x1 += 2;
				bounds.y0 += 5;
				bounds.y1 += 5;
				rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, label);
			}

			if (bitmap)
			{
				draw_bitmap_in_rect(bitmap, &virtual_key_bounds[key_index], &virtual_key_bounds[key_index], NULL, NONE, NULL, FALSE);
			}
		}
	}
}

static long virtual_keyboard_free_space_in_text_buffer(
	void)
{
	return virtual_keyboard_globals.buffer_size - (ustrlen(virtual_keyboard_globals.text_buffer) + 1) * sizeof(wchar_t);
}

static void virtual_keyboard_backspace(
	void)
{
	if (virtual_keyboard_globals.insertion_point > virtual_keyboard_globals.text_buffer)
	{
		long size = virtual_keyboard_globals.buffer_size - (long)virtual_keyboard_globals.insertion_point + (long)virtual_keyboard_globals.text_buffer;

		if (size >= 0)
		{
			csmemmove(virtual_keyboard_globals.insertion_point - 1, virtual_keyboard_globals.insertion_point, size);
			virtual_keyboard_globals.text_buffer[virtual_keyboard_globals.buffer_size / sizeof(wchar_t) - 1] = 0;
			virtual_keyboard_globals.insertion_point--;
		}
	}

	ui_play_audio_feedback_sound(1);
}

static boolean virtual_keyboard_select(
	void)
{
	switch (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column])
	{
	case _virtual_key_done:
		if (ustrcmp(virtual_keyboard_globals.original_buffer, virtual_keyboard_globals.text_buffer))
		{
			if (virtual_keyboard_globals.text_buffer[0])
			{
				if (saved_game_file_name_unique(virtual_keyboard_globals.text_buffer))
				{
					goto save_buffer;
				}

				display_error(27, NONE, TRUE, FALSE);
				virtual_keyboard_cancel();
			}
			else
			{
				display_error(29, NONE, TRUE, FALSE);
				virtual_keyboard_cancel();
			}
		}
		else
		{
save_buffer:
			virtual_keyboard_globals.buffer_saved = TRUE;
		}

		ui_play_audio_feedback_sound(3);
		virtual_keyboard_globals.active = FALSE;
		event_manager_flush();
		break;

	case _virtual_key_shift:
		ui_play_audio_feedback_sound(1);
		virtual_keyboard_globals.shift_active = !virtual_keyboard_globals.shift_active;
		break;

	case _virtual_key_caps_lock:
		ui_play_audio_feedback_sound(1);
		virtual_keyboard_globals.caps_active = !virtual_keyboard_globals.caps_active;
		break;

	case _virtual_key_symbols:
		ui_play_audio_feedback_sound(1);
		virtual_keyboard_globals.symbols_active = !virtual_keyboard_globals.symbols_active;
		break;

	case _virtual_key_backspace:
		if (virtual_keyboard_globals.first_key_replaces_buffer == TRUE)
		{
			match_assert(THIS_FILE, 854, virtual_keyboard_globals.buffer_size>0);
			csmemset(virtual_keyboard_globals.text_buffer, 0, virtual_keyboard_globals.buffer_size);
			virtual_keyboard_globals.insertion_point = virtual_keyboard_globals.text_buffer;
			virtual_keyboard_globals.first_key_replaces_buffer = FALSE;
		}
		else
		{
			virtual_keyboard_backspace();
		}
		break;

	case _virtual_key_cursor_left:
		if (virtual_keyboard_globals.insertion_point > virtual_keyboard_globals.text_buffer)
		{
			virtual_keyboard_globals.insertion_point--;
		}

		virtual_keyboard_globals.first_key_replaces_buffer = FALSE;
		ui_play_audio_feedback_sound(1);
		break;

	case _virtual_key_cursor_right:
		if (*virtual_keyboard_globals.insertion_point)
		{
			virtual_keyboard_globals.insertion_point++;
		}

		virtual_keyboard_globals.first_key_replaces_buffer = FALSE;
		ui_play_audio_feedback_sound(1);
		break;

	case _virtual_key_space:
		if (virtual_keyboard_globals.first_key_replaces_buffer == TRUE)
		{
			match_assert(THIS_FILE, 889, virtual_keyboard_globals.buffer_size>0);
			csmemset(virtual_keyboard_globals.text_buffer, 0, virtual_keyboard_globals.buffer_size);
			virtual_keyboard_globals.insertion_point = virtual_keyboard_globals.text_buffer;
			virtual_keyboard_globals.first_key_replaces_buffer = FALSE;
		}

		if (virtual_keyboard_free_space_in_text_buffer() >= (long)sizeof(wchar_t))
		{
			csmemmove(virtual_keyboard_globals.insertion_point + 1, virtual_keyboard_globals.insertion_point,
				virtual_keyboard_globals.buffer_size - (long)virtual_keyboard_globals.insertion_point + (long)virtual_keyboard_globals.text_buffer - sizeof(wchar_t));
			*virtual_keyboard_globals.insertion_point = L' ';
			virtual_keyboard_globals.insertion_point++;
			ui_play_audio_feedback_sound(2);
		}
		else
		{
			ui_play_audio_feedback_sound(4);
		}
		break;

	default:
		if (virtual_keyboard_globals.first_key_replaces_buffer == TRUE)
		{
			match_assert(THIS_FILE, 914, virtual_keyboard_globals.buffer_size>0);
			csmemset(virtual_keyboard_globals.text_buffer, 0, virtual_keyboard_globals.buffer_size);
			virtual_keyboard_globals.insertion_point = virtual_keyboard_globals.text_buffer;
			virtual_keyboard_globals.first_key_replaces_buffer = FALSE;
		}

		if (virtual_keyboard_free_space_in_text_buffer() >= (long)sizeof(wchar_t))
		{
			csmemmove(virtual_keyboard_globals.insertion_point + 1, virtual_keyboard_globals.insertion_point,
				virtual_keyboard_globals.buffer_size - (long)virtual_keyboard_globals.insertion_point + (long)virtual_keyboard_globals.text_buffer - sizeof(wchar_t));
			*virtual_keyboard_globals.insertion_point = virtual_keyboard_get_current_character();
			virtual_keyboard_globals.insertion_point++;

			if (!ustrcmp(virtual_keyboard_globals.text_buffer, L".fortune"))
			{
				unsigned long fortune_index = system_milliseconds() % 10;

				fortune_index = PIN(fortune_index, 0, 9);
				virtual_keyboard_globals.caption_index = (word)(fortune_index + 11);

				if (virtual_keyboard_globals.original_buffer[0])
				{
					ustrcpy(virtual_keyboard_globals.text_buffer, virtual_keyboard_globals.original_buffer);
					virtual_keyboard_globals.insertion_point = virtual_keyboard_globals.text_buffer + ustrlen(virtual_keyboard_globals.text_buffer);
				}
				else
				{
					csmemset(virtual_keyboard_globals.text_buffer, 0, virtual_keyboard_globals.buffer_size);
					virtual_keyboard_globals.insertion_point = virtual_keyboard_globals.text_buffer;
				}
			}

			ui_play_audio_feedback_sound(2);
		}
		else
		{
			ui_play_audio_feedback_sound(4);
		}
		break;
	}

	if (virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column] != _virtual_key_shift)
	{
		virtual_keyboard_globals.shift_active = FALSE;
	}

	return TRUE;
}

static void virtual_keyboard_process_internal(
	void)
{
	unsigned long time = system_milliseconds();
	struct event_record event;
	long action = NONE;
	boolean handled = FALSE;

	while (get_next_event(&event, NONE))
	{
		switch (event.type)
		{
		case _event_type_button:
			switch (event.data.button.code)
			{
			case _gamepad_analog_button_a:
				if (event.data.button.frames == 1)
				{
					action = _virtual_keyboard_event_select;
				}
				break;

			case _gamepad_analog_button_b:
			case _gamepad_binary_button_back:
				if (event.data.button.frames == 1)
				{
					action = _virtual_keyboard_event_cancel;
				}
				break;

			case _gamepad_binary_button_dpad_up:
				if (virtual_keyboard_globals.last_event != _virtual_keyboard_event_up
					|| time - last_repeat_time >= VIRTUAL_KEYBOARD_REPEAT_MILLISECONDS
					|| event.data.button.frames == 1)
				{
					action = _virtual_keyboard_event_up;
					last_repeat_time = time;
				}
				break;

			case _gamepad_binary_button_dpad_left:
				if (virtual_keyboard_globals.last_event != _virtual_keyboard_event_left
					|| time - last_repeat_time >= VIRTUAL_KEYBOARD_REPEAT_MILLISECONDS
					|| event.data.button.frames == 1)
				{
					action = _virtual_keyboard_event_left;
					last_repeat_time = time;
				}
				break;

			case _gamepad_binary_button_dpad_down:
				if (virtual_keyboard_globals.last_event != _virtual_keyboard_event_down
					|| time - last_repeat_time >= VIRTUAL_KEYBOARD_REPEAT_MILLISECONDS
					|| event.data.button.frames == 1)
				{
					action = _virtual_keyboard_event_down;
					last_repeat_time = time;
				}
				break;

			case _gamepad_binary_button_dpad_right:
				if (virtual_keyboard_globals.last_event != _virtual_keyboard_event_right
					|| time - last_repeat_time >= VIRTUAL_KEYBOARD_REPEAT_MILLISECONDS
					|| event.data.button.frames == 1)
				{
					action = _virtual_keyboard_event_right;
					last_repeat_time = time;
				}
				break;

			case _gamepad_binary_button_start:
				if (event.data.button.frames == 1)
				{
					virtual_keyboard_globals.row = 0;
					virtual_keyboard_globals.column = 0;
					action = _virtual_keyboard_event_select;
				}
				break;

			case _gamepad_analog_button_x:
				if (event.data.button.frames == 1)
				{
					if (virtual_keyboard_globals.first_key_replaces_buffer == event.data.button.frames)
					{
						match_assert(THIS_FILE, 635, virtual_keyboard_globals.buffer_size>0);
						csmemset(virtual_keyboard_globals.text_buffer, 0, virtual_keyboard_globals.buffer_size);
						virtual_keyboard_globals.insertion_point = virtual_keyboard_globals.text_buffer;
						virtual_keyboard_globals.first_key_replaces_buffer = FALSE;
						ui_play_audio_feedback_sound(1);
					}
					else
					{
						virtual_keyboard_backspace();
					}

					handled = TRUE;
				}
				break;

			case _gamepad_analog_button_left_trigger:
				if (event.data.button.frames == 1)
				{
					virtual_keyboard_globals.first_key_replaces_buffer = FALSE;

					if (virtual_keyboard_globals.insertion_point > virtual_keyboard_globals.text_buffer)
					{
						virtual_keyboard_globals.insertion_point--;
					}

					ui_play_audio_feedback_sound(1);
					handled = TRUE;
				}
				break;

			case _gamepad_analog_button_right_trigger:
				if (event.data.button.frames == 1)
				{
					virtual_keyboard_globals.first_key_replaces_buffer = FALSE;

					if (*virtual_keyboard_globals.insertion_point)
					{
						virtual_keyboard_globals.insertion_point++;
					}

					ui_play_audio_feedback_sound(1);
					handled = TRUE;
				}
				break;
			}
			break;

		case _event_type_left_analog_stick:
			if (event.data.stick.y == SHORT_MAX)
			{
				action = _virtual_keyboard_event_up;
			}
			else if (event.data.stick.y == SHORT_MIN)
			{
				action = _virtual_keyboard_event_down;
			}
			else if (event.data.stick.x == SHORT_MIN)
			{
				action = _virtual_keyboard_event_left;
			}
			else if (event.data.stick.x == SHORT_MAX)
			{
				action = _virtual_keyboard_event_right;
			}
			break;
		}
	}

	if (action != NONE)
	{
		virtual_keyboard_globals.last_key = virtual_keyboard_layout[virtual_keyboard_globals.row][virtual_keyboard_globals.column];

		switch (action)
		{
		case _virtual_keyboard_event_left:
			handled = virtual_keyboard_tab_left();
			break;

		case _virtual_keyboard_event_right:
			handled = virtual_keyboard_tab_right();
			break;

		case _virtual_keyboard_event_up:
			handled = virtual_keyboard_tab_up();
			break;

		case _virtual_keyboard_event_down:
			handled = virtual_keyboard_tab_down();
			break;

		case _virtual_keyboard_event_select:
			handled = virtual_keyboard_select();
			break;

		case _virtual_keyboard_event_cancel:
			handled = virtual_keyboard_cancel();
			break;
		}

		if (handled == TRUE)
		{
			virtual_keyboard_globals.time_of_last_event = time;
			virtual_keyboard_globals.last_event = (short)action;
		}
	}
}
