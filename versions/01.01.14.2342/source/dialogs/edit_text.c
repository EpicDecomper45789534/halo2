/*
EDIT_TEXT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "dialogs/edit_text.h"
#include "input/input.h"
#include "text/international_strings.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\dialogs\\edit_text.c"

/* ---------- macros */

#define valid_edit_text(edit) ((edit) && (edit)->buffer && (edit)->maximum_length > 0 && csstrlen((edit)->buffer) <= (unsigned int)(edit)->maximum_length)

/* ---------- prototypes */

static void edit_text_fix_selection(struct edit_text *edit);

/* ---------- public code */

void edit_text_new(
	struct edit_text *edit)
{
	match_assert(THIS_FILE, 25, valid_edit_text(edit));

	edit_text_selection_reset(edit);
}

void edit_text_handle_key(
	struct edit_text *edit,
	struct key_stroke const *key)
{
	match_assert(THIS_FILE, 35, valid_edit_text(edit));

	edit_text_fix_selection(edit);

	if (key->key_code == _key_backspace || key->key_code == _key_delete)
	{
		short selection_start;
		short selection_end;

		if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			csmemmove(&edit->buffer[selection_start], &edit->buffer[selection_end], csstrlen(&edit->buffer[selection_end]) + 1);
			edit->insertion_point_index = selection_start;
			edit->selection_start_index = NONE;
			align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
		}
		else if (key->key_code == _key_backspace && edit->insertion_point_index > 0)
		{
			short old_insertion_point_index = edit->insertion_point_index;

			get_previous_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
			csmemmove(&edit->buffer[edit->insertion_point_index], &edit->buffer[old_insertion_point_index], csstrlen(&edit->buffer[old_insertion_point_index]) + 1);
			align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
		}
		else if (key->key_code == _key_delete && edit->insertion_point_index < csstrlen(edit->buffer))
		{
			short deletion_point_index = edit->insertion_point_index;

			get_next_character((unsigned char *)edit->buffer, &deletion_point_index);
			csmemmove(&edit->buffer[edit->insertion_point_index], &edit->buffer[deletion_point_index], csstrlen(&edit->buffer[deletion_point_index]) + 1);
			align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
		}
	}
	else if (key->key_code == _key_left_arrow || key->key_code == _key_right_arrow)
	{
		short selection_start;
		short selection_end;

		if (!TEST_FLAG(key->modifier_flags, _key_modifier_shift_bit) && edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			if (key->key_code == _key_left_arrow)
			{
				edit->insertion_point_index = selection_start;
				edit->selection_start_index = NONE;
				align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
			}
			else
			{
				edit->insertion_point_index = selection_end;
				edit->selection_start_index = NONE;
				align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
			}
		}
		else
		{
			if (TEST_FLAG(key->modifier_flags, _key_modifier_shift_bit) && edit->selection_start_index == NONE)
			{
				edit->selection_start_index = edit->insertion_point_index;
			}

			if (key->key_code == _key_left_arrow && edit->insertion_point_index > 0)
			{
				get_previous_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
			}
			else if (key->key_code == _key_right_arrow && edit->insertion_point_index < csstrlen(edit->buffer))
			{
				get_next_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
			}

			if (edit->selection_start_index == edit->insertion_point_index)
			{
				edit->selection_start_index = NONE;
				align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
			}
		}
	}
	else if (key->ascii_code && (byte)key->ascii_code != UNSIGNED_CHAR_MAX)
	{
		short selection_start;
		short selection_end;

		if (edit_text_get_selection_indices(edit, &selection_start, &selection_end))
		{
			csmemmove(&edit->buffer[selection_start] + 1, &edit->buffer[selection_end], csstrlen(&edit->buffer[selection_end]) + 1);
			edit->insertion_point_index = selection_start;
			edit->selection_start_index = NONE;
			edit->buffer[edit->insertion_point_index] = key->ascii_code;
			edit->insertion_point_index++;
			align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
		}
		else if (csstrlen(edit->buffer) < edit->maximum_length)
		{
			csmemmove(&edit->buffer[edit->insertion_point_index] + 1, &edit->buffer[edit->insertion_point_index], csstrlen(&edit->buffer[edit->insertion_point_index]) + 1);
			edit->buffer[edit->insertion_point_index] = key->ascii_code;
			edit->insertion_point_index++;
			align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);
		}
	}
}

void edit_text_selection_reset(
	struct edit_text *edit)
{
	match_assert(THIS_FILE, 159, valid_edit_text(edit));

	edit_text_fix_selection(edit);
	edit->insertion_point_index = (short)csstrlen(edit->buffer);
	edit->selection_start_index = NONE;
}

boolean edit_text_get_selection_indices(
	struct edit_text *edit,
	short *start_index,
	short *end_index)
{
	boolean selection_valid = FALSE;

	match_assert(THIS_FILE, 174, valid_edit_text(edit));

	edit_text_fix_selection(edit);

	if (edit->selection_start_index != NONE)
	{
		*start_index = MIN(edit->selection_start_index, edit->insertion_point_index);
		*end_index = MAX(edit->selection_start_index, edit->insertion_point_index);
		selection_valid = TRUE;
	}

	return selection_valid;
}

/* ---------- private code */

static void edit_text_fix_selection(
	struct edit_text *edit)
{
	short length = (short)csstrlen(edit->buffer);

	edit->insertion_point_index = PIN(edit->insertion_point_index, 0, length);
	edit->selection_start_index = PIN(edit->selection_start_index, NONE, length);

	if (edit->insertion_point_index == edit->selection_start_index)
	{
		edit->selection_start_index = NONE;
	}

	align_to_character((unsigned char *)edit->buffer, &edit->insertion_point_index);

	if (edit->selection_start_index != NONE)
	{
		align_to_character((unsigned char *)edit->buffer, &edit->selection_start_index);
	}
}
