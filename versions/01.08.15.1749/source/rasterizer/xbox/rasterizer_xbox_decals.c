/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "bitmaps/bitmap_macros.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_decals.c"

enum
{
	MAXIMUM_DECAL_VERTICES_PER_MAP = 10240,
	MAXIMUM_DECALS_PER_MAP = 2048
};

/* ---------- structures */

struct decal_vertex
{
	real_point3d position;
	unsigned long texcoord;
};

struct shader_decal_map
{
	word flags;
	short type;
	short framebuffer_blend_function;
	word pad;
	long unused1[5];
	struct tag_reference map;
	long unused2[5];
};

/* ---------- prototypes */

static void rasterizer_decal_vertices_purge_proc(long cache_index);
static boolean rasterizer_decal_vertices_locked_proc(long cache_index);

/* ---------- globals */

static short local_layer= 0;
static long local_bitmap_group_index= 0;
static short local_bitmap_index= 0;
static short local_framebuffer_blend_function= 0;
static IDirect3DVertexBuffer8 *local_d3d_vertex_buffer= NULL;
static struct lruv_cache *local_vertex_cache= NULL;
static boolean locked_warning_issued= FALSE;
static boolean permanent_warning_issued= FALSE;
static boolean local_filthy_decal_fog_hack_enabled= FALSE;
static long last_decal_index_queried_by_lruv_cache= NONE;

/* ---------- private code */

static void rasterizer_decal_vertices_purge_proc(
	long cache_index)
{
	long decal_index= cache_index;

	match_assert(THIS_FILE, 29, lruv_has_locked_proc(local_vertex_cache));
	match_assert(THIS_FILE, 30, decal_index);
	match_assert(THIS_FILE, 31, decal_index!=NONE);
	match_assert(THIS_FILE, 32, decal_index!=0);

#ifdef DEBUG
	if (TEST_FLAG(DATUM_GET(global_decal_data, decal_index, struct decal_datum)->flags, _decal_locked_bit) && !locked_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting locked decal (#%d, queried=#%d) in rasterizer -- tell Bernie!!", decal_index, last_decal_index_queried_by_lruv_cache);
		locked_warning_issued= TRUE;
	}

	if (TEST_FLAG(DATUM_GET(global_decal_data, decal_index, struct decal_datum)->flags, _decal_permanent_bit) && !permanent_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting permanent decal (#%d, queried=#%d) in rasterizer -- tell Bernie!!", decal_index, last_decal_index_queried_by_lruv_cache);
		permanent_warning_issued= TRUE;
	}
#endif

	decal_delete(decal_index);
}

static boolean rasterizer_decal_vertices_locked_proc(
	long cache_index)
{
	long decal_index= cache_index;
	boolean locked;
	word flags;

	match_assert(THIS_FILE, 71, decal_index);
	match_assert(THIS_FILE, 72, decal_index!=NONE);
	match_assert(THIS_FILE, 73, decal_index!=0);

	flags= DATUM_GET(global_decal_data, decal_index, struct decal_datum)->flags;
	locked= TEST_FLAG(flags, _decal_locked_bit) || TEST_FLAG(flags, _decal_permanent_bit);

	last_decal_index_queried_by_lruv_cache= decal_index;

	return locked;
}

/* ---------- public code */

void _rasterizer_decals_initialize(
	void)
{
	match_assert(THIS_FILE, 89, global_d3d_device);

	local_d3d_vertex_buffer= (IDirect3DVertexBuffer8 *)match_malloc(THIS_FILE, 91, sizeof(IDirect3DVertexBuffer8));
	match_assert(THIS_FILE, 92, local_d3d_vertex_buffer);
	local_d3d_vertex_buffer->Common= D3DCOMMON_TYPE_VERTEXBUFFER | 1;
	local_d3d_vertex_buffer->Data= (unsigned long)game_state_gpu_malloc("decal vertices", NULL, MAXIMUM_DECAL_VERTICES_PER_MAP*sizeof(struct decal_vertex));
	local_d3d_vertex_buffer->Lock= 0;
	match_assert(THIS_FILE, 96, local_d3d_vertex_buffer->Data);

	IDirect3DVertexBuffer8_Register(local_d3d_vertex_buffer, NULL);

	local_vertex_cache= game_state_lruv_cache_new("decal vertex cache", MAXIMUM_DECAL_VERTICES_PER_MAP*sizeof(struct decal_vertex)/64, 6,
		MAXIMUM_DECALS_PER_MAP, rasterizer_decal_vertices_purge_proc, rasterizer_decal_vertices_locked_proc);
	match_assert(THIS_FILE, 106, local_vertex_cache);
}

void _rasterizer_decals_update_function_pointers(
	void)
{
	match_assert(THIS_FILE, 116, local_vertex_cache);

	lruv_update_function_pointers(local_vertex_cache, rasterizer_decal_vertices_purge_proc, rasterizer_decal_vertices_locked_proc);
}

void _rasterizer_decals_initialize_for_new_map(
	void)
{
}

void _rasterizer_decals_dispose_from_old_map(
	void)
{
	match_assert(THIS_FILE, 131, local_vertex_cache);

	decals_unlock(TRUE);
	lruv_flush(local_vertex_cache);
}

void _rasterizer_decals_flush(
	void)
{
	match_assert(THIS_FILE, 142, local_vertex_cache);

	decals_unlock(FALSE);
	lruv_flush(local_vertex_cache);
}

void _rasterizer_decals_dispose(
	void)
{
	match_assert(THIS_FILE, 153, local_vertex_cache);
	match_assert(THIS_FILE, 154, local_d3d_vertex_buffer);
	match_assert(THIS_FILE, 155, global_d3d_device);

	if (local_d3d_vertex_buffer)
	{
		IDirect3DVertexBuffer8_Release(local_d3d_vertex_buffer);
		local_d3d_vertex_buffer= NULL;
	}

	lruv_delete(local_vertex_cache);
}

void rasterizer_decal_vertices_begin_update(
	void)
{
	BYTE *vertices;

	match_assert(THIS_FILE, 170, global_d3d_device);

	lruv_idle(local_vertex_cache);
	IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, 0, MAXIMUM_DECAL_VERTICES_PER_MAP*sizeof(struct decal_vertex), &vertices, 0);
}

void rasterizer_decal_vertices_end_update(
	void)
{
}

long _rasterizer_decal_vertices_new(
	long cache_size)
{
	match_assert(THIS_FILE, 201, cache_size>sizeof(struct decal_vertex));
	match_assert(THIS_FILE, 202, cache_size%sizeof(struct decal_vertex)==0);

	return lruv_block_new(local_vertex_cache, cache_size);
}

void *_rasterizer_decal_vertices_lock(
	long cache_index,
	long cache_size)
{
	void *result= NULL;

	match_assert(THIS_FILE, 214, cache_index!=NONE);
	match_assert(THIS_FILE, 215, local_vertex_cache);
	match_assert(THIS_FILE, 216, global_d3d_device);

	{
		unsigned long cache_offset= lruv_block_get_address(local_vertex_cache, cache_index);

		IDirect3DVertexBuffer8_Lock(local_d3d_vertex_buffer, cache_offset, cache_size, (BYTE **)&result, D3DLOCK_READONLY);
	}

	return result;
}

void _rasterizer_decal_vertices_unlock(
	void)
{
	IDirect3DVertexBuffer8_Unlock(local_d3d_vertex_buffer);
}

void _rasterizer_decal_vertices_delete(
	long cache_index)
{
	match_assert(THIS_FILE, 256, cache_index!=NONE);
	match_assert(THIS_FILE, 257, local_vertex_cache);

	lruv_block_delete(local_vertex_cache, cache_index);
}

void _rasterizer_decals_begin(
	short layer)
{
	match_assert(THIS_FILE, 277, global_d3d_device);

	{
		short const decal_profiles[NUMBER_OF_DECAL_LAYERS]= { 9, 10, 6, 7, 20 };

		if (layer>=0 && layer<NUMBER_OF_DECAL_LAYERS)
		{
			rasterizer_profile_begin(decal_profiles[layer]);
		}
	}

	local_layer= layer;

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_decals)
	{
		match_assert(THIS_FILE, 301, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

		local_framebuffer_blend_function= NONE;
		local_bitmap_index= NONE;
		local_bitmap_group_index= NONE;

		local_filthy_decal_fog_hack_enabled= FALSE;

		rasterizer_set_texture(0, 0, 1, NONE, 0);

		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, *(DWORD *)&rasterizer_debug_options.zbias);

		if (layer==_decal_layer_alpha_tested)
		{
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 127);
			rasterizer_set_stencil_mode(4);
		}
		else
		{
			if (rasterizer_debug_options.filthy_decal_fog_hack_enabled && global_window_parameters.fog.atmospheric_maximum_density==1.0f)
			{
				local_filthy_decal_fog_hack_enabled= TRUE;
			}

			if (local_filthy_decal_fog_hack_enabled)
			{
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0);
			}
			else
			{
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			}
		}

		rasterizer_set_vertex_shader_permutation(2, _rasterizer_vertex_type_decal, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);

		if (local_filthy_decal_fog_hack_enabled)
		{
			pixel_shader.definition.PSCombinerCount= 3;
			pixel_shader.definition.PSConstant0[0]= 0x01000000;
			pixel_shader.definition.PSAlphaInputs[2]= 0x1C151115;
			pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		}
		else
		{
			pixel_shader.definition.PSCombinerCount= 2;
		}

		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);

		IDirect3DDevice8_SetStreamSource(global_d3d_device, 0, local_d3d_vertex_buffer, sizeof(struct decal_vertex));
	}
}

void _rasterizer_decals_draw(
	short cluster_index)
{
	boolean success= TRUE;

	match_assert(THIS_FILE, 402, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_decals)
	{
		long decal_index= decal_get_first_decal_index(cluster_index, local_layer);

		while (decal_index!=NONE)
		{
			struct decal_datum *decal= DATUM_GET(global_decal_data, decal_index, struct decal_datum);
			struct decal_definition *definition= (struct decal_definition *)tag_get(DECAL_DEFINITION_TAG, decal->definition_index);
			struct shader_decal_map *shader= (struct shader_decal_map *)(definition->shader + 0x28);

			if (local_framebuffer_blend_function!=shader->framebuffer_blend_function)
			{
				local_framebuffer_blend_function= shader->framebuffer_blend_function;

				if (local_framebuffer_blend_function==1 || local_framebuffer_blend_function==2)
				{
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _all_channels));
				}
				else
				{
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
				}

				switch (local_framebuffer_blend_function)
				{
				case 3:
				case 4:
				case 6:
					pixel_shader.definition.PSRGBInputs[0]= 0x08040000;
					pixel_shader.definition.PSRGBInputs[1]= 0x340C0000;
					break;
				case 1:
				case 5:
					pixel_shader.definition.PSRGBInputs[0]= 0x28240820;
					pixel_shader.definition.PSRGBInputs[1]= 0x340C1420;
					pixel_shader.definition.PSAlphaInputs[1]= 0x341C1420;
					break;
				case 2:
					pixel_shader.definition.PSRGBInputs[0]= 0xA8240820;
					pixel_shader.definition.PSRGBInputs[1]= 0x340C14A0;
					pixel_shader.definition.PSAlphaInputs[1]= 0x341C14A0;
					break;
				case 0:
					pixel_shader.definition.PSRGBInputs[0]= 0x08040000;
					pixel_shader.definition.PSRGBInputs[1]= 0x200C0000;
					pixel_shader.definition.PSAlphaInputs[1]= 0x34180000;
					break;
				case 7:
					pixel_shader.definition.PSRGBInputs[0]= 0x08040000;
					pixel_shader.definition.PSRGBInputs[1]= 0x340C0000;
					pixel_shader.definition.PSAlphaInputs[1]= 0x34180000;
					break;
				default:
					match_vassert(THIS_FILE, 462, FALSE, "### ERROR unsupported framebuffer blend function");
					break;
				}

				rasterizer_set_framebuffer_blend_function(local_framebuffer_blend_function);
				rasterizer_set_pixel_shader(&pixel_shader);

				if (rasterizer_debug_options.statistics_mode==2)
				{
					rasterizer_frame_statistics.unknown_58++;
				}
			}

			if (local_bitmap_group_index!=shader->map.index || local_bitmap_index!=decal->bitmap_index)
			{
				local_bitmap_group_index= shader->map.index;
				local_bitmap_index= decal->bitmap_index;

				rasterizer_set_texture(0, 0, 1, local_bitmap_group_index, local_bitmap_index);

				if (rasterizer_debug_options.statistics_mode==2)
				{
					rasterizer_frame_statistics.unknown_5C++;
				}
			}

			if (success)
			{
				unsigned long vertex_data_offset= lruv_block_get_address(local_vertex_cache, decal_index);
				pixel32 color= decal->color;
				unsigned long intensity= ((color>>24)*decal->intensity + 127)>>8;

				match_assert(THIS_FILE, 502, intensity<=PIXEL32_COMPONENT_MASK);
				match_assert(THIS_FILE, 503, vertex_data_offset%sizeof(struct decal_vertex)==0);

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData4ub(global_d3d_device, 9, (BYTE)(color>>16), (BYTE)(color>>8), (BYTE)color, (BYTE)(PIXEL32_COMPONENT_MASK - intensity)));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_DrawPrimitive(global_d3d_device, D3DPT_QUADLIST, vertex_data_offset/sizeof(struct decal_vertex), decal->quad_count));

				if (rasterizer_debug_options.statistics_mode==2)
				{
					rasterizer_frame_statistics.unknown_54++;
					rasterizer_frame_statistics.unknown_50+= decal->quad_count*2;
					rasterizer_frame_statistics.unknown_4C+= decal->quad_count*4;
				}
			}

			decal_index= decal->next_decal_index;
		}

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_decals_draw failed");
		}
	}
}

void _rasterizer_decals_end(
	void)
{
	if (local_layer==_decal_layer_alpha_tested)
	{
		rasterizer_set_stencil_mode(2);
	}

	{
		short const decal_profiles[NUMBER_OF_DECAL_LAYERS]= { 9, 10, 6, 7, 20 };

		if (local_layer>=0 && local_layer<NUMBER_OF_DECAL_LAYERS)
		{
			rasterizer_profile_end(decal_profiles[local_layer]);
		}
	}
}
