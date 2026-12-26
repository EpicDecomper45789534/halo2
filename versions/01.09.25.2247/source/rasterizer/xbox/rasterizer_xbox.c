/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox.c"

enum
{
	RASTERIZER_MAXIMUM_TEXTURE_STAGES = 4,
	RASTERIZER_MAXIMUM_NODES_PER_MODEL = 44
};

/* ---------- globals */

static short current_vertex_shader_index = NONE;
static short current_stencil_mode = NONE;

/* ---------- public code */

void _rasterizer_reset_state(void)
{
}

void rasterizer_spin_begin(short stall_type)
{
}

void rasterizer_spin_end(void)
{
}

void _rasterizer_windows_begin(void)
{
	match_assert(THIS_FILE, 1328, global_d3d_device);
}

void _rasterizer_window_get_fog(struct render_fog *fog)
{
	match_assert(THIS_FILE, 1437, fog);

	*fog = global_window_parameters.fog;
}

void _rasterizer_windows_end(void)
{
	match_assert(THIS_FILE, 1626, global_d3d_device);
}

void _rasterizer_set_vblank_callback(void (__cdecl *callback)(void const *))
{
	IDirect3DDevice8_SetVerticalBlankCallback(global_d3d_device, (D3DCALLBACK)callback);
}

boolean rasterizer_set_texture_bitmap_data(short stage, struct bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 1932, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);

	if (bitmap)
	{
		IDirect3DDevice8_SetTexture(global_d3d_device, stage, (IDirect3DBaseTexture8 *)texture_cache_bitmap_load(bitmap));
	}
	else
	{
		display_assert("### YOU GOT FUCKED in rasterizer_set_texture_bitmap_data", THIS_FILE, 1940, TRUE);
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return TRUE;
}

boolean rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 1955, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);

	if (bitmap_group_index != NONE)
	{
		struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap);
				success = TRUE;
			}
		}
	}

	if (!success)
	{
		display_assert("### YOU GOT FUCKED in rasterizer_set_texture_direct", THIS_FILE, 1979, TRUE);
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return success;
}

boolean rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index)
{
	boolean pending = FALSE;

	match_assert(THIS_FILE, 2000, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);

	if (bitmap_group_index != NONE)
	{
		struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				if (_texture_cache_bitmap_get_hardware_format(bitmap, FALSE, TRUE))
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap);
				}
				else
				{
					pending = TRUE;
				}

				return pending;
			}
		}
	}

	display_assert("### YOU GOT FUCKED in rasterizer_set_texture_direct_non_blocking", THIS_FILE, 2032, TRUE);
	error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);

	return pending;
}

void rasterizer_set_vertex_shader(short vertex_shader_index)
{
	match_assert(THIS_FILE, 2610, vertex_shader_index>=0);
	match_assert(THIS_FILE, 2611, vertex_shader_index<NUMBER_OF_VERTEX_SHADERS);

	if (vertex_shader_index != current_vertex_shader_index)
	{
		boolean success;

		if (vertex_shader_table[vertex_shader_index].handle != NONE)
		{
			IDirect3DDevice8_SetVertexShader(global_d3d_device, vertex_shader_table[vertex_shader_index].handle);
			success = TRUE;
			if (rasterizer_debug_options.statistics_mode)
			{
				rasterizer_frame_statistics.unknown_158 += vertex_shader_table[vertex_shader_index].code_size;
			}
		}
		else
		{
			error(_error_silent, "### ERROR vertex shader not valid (#%d)", vertex_shader_index);
			success = FALSE;
		}

		current_vertex_shader_index = vertex_shader_index;

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_set_vertex_shader failed");
		}
	}
}

void rasterizer_set_model_skinning(struct render_skinning const *skinning)
{
	static real vsh_constants__nodes[RASTERIZER_MAXIMUM_NODES_PER_MODEL * 3][4];
	short node_index;

	match_assert(THIS_FILE, 2746, skinning);
	match_assert(THIS_FILE, 2747, skinning->node_matrices);
	match_assert(THIS_FILE, 2748, skinning->node_matrix_count>0 && skinning->node_matrix_count<RASTERIZER_MAXIMUM_NODES_PER_MODEL);

	for (node_index = 0; node_index < skinning->node_matrix_count; node_index++)
	{
		real_matrix4x3 const *matrix = &skinning->node_matrices[node_index];
		real *constants = vsh_constants__nodes[node_index * 3];
		real scale = matrix->scale;

		constants[0] = scale * matrix->forward.i;
		constants[1] = scale * matrix->left.i;
		constants[2] = scale * matrix->up.i;
		constants[3] = matrix->position.x;
		constants[4] = scale * matrix->forward.j;
		constants[5] = scale * matrix->left.j;
		constants[6] = scale * matrix->up.j;
		constants[7] = matrix->position.y;
		constants[8] = scale * matrix->forward.k;
		constants[9] = scale * matrix->left.k;
		constants[10] = scale * matrix->up.k;
		constants[11] = matrix->position.z;
	}

	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -36, vsh_constants__nodes, skinning->node_matrix_count * 3);

	if (rasterizer_debug_options.statistics_mode)
	{
		*(long *)&rasterizer_frame_statistics.unknown_144[0xC] += skinning->node_matrix_count * 48;
	}
}

short rasterizer_get_stencil_mode(void)
{
	return current_stencil_mode;
}

void rasterizer_set_stencil_mode(short stencil_mode)
{
	match_assert(THIS_FILE, 3031, global_d3d_device);

	if (!rasterizer_debug_options.stencil_mask_enabled)
	{
		stencil_mode = 0;
	}

	if (stencil_mode != current_stencil_mode)
	{
		switch (stencil_mode)
		{
		case 0:
			SetRenderStateSmart(D3DRS_STENCILENABLE, FALSE);
			break;
		case 1:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
			SetRenderStateSmart(D3DRS_STENCILREF, 1);
			SetRenderStateSmart(D3DRS_STENCILMASK, 1);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 1);
			break;
		case 2:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			SetRenderStateSmart(D3DRS_STENCILREF, 0);
			SetRenderStateSmart(D3DRS_STENCILMASK, 1);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 0);
			break;
		case 3:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
			SetRenderStateSmart(D3DRS_STENCILREF, 0);
			SetRenderStateSmart(D3DRS_STENCILMASK, 1);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 0);
			break;
		case 4:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			SetRenderStateSmart(D3DRS_STENCILREF, 2);
			SetRenderStateSmart(D3DRS_STENCILMASK, 1);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 2);
			break;
		case 5:
			SetRenderStateSmart(D3DRS_STENCILENABLE, TRUE);
			SetRenderStateSmart(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
			SetRenderStateSmart(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
			SetRenderStateSmart(D3DRS_STENCILREF, 0);
			SetRenderStateSmart(D3DRS_STENCILMASK, 3);
			SetRenderStateSmart(D3DRS_STENCILWRITEMASK, 0);
			break;
		default:
			match_vassert(THIS_FILE, 3096, FALSE, "### ERROR unsupported stencil mode");
			break;
		}
		current_stencil_mode = stencil_mode;
	}
}
