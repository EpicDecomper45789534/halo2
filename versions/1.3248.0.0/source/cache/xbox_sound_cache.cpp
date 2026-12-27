#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cseries/allocation.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\xbox_sound_cache.cpp"

#ifdef _XBOX
#define SOUND_STABBED_FILE_NAME "d:\\sound_stabbed.txt"
#else
#define SOUND_STABBED_FILE_NAME "sound_stabbed.txt"
#endif

enum
{
	k_sound_cache_page_size_bits = 13,
	k_sound_cache_page_count = 0x4000,
	k_sound_cache_size = k_sound_cache_page_count << k_sound_cache_page_size_bits,
	k_sound_cache_maximum_sound_count = 2048,

	k_sound_cache_buffer_size = 65536,
	k_max_adpcm_chunk_size = 0x24000,

	k_sound_cache_close_timeout_milliseconds = 5000,
	k_sound_cache_stabbed_interval_milliseconds = 10000
};

enum
{
	_sound_cache_line_allocated = 0,
	_sound_cache_line_used_this_frame,
	_sound_cache_line_old,
	_sound_cache_line_locked,
	k_sound_cache_line_count
};

/* ---------- macros */

#define cache_sound_get(cache_block_index) (DATUM_GET(xbox_sound_cache_globals.cache_sounds, cache_block_index, s_cache_sound_datum))

/* ---------- types */

struct s_cache_sound_datum : s_datum_header
{
	bool available;
	bool postprocessed;
	byte software_reference_count;
	byte hardware_reference_count;
	long owner_tag_index;
	s_sound_permutation_chunk *sound;
};

/* The assertions call a pointer to it ear_candy_task. */
struct s_sound_ear_candy_task
{
	long cache_block_index;
	long encoding;
	long sample_bytes;
};

struct s_xbox_sound_cache_globals
{
	s_data_array *cache_sounds;
	void *base_address;
	s_lruv_cache *cache;
};

/* ---------- prototypes */

bool sound_cache_locked_block_proc(long block_index);
char const *sound_cache_get_sound_cache_packet_name(char *buffer, long buffer_size, long block_index);
#ifdef TAG_BUILD
void sound_byte_swap_samples(short compression, void *samples, long size);
#endif
long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count);
real_rgb_color const *sound_lruv_render_page_usage_callback(long row, unsigned char page_usage);

/* ---------- globals */

extern bool debug_memory_display_lines;
extern s_status_line debug_memory_lines[9];

bool sound_cache_graph = false;
bool debug_sound_cache = false;
bool debug_sound_stabbed = false;
bool debug_sound_reference_counts = false;
s_status_line sound_cache_lines[k_sound_cache_line_count];

static s_xbox_sound_cache_globals xbox_sound_cache_globals;

/* ---------- code */

bool sound_cache_sound_loaded(s_sound_permutation_chunk *sound)
{
	unsigned long cache_entry_flags = _sound_cache_sound_request(NONE, sound, 0);

	return TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit);
}

bool sound_cache_sound_add_reference(s_sound_permutation_chunk *sound)
{
	unsigned long cache_entry_flags = _sound_cache_sound_request(NONE, sound, FLAG(_sound_cache_request_add_reference_bit));

	return TEST_BIT(cache_entry_flags, _sound_cache_entry_added_reference_bit);
}

unsigned long _sound_cache_sound_request(long tag_index, s_sound_permutation_chunk *sound, unsigned long request_flags);

/* an assertion calls it pcm_size_from_adpcm_size: 36 bytes hold 64 samples */

bool sound_cache_locked_block_proc(long block_index)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(block_index);
	bool locked = cache_sound->software_reference_count != 0 || cache_sound->hardware_reference_count != 0;

	if (!locked && !async_test_completion_flag(&cache_sound->available))
	{
		locked = true;
	}

	return locked;
}

char const *sound_cache_get_sound_cache_packet_name(char *buffer, long buffer_size, long block_index)
{
	s_cache_sound_datum *cache_sound = cache_sound_get(block_index);

	return csnzprintf(
		buffer,
		buffer_size,
		"%s",
		tag_get_name(cache_sound->owner_tag_index));
}

/* Called until the samples are read; then the sound is available, and its samples are not swapped yet. */

real_rgb_color const *sound_lruv_render_page_usage_callback(long row, unsigned char page_usage)
{
	real_rgb_color const *color = NULL;
	real_rgb_color const *colors[k_lruv_cache_page_usage_flags_built_in_count];

	colors[_lruv_cache_page_usage_allocated_bit] = global_real_rgb_red;
	colors[_lruv_cache_page_usage_used_this_frame_bit] = global_real_rgb_green;
	colors[_lruv_cache_page_usage_old_bit] = global_real_rgb_blue;
	colors[_lruv_cache_page_usage_locked_bit] = global_real_rgb_yellow;

	if (TEST_BIT(page_usage, row))
	{
		color = colors[row];
	}

	return color;
}
