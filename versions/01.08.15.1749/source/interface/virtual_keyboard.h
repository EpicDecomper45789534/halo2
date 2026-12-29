#ifndef __VIRTUAL_KEYBOARD_H__
#define __VIRTUAL_KEYBOARD_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

#include <wchar.h>

/* ---------- types */

struct virtual_key
{
	word virtual_key;
	word lowercase_character;
	word shift_character;
	word caps_character;
	word symbols_character;
	word shift_caps_character;
	word shift_symbols_character;
	word caps_symbols_character;
	struct tag_reference unselected_background_bitmap_tag;
	struct tag_reference selected_background_bitmap_tag;
	struct tag_reference active_background_bitmap_tag;
	struct tag_reference sticky_background_bitmap_tag;
};

struct virtual_keyboard
{
	struct tag_reference font_tag;
	struct tag_reference background_bitmap_tag;
	struct tag_reference special_key_labels_string_list_tag;
	struct tag_block virtual_keys;
};

/* ---------- prototypes */

boolean virtual_keyboard_initialize(void);
void virtual_keyboard_dispose(void);
boolean virtual_keyboard_launch(wchar_t *text_buffer, unsigned short buffer_size, short caption_index);
boolean virtual_keyboard_active(void);
boolean virtual_keyboard_last_exit_saved_text(void);
void virtual_keyboard_close(void);
void virtual_keyboard_render(void);
void virtual_keyboard_process(void);

#endif
