/*
BINK_PLAYBACK.C
*/

/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "bink/bink_sdk.h"
#include "bitmaps/bitmaps.h"
#include "cache/xbox_texture_cache.h"
#include "cseries/errors.h"
#include "input/input.h"
#include "interface/attract_mode.h"
#include "interface/event_manager.h"
#include "interface/interface.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "shaders/shader_definitions.h"
#include "sound/sound_dsound_xbox.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\bink\\bink_playback.c"

enum
{
	MAXIMUM_BINK_POINTER_BLOCKS = 16,
	BINK_MEMORY_POOL_SIZE = 4 * MEG,
	BINK_TEXTURE_HEADER_FORMAT = 0x11e29,
	CPU_PAGE_SIZE = 0x1000,
	FRAMEBUFFER_BLEND_FUNCTION_ALPHA_MULTIPLY_ADD = 7
};

/* ---------- types */

struct bink_globals
{
	unsigned long playback_flags;
	HBINK bink;
	short bink_frame_width;
	short bink_frame_height;
	boolean has_alpha;
	boolean time_to_decompress_next_frame;
	long surface_type_index;
	long surface_type;
	long bytes_per_pixel;
	D3DBaseTexture *texture;
	boolean skip_next_render;
	boolean initialized;
	struct rasterizer_dynamic_screen_geometry_parameters screen_geometry_parameters;
	void *memory_pool_base;
	long memory_pool_offset;
	long memory_pool_size;
};

/* ---------- prototypes */

static void bink_get_memory_available(char const *message);
static void *bink_alloc_permanent(unsigned long size_in_bytes);
static void *RADLINK bink_alloc(unsigned long size_in_bytes);
static void RADLINK bink_free(void *pointer);
static void bink_draw_frame(void);
static boolean bink_query_analog_controller_buttons(void);
static void bink_decompress_frame(void);

/* ---------- globals */

#ifdef DEBUG
boolean debug_bink = FALSE;
#endif
static struct bink_globals bink_globals;

/* In kilobytes. */
static long bink_memory_available = NONE;

static void *bink_pointer_list[MAXIMUM_BINK_POINTER_BLOCKS];
static long bink_pointer_count;
static struct bitmap_data bink_bitmap;
static D3DBaseTexture bink_texture_header;

/* ---------- public code */

boolean bink_playback_active(void)
{
	return bink_globals.bink != NULL;
}

boolean bink_playback_ui_rendering_inhibited(void)
{
	return TEST_FLAG(bink_globals.playback_flags, _bink_playback_dont_render_ui_bit) != 0;
}

boolean bink_playback_in_progress(void)
{
	return bink_globals.bink != NULL;
}

/* ---------- private code */

/* The message says where in the code this is, for a debugger. */
static void bink_get_memory_available(char const *message)
{
	MEMORYSTATUS status;

	csmemset(&status, 0, sizeof(status));
	status.dwLength = sizeof(status);
	GlobalMemoryStatus(&status);

	bink_memory_available = status.dwAvailPhys >> 10;
}

static void *bink_alloc_permanent(unsigned long size_in_bytes)
{
	char *pointer = (char *)bink_globals.memory_pool_base + bink_globals.memory_pool_size - size_in_bytes;

	bink_globals.memory_pool_size -= size_in_bytes;

	return pointer;
}

static void *RADLINK bink_alloc(unsigned long size_in_bytes)
{
	char *pointer;

	bink_get_memory_available("begin bink_alloc");

	if (bink_pointer_count > 0 && !bink_pointer_list[0])
	{
		short pointer_index;

		for (pointer_index = 0; pointer_index < bink_pointer_count; pointer_index++)
		{
			match_vassert(THIS_FILE, 493, !bink_pointer_list[pointer_index], "### FATAL_ERROR bink just confused the hell out of me (1)");
		}

		bink_pointer_count = 0;
		bink_globals.memory_pool_offset = 0;
	}

	pointer = (char *)bink_globals.memory_pool_base + bink_globals.memory_pool_offset;
	bink_globals.memory_pool_offset += size_in_bytes;
	match_vassert(THIS_FILE, 507, bink_globals.memory_pool_offset <= bink_globals.memory_pool_size,
		csprintf(temporary, "### FATAL_ERROR bink needs more memory (requested %d bytes over the %d-byte limit)",
			bink_globals.memory_pool_offset - bink_globals.memory_pool_size, bink_globals.memory_pool_size));
	match_vassert(THIS_FILE, 508, bink_pointer_count < MAXIMUM_BINK_POINTER_BLOCKS, "### FATAL_ERROR bink needs more pointer blocks");
	bink_pointer_list[bink_pointer_count++] = pointer;

	bink_get_memory_available("end bink_alloc");

	return pointer;
}

static void RADLINK bink_free(void *pointer)
{
	long pointer_index;

	bink_get_memory_available("begin bink_free");

	for (pointer_index = 0; pointer_index < bink_pointer_count; pointer_index++)
	{
		if (bink_pointer_list[pointer_index] == pointer)
		{
			bink_pointer_list[pointer_index] = NULL;
			break;
		}
	}
	match_vassert(THIS_FILE, 533, pointer_index < bink_pointer_count, "### FATAL_ERROR bink just confused the hell out of me (2)");

	bink_get_memory_available("end bink_free");
}

static void bink_draw_frame(void)
{
	long dynamic_vertex_buffer_index = rasterizer_dynamic_vertices_new(_rasterizer_vertex_type_dynamic_screen, 4);

	if (dynamic_vertex_buffer_index != NONE)
	{
		struct dynamic_screen_vertex *vertices = rasterizer_dynamic_vertices_lock(dynamic_vertex_buffer_index);
		rectangle2d bounds;
		short vertex_index;

		match_assert(THIS_FILE, 586, vertices);

		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_full_screen_bit))
		{
			bounds = rasterizer_globals.screen_bounds;
		}
		else
		{
			short width = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
			short height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

			bounds.x0 = (width - bink_globals.bink_frame_width) / 2;
			bounds.x1 = (width + bink_globals.bink_frame_width) / 2;
			bounds.y0 = (height - bink_globals.bink_frame_height) / 2;
			bounds.y1 = (height + bink_globals.bink_frame_height) / 2;
		}

		for (vertex_index = 0; vertex_index < 4; vertex_index++)
		{
			real u = ((vertex_index ^ (vertex_index >> 1)) & 1) ? (real)bink_globals.bink_frame_width : 0.0f;
			real v = (vertex_index & 2) ? (real)bink_globals.bink_frame_height : 0.0f;
			real x = ((vertex_index ^ (vertex_index >> 1)) & 1) ? (real)bounds.x1 : (real)bounds.x0;
			real y = (vertex_index & 2) ? (real)bounds.y1 : (real)bounds.y0;

			vertices[vertex_index].position.x = x;
			vertices[vertex_index].position.y = y;
			vertices[vertex_index].texcoord.x = u;
			vertices[vertex_index].texcoord.y = v;
			vertices[vertex_index].color = 0xFFFFFFFF;
		}

		rasterizer_dynamic_vertices_unlock(dynamic_vertex_buffer_index);
		/* a negative triangle buffer index is the number of vertices of each primitive */
		rasterizer_dynamic_screen_geometry_draw(&bink_globals.screen_geometry_parameters, -4, dynamic_vertex_buffer_index, 2);
		rasterizer_dynamic_vertices_delete(dynamic_vertex_buffer_index);
	}
}

static boolean bink_query_analog_controller_buttons(void)
{
	boolean button_down = FALSE;
	short gamepad_index;

	for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
	{
		struct gamepad_state const *state;

		if (button_down)
		{
			break;
		}

		state = input_get_gamepad_state(gamepad_index);

		if (state)
		{
			if (state->button_frames[_gamepad_binary_button_start] == 1)
			{
				button_down = TRUE;
			}
			else if (state->button_frames[_gamepad_binary_button_back] == 1)
			{
				button_down = TRUE;
			}
			else
			{
				short button_index;

				for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS; button_index++)
				{
					if (state->button_frames[button_index] == 1)
					{
						button_down = TRUE;
						break;
					}
				}
			}
		}
	}

	return button_down;
}

/* ---------- public code */

void bink_playback_initialize(void)
{
	csmemset(&bink_globals, 0, sizeof(bink_globals));
	RADSetMemory(bink_alloc, bink_free);
	bink_globals.initialized = TRUE;
}

/* ---------- private code */

static void bink_decompress_frame(void)
{
	D3DLOCKED_RECT locked_rect;

	BinkDoFrame(bink_globals.bink);

	IDirect3DTexture8_LockRect((IDirect3DTexture8 *)bink_globals.texture, 0, &locked_rect, NULL, 0);
	BinkCopyToBuffer(bink_globals.bink, locked_rect.pBits, locked_rect.Pitch, bink_globals.bink->Height, 0, 0, bink_globals.surface_type | BINKCOPYALL);
	IDirect3DTexture8_UnlockRect((IDirect3DTexture8 *)bink_globals.texture, 0);
}

/* ---------- public code */

void bink_playback_stop(void)
{
	if (bink_globals.initialized)
	{
		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_prevent_events_to_ui_bit))
		{
			event_manager_suppress(FALSE);
		}

		if (bink_globals.texture)
		{
			texture_cache_return_memory();
			bink_globals.texture = NULL;
		}

		if (bink_globals.bink)
		{
			BinkClose(bink_globals.bink);
			bink_globals.bink = NULL;
		}

		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_return_to_main_menu_when_finished_bit))
		{
			main_menu_load();
		}

		bink_globals.playback_flags = 0;
		attract_mode_reset_timer();
	}
}

void bink_playback_dispose(void)
{
	bink_playback_stop();
	csmemset(&bink_globals, 0, sizeof(bink_globals));
}

void bink_playback_update(void)
{
	if (bink_globals.bink)
	{
		boolean stop_playback = FALSE;

		bink_globals.time_to_decompress_next_frame = !BinkWait(bink_globals.bink);

		if (TEST_FLAG(bink_globals.playback_flags, _bink_playback_button_click_stops_movie_bit))
		{
			stop_playback = bink_query_analog_controller_buttons();
		}

		if (!stop_playback)
		{
			if (bink_globals.time_to_decompress_next_frame)
			{
				BinkNextFrame(bink_globals.bink);
			}

			stop_playback = bink_globals.bink->FrameNum == bink_globals.bink->Frames - 1 &&
				!TEST_FLAG(bink_globals.playback_flags, _bink_playback_loop_bit);
		}

		if (stop_playback)
		{
			bink_playback_stop();
		}
	}
}

void bink_playback_render(void)
{
	if (bink_globals.bink)
	{
		if (bink_globals.skip_next_render)
		{
			bink_globals.skip_next_render = FALSE;
			return;
		}

		if (bink_globals.time_to_decompress_next_frame)
		{
			bink_decompress_frame();
		}

		bink_draw_frame();
	}
}

void bink_playback_start(char const *full_pathname, unsigned long flags)
{
	bink_get_memory_available("entering bink code...");

	if (bink_globals.initialized)
	{
		match_vassert(THIS_FILE, 279, !bink_globals.bink, "there is already a bink movie being played");

		bink_globals.memory_pool_size = BINK_MEMORY_POOL_SIZE;
		bink_globals.memory_pool_offset = 0;
		bink_globals.memory_pool_base = texture_cache_steal_memory(bink_globals.memory_pool_size);

		if (bink_globals.memory_pool_base)
		{
			struct IDirectSound *dsound;
			boolean success;

			dsound = dsound_get();
			success = FALSE;
			if (dsound)
			{
				bink_get_memory_available("begin BinkSoundUseDirectSound");
				if (BinkSoundUseDirectSound(dsound))
				{
					success = TRUE;
				}
				bink_get_memory_available("end BinkSoundUseDirectSound");
			}
			if (!success)
			{
				error(_error_silent, "### ERROR no DirectSound for bink");
			}

			bink_get_memory_available("begin BinkOpen");
			bink_globals.bink = BinkOpen(full_pathname, 0);
			bink_get_memory_available("end BinkOpen");

			if (bink_globals.bink)
			{
				long frame_memory_size = (bink_globals.bink->Height * bink_globals.bink->Width * 4 + CPU_PAGE_SIZE - 1) & ~(CPU_PAGE_SIZE - 1);
				byte *frame_memory = bink_alloc_permanent(frame_memory_size);

				csmemset(frame_memory, 0, frame_memory_size);

				bink_get_memory_available("begin XPhysicalProtect");
				XPhysicalProtect(frame_memory, frame_memory_size, PAGE_READWRITE | PAGE_WRITECOMBINE);
				bink_get_memory_available("end XPhysicalProtect");

				bink_globals.bink_frame_width = (short)bink_globals.bink->Width;
				bink_globals.bink_frame_height = (short)bink_globals.bink->Height;
				bink_globals.surface_type_index = 0;
				bink_globals.surface_type = BINKSURFACE32;
				bink_globals.bytes_per_pixel = 4;
				bink_globals.has_alpha = FALSE;
				bink_globals.texture = NULL;

				bink_texture_header.Common = D3DCOMMON_TYPE_TEXTURE | 1;
				bink_texture_header.Data = 0;
				bink_texture_header.Lock = 0;
				bink_texture_header.Size = (((((unsigned long)(bink_globals.bink_frame_width * 4) >> 6) - 1) << 12 |
					(bink_globals.bink_frame_height - 1)) << 12) | (bink_globals.bink_frame_width - 1);
				bink_texture_header.Format = BINK_TEXTURE_HEADER_FORMAT;
				IDirect3DBaseTexture8_Register(&bink_texture_header, frame_memory);

				csmemset(&bink_globals.screen_geometry_parameters, 0, sizeof(bink_globals.screen_geometry_parameters));
				bink_globals.screen_geometry_parameters.map_texture_scale[0].i = 1.0f;
				bink_globals.screen_geometry_parameters.map_texture_scale[0].j = 1.0f;
				bink_globals.screen_geometry_parameters.map_scale[0].i = 1.0f;
				bink_globals.screen_geometry_parameters.map_scale[0].j = 1.0f;
				bink_globals.screen_geometry_parameters.meter_parameters = NULL;
				bink_globals.screen_geometry_parameters.point_sampled = FALSE;
				bink_globals.screen_geometry_parameters.framebuffer_blend_function = FRAMEBUFFER_BLEND_FUNCTION_ALPHA_MULTIPLY_ADD;

				bink_bitmap.signature = BITMAP_SIGNATURE;
				bink_bitmap.width = bink_globals.bink_frame_width;
				bink_bitmap.height = bink_globals.bink_frame_height;
				bink_bitmap.depth = 1;
				bink_bitmap.type = _bitmap_type_2d;
				bink_bitmap.format = _bitmap_format_x8r8g8b8;
				bink_bitmap.flags = FLAG(_bitmap_linear_bit);
				bink_bitmap.pixels_size = bitmap_format_get_bits_per_pixel(bink_bitmap.format) * bink_bitmap.width * bink_bitmap.height / 8;
				bink_bitmap.tag_index = NONE;
				bink_bitmap.cache_block_index = NONE;
				bink_bitmap.hardware_format = bink_globals.texture;
				bink_bitmap.base_address = (void *)NONE;
				bink_globals.screen_geometry_parameters.map[0] = NULL;
				bink_globals.skip_next_render = TRUE;

				bink_globals.playback_flags = flags;
				if (TEST_FLAG(flags, _bink_playback_prevent_events_to_ui_bit))
				{
					bink_get_memory_available("begin event_manager");
					event_manager_flush();
					event_manager_suppress(TRUE);
					bink_get_memory_available("end event_manager");
				}

			}
			else
			{
				error(_error_silent, "### ERROR failed to open bink file '%s'", full_pathname);
				texture_cache_return_memory();
			}
		}
		else
		{
			error(0, "### ERROR bink failed to fucking steal some fucking memory from the fucking texture cache");
			texture_cache_return_memory();
		}
	}
}
