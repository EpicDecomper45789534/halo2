#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "game/game_globals.h"
#include "ime/ime_interface.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_multiplayer_pregame_lobby.h"
#include "interface/screens/screen_player_profile_edit_menu.h"
#include "interface/screens/screen_variant_editing_options.h"
#include "interface/screens/screen_xbox_live_task_progress_dialog.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_button.h"
#include "interface/user_interface_widget_group.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\virtual_keyboard.cpp"

enum
{
	k_number_of_virtual_keyboard_rows = 5,
	k_number_of_virtual_keyboard_columns = 11,
	k_max_short_buffer_length = 17,
	k_max_buffer_length = 150,
	k_revert_buffer_length = 256,
	k_escaped_buffer_length = 1024,
	k_gamertag_length = 16
};

/* the keys of _event_type_character; the names are ours, the numbers are those of Windows */
enum
{
	_virtual_keyboard_key_backspace = 0x08,
	_virtual_keyboard_key_return = 0x0D,
	_virtual_keyboard_key_escape = 0x1B,
	_virtual_keyboard_key_left = 0x25,
	_virtual_keyboard_key_up,
	_virtual_keyboard_key_right,
	_virtual_keyboard_key_down,
	_virtual_keyboard_key_delete = 0x2E
};

enum
{
	_virtual_keyboard_buffer_text = 2,
	_virtual_keyboard_instructions_text = 3
};

enum e_validation_result
{
	_validation_result_ok = 0,
	_validation_result_invalid_string,
	_validation_result_duplicate_name
};

enum e_keyboard_button
{
	_keyboard_button_one = 0,
	_keyboard_button_two,
	_keyboard_button_three,
	_keyboard_button_four,
	_keyboard_button_five,
	_keyboard_button_six,
	_keyboard_button_seven,
	_keyboard_button_eight,
	_keyboard_button_nine,
	_keyboard_button_zero,
	_keyboard_button_a,
	_keyboard_button_b,
	_keyboard_button_c,
	_keyboard_button_d,
	_keyboard_button_e,
	_keyboard_button_f,
	_keyboard_button_g,
	_keyboard_button_h,
	_keyboard_button_i,
	_keyboard_button_j,
	_keyboard_button_k,
	_keyboard_button_l,
	_keyboard_button_m,
	_keyboard_button_n,
	_keyboard_button_o,
	_keyboard_button_p,
	_keyboard_button_q,
	_keyboard_button_r,
	_keyboard_button_s,
	_keyboard_button_t,
	_keyboard_button_u,
	_keyboard_button_v,
	_keyboard_button_w,
	_keyboard_button_x,
	_keyboard_button_y,
	_keyboard_button_z,
	_keyboard_button_backspace,
	_keyboard_button_space,
	_keyboard_button_left_arrow,
	_keyboard_button_right_arrow,
	_keyboard_button_done,
	_keyboard_button_shift,
	_keyboard_button_caps,
	_keyboard_button_accents,
	_keyboard_button_symbols,
	_keyboard_button_accents_unavailable,
	_keyboard_button_symbols_unavailable,
	k_keyboard_button_count
};

enum e_keyboard_modifier
{
	_modifier_shift_bit = 0,
	_modifier_caps_bit,
	_modifier_accents_bit,
	_modifier_symbols_bit
};

enum e_context_validation_flags
{
	_validation_flag_require_alnum_bit = 0,
	_validation_flag_require_alnum_or_space_bit,
	_validation_flag_allow_empty_bit,
	_validation_flag_gamertag_bit
};

/* ---------- classes */

class c_virtual_keyboard_button : public c_button_widget
{
public:
	c_virtual_keyboard_button() :
		c_button_widget(NONE, 0)
	{
	}

	virtual bool handle_event(s_event_record *event);
	virtual short get_bitmap_sprite_index();
};

class c_screen_virtual_keyboard : public c_screen_widget
{
public:
	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);

	c_screen_virtual_keyboard(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_virtual_keyboard();

	virtual void update();
	virtual void render(rectangle2d const *bounds);
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return &c_screen_virtual_keyboard::load;
	}

	e_virtual_keyboard_context get_context()
	{
		return m_context;
	}

	void set_context(e_virtual_keyboard_context context)
	{
		m_context = context;
	}

	bool get_shift_state()
	{
		return (m_modifiers & FLAG(_modifier_shift_bit)) ? true : false;
	}

	bool get_caps_state()
	{
		return (m_modifiers & FLAG(_modifier_caps_bit)) ? true : false;
	}

	bool get_accents_state()
	{
		return (m_modifiers & FLAG(_modifier_accents_bit)) ? true : false;
	}

	bool get_symbols_state()
	{
		return (m_modifiers & FLAG(_modifier_symbols_bit)) ? true : false;
	}

	void activate_ime();
	void reset_keyboard_state();
	void cancel();
	char get_next_key(e_event_type event_type);
	e_validation_result validate_buffer_for_context();
	void set_insertion_point(wchar_t *insertion_point);
	void set_text_buffer(wchar_t *buffer, short length);
	void set_variant_saved_game_file_type(e_saved_game_file_type variant_type);
	void button_selected(short button_index);
	void done();
	bool done_context_new_player_profile_name();
	bool done_context_new_player_profile_name_from_start_screen();
	bool done_context_new_player_profile_name_from_controller_sign_in();
	bool done_context_new_player_profile_name_from_solo_campaign_start();
	bool done_context_edit_player_profile_name();
	bool done_context_new_variant_name();
	bool done_context_edit_variant_name();
	bool done_context_new_playlist_name();
	bool done_context_edit_playlist_name();
	bool done_context_new_saved_film_name();
	bool done_context_edit_saved_film_name();
	bool done_context_name_network_squad();
	bool done_context_dot_command();
	bool done_context_search_description();
	bool done_context_text_message();
	bool done_context_text_chat_message();
	bool insert_character(wchar_t character);
	void backspace();
	void move_insertion_point(int direction);
	void shift_selected();
	void caps_selected();
	void accents_selected();
	void symbols_selected();
	void set_characters_according_to_modifiers();

	static bool rename_default_variant_name_is_unique(c_screen_virtual_keyboard *screen);
	static bool profile_name_is_unique(c_screen_virtual_keyboard *screen);
	static bool variant_name_is_unique(c_screen_virtual_keyboard *screen);
	static void message_verification_update(c_screen_xbox_live_task_progress_dialog *dialog);

protected:
	void clear_selected_text();
	void update_text_buffer();
	void precache_button_set(string_id const *button_set, long count);

private:
	e_virtual_keyboard_context m_context;
	e_saved_game_file_type m_variant_saved_game_file_type;
	wchar_t m_revert_buffer[k_revert_buffer_length];
	wchar_t *m_buffer;
	wchar_t *m_insertion_point;
	short m_buffer_length;
	short m_row;
	short m_column;
	short m_modifiers;
	bool m_text_selected;
	c_virtual_keyboard_button m_buttons[k_keyboard_button_count];
	long m_text_verification_task_index;
	bool m_insertion_point_moved; /* nothing reads these two but the destructor; the names are ours */
	bool m_ime_activated;
};

struct s_context_validation_entry
{
	unsigned long flags;
	bool (*unique_check)(c_screen_virtual_keyboard *screen);
};

/* ---------- globals */

static string_id const k_caps_buttons[k_keyboard_button_count] =
{
	_string_id_numeral_one, _string_id_numeral_two, _string_id_numeral_three, _string_id_numeral_four, _string_id_numeral_five, _string_id_numeral_six, _string_id_numeral_seven, _string_id_numeral_eight,
	_string_id_numeral_nine, _string_id_numeral_zero, _string_id_uppercase_a, _string_id_uppercase_b, _string_id_uppercase_c, _string_id_uppercase_d, _string_id_uppercase_e, _string_id_uppercase_f,
	_string_id_uppercase_g, _string_id_uppercase_h, _string_id_uppercase_i, _string_id_uppercase_j, _string_id_uppercase_k, _string_id_uppercase_l, _string_id_uppercase_m, _string_id_uppercase_n,
	_string_id_uppercase_o, _string_id_uppercase_p, _string_id_uppercase_q, _string_id_uppercase_r, _string_id_uppercase_s, _string_id_uppercase_t, _string_id_uppercase_u, _string_id_uppercase_v,
	_string_id_uppercase_w, _string_id_uppercase_x, _string_id_uppercase_y, _string_id_uppercase_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_accents_buttons[k_keyboard_button_count] =
{
	_string_id_accent_one, _string_id_accent_two, _string_id_accent_three, _string_id_accent_four, _string_id_accent_five, _string_id_accent_six, _string_id_accent_seven, _string_id_accent_eight,
	_string_id_accent_nine, _string_id_accent_zero, _string_id_accent_a, _string_id_accent_b, _string_id_accent_c, _string_id_accent_d, _string_id_accent_e, _string_id_accent_f,
	_string_id_accent_g, _string_id_accent_h, _string_id_accent_i, _string_id_accent_j, _string_id_accent_k, _string_id_accent_l, _string_id_accent_m, _string_id_accent_n,
	_string_id_accent_o, _string_id_accent_p, _string_id_accent_q, _string_id_accent_r, _string_id_accent_s, _string_id_accent_t, _string_id_accent_u, _string_id_accent_v,
	_string_id_accent_w, _string_id_accent_x, _string_id_accent_y, _string_id_accent_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_accents_shift_buttons[k_keyboard_button_count] =
{
	_string_id_shift_accent_one, _string_id_shift_accent_two, _string_id_shift_accent_three, _string_id_shift_accent_four, _string_id_shift_accent_five, _string_id_shift_accent_six, _string_id_shift_accent_seven, _string_id_shift_accent_eight,
	_string_id_shift_accent_nine, _string_id_shift_accent_zero, _string_id_shift_accent_a, _string_id_shift_accent_b, _string_id_shift_accent_c, _string_id_shift_accent_d, _string_id_shift_accent_e, _string_id_shift_accent_f,
	_string_id_shift_accent_g, _string_id_shift_accent_h, _string_id_shift_accent_i, _string_id_shift_accent_j, _string_id_shift_accent_k, _string_id_shift_accent_l, _string_id_shift_accent_m, _string_id_shift_accent_n,
	_string_id_shift_accent_o, _string_id_shift_accent_p, _string_id_shift_accent_q, _string_id_shift_accent_r, _string_id_shift_accent_s, _string_id_shift_accent_t, _string_id_shift_accent_u, _string_id_shift_accent_v,
	_string_id_shift_accent_w, _string_id_shift_accent_x, _string_id_shift_accent_y, _string_id_shift_accent_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_symbols_buttons[k_keyboard_button_count] =
{
	_string_id_symbol_numeral_one, _string_id_symbol_numeral_two, _string_id_symbol_numeral_three, _string_id_symbol_numeral_four, _string_id_symbol_numeral_five, _string_id_symbol_numeral_six, _string_id_symbol_numeral_seven, _string_id_symbol_numeral_eight,
	_string_id_symbol_numeral_nine, _string_id_symbol_numeral_zero, _string_id_symbol_a, _string_id_symbol_b, _string_id_symbol_c, _string_id_symbol_d, _string_id_symbol_e, _string_id_symbol_f,
	_string_id_symbol_g, _string_id_symbol_h, _string_id_symbol_i, _string_id_symbol_j, _string_id_symbol_k, _string_id_symbol_l, _string_id_symbol_m, _string_id_symbol_n,
	_string_id_symbol_o, _string_id_symbol_p, _string_id_symbol_q, _string_id_symbol_r, _string_id_symbol_s, _string_id_symbol_t, _string_id_symbol_u, _string_id_symbol_v,
	_string_id_symbol_w, _string_id_symbol_x, _string_id_symbol_y, _string_id_symbol_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_shift_buttons[k_keyboard_button_count] =
{
	_string_id_shift_one, _string_id_shift_two, _string_id_shift_three, _string_id_shift_four, _string_id_shift_five, _string_id_shift_six, _string_id_shift_seven, _string_id_shift_eight,
	_string_id_shift_nine, _string_id_shift_zero, _string_id_uppercase_a, _string_id_uppercase_b, _string_id_uppercase_c, _string_id_uppercase_d, _string_id_uppercase_e, _string_id_uppercase_f,
	_string_id_uppercase_g, _string_id_uppercase_h, _string_id_uppercase_i, _string_id_uppercase_j, _string_id_uppercase_k, _string_id_uppercase_l, _string_id_uppercase_m, _string_id_uppercase_n,
	_string_id_uppercase_o, _string_id_uppercase_p, _string_id_uppercase_q, _string_id_uppercase_r, _string_id_uppercase_s, _string_id_uppercase_t, _string_id_uppercase_u, _string_id_uppercase_v,
	_string_id_uppercase_w, _string_id_uppercase_x, _string_id_uppercase_y, _string_id_uppercase_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static string_id const k_normal_buttons[k_keyboard_button_count] =
{
	_string_id_numeral_one, _string_id_numeral_two, _string_id_numeral_three, _string_id_numeral_four, _string_id_numeral_five, _string_id_numeral_six, _string_id_numeral_seven, _string_id_numeral_eight,
	_string_id_numeral_nine, _string_id_numeral_zero, _string_id_lowercase_a, _string_id_lowercase_b, _string_id_lowercase_c, _string_id_lowercase_d, _string_id_lowercase_e, _string_id_lowercase_f,
	_string_id_lowercase_g, _string_id_lowercase_h, _string_id_lowercase_i, _string_id_lowercase_j, _string_id_lowercase_k, _string_id_lowercase_l, _string_id_lowercase_m, _string_id_lowercase_n,
	_string_id_lowercase_o, _string_id_lowercase_p, _string_id_lowercase_q, _string_id_lowercase_r, _string_id_lowercase_s, _string_id_lowercase_t, _string_id_lowercase_u, _string_id_lowercase_v,
	_string_id_lowercase_w, _string_id_lowercase_x, _string_id_lowercase_y, _string_id_lowercase_z, _string_id_backspace, _string_id_space, _string_id_left_arrow, _string_id_right_arrow,
	_string_id_done, _string_id_shift, _string_id_caps_lock, _string_id_accents, _string_id_symbols, _string_id_accents, _string_id_symbols
};

static char const k_button_matrix[k_number_of_virtual_keyboard_rows][k_number_of_virtual_keyboard_columns] =
{
	{
		_keyboard_button_one, _keyboard_button_two, _keyboard_button_three, _keyboard_button_four, _keyboard_button_five, _keyboard_button_six, _keyboard_button_seven, _keyboard_button_eight, _keyboard_button_nine, _keyboard_button_zero, _keyboard_button_symbols
	},
	{
		_keyboard_button_a, _keyboard_button_b, _keyboard_button_c, _keyboard_button_d, _keyboard_button_e, _keyboard_button_f, _keyboard_button_g, _keyboard_button_h, _keyboard_button_i, _keyboard_button_j, _keyboard_button_shift
	},
	{
		_keyboard_button_k, _keyboard_button_l, _keyboard_button_m, _keyboard_button_n, _keyboard_button_o, _keyboard_button_p, _keyboard_button_q, _keyboard_button_r, _keyboard_button_s, _keyboard_button_t, _keyboard_button_caps
	},
	{
		_keyboard_button_u, _keyboard_button_v, _keyboard_button_w, _keyboard_button_x, _keyboard_button_y, _keyboard_button_z, _keyboard_button_backspace, _keyboard_button_backspace, _keyboard_button_backspace, _keyboard_button_backspace, _keyboard_button_accents
	},
	{
		_keyboard_button_space, _keyboard_button_space, _keyboard_button_space, _keyboard_button_space, _keyboard_button_space, _keyboard_button_space, _keyboard_button_left_arrow, _keyboard_button_left_arrow, _keyboard_button_right_arrow, _keyboard_button_right_arrow, _keyboard_button_done
	}
};

static s_context_validation_entry const k_context_validation_entries[k_context_count] =
{
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::profile_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::variant_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::variant_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_or_space_bit), &c_screen_virtual_keyboard::rename_default_variant_name_is_unique },
	{ FLAG(_validation_flag_require_alnum_bit), NULL },
	{ FLAG(_validation_flag_require_alnum_bit), NULL },
	{ FLAG(_validation_flag_require_alnum_bit), NULL },
	{ FLAG(_validation_flag_require_alnum_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL },
	{ FLAG(_validation_flag_allow_empty_bit), NULL }
};

/* ---------- code */

c_screen_widget *c_screen_virtual_keyboard::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_virtual_keyboard *screen = UI_NEW(THIS_FILE, 545)
		c_screen_virtual_keyboard(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 546, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);

	return screen;
}

c_screen_virtual_keyboard::c_screen_virtual_keyboard(
	e_user_interface_channel channel,
	e_window_index window_index,
	short controller_mask) :
	c_screen_widget(_screen_virtual_keyboard, channel, window_index, controller_mask),
	m_context(_context_none),
	m_variant_saved_game_file_type(static_cast<e_saved_game_file_type>(NONE)),
	m_revert_buffer(),
	m_buffer(NULL),
	m_insertion_point(NULL),
	m_buffer_length(0),
	m_row(4),
	m_column(10),
	m_modifiers(0),
	m_text_selected(false),
	m_buttons(),
	m_text_verification_task_index(NONE),
	m_insertion_point_moved(true),
	m_ime_activated(false)
{
	for (short index = 0; index < NUMBEROF(m_buttons); index++)
	{
		m_buttons[index].set_button_index(index);
		m_buttons[index].set_controller_mask(controller_mask);
	}

	user_interface_controller_set_virtual_keyboard_active(true);
}

c_screen_virtual_keyboard::~c_screen_virtual_keyboard()
{
	if (m_ime_activated && m_context != _context_text_chat_message && c_ime_interface::exists())
	{
		c_ime_interface::get()->deactivate();
	}

	user_interface_controller_set_virtual_keyboard_active(false);
}

/* Names of players and variants are not entered with an input method editor. */

void c_screen_virtual_keyboard::cancel()
{
	if (m_buffer != NULL)
	{
		ustrnzcpy(m_buffer, m_revert_buffer, m_buffer_length);
	}

	switch (m_context)
	{
	case _context_new_saved_film_name:
		console_printf("delete newly created saved film here (saved film?!?)");
		break;
	}
}

bool c_screen_virtual_keyboard::rename_default_variant_name_is_unique(c_screen_virtual_keyboard *screen)
{
	return saved_game_file_name_unique(screen->m_variant_saved_game_file_type, screen->m_buffer);
}

bool c_screen_virtual_keyboard::variant_name_is_unique(c_screen_virtual_keyboard *screen)
{
	return (ustrcmp(screen->m_buffer, screen->m_revert_buffer) != 0 &&
		!saved_game_file_name_unique(screen->m_variant_saved_game_file_type, screen->m_buffer)) ? 0 : 1;
}

void c_screen_virtual_keyboard::set_insertion_point(wchar_t *insertion_point)
{
	m_insertion_point = insertion_point;
	m_insertion_point_moved = true;
}

bool c_screen_virtual_keyboard::done_context_name_network_squad()
{
	bool result = true;
	user_interface_set_squad_name(NULL, m_buffer);
	return result;
}

/* nothing is left of it */

void c_screen_virtual_keyboard::clear_selected_text()
{
	if (m_text_selected)
	{
		if (m_buffer != NULL)
		{
			ustrnzcpy(m_buffer, L"", m_buffer_length);
		}
		m_insertion_point = m_buffer;
		m_text_selected = false;
	}
}

void c_screen_virtual_keyboard::move_insertion_point(int direction)
{
	m_text_selected = false;

	if (direction > 0)
	{
		if (*m_insertion_point != 0)
		{
			m_insertion_point++;
		}
	}
	else if (direction < 0)
	{
		if (m_insertion_point > m_buffer)
		{
			m_insertion_point--;
		}
	}

	user_interface_play_sound(_user_interface_sound_effect_virtual_keyboard_cursor);
}

void c_screen_virtual_keyboard::shift_selected()
{
	if (TEST_FLAG(m_modifiers, _modifier_shift_bit))
	{
		SET_FLAG(m_modifiers, _modifier_shift_bit, false);
	}
	else
	{
		SET_FLAG(m_modifiers, _modifier_shift_bit, true);
	}

	SET_FLAG(m_modifiers, _modifier_caps_bit, false);
	SET_FLAG(m_modifiers, _modifier_symbols_bit, false);
	set_characters_according_to_modifiers();
}

void c_screen_virtual_keyboard::caps_selected()
{
	if (TEST_FLAG(m_modifiers, _modifier_caps_bit))
	{
		SET_FLAG(m_modifiers, _modifier_caps_bit, false);
	}
	else
	{
		SET_FLAG(m_modifiers, _modifier_caps_bit, true);
	}

	SET_FLAG(m_modifiers, _modifier_shift_bit, false);
	SET_FLAG(m_modifiers, _modifier_accents_bit, false);
	SET_FLAG(m_modifiers, _modifier_symbols_bit, false);
	set_characters_according_to_modifiers();
}

void c_screen_virtual_keyboard::accents_selected()
{
	if (TEST_FLAG(m_modifiers, _modifier_accents_bit))
	{
		SET_FLAG(m_modifiers, _modifier_accents_bit, false);
	}
	else
	{
		SET_FLAG(m_modifiers, _modifier_accents_bit, true);
	}

	SET_FLAG(m_modifiers, _modifier_caps_bit, false);
	SET_FLAG(m_modifiers, _modifier_symbols_bit, false);
	set_characters_according_to_modifiers();
}

void c_screen_virtual_keyboard::symbols_selected()
{
	if (TEST_FLAG(m_modifiers, _modifier_symbols_bit))
	{
		SET_FLAG(m_modifiers, _modifier_symbols_bit, false);
	}
	else
	{
		SET_FLAG(m_modifiers, _modifier_symbols_bit, true);
	}

	SET_FLAG(m_modifiers, _modifier_shift_bit, false);
	SET_FLAG(m_modifiers, _modifier_caps_bit, false);
	SET_FLAG(m_modifiers, _modifier_accents_bit, false);
	set_characters_according_to_modifiers();
}

void c_screen_virtual_keyboard::set_characters_according_to_modifiers()
{
	bool caps = TEST_FLAG(m_modifiers, _modifier_caps_bit);
	bool accents = TEST_FLAG(m_modifiers, _modifier_accents_bit);
	bool symbols_active = TEST_FLAG(m_modifiers, _modifier_symbols_bit);
	bool shift = TEST_FLAG(m_modifiers, _modifier_shift_bit);
	string_id string;

	for (long index = 0; index < k_keyboard_button_count; index++)
	{
		if (caps)
		{
			string = k_caps_buttons[index];
		}
		else if (accents)
		{
			if (shift)
			{
				string = k_accents_shift_buttons[index];
			}
			else
			{
				string = k_accents_buttons[index];
			}
		}
		else if (symbols_active)
		{
			string = k_symbols_buttons[index];
		}
		else if (shift)
		{
			string = k_shift_buttons[index];
		}
		else
		{
			string = k_normal_buttons[index];
		}

		m_buttons[index].set_string_from_string_id(string);
	}
}

void c_screen_virtual_keyboard::update_text_buffer()
{
	c_text_widget *text_widget = try_and_get_nth_text_widget(_virtual_keyboard_buffer_text);
	if (text_widget != NULL && m_buffer != NULL)
	{
		text_widget->set_string(m_buffer);
	}
}
