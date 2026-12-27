#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#ifndef TAG_BUILD
#include "cache/cache_files_windows.h"
#endif
#include "cache/geometry_cache.h"
#ifndef TAG_BUILD
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#endif
#include "cseries/cseries_windows.h"
#ifndef TAG_BUILD
#include "cseries/debug_memory.h"
#endif
#include "cseries/profile.h"
#include "cseries/threads.h"
#ifndef TAG_BUILD
#include "data_mining/data_mining.h"
#include "effects/particle_model_definitions.h"
#endif
#include "decorators/decorators.h"
#ifndef TAG_BUILD
#include "game/game_time.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "interface/terminal.h"
#endif
#include "main/console.h"
#ifndef TAG_BUILD
#include "math/color_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "memory/static_arrays.h"
#endif
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/rasterizer_globals.h"
#ifdef TAG_BUILD
#include "tag_files/tag_field_values.h"
#else
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "render/render_water.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#endif
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\pc_geometry_cache.cpp"

enum
{
	k_maximum_d3d_buffer_count = 100000,

	/* how long the buffers of the old map live on */
	k_old_buffers_frame_count = 100,
	k_old_buffers_milliseconds = 100000,
	k_old_buffers_sleep_milliseconds = 1000,

	k_debug_memory_line_count = 9
};

#ifndef TAG_BUILD
enum
{
	k_maximum_geometry_blocks = SHORT_MAX,

	k_geometry_cache_page_size_bits = 12,
	k_geometry_cache_page_size = 1 << k_geometry_cache_page_size_bits,
	k_geometry_cache_size = 128 * MEG,

	k_geometry_cache_locked_block_age = 5,
	k_geometry_cache_blocked_report_milliseconds = 3,
	k_geometry_cache_stabbed_report_interval_milliseconds = 10000,
	k_geometry_cache_stab_reload_interval_milliseconds = 60000,
	k_geometry_cache_delete_timeout_milliseconds = 30000
};

enum
{
	_geometry_cache_page_structure_bsp_bit = _lruv_cache_page_custom1_bit,
	_geometry_cache_page_structure_lightmap_bit = _lruv_cache_page_custom2_bit
};
#endif

/* The lines of geometry_cache_status_lines and geometry_cache_usage_status_lines, those of 2004. */
enum
{
	_geometry_cache_status_line_size = 0,
	_geometry_cache_status_line_locked,
	_geometry_cache_status_line_predicted,
	_geometry_cache_status_line_blocked,
	_geometry_cache_status_line_load,
	_geometry_cache_status_line_stab_reload,
	k_geometry_cache_status_line_count
};

enum e_geometry_cache_usage
{
	_geometry_cache_usage_structure_bsp = 0,
	_geometry_cache_usage_structure_lightmap,
	_geometry_cache_usage_other,
	k_geometry_cache_usage_count
};

/* ---------- macros */

#ifndef TAG_BUILD
#define geometry_block_datum_get(index) (DATUM_GET(pc_geometry_cache_globals.geometry_blocks, (index), geometry_block_datum))
#endif

/* ---------- types */

/* The beginning of the structure in cseries/debug_memory.cpp. */
struct s_debug_memory_globals
{
	unsigned long header_signature;
	long current_heap_size;
	long current_nonheap_size;
	long largest_heap_size;
	long largest_nonheap_size;
};

#ifndef TAG_BUILD
struct geometry_block_datum :
	s_datum_header
{
	bool available;
	unsigned char priority;
	long geometry_block_task_id;
	geometry_block_info *block_info;
};

struct s_pc_geometry_cache_globals
{
	s_data_array *geometry_blocks;
	char *cache_base_address;
	long cache_base_address_allocation_size;
	s_lruv_cache *cache;
	long blocking_frame_count;
	e_geometry_block_type blocking_block_type;
	long structure_block_pending_count;
	unsigned long stab_reload_time;
	bool stab_reload_pending;
};
#endif

/* ---------- prototypes */

#ifndef TAG_BUILD
real_rgb_color const *geometry_lruv_render_page_usage_callback(long row, unsigned char page_usage);
#endif

/* ---------- globals */

/* cseries/debug_memory.cpp; the names of the last two are ours */
extern s_debug_memory_globals debug_memory_globals;
extern bool debug_memory_display_lines;
extern s_status_line debug_memory_lines[k_debug_memory_line_count];

/* rasterizer/dx9/rasterizer_dx9_main.cpp */
extern IDirect3DVertexBuffer9 *global_d3d_vertex_buffers[k_maximum_d3d_buffer_count];
extern IDirect3DIndexBuffer9 *global_d3d_index_buffers[k_maximum_d3d_buffer_count];
extern long global_d3d_vertex_buffer_count;
extern long global_d3d_index_buffer_count;
extern long g_index_buffer_next_index;
extern HANDLE g_rasterizer_loading_thread;

#ifndef TAG_BUILD
static unsigned long geometry_cache_block_start_time;
static s_pc_geometry_cache_globals pc_geometry_cache_globals;

/* The name is ours. */
static bool g_geometry_cache_index_buffers_created;
bool g_geometry_cache_flushing;
static bool geometry_cache_report_blocked_time;
#endif

geometry_cache_debug_options_definition geometry_cache_debug_options = { false, false, false, false, false, false, false };

/* The names are ours. */
static IDirect3DVertexBuffer9 **g_old_vertex_buffers;
static long g_old_vertex_buffer_count;
static IDirect3DIndexBuffer9 **g_old_index_buffers;
static long g_old_index_buffer_count;
static unsigned long g_old_buffers_start_milliseconds;
static bool g_geometry_cache_unused_flag;
static bool volatile g_free_old_buffers_running;
static HANDLE g_free_old_buffers_thread;

/* Nothing uses these two any more. */
s_status_line geometry_cache_status_lines[k_geometry_cache_status_line_count];
s_status_line geometry_cache_usage_status_lines[k_geometry_cache_usage_count];

#ifndef TAG_BUILD

/* ---------- inline code */

void geometry_cache_open(void)
{
	pc_geometry_cache_globals.blocking_frame_count = 0;
	pc_geometry_cache_globals.stab_reload_pending = false;
	pc_geometry_cache_globals.stab_reload_time = 0;

	if (pc_geometry_cache_globals.geometry_blocks)
	{
		data_make_valid(pc_geometry_cache_globals.geometry_blocks);
	}
}

/* Nobody calls this one: the name is a guess. A thread frees the buffers of the old map when the new one has been drawn for a while. */

void geometry_cache_update_for_render(void)
{
	if (pc_geometry_cache_globals.blocking_frame_count > 0)
	{
		pc_geometry_cache_globals.blocking_frame_count--;
	}
}

bool geometry_cache_is_blocking(void)
{
	bool blocking = pc_geometry_cache_globals.blocking_frame_count > 0 && pc_geometry_cache_globals.blocking_block_type != _geometry_block_type_screenshot;

	return blocking;
}

void geometry_cache_list_print_string(char *buffer, long buffer_size, long block_index);

void geometry_cache_debug_render(void)
{
	if (true)
	{
		if (geometry_cache_debug_options.display_cache_graph)
		{
			lruv_render_page_usage(pc_geometry_cache_globals.cache, "geometry cache:", geometry_lruv_render_page_usage_callback, 2, 100);
		}

		if (geometry_cache_debug_options.display_cache_list)
		{
			lruv_render_page_list(pc_geometry_cache_globals.cache, "geometry list", geometry_cache_list_print_string);
		}
	}
}

real_rgb_color const *geometry_lruv_render_page_usage_callback(long row, unsigned char page_usage)
{
	real_rgb_color const *color = NULL;

	switch (row)
	{
		case 0:
			if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
			{
				if (TEST_BIT(page_usage, _geometry_cache_page_structure_bsp_bit))
				{
					color = global_real_rgb_red;
				}
				else if (TEST_BIT(page_usage, _geometry_cache_page_structure_lightmap_bit))
				{
					color = global_real_rgb_orange;
				}
				else if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
				{
					color = global_real_rgb_yellow;
				}
			}
			else
			{
				color = global_real_rgb_grey;
			}
			break;
		case 1:
			if (TEST_BIT(page_usage, _lruv_cache_page_usage_allocated_bit))
			{
				if (TEST_BIT(page_usage, _lruv_cache_page_usage_used_this_frame_bit))
				{
					color = global_real_rgb_green;
				}
				else if (!TEST_BIT(page_usage, _lruv_cache_page_usage_old_bit))
				{
					color = global_real_rgb_blue;
				}
			}
			break;
	}

	return color;
}

long geometry_cache_get_locked_size(void)
{
	long page_size = k_geometry_cache_page_size;
	long locked_page_count = lruv_get_locked_pages(pc_geometry_cache_globals.cache, k_geometry_cache_locked_block_age);

	return page_size * locked_page_count;
}

/* The names of these three are ours. The buffers of the hardware are made when the structure has been loaded. */

#else

/* ---------- code */

/* The tools have the geometry of every model in memory: there is nothing to cache. */

void geometry_cache_open(void)
{
}

/* Nobody calls this one: the name is a guess. A thread frees the buffers of the old map when the new one has been drawn for a while. */

void geometry_cache_update_for_render(void)
{
}

bool geometry_cache_is_blocking(void)
{
	return false;
}

/* Nobody calls this one nor the two behind _geometry_cache_block_query: the names follow the order of 2004. */

void geometry_cache_debug_render(void)
{
}

long geometry_cache_get_locked_size(void)
{
	return 0;
}

/* Nobody calls these two and nothing reads the flag. The names are ours. */

#endif
