#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_system_memory.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer_text.h"
#include "text/font_cache.h"
#include "text/font_fallback.h"
#include "text/font_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\text\\font_cache.cpp"

enum
{
	_font_cache_status_line_characters = 0,
	_font_cache_status_line_pixels,
	_font_cache_status_line_predicted,
	k_font_cache_status_line_count
};

enum e_character_lifecycle
{
	_character_lifecycle_initialized = 0,
	_character_lifecycle_index_being_read,
	_character_lifecycle_index_read,
	_character_lifecycle_character_data_being_read,
	_character_lifecycle_done
};

enum
{
	k_font_cache_maximum_character_count = 512,
	k_font_cache_maximum_predicted_count = 256,
	k_font_cache_hash_table_number_of_buckets = 2 * k_font_cache_maximum_character_count,

	k_font_pixel_cache_page_size_bits = 5,
	k_font_pixel_cache_page_size = 1 << k_font_pixel_cache_page_size_bits,
	k_font_pixel_cache_page_count = 4096,
	k_font_pixel_cache_size = k_font_pixel_cache_page_count * k_font_pixel_cache_page_size
};

/* A font file has a header, the index of every possible character, and then the characters. */
enum
{
	k_font_file_header_size = 1024,
	k_font_file_character_index_count = 65536,
	k_font_file_characters_offset = k_font_file_header_size + k_font_file_character_index_count * sizeof(long)
};

/* ---------- types */

typedef c_flags<e_font_cache_flags, unsigned long, k_font_cache_flag_count> c_font_cache_flags;

struct s_character_key
{
	e_font_index font_index;
	e_utf32 character;
};

struct s_character_datum : s_datum_header
{
	s_character_key key;
	bool volatile character_index_ready;
	bool volatile character_data_ready;
	e_character_lifecycle lifecycle;
	long async_task_id;
	long character_index;
	s_font_character character;
	long pixels_index;
	long last_used_time;
	long hardware_block_index;
};

struct s_font_cache_predicted_datum : s_datum_header
{
	e_font_id font;
	utf32 character;
};

struct s_font_pixel_datum : s_datum_header
{
	bool volatile ready;
	e_character_data_index character_data_index;
	long async_task_id;
};

struct s_font_cache_globals
{
	s_status_line status_lines[k_font_cache_status_line_count];
	c_hash_table<e_character_data_index, s_character_key> character_hash_table;
	s_data_array *character_data;
	s_data_array *predicted_data;
	s_data_array *pixel_data;
	s_lruv_cache *pixel_cache;
	void *pixel_base_address;
	long time;
};

/* ---------- prototypes */

bool font_cache_load_internal_pixels(e_character_data_index character_data_index, c_font_cache_flags flags);
static e_character_data_index character_data_find(e_font_index font_index, e_utf32 character);
void character_data_free(e_character_data_index character_data_index);
static bool character_data_locked(e_character_data_index character_data_index);
bool character_data_do_work(e_character_data_index character_data_index, bool block);
bool font_character_compare_function(void const *in_key1, void const *in_key2);
void font_pixel_cache_delete_block_proc(long block_index);
bool font_pixel_cache_locked_block_proc(long block_index);
static void *font_pixel_get_address(long pixels_index);

/* ---------- globals */

bool g_font_cache_status = false;
s_font_cache_globals font_cache_globals;

/* ---------- code */

inline s_character_datum *character_get(e_character_data_index character_index)
{
	return DATUM_GET(font_cache_globals.character_data, character_index, s_character_datum);
}

void font_cache_debug_render(void)
{
	if (g_font_cache_status)
	{
		unsigned long white = 0xFFFFFFFF;
		bitmap_data *bitmap = rasterizer_text_cache_get_bitmap();
		long blend_function = 0;
		real_rectangle2d bounds;

		match_assert(THIS_FILE, 199, bitmap);

		bounds.x0 = bounds.y0 = 0.0f;
		bounds.x1 = bitmap->width;
		bounds.y1 = bitmap->height;
		draw_bitmap(bitmap, &bounds, &bounds, white, false, blend_function);
	}
}

void font_cache_idle(void);

bool font_cache_get_pixels(e_character_data_index character_data_index, c_static_array<unsigned short, 32768> *pixel_buffer)
{
	bool success = false;
	c_font_cache_flags flags;

	flags.clear();
	flags.set(_font_cache_block_bit, true);
	flags.set(_font_cache_load_bit, true);
	success = font_cache_load_internal_pixels(character_data_index, flags);
	if (success)
	{
		s_character_datum const *character = character_get(character_data_index);
		void *pixels = font_pixel_get_address(character->pixels_index);

		font_unpack_character_pixels(character->character.packed_size, pixels, pixel_buffer->get_elements());
	}

	return success;
}

static e_character_data_index character_data_find(e_font_index font_index, e_utf32 character)
{
	e_character_data_index index = _character_data_index_none;
	s_character_key key;

	key.font_index = font_index;
	key.character = character;
	font_cache_globals.character_hash_table.find(&key, &index);

	return index;
}

void character_data_free(e_character_data_index character_data_index)
{
	s_character_datum *character_datum = character_get(character_data_index);

	match_assert(THIS_FILE, 596, !character_data_locked(character_data_index));

	if (character_datum->hardware_block_index != NONE)
	{
		rasterizer_text_flush_hardware_character(character_datum->hardware_block_index);
		match_assert(THIS_FILE, 601, character_datum->hardware_block_index == NONE);
	}

	if (character_datum->pixels_index != NONE)
	{
		lruv_block_delete(font_cache_globals.pixel_cache, character_datum->pixels_index);
	}

	{
		bool removed = font_cache_globals.character_hash_table.remove(&character_datum->key);

		match_assert(THIS_FILE, 613, removed);
	}

	datum_delete(font_cache_globals.character_data, character_data_index);
}

static bool character_data_locked(e_character_data_index character_data_index)
{
	s_character_datum const *character = character_get(character_data_index);
	bool locked = false;
	long time_since_used = font_cache_globals.time - character->last_used_time;

	locked = locked || time_since_used <= 1;
	locked = locked || character->lifecycle == _character_lifecycle_index_being_read;
	locked = locked || character->lifecycle == _character_lifecycle_character_data_being_read;
	if (character->pixels_index != NONE)
	{
		s_font_pixel_datum const *font_pixel_datum = DATUM_GET(font_cache_globals.pixel_data, character->pixels_index, s_font_pixel_datum const);

		locked = locked || !font_pixel_datum->ready;
	}

	return locked;
}

long character_data_get_hardware_block_index(e_character_data_index character_data_index)
{
	long hardware_block_index = NONE;

	match_assert(THIS_FILE, 806, character_data_index != _character_data_index_none);

	if (character_data_index != _character_data_index_none)
	{
		s_character_datum const *character_datum = character_get(character_data_index);

		hardware_block_index = character_datum->hardware_block_index;
	}

	return hardware_block_index;
}

void character_data_set_hardware_block_index(e_character_data_index character_data_index, long hardware_block_index)
{
	match_assert(THIS_FILE, 822, character_data_index != _character_data_index_none);

	if (character_data_index != _character_data_index_none)
	{
		s_character_datum *character_datum = character_get(character_data_index);

		character_datum->hardware_block_index = hardware_block_index;
	}
}

e_character_data_index font_cache_get_character_data_index(e_font_id font, utf32 character)
{
	e_font_index font_index = font_get_font_index(font);
	e_character_data_index character_data_index = character_data_find(font_index, character.character);

	return character_data_index;
}

s_font_character const *character_data_get_character(e_character_data_index character_data_index)
{
	s_font_character const *result = NULL;
	s_character_datum const *character = character_get(character_data_index);

	if (character->lifecycle == _character_lifecycle_done)
	{
		result = &character->character;
	}

	return result;
}

bool font_character_compare_function(void const *in_key1, void const *in_key2)
{
	s_character_key const *key1 = (s_character_key const *)in_key1;
	s_character_key const *key2 = (s_character_key const *)in_key2;
	bool equal = key1->font_index == key2->font_index && key1->character == key2->character;

	return equal;
}

void font_pixel_cache_delete_block_proc(long block_index)
{
	s_font_pixel_datum const *font_pixel_datum = DATUM_GET(font_cache_globals.pixel_data, block_index, s_font_pixel_datum const);
	e_character_data_index character_data_index = font_pixel_datum->character_data_index;
	s_character_datum *character = character_get(character_data_index);

	while (font_pixel_cache_locked_block_proc(block_index))
	{
		async_idle();
	}

	character->pixels_index = NONE;
	datum_delete(font_cache_globals.pixel_data, block_index);
}

bool font_pixel_cache_locked_block_proc(long block_index)
{
	bool locked = false;
	s_font_pixel_datum const *font_pixel_datum = DATUM_GET(font_cache_globals.pixel_data, block_index, s_font_pixel_datum const);

	if (!font_pixel_datum->ready)
	{
		locked = true;
	}

	return locked;
}

static void *font_pixel_get_address(long pixels_index)
{
	void *address = NULL;
	unsigned long offset = lruv_block_get_address(font_cache_globals.pixel_cache, pixels_index);

	address = offset_pointer(font_cache_globals.pixel_base_address, offset);

	return address;
}

void font_cache_flush(void)
{
	if (font_cache_globals.character_data)
	{
		c_data_iterator<s_character_datum> character_iterator;
		c_data_iterator<s_font_cache_predicted_datum> predicted_iterator;

		predicted_iterator.begin(font_cache_globals.predicted_data);
		while (predicted_iterator.next())
		{
			datum_delete(font_cache_globals.predicted_data, predicted_iterator.get_index());
		}

		character_iterator.begin(font_cache_globals.character_data);
		while (character_iterator.next())
		{
			while (character_iterator.get_datum()->lifecycle != _character_lifecycle_done)
			{
				character_data_do_work((e_character_data_index)character_iterator.get_index(), true);
			}
		}

		font_cache_idle();
		font_cache_idle();

		character_iterator.begin(font_cache_globals.character_data);
		while (character_iterator.next())
		{
			e_character_data_index character_index = (e_character_data_index)character_iterator.get_index();

			if (!character_data_locked(character_index))
			{
				character_data_free(character_index);
			}
		}
	}
}
