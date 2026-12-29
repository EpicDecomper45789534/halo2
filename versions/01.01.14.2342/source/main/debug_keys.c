/*
DEBUG_KEYS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "input/input.h"
#include "ai/ai_debug.h"
#include "main/debug_keys.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\main\\debug_keys.c"

enum
{
	_debug_key_no_modifier = 0,
	_debug_key_shift,
	_debug_key_ctrl,
	_debug_key_shift_ctrl,
	NUMBER_OF_DEBUG_KEY_MODIFIERS
};

/* ---------- types */

typedef void (*debug_keypress_function)(boolean key_is_down);

struct debug_key
{
	char const *name;
	short key_code;
	short modifier;
	debug_keypress_function function;
	boolean toggle_variable;
	boolean *variable;
};

/* ---------- prototypes */

void ai_debug_change_selected_encounter(boolean next);
void ai_debug_change_selected_actor(boolean next);
void ai_profile_change_render_spray(void);
void ai_scripting_erase_all(void);

static void debug_key_select_this_actor(boolean key_is_down);
static void debug_key_select_next_encounter(boolean key_is_down);
static void debug_key_select_prev_encounter(boolean key_is_down);
static void debug_key_select_next_actor(boolean key_is_down);
static void debug_key_select_prev_actor(boolean key_is_down);
static void debug_key_render_spray(boolean key_is_down);
static void debug_key_profile_reset(boolean key_is_down);
static void debug_key_erase_all_actors(boolean key_is_down);
static void debug_key_play_animation(boolean key_is_down);

/* ---------- globals */

struct debug_key global_debug_key_list[] =
{
	{ "Select This Actor", _key_f1, _debug_key_no_modifier, debug_key_select_this_actor, FALSE, NULL },
	{ "Select Prev Encounter", _key_f2, _debug_key_no_modifier, debug_key_select_prev_encounter, FALSE, NULL },
	{ "Select Next Encounter", _key_f3, _debug_key_no_modifier, debug_key_select_next_encounter, FALSE, NULL },
	{ "Select Next Actor", _key_f4, _debug_key_no_modifier, debug_key_select_next_actor, FALSE, NULL },
	{ "Select Prev Actor", _key_f4, _debug_key_shift, debug_key_select_prev_actor, FALSE, NULL },
	{ "Show Actor Spray", _key_f5, _debug_key_no_modifier, debug_key_render_spray, FALSE, NULL },
	{ "Erase All Actors", _key_f6, _debug_key_no_modifier, debug_key_erase_all_actors, FALSE, NULL },
	{ "Play animation", _key_k, _debug_key_no_modifier, debug_key_play_animation, FALSE, NULL },
	{ "Profile Reset", _key_f9, _debug_key_no_modifier, debug_key_profile_reset, FALSE, NULL },
	{ NULL, NONE, _debug_key_no_modifier, NULL, FALSE, NULL }
};

long *global_debug_key_down = NULL;

/* ---------- code */

void debug_keys_initialize(void)
{
	struct debug_key *key;
	long key_count = 0;

	for (key = global_debug_key_list; key->name; key++, key_count++)
	{
		if (key->variable)
		{
			*key->variable = FALSE;
		}
	}

	global_debug_key_down = (long *)match_malloc(THIS_FILE, 88, BIT_VECTOR_SIZE_IN_BYTES(key_count));
	match_assert(THIS_FILE, 89, global_debug_key_down);

	csmemset(global_debug_key_down, 0, BIT_VECTOR_SIZE_IN_BYTES(key_count));

	return;
}

void debug_keys_dispose(void)
{
	if (global_debug_key_down)
	{
		match_free(THIS_FILE, 100, global_debug_key_down);
		global_debug_key_down = NULL;
	}

	return;
}

void debug_keys_update(void)
{
	boolean shift_down = input_key_is_down(_key_shift);
	boolean ctrl_down = input_key_is_down(_key_control);
	boolean modifier_down[NUMBER_OF_DEBUG_KEY_MODIFIERS];
	long key_index;
	struct debug_key *key;

	modifier_down[_debug_key_no_modifier] = !shift_down && !ctrl_down;
	modifier_down[_debug_key_shift] = shift_down && !ctrl_down;
	modifier_down[_debug_key_ctrl] = !shift_down && ctrl_down;
	modifier_down[_debug_key_shift_ctrl] = shift_down && ctrl_down;

	for (key_index = 0, key = global_debug_key_list; key->name; key++, key_index++)
	{
		boolean down = input_key_is_down(key->key_code) && modifier_down[key->modifier];

		if (!key->toggle_variable && key->variable)
		{
			*key->variable = down;
		}

		if (BIT_VECTOR_TEST_FLAG(global_debug_key_down, key_index))
		{
			if (!down)
			{
				BIT_VECTOR_SET_FLAG(global_debug_key_down, key_index, FALSE);

				if (key->toggle_variable && key->variable)
				{
					*key->variable = !*key->variable;
				}

				if (key->function)
				{
					key->function(FALSE);
				}
			}
		}
		else if (down)
		{
			BIT_VECTOR_SET_FLAG(global_debug_key_down, key_index, TRUE);

			if (key->function)
			{
				key->function(TRUE);
			}
		}
	}

	return;
}

/* ---------- private code */

static void debug_key_select_this_actor(boolean key_is_down)
{
	if (key_is_down)
	{
		ai_debug.select_this_actor = TRUE;
	}

	return;
}

static void debug_key_select_next_encounter(boolean key_is_down)
{
	if (key_is_down)
	{
		ai_debug_change_selected_encounter(TRUE);
	}

	return;
}

static void debug_key_select_prev_encounter(boolean key_is_down)
{
	if (key_is_down)
	{
		ai_debug_change_selected_encounter(FALSE);
	}

	return;
}

static void debug_key_select_next_actor(boolean key_is_down)
{
	if (key_is_down)
	{
		ai_debug_change_selected_actor(TRUE);
	}

	return;
}

static void debug_key_select_prev_actor(boolean key_is_down)
{
	if (key_is_down)
	{
		ai_debug_change_selected_actor(FALSE);
	}

	return;
}

static void debug_key_render_spray(boolean key_is_down)
{
	if (key_is_down)
	{
		ai_profile_change_render_spray();
	}

	return;
}

static void debug_key_profile_reset(boolean key_is_down)
{
	if (key_is_down)
	{
		profile_initialize();
	}

	return;
}

static void debug_key_erase_all_actors(boolean key_is_down)
{
	if (key_is_down)
	{
		ai_scripting_erase_all();
	}

	return;
}

static void debug_key_play_animation(boolean key_is_down)
{
	return;
}
