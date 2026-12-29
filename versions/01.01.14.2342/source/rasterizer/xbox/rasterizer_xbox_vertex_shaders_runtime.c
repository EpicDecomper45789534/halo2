/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_vertex_shaders_runtime.c"

enum
{
	NUMBER_OF_PACKED_VERTEX_SHADERS = 3,
	MAXIMUM_PACKED_VERTEX_SHADER_INSTRUCTIONS = 136
};

/* ---------- structures */

struct packed_vertex_shader
{
	short vertex_shader_index;
	boolean loaded;
	long offset;
};

/* ---------- globals */

static short current_vertex_shader_index= NONE;

static struct packed_vertex_shader packed_shaders[NUMBER_OF_PACKED_VERTEX_SHADERS]=
{
	{ 10 },
	{ 9 },
	{ 27 }
};

/* ---------- public code */

void rasterizer_set_vertex_shader_permutation(
	short vertex_shader_index,
	short vertex_type,
	short permutation_index)
{
	short const *translation_table= NULL;
	boolean success= TRUE;
	short permutation_count= 1;

	match_assert(THIS_FILE, 135, vertex_shader_index>=0 && vertex_shader_index<NUMBER_OF_VERTEX_SHADERS);

	switch (vertex_shader_index)
	{
	case 0:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 0 },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 1:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 1 },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 4:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][2]=
		{
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ 4, 3 },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
		};

		translation_table= &table[0][0];
		permutation_count= 2;
		break;
	}
	case 38:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 38 },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 65:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][4]=
		{
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ 65, 2, 12, 66 },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
		};

		translation_table= &table[0][0];
		permutation_count= 4;
		break;
	}
	case 56:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 56 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 16:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 16 },
			{ 16 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 49:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 49 },
			{ 49 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 29:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 29 },
			{ 29 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 40:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 40 },
			{ 40 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 21:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][3]=
		{
			{ 21, 41, 59 },
			{ 21, 41, 59 },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
		};

		translation_table= &table[0][0];
		permutation_count= 3;
		break;
	}
	case 58:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 58 },
			{ 58 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 42:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][3]=
		{
			{ 26, 42, 44 },
			{ 26, 42, 44 },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
		};

		translation_table= &table[0][0];
		permutation_count= 3;
		break;
	}
	case 51:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 51 },
			{ 51 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 6:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 6 },
			{ 6 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 8:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 8 },
			{ 8 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 37:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][6]=
		{
			{ 37, 7, 54, 55, 53, 52 },
			{ 37, 7, 54, 55, 53, 52 },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
		};

		translation_table= &table[0][0];
		permutation_count= 6;
		break;
	}
	case 10:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][4]=
		{
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ 17, 10, 9, 27 },
			{ 17, 10, 9, 27 },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE },
		};

		translation_table= &table[0][0];
		permutation_count= 4;
		break;
	}
	case 64:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 64 },
			{ 64 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 39:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 39 },
			{ 39 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 13:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 13 },
			{ 13 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 5:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 5 },
			{ 5 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 24:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][6]=
		{
			{ 24, 48, 34, 19, 35, NONE },
			{ 24, 48, 34, 19, 35, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ 47, 60, 57, 45, 62, 31 },
			{ 47, 60, 57, 45, 62, 31 },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
			{ NONE, NONE, NONE, NONE, NONE, NONE },
		};

		translation_table= &table[0][0];
		permutation_count= 6;
		break;
	}
	case 20:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 20 },
			{ 20 },
			{ NONE },
			{ NONE },
			{ 18 },
			{ 18 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 23:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 23 },
			{ 23 },
			{ NONE },
			{ NONE },
			{ 14 },
			{ 14 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 46:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 46 },
			{ 46 },
			{ NONE },
			{ NONE },
			{ 30 },
			{ 30 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 43:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][3]=
		{
			{ 28, 43, 61 },
			{ 28, 43, 61 },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ 63, 36, NONE },
			{ 63, 36, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
			{ NONE, NONE, NONE },
		};

		translation_table= &table[0][0];
		permutation_count= 3;
		break;
	}
	case 25:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 25 },
			{ 25 },
			{ NONE },
			{ NONE },
			{ 50 },
			{ 50 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 22:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ 22 },
			{ 22 },
			{ NONE },
			{ NONE },
			{ 32 },
			{ 32 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 15:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][1]=
		{
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ 15 },
			{ 15 },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
			{ NONE },
		};

		translation_table= &table[0][0];
		break;
	}
	case 33:
	{
		static short const table[NUMBER_OF_RASTERIZER_VERTEX_TYPES][2]=
		{
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ NONE, NONE },
			{ 33, 11 },
		};

		translation_table= &table[0][0];
		permutation_count= 2;
		break;
	}
	default:
		match_vassert(THIS_FILE, 876, FALSE, "### ERROR unsupported vertex shader");
		break;
	}

	match_assert(THIS_FILE, 879, vertex_type>=0 && vertex_type<NUMBER_OF_RASTERIZER_VERTEX_TYPES);
	match_assert(THIS_FILE, 880, permutation_index>=0 && permutation_index<permutation_count);
	match_assert(THIS_FILE, 881, translation_table[vertex_type*permutation_count + permutation_index]!=NONE);
	vertex_shader_index= translation_table[vertex_type*permutation_count + permutation_index];

	if (vertex_shader_index!=current_vertex_shader_index)
	{
		short packed_shader_index;

		if (!packed_shaders[1].offset)
		{
			long offset= 0;

			for (packed_shader_index= 0; packed_shader_index<NUMBER_OF_PACKED_VERTEX_SHADERS; packed_shader_index++)
			{
				UINT size;

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_GetVertexShaderSize(global_d3d_device, vertex_shader_table[packed_shaders[packed_shader_index].vertex_shader_index].handle, &size));
				packed_shaders[packed_shader_index].offset= offset;
				offset+= size;
			}

			match_vassert(THIS_FILE, 930, offset<=MAXIMUM_PACKED_VERTEX_SHADER_INSTRUCTIONS, "### ERROR packed vertex shaders don't fit in GPU memory");
		}

		for (packed_shader_index= 0; packed_shader_index<NUMBER_OF_PACKED_VERTEX_SHADERS; packed_shader_index++)
		{
			if (vertex_shader_index==packed_shaders[packed_shader_index].vertex_shader_index)
			{
				break;
			}
		}

		if (packed_shader_index<NUMBER_OF_PACKED_VERTEX_SHADERS)
		{
			if (packed_shaders[packed_shader_index].loaded)
			{
				long offset= packed_shaders[packed_shader_index].offset;

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SelectVertexShader(global_d3d_device, 0L, (UINT)offset));
			}
			else
			{
				long handle= vertex_shader_table[packed_shaders[packed_shader_index].vertex_shader_index].handle;
				long offset= packed_shaders[packed_shader_index].offset;

				match_vassert(THIS_FILE, 956, handle, "### ERROR vertex shader was not valid");
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_LoadVertexShader(global_d3d_device, (DWORD)handle, (UINT)offset));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SelectVertexShader(global_d3d_device, (DWORD)handle, (UINT)offset));
				packed_shaders[packed_shader_index].loaded= TRUE;
			}
		}
		else
		{
			long handle= vertex_shader_table[vertex_shader_index].handle;

			match_vassert(THIS_FILE, 969, handle, "### ERROR vertex shader was not valid");
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShader(global_d3d_device, (DWORD)handle));

			for (packed_shader_index= 0; packed_shader_index<NUMBER_OF_PACKED_VERTEX_SHADERS; packed_shader_index++)
			{
				packed_shaders[packed_shader_index].loaded= FALSE;
			}

			if (rasterizer_debug_options.statistics_mode)
			{
				rasterizer_frame_statistics.unknown_158+= vertex_shader_table[vertex_shader_index].code_size;
			}
		}

		current_vertex_shader_index= vertex_shader_index;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_vertex_shader failed");
	}
}
