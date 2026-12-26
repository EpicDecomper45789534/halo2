/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cseries/threads.h"
#include "decorators/decorators.h"
#include "main/console.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/rasterizer_globals.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include <new>

/* ---------- constants */

#define THIS_FILE "..\\cache\\pc_geometry_cache.cpp"

enum
{
	k_maximum_d3d_buffer_count = 100000,

	/* how long the buffers of the old map live on */
	k_old_buffers_frame_count = 100,
	k_old_buffers_milliseconds = 100000,
	k_old_buffers_sleep_milliseconds = 1000,

	k_debug_memory_line_count = 9
};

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

/* ---------- prototypes */

static unsigned long __stdcall geometry_cache_free_old_buffers(void *parameter);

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

geometry_cache_debug_options_definition geometry_cache_debug_options = { false, false, false, false, false, false, false };

/* The names are ours. */
static IDirect3DVertexBuffer9 **g_old_vertex_buffers;
static long g_old_vertex_buffer_count;
static IDirect3DIndexBuffer9 **g_old_index_buffers;
static long g_old_index_buffer_count;
static unsigned long g_old_buffers_start_milliseconds;
static bool g_geometry_cache_unused_flag;
static bool g_free_old_buffers_running;
static HANDLE g_free_old_buffers_thread;

/* Nothing uses these two any more. */
s_status_line geometry_cache_status_lines[k_geometry_cache_status_line_count];
s_status_line geometry_cache_usage_status_lines[k_geometry_cache_usage_count];

/* ---------- code */

/* The tools have the geometry of every model in memory: there is nothing to cache. */
void geometry_cache_new(void)
{
	status_lines_initialize(debug_memory_lines, &debug_memory_display_lines, k_debug_memory_line_count);
}

void geometry_cache_delete(void)
{
}

void geometry_cache_memory_initialize(e_map_memory_configuration memory_configuration)
{
}

void geometry_cache_memory_dispose(void)
{
}

void geometry_cache_open(void)
{
}

/* Nobody calls this one: the name is a guess. A thread frees the buffers of the old map when the new one has been drawn for a while. */
void geometry_cache_free_buffers(void)
{
	if (g_free_old_buffers_thread)
	{
		g_free_old_buffers_running = false;
		WaitForSingleObject(g_free_old_buffers_thread, INFINITE);
	}

	g_free_old_buffers_thread = NULL;
	g_free_old_buffers_running = true;

	if (global_d3d_index_buffer_count > 0 && global_d3d_vertex_buffer_count > 0)
	{
		g_old_buffers_start_milliseconds = system_milliseconds();
		g_old_index_buffer_count = global_d3d_index_buffer_count;
		g_old_vertex_buffer_count = global_d3d_vertex_buffer_count;
		g_old_index_buffers = NULL;
		g_old_vertex_buffers = NULL;

		if (global_d3d_index_buffer_count > 0)
		{
			g_old_index_buffers = new IDirect3DIndexBuffer9 *[global_d3d_index_buffer_count];
			csmemcpy(g_old_index_buffers, global_d3d_index_buffers, global_d3d_index_buffer_count * sizeof(global_d3d_index_buffers[0]));
		}

		if (global_d3d_vertex_buffer_count > 0)
		{
			g_old_vertex_buffers = new IDirect3DVertexBuffer9 *[global_d3d_vertex_buffer_count];
			csmemcpy(g_old_vertex_buffers, global_d3d_vertex_buffers, global_d3d_vertex_buffer_count * sizeof(global_d3d_vertex_buffers[0]));
		}

		g_free_old_buffers_thread = CreateThread(NULL, 0, geometry_cache_free_old_buffers, NULL, 0, NULL);
	}

	csmemset(global_d3d_index_buffers, 0, sizeof(global_d3d_index_buffers));
	csmemset(global_d3d_vertex_buffers, 0, sizeof(global_d3d_vertex_buffers));
	global_d3d_index_buffer_count = 0;
	global_d3d_vertex_buffer_count = 0;
	g_index_buffer_next_index = 0;
}

static unsigned long __stdcall geometry_cache_free_old_buffers(void *parameter)
{
	long buffer_index;

	if (g_rasterizer_loading_thread)
	{
		while (g_free_old_buffers_running && WaitForSingleObject(g_rasterizer_loading_thread, k_old_buffers_sleep_milliseconds) == WAIT_TIMEOUT)
		{
		}

		if (g_free_old_buffers_running)
		{
			__int64 start_frame_index = rasterizer_globals.frame_index;

			while (rasterizer_globals.frame_index - start_frame_index < k_old_buffers_frame_count && g_free_old_buffers_running)
			{
				sleep(k_old_buffers_sleep_milliseconds);
			}
		}
	}
	else
	{
		while (system_milliseconds() - g_old_buffers_start_milliseconds < k_old_buffers_milliseconds && g_free_old_buffers_running)
		{
			sleep(k_old_buffers_sleep_milliseconds);
		}
	}

	for (buffer_index = 0; buffer_index < g_old_index_buffer_count; buffer_index++)
	{
		g_old_index_buffers[buffer_index]->Release();
		g_old_index_buffers[buffer_index] = NULL;
	}

	for (buffer_index = 0; buffer_index < g_old_vertex_buffer_count; buffer_index++)
	{
		g_old_vertex_buffers[buffer_index]->Release();
		g_old_vertex_buffers[buffer_index] = NULL;
	}

	delete[] g_old_index_buffers;
	delete[] g_old_vertex_buffers;
	g_free_old_buffers_running = false;

	return 0;
}

void geometry_cache_close(void)
{
}

bool geometry_cache_in_use(void)
{
	return false;
}

void geometry_cache_block_for_one_frame(e_geometry_block_type block_type)
{
}

void geometry_cache_update_for_render(void)
{
}

bool geometry_cache_is_blocking(void)
{
	return false;
}

void geometry_cache_idle(void)
{
	if (debug_memory_display_lines)
	{
		tag_iterator iterator;
		long tag_index;
		long animation_size;

		debug_memory_lines[0].text.print("======================================");
		debug_memory_lines[1].text.print("total heap size (largest):  %.1f (%.1f) megs",
			(real)debug_memory_globals.current_heap_size / MEG, (real)debug_memory_globals.largest_heap_size / MEG);
		debug_memory_lines[2].text.print("total nonheap size (largest):  %.1f (%.1f) megs",
			(real)debug_memory_globals.current_nonheap_size / MEG, (real)debug_memory_globals.largest_nonheap_size / MEG);

		animation_size = 0;
		tag_iterator_new(&iterator, MODEL_ANIMATION_GRAPH_TAG);
		while ((tag_index = tag_iterator_next(&iterator)) != NONE)
		{
			animation_size += tag_size(tag_index);
		}

		debug_memory_lines[6].text.print("total animation size: %.1f megs", (real)animation_size / MEG);
		debug_memory_lines[8].text.print("======================================");
	}
	else
	{
		for (long line_index = 0; line_index < k_debug_memory_line_count; line_index++)
		{
			debug_memory_lines[line_index].text.clear();
		}
	}
}

void geometry_cache_block_new(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 722, block_info);

	block_info->runtime_cache_block_index = NONE;
	block_info->runtime_section_data_valid = false;
}

void geometry_cache_block_delete(geometry_block_info *block_info)
{
	match_assert(THIS_FILE, 735, block_info);

	block_info->runtime_cache_block_index = NONE;
}

/* Nobody calls this one nor the two behind _geometry_cache_block_query: the names follow the order of 2004. */
void geometry_cache_set_blocking(bool blocking)
{
}

bool _geometry_cache_block_query(geometry_block_info *block_info, long flags)
{
	static profile_section profile_section_geometry_cache_block_query = { "geometry_cache_block_query", NONE, true };
	c_profile_section_scoped profile_scope_geometry_cache_block_query(&profile_section_geometry_cache_block_query);
	bool result = false;

	result = true;

	return result;
}

void geometry_cache_flush(void)
{
}

void geometry_cache_flush_tag(long owner_tag_index)
{
}

void geometry_cache_clear_structure_block_pending_count(void)
{
}

long geometry_cache_get_structure_block_pending_count(void)
{
	return 0;
}

void geometry_cache_debug_render(void)
{
}

long geometry_cache_get_locked_size(void)
{
	return 0;
}

void geometry_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
}

/* Nobody calls these two and nothing reads the flag. The names are ours. */
void geometry_cache_set_unused_flag(void)
{
	g_geometry_cache_unused_flag = true;
}

void geometry_cache_unused_nothing(void)
{
}
