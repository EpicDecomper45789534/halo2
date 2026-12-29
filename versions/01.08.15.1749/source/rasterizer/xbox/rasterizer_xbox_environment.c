/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps_inlines.h"
#include "game/game_globals.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_memory_pool.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_water.h"
#include "render/render.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_environment.c"

/* ---------- prototypes */

static void rasterizer_environment_specular_spot_light_begin(long light_index);

/* ---------- globals */

static short local_specular_light_permutation= NONE;
static real_rgb_color local_lightmap_ambient_color;
static boolean local_lightmap_missing;
static real local_specular_light_brightness;
static struct transparent_geometry_group local_group;

/* ---------- public code */

void _rasterizer_environment_lightmaps_begin(
	void)
{
	match_assert(THIS_FILE, 17, global_d3d_device);

	rasterizer_profile_begin(3);

	if ((rasterizer_debug_options.drawing_mode==0 || rasterizer_debug_options.drawing_mode==2 || rasterizer_debug_options.drawing_mode==6 ||
		rasterizer_debug_options.drawing_mode==3 || rasterizer_debug_options.drawing_mode==4 || rasterizer_debug_options.drawing_mode==7 ||
		rasterizer_debug_options.drawing_mode==5 || rasterizer_debug_options.drawing_mode==8) &&
		rasterizer_debug_options.draw_environment_lightmaps)
	{
		rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 127);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	}
}

void _rasterizer_environment_lightmap_begin(
	struct bitmap_data const *lightmap)
{
	match_assert(THIS_FILE, 68, global_d3d_device);

	if ((rasterizer_debug_options.drawing_mode==0 || rasterizer_debug_options.drawing_mode==2 || rasterizer_debug_options.drawing_mode==6 ||
		rasterizer_debug_options.drawing_mode==3 || rasterizer_debug_options.drawing_mode==4 || rasterizer_debug_options.drawing_mode==7 ||
		rasterizer_debug_options.drawing_mode==5 || rasterizer_debug_options.drawing_mode==8) &&
		rasterizer_debug_options.draw_environment_lightmaps)
	{
		if (lightmap)
		{
			rasterizer_set_texture_bitmap_data(2, (struct bitmap_data *)lightmap);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			local_lightmap_missing= FALSE;
		}
		else
		{
			IDirect3DDevice8_SetTexture(global_d3d_device, 2, NULL);
			local_lightmap_missing= TRUE;
		}

		if (rasterizer_globals.lightmap_mode>0)
		{
			if (rasterizer_globals.lightmap_mode==2)
			{
				local_lightmap_ambient_color.red= local_lightmap_ambient_color.green= local_lightmap_ambient_color.blue= rasterizer_debug_options.lightmap_ambient;
			}
			else
			{
				unsigned long seed= (unsigned long)lightmap;

				local_lightmap_ambient_color.red= real_seed_random(&seed);
				local_lightmap_ambient_color.green= real_seed_random(&seed);
				local_lightmap_ambient_color.blue= real_seed_random(&seed);
			}
		}
	}
}

void _rasterizer_environment_lightmap_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 135, global_d3d_device);

	if (rasterizer_debug_options.drawing_mode==9)
	{
		if (vertex_buffer->type==1)
		{
			struct
			{
				short vertex_shader_permutation_index;
				long pixel_shader_input;
			} vector_modes[]=
			{
				{ 0, PS_REGISTER_T0 },
				{ 0, PS_REGISTER_T1 },
				{ 0, PS_REGISTER_T2 },
				{ 0, PS_REGISTER_T3 },
				{ 1, PS_REGISTER_T0 },
				{ 1, PS_REGISTER_T1 },
				{ 1, PS_REGISTER_T2 },
				{ 1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA },
				{ 1, PS_REGISTER_T3 },
				{ NONE, NONE },
				{ 0, PS_REGISTER_V0 },
				{ 0, PS_REGISTER_V1 },
				{ 1, PS_REGISTER_V0 },
				{ 1, PS_REGISTER_V1 },
				{ 2, PS_REGISTER_V0 },
				{ 2, PS_REGISTER_V1 },
				{ 3, PS_REGISTER_V0 },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ 5, PS_REGISTER_V1 },
				{ 2, PS_REGISTER_V0 | PS_CHANNEL_ALPHA },
				{ 2, PS_REGISTER_V1 | PS_CHANNEL_ALPHA },
				{ 2, PS_REGISTER_FOG | PS_CHANNEL_ALPHA },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ 2, PS_REGISTER_T0 },
				{ 2, PS_REGISTER_T1 },
				{ 2, PS_REGISTER_T2 },
				{ 2, PS_REGISTER_T3 },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ 3, PS_REGISTER_V1 },
				{ 4, PS_REGISTER_V0 },
				{ 4, PS_REGISTER_V1 },
				{ 5, PS_REGISTER_V0 },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ NONE, NONE },
				{ 3, PS_REGISTER_R0 }
			};
			short mode= rasterizer_debug_options.pad3%1000;
			short bitmap_index= rasterizer_debug_options.pad3/1000;

			if (mode>=0 && mode<51 && vector_modes[mode].vertex_shader_permutation_index!=NONE)
			{
				boolean use_vector_map= mode==50;

				if (use_vector_map && global_rasterizer_data->test[3].index!=NONE)
				{
					rasterizer_set_texture_direct(0, global_rasterizer_data->test[3].index, 0);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
				}
				else
				{
					rasterizer_set_texture_direct(0, global_rasterizer_data->vector_normalization.index, bitmap_index);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
				}
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, bitmap_index);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, bitmap_index);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, bitmap_index);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

				rasterizer_set_vertex_shader_permutation(37, vertex_buffer->type, vector_modes[mode].vertex_shader_permutation_index);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(use_vector_map ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_CUBEMAP,
					PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);

				if (use_vector_map)
				{
					real_vector4d vsh_constants[3];

					vsh_constants[0].i= rasterizer_debug_options.pad3_scale;
					vsh_constants[0].j= 1.0f;
					vsh_constants[0].k= 1.0f;
					vsh_constants[0].l= 1.0f;
					vsh_constants[1].i= 1.0f;
					vsh_constants[1].j= 0.0f;
					vsh_constants[1].k= 0.0f;
					vsh_constants[1].l= 0.0f;
					vsh_constants[2].i= 0.0f;
					vsh_constants[2].j= 1.0f;
					vsh_constants[2].k= 0.0f;
					vsh_constants[2].l= 0.0f;

					IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);

					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(3, 0);
					pixel_shader.definition.PSConstant0[0]= 0x00ff0000;
					pixel_shader.definition.PSConstant1[0]= 0x000000ff;
					pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL);
					pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
					pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
					pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
					pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_R1, PS_REGISTER_C1);
					pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
					pixel_shader.definition.PSFinalCombinerInputsABCD= 0x18200000 | vector_modes[mode].pixel_shader_input;
				}
				else
				{
					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
					pixel_shader.definition.PSFinalCombinerInputsABCD= vector_modes[mode].pixel_shader_input;
				}

				rasterizer_set_pixel_shader(&pixel_shader);
				rasterizer_draw_dynamic_triangles_static_vertices2(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer,
					&vertex_buffer[!local_lightmap_missing]);
			}
		}
	}
	else if ((rasterizer_debug_options.drawing_mode==0 || rasterizer_debug_options.drawing_mode==2 || rasterizer_debug_options.drawing_mode==6 ||
		rasterizer_debug_options.drawing_mode==3 || rasterizer_debug_options.drawing_mode==4 || rasterizer_debug_options.drawing_mode==7 ||
		rasterizer_debug_options.drawing_mode==5 || rasterizer_debug_options.drawing_mode==8) &&
		rasterizer_debug_options.draw_environment_lightmaps)
	{
		struct shader_environment const *shader_environment;

		match_assert(THIS_FILE, 346, shader);
		match_assert(THIS_FILE, 347, vertex_buffer);
		shader_environment= (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);

		rasterizer_set_vertex_shader_permutation(16, vertex_buffer->type, shader_get_vertex_shader_permutation(shader));

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE,
			TEST_FLAG(shader_environment->environment.flags, _shader_environment_alpha_tested_bit) && rasterizer_debug_options.environment_alpha_testing_enabled);

		rasterizer_set_texture(0, 0, 3, TEST_FLAG(shader_environment->environment.flags, _shader_environment_bump_map_is_specular_mask_bit) ? NONE : shader_environment->environment.diffuse.bump_map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		rasterizer_set_texture(1, 0, 0, shader_environment->environment.self_illumination.map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		if (TEST_FLAG(shader_environment->environment.self_illumination.flags, _shader_environment_self_illumination_unfiltered_bit))
		{
			SetTextureStageStateSmart(1, D3DTSS_MAGFILTER, D3DTEXF_POINT);
			SetTextureStageStateSmart(1, D3DTSS_MINFILTER, D3DTEXF_POINT);
			SetTextureStageStateSmart(1, D3DTSS_MIPFILTER, D3DTEXF_POINT);
		}
		else
		{
			SetTextureStageStateSmart(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			SetTextureStageStateSmart(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			SetTextureStageStateSmart(1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		}

		{
			real_vector4d vsh_constants[3];

			vsh_constants[0].i= shader_environment->environment.diffuse.runtime_bump_map_scale.i;
			vsh_constants[0].j= shader_environment->environment.diffuse.runtime_bump_map_scale.j;
			vsh_constants[0].k= shader_environment->environment.self_illumination.map_scale;
			vsh_constants[0].l= 1.0f;
			vsh_constants[1].i= 1.0f;
			vsh_constants[1].j= 0.0f;
			vsh_constants[1].k= 0.0f;
			vsh_constants[1].l= 0.0f;
			vsh_constants[2].i= 0.0f;
			vsh_constants[2].j= 1.0f;
			vsh_constants[2].k= 0.0f;
			vsh_constants[2].l= 0.0f;

			shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec, &vsh_constants[1].l, &vsh_constants[2].l);

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
		}

		if (shader_environment->environment.self_illumination.map.index==NONE)
		{
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE,
				local_lightmap_missing ? PS_TEXTUREMODES_NONE : PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, 0);
			pixel_shader.definition.PSRGBInputs[0]= rasterizer_debug_options.lightmap_incident_radiosity_enabled ? 0x484b0a01 : 0x20200000;
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0);
			pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}
		else
		{
			struct shader_environment_self_illumination_properties const *illumination= &shader_environment->environment.self_illumination;
			real primary_value;
			real secondary_value;
			real plasma_value;
			real_rgb_color primary_color;
			real_rgb_color secondary_color;
			real_rgb_color plasma_on_color;
			real_rgb_color plasma_off_color;

			match_assert(THIS_FILE, 447, illumination->primary_animation_period!=0.0f);
			match_assert(THIS_FILE, 448, illumination->secondary_animation_period!=0.0f);
			match_assert(THIS_FILE, 449, illumination->plasma_animation_period!=0.0f);

			primary_value= periodic_function_evaluate(illumination->primary_animation_function,
				(global_frame_parameters.game_time_sec + illumination->primary_animation_phase)/illumination->primary_animation_period);
			secondary_value= periodic_function_evaluate(illumination->secondary_animation_function,
				(global_frame_parameters.game_time_sec + illumination->secondary_animation_phase)/illumination->secondary_animation_period);
			plasma_value= periodic_function_evaluate(illumination->plasma_animation_function,
				(global_frame_parameters.game_time_sec + illumination->plasma_animation_phase)/illumination->plasma_animation_period);

			scale_vector3d((real_vector3d const *)&illumination->primary_off_color, 1.0f - primary_value, (real_vector3d *)&primary_color);
			scale_vector3d((real_vector3d const *)&illumination->secondary_off_color, 1.0f - secondary_value, (real_vector3d *)&secondary_color);
			point_from_line3d((real_point3d const *)&primary_color, (real_vector3d const *)&illumination->primary_on_color, primary_value, (real_point3d *)&primary_color);
			point_from_line3d((real_point3d const *)&secondary_color, (real_vector3d const *)&illumination->secondary_on_color, secondary_value, (real_point3d *)&secondary_color);
			scale_vector3d((real_vector3d const *)&illumination->plasma_on_color, 1.0f, (real_vector3d *)&plasma_on_color);
			scale_vector3d((real_vector3d const *)&illumination->plasma_off_color, 1.0f, (real_vector3d *)&plasma_off_color);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D,
				local_lightmap_missing ? PS_TEXTUREMODES_NONE : PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_MUX_MSB | PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_INPUTMAPPING_HALFBIAS_NEGATE | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_INPUTMAPPING_HALFBIAS_NEGATE | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY);
			pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBInputs[1]= rasterizer_debug_options.lightmap_incident_radiosity_enabled ? 0x484b0a01 : 0x20200000;
			pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader.definition.PSConstant0[2]= 0x00ff0000;
			pixel_shader.definition.PSConstant1[2]= 0x0000ff00;
			pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
			pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_INPUTMAPPING_EXPAND_NORMAL | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_INPUTMAPPING_EXPAND_NORMAL | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_AB_CD_MUX);
			pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_R1, PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, 0);
			pixel_shader.definition.PSAlphaInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0);
			pixel_shader.definition.PSAlphaOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(plasma_value);
			pixel_shader.definition.PSConstant0[3]= real_rgb_color_to_pixel32(&primary_color);
			pixel_shader.definition.PSConstant1[3]= real_rgb_color_to_pixel32(&secondary_color);
			pixel_shader.definition.PSConstant0[4]= real_rgb_color_to_pixel32(&plasma_on_color);
			pixel_shader.definition.PSConstant1[4]= real_rgb_color_to_pixel32(&plasma_off_color);
		}

		pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(&shader_environment->environment.diffuse.material_color);

		switch (rasterizer_globals.lightmap_mode)
		{
		case 1:
			{
				real_vector4d vsh_constants[4];

				vsh_constants[0].i= 0.5f;
				vsh_constants[0].j= 0.6f;
				vsh_constants[0].k= 0.6f;
				vsh_constants[0].l= 1.0f;
				vsh_constants[1].i= 0.0f;
				vsh_constants[1].j= 0.0f;
				vsh_constants[1].k= 1.0f;
				vsh_constants[1].l= 0.1f;
				vsh_constants[2].i= 0.9f;
				vsh_constants[2].j= 0.9f;
				vsh_constants[2].k= 0.8f;
				vsh_constants[2].l= 0.0f;
				vsh_constants[3].i= 0.1f;
				vsh_constants[3].j= 0.1f;
				vsh_constants[3].k= 0.3f;
				vsh_constants[3].l= 0.0f;

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, vsh_constants, 4);
				pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ONE, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_R0);
			}
			break;

		case 2:
		case 3:
			pixel_shader.definition.PSFinalCombinerConstant1= real_rgb_color_to_pixel32(&local_lightmap_ambient_color);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ONE, PS_REGISTER_C1, PS_REGISTER_ZERO, PS_REGISTER_R0);
			break;
		}

		switch (rasterizer_debug_options.drawing_mode)
		{
		case 0:
			break;

		case 2:
		case 4:
		case 5:
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
			break;

		case 6:
		case 7:
		case 8:
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_NEGATIVE_ONE, PS_REGISTER_ONE, PS_REGISTER_ONE);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_2);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1 | PS_CHANNEL_ALPHA);
			break;

		case 3:
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, 0);
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE);
			break;

		default:
			match_vassert(THIS_FILE, 574, FALSE, "### ERROR unsupported drawing mode in environment lightmap pass");
			break;
		}

		rasterizer_set_pixel_shader(&pixel_shader);
		rasterizer_draw_dynamic_triangles_static_vertices2(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer,
			&vertex_buffer[!local_lightmap_missing]);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_2C++;
			rasterizer_frame_statistics.unknown_28+= triangle_count;
			rasterizer_frame_statistics.unknown_24+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
		}
	}
}

void _rasterizer_environment_lightmap_end(
	void)
{
}

void _rasterizer_environment_lightmaps_end(
	void)
{
	rasterizer_profile_end(3);
}

void _rasterizer_environment_diffuse_lights_begin(
	void)
{
	match_assert(THIS_FILE, 626, global_d3d_device);

	rasterizer_profile_begin(5);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_diffuse_lights)
	{
		rasterizer_set_texture_direct(2, global_rasterizer_data->distance_attenuation.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_POINT);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_POINT);
		rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_POINT);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_POINT);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_ONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_PROJECT3D, PS_TEXTUREMODES_CUBEMAP);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(4, 0);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_T2, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_R0, PS_REGISTER_C0);
		pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R1, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
	}
}

void _rasterizer_environment_diffuse_light_begin(
	long light_index)
{
	match_assert(THIS_FILE, 722, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_diffuse_lights)
	{
		struct rasterizer_light_submit_parameters const *light;
		real_matrix3x3 gel_basis;

		match_assert(THIS_FILE, 728, light_index>=0 && light_index<rasterizer_lights.light_count);
		light= &rasterizer_lights.lights[light_index];
		match_assert(THIS_FILE, 731, light->radius>0.0f);

		rasterizer_set_texture(1, 2, 1, light->definition->gel.map.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		match_assert(THIS_FILE, 747, light->definition->gel.yaw_period>0.0f);
		match_assert(THIS_FILE, 748, light->definition->gel.pitch_period>0.0f);
		match_assert(THIS_FILE, 749, light->definition->gel.roll_period>0.0f);

		{
			real_matrix4x3 matrix;
			real yaw= periodic_function_evaluate(light->definition->gel.yaw_function, global_frame_parameters.game_time_sec/light->definition->gel.yaw_period)*(2.0f*_pi);
			real pitch= periodic_function_evaluate(light->definition->gel.pitch_function, global_frame_parameters.game_time_sec/light->definition->gel.pitch_period)*(2.0f*_pi);
			real roll= periodic_function_evaluate(light->definition->gel.roll_function, global_frame_parameters.game_time_sec/light->definition->gel.roll_period)*(2.0f*_pi);

			matrix4x3_rotation_from_angles(&matrix, yaw, pitch, roll);
			matrix4x3_transform_normal(&matrix, &light->forward, &gel_basis.forward);
			matrix4x3_transform_normal(&matrix, &light->up, &gel_basis.up);
		}

		cross_product3d(&gel_basis.forward, &gel_basis.up, &gel_basis.left);
		normalize3d(&gel_basis.left);

		{
			real_vector4d vsh_constants[5];

			vsh_constants[0].i= light->position.x;
			vsh_constants[0].j= light->position.y;
			vsh_constants[0].k= light->position.z;
			vsh_constants[0].l= 0.5f/light->radius;
			vsh_constants[1].i= -gel_basis.forward.i;
			vsh_constants[1].j= -gel_basis.forward.j;
			vsh_constants[1].k= -gel_basis.forward.k;
			vsh_constants[1].l= 1.0f;
			vsh_constants[2].i= -gel_basis.left.i;
			vsh_constants[2].j= -gel_basis.left.j;
			vsh_constants[2].k= -gel_basis.left.k;
			vsh_constants[2].l= 1.0f;
			vsh_constants[3].i= -gel_basis.up.i;
			vsh_constants[3].j= -gel_basis.up.j;
			vsh_constants[3].k= -gel_basis.up.k;
			vsh_constants[3].l= 1.0f;
			vsh_constants[4].i= 0.0f;
			vsh_constants[4].j= 0.0f;
			vsh_constants[4].k= 0.0f;
			vsh_constants[4].l= 1.0f;

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, vsh_constants, 5);
		}

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSCONSTANT0_0, real_rgb_color_to_pixel32(&light->color));
	}
}

void _rasterizer_environment_diffuse_light_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 818, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_diffuse_lights)
	{
		struct shader_environment const *shader_environment;

		match_assert(THIS_FILE, 825, shader);
		shader_environment= (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);
		match_assert(THIS_FILE, 830, vertex_buffer);

		rasterizer_set_vertex_shader_permutation(49, vertex_buffer->type, shader_get_vertex_shader_permutation(shader));
		rasterizer_set_texture(0, 0, 3,
			TEST_FLAG(shader_environment->environment.flags, _shader_environment_bump_map_is_specular_mask_bit) ? NONE : shader_environment->environment.diffuse.bump_map.index,
			shader_permutation_index);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		{
			real_vector4d vsh_constants[3];

			vsh_constants[0].i= shader_environment->environment.diffuse.runtime_bump_map_scale.i;
			vsh_constants[0].j= shader_environment->environment.diffuse.runtime_bump_map_scale.j;
			vsh_constants[0].k= 1.0f;
			vsh_constants[0].l= 1.0f;
			vsh_constants[1].i= 1.0f;
			vsh_constants[1].j= 0.0f;
			vsh_constants[1].k= 0.0f;
			vsh_constants[1].l= 0.0f;
			vsh_constants[2].i= 0.0f;
			vsh_constants[2].j= 1.0f;
			vsh_constants[2].k= 0.0f;
			vsh_constants[2].l= 0.0f;

			shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec, &vsh_constants[1].l, &vsh_constants[2].l);

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
		}

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSFINALCOMBINERCONSTANT0, real_rgb_color_to_pixel32(&shader_environment->environment.diffuse.material_color));
		rasterizer_draw_dynamic_triangles_static_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_48++;
			rasterizer_frame_statistics.unknown_44+= triangle_count;
			rasterizer_frame_statistics.unknown_40+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
		}
	}
}

void _rasterizer_environment_diffuse_light_end(
	void)
{
}

void _rasterizer_environment_diffuse_lights_end(
	void)
{
	rasterizer_profile_end(5);
}

void _rasterizer_environment_diffuse_textures_begin(
	void)
{
	match_assert(THIS_FILE, 920, global_d3d_device);

	rasterizer_profile_begin(8);

	if ((rasterizer_debug_options.drawing_mode==0 || rasterizer_debug_options.drawing_mode==1 || rasterizer_debug_options.drawing_mode==3 ||
		rasterizer_debug_options.drawing_mode==4 || rasterizer_debug_options.drawing_mode==7 || rasterizer_debug_options.drawing_mode==5 ||
		rasterizer_debug_options.drawing_mode==8) && rasterizer_debug_options.draw_environment_textures)
	{
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, rasterizer_debug_options.environment_specular_mask_enabled ?
			D3DCOLORWRITEENABLE_ALL : D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, rasterizer_debug_options.drawing_mode==1 ? D3DBLEND_ONE : D3DBLEND_DESTCOLOR);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, rasterizer_debug_options.drawing_mode==1 ? D3DBLEND_ONE : D3DBLEND_ZERO);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, rasterizer_debug_options.drawing_mode!=1);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
		rasterizer_set_stencil_mode(5);
	}
}

void _rasterizer_environment_diffuse_texture_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 967, global_d3d_device);

	if ((rasterizer_debug_options.drawing_mode==0 || rasterizer_debug_options.drawing_mode==1 || rasterizer_debug_options.drawing_mode==3 ||
		rasterizer_debug_options.drawing_mode==4 || rasterizer_debug_options.drawing_mode==7 || rasterizer_debug_options.drawing_mode==5 ||
		rasterizer_debug_options.drawing_mode==8) && rasterizer_debug_options.draw_environment_textures)
	{
		struct shader_environment const *shader_environment;
		point2d base_map_size;
		point2d primary_detail_map_size;
		point2d secondary_detail_map_size;
		point2d micro_detail_map_size;
		real_vector2d primary_detail_scale;
		real_vector2d secondary_detail_scale;
		real_vector2d micro_detail_scale;

		match_assert(THIS_FILE, 980, shader);
		shader_environment= (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);
		match_assert(THIS_FILE, 994, vertex_buffer);

		rasterizer_set_vertex_shader_permutation(40, vertex_buffer->type, shader_get_vertex_shader_permutation(shader));

		base_map_size= *rasterizer_set_texture(0, 0, 1, shader_environment->environment.diffuse.base_map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		primary_detail_map_size= *rasterizer_set_texture(1, 0, 2, shader_environment->environment.diffuse.primary_detail_map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		secondary_detail_map_size= *rasterizer_set_texture(2, 0, 2, shader_environment->environment.diffuse.secondary_detail_map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		micro_detail_map_size= *rasterizer_set_texture(3, 0, 2, shader_environment->environment.diffuse.micro_detail_map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		if (TEST_FLAG(shader_environment->environment.diffuse.flags, _shader_environment_diffuse_rescale_detail_maps_bit))
		{
			primary_detail_scale.i= (real)base_map_size.x/(real)primary_detail_map_size.x;
			primary_detail_scale.j= (real)base_map_size.y/(real)primary_detail_map_size.y;
			secondary_detail_scale.i= (real)base_map_size.x/(real)secondary_detail_map_size.x;
			secondary_detail_scale.j= (real)base_map_size.y/(real)secondary_detail_map_size.y;
			micro_detail_scale.i= (real)base_map_size.x/(real)micro_detail_map_size.x;
			micro_detail_scale.j= (real)base_map_size.y/(real)micro_detail_map_size.y;
		}
		else
		{
			primary_detail_scale.i= 1.0f;
			primary_detail_scale.j= 1.0f;
			secondary_detail_scale.i= 1.0f;
			secondary_detail_scale.j= 1.0f;
			micro_detail_scale.i= micro_detail_scale.j= 1.0f;
		}

		{
			real_vector4d vsh_constants[3];

			vsh_constants[0].i= primary_detail_scale.i*shader_environment->environment.diffuse.primary_detail_map_scale;
			vsh_constants[0].j= primary_detail_scale.j*shader_environment->environment.diffuse.primary_detail_map_scale;
			vsh_constants[0].k= secondary_detail_scale.i*shader_environment->environment.diffuse.secondary_detail_map_scale;
			vsh_constants[0].l= secondary_detail_scale.j*shader_environment->environment.diffuse.secondary_detail_map_scale;
			vsh_constants[1].i= 1.0f;
			vsh_constants[1].j= 0.0f;
			vsh_constants[1].k= micro_detail_scale.i*shader_environment->environment.diffuse.micro_detail_map_scale;
			vsh_constants[1].l= 0.0f;
			vsh_constants[2].i= 0.0f;
			vsh_constants[2].j= 1.0f;
			vsh_constants[2].k= micro_detail_scale.j*shader_environment->environment.diffuse.micro_detail_map_scale;
			vsh_constants[2].l= 0.0f;

			shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec, &vsh_constants[1].l, &vsh_constants[2].l);

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(3, 0);

		switch (shader_environment->environment.type)
		{
		default:
			match_vassert(THIS_FILE, 1144, FALSE, "### ERROR unsupported environment shader type");
			break;

		case 2:
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_T2, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
			pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			break;

		case 1:
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_T2, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
			pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			break;

		case 0:
			pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_T2, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
			pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			break;
		}

		switch (shader_environment->environment.diffuse.detail_map_function)
		{
		default:
			match_vassert(THIS_FILE, 1162, FALSE, "### ERROR unsupported environment shader detail function");
			break;

		case 2:
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_R0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
			break;

		case 1:
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;

		case 0:
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_R0);
			break;
		}

		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);

		switch (shader_environment->environment.diffuse.micro_detail_map_function)
		{
		default:
			match_vassert(THIS_FILE, 1183, FALSE, "### ERROR unsupported environment shader detail function");
			break;

		case 2:
			pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
			break;

		case 1:
			pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T3, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;

		case 0:
			pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T3, PS_REGISTER_R0, PS_REGISTER_T3);
			break;
		}

		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);

		switch (rasterizer_debug_options.drawing_mode)
		{
		case 0:
		case 5:
		case 8:
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			break;

		case 1:
			pixel_shader.definition.PSFinalCombinerConstant0= real_alpha_to_pixel32(0.33f);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			break;

		case 3:
		case 4:
		case 7:
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
			break;

		default:
			match_vassert(THIS_FILE, 1205, FALSE, "### ERROR unsupported drawing mode in environment texture pass");
			break;
		}

		rasterizer_set_pixel_shader(&pixel_shader);
		rasterizer_draw_dynamic_triangles_static_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_68++;
			rasterizer_frame_statistics.unknown_64+= triangle_count;
			rasterizer_frame_statistics.unknown_60+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
		}
	}
}

void _rasterizer_environment_diffuse_textures_end(
	void)
{
	rasterizer_set_stencil_mode(2);
	rasterizer_profile_end(8);
}

void _rasterizer_environment_specular_lights_begin(
	void)
{
	match_assert(THIS_FILE, 1252, global_d3d_device);

	rasterizer_profile_begin(11);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_specular_lights)
	{
		rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	}
}

static void rasterizer_environment_specular_spot_light_begin(
	long light_index)
{
	match_assert(THIS_FILE, 1310, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_specular_lights)
	{
		struct rasterizer_light_submit_parameters const *light;
		long gel_bitmap_group_index;
		real_matrix4x3 gel_matrix;

		match_assert(THIS_FILE, 1316, light_index>=0 && light_index<rasterizer_lights.light_count);
		light= &rasterizer_lights.lights[light_index];
		match_assert(THIS_FILE, 1319, light->radius>0.0f);

		gel_bitmap_group_index= light->definition->gel.map.index;

		if (gel_bitmap_group_index==NONE)
		{
			gel_bitmap_group_index= light->definition->gel.secondary_map.index;
		}

		gel_matrix.forward= light->forward;
		gel_matrix.up= light->up;
		cross_product3d(&light->forward, &light->up, &gel_matrix.left);
		normalize3d(&gel_matrix.left);

		{
			real_vector4d vsh_constants[5];
			real radius= light->definition->geometry.specular_radius_multiplier*light->radius;
			real half_radius= 0.5f*radius;
			real scale= 1.0f/(radius - half_radius);

			vsh_constants[0].i= light->position.x;
			vsh_constants[0].j= light->position.y;
			vsh_constants[0].k= light->position.z;
			vsh_constants[0].l= 0.5f/radius;
			vsh_constants[1].i= -gel_matrix.forward.i;
			vsh_constants[1].j= -gel_matrix.forward.j;
			vsh_constants[1].k= -gel_matrix.forward.k;
			vsh_constants[1].l= 1.0f;
			vsh_constants[2].i= -gel_matrix.left.i;
			vsh_constants[2].j= -gel_matrix.left.j;
			vsh_constants[2].k= -gel_matrix.left.k;
			vsh_constants[2].l= 1.0f;
			vsh_constants[3].i= -gel_matrix.up.i;
			vsh_constants[3].j= -gel_matrix.up.j;
			vsh_constants[3].k= -gel_matrix.up.k;
			vsh_constants[3].l= 1.0f;
			vsh_constants[4].i= gel_matrix.forward.i*scale;
			vsh_constants[4].j= gel_matrix.forward.j*scale;
			vsh_constants[4].k= gel_matrix.forward.k*scale;
			vsh_constants[4].l= -(half_radius*scale);

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, vsh_constants, 5);
		}

		rasterizer_set_texture(1, 2, 1, gel_bitmap_group_index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= 0x000000ff;
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		pixel_shader.definition.PSConstant0[1]= 0x000000ff;
		pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0, PS_REGISTER_T1);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1, PS_REGISTER_R0, PS_REGISTER_C0);
		pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSAlphaInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
		pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_FOG | PS_INPUTMAPPING_UNSIGNED_INVERT | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
	}
}

void _rasterizer_environment_specular_light_begin(
	long light_index)
{
	match_assert(THIS_FILE, 1471, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_specular_lights)
	{
		struct rasterizer_light_submit_parameters const *light;

		match_assert(THIS_FILE, 1477, light_index>=0 && light_index<rasterizer_lights.light_count);
		light= &rasterizer_lights.lights[light_index];
		match_assert(THIS_FILE, 1480, light->radius);

		if (light->definition->geometry.runtime_cosine_falloff_angle!=-1.0f &&
			(light->definition->gel.map.index!=NONE || light->definition->gel.secondary_map.index!=NONE))
		{
			local_specular_light_permutation= 1;
			local_specular_light_brightness= real_rgb_color_brightness(&light->color);
			rasterizer_environment_specular_spot_light_begin(light_index);
		}
		else
		{
			local_specular_light_permutation= 0;
			local_specular_light_brightness= real_rgb_color_brightness(&light->color);

			{
				real_vector4d vsh_constants[5];
				real scale= 1.0f/(light->definition->geometry.specular_radius_multiplier*light->radius);

				vsh_constants[0].i= light->position.x;
			vsh_constants[0].j= light->position.y;
			vsh_constants[0].k= light->position.z;
				vsh_constants[0].l= scale*0.5f;
				vsh_constants[1].i= 0.0f;
				vsh_constants[1].j= 0.0f;
				vsh_constants[1].k= 0.0f;
				vsh_constants[1].l= 1.0f;
				vsh_constants[2].i= 0.0f;
				vsh_constants[2].j= 0.0f;
				vsh_constants[2].k= 0.0f;
				vsh_constants[2].l= 1.0f;
				vsh_constants[3].i= 0.0f;
				vsh_constants[3].j= 0.0f;
				vsh_constants[3].k= 0.0f;
				vsh_constants[3].l= 1.0f;
				vsh_constants[4].i= 0.0f;
				vsh_constants[4].j= 0.0f;
				vsh_constants[4].k= 0.0f;
				vsh_constants[4].l= 1.0f;

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, vsh_constants, 5);
			}

			rasterizer_set_texture_direct(1, global_rasterizer_data->distance_attenuation.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_BORDER);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT3D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= 0x000000ff;
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSConstant0[1]= 0x000000ff;
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0, PS_REGISTER_T1);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1, PS_REGISTER_R0, PS_REGISTER_C0);
		pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSAlphaInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
		pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
		}
	}
}

void _rasterizer_environment_specular_light_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 1631, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_specular_lights)
	{
		struct shader_environment const *shader_environment;

		match_assert(THIS_FILE, 1638, shader);
		shader_environment= (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);

		if (shader_environment->environment.specular.brightness>0.0f && local_specular_light_brightness>0.0f)
		{
			match_assert(THIS_FILE, 1644, vertex_buffer);

			rasterizer_set_vertex_shader_permutation(21, vertex_buffer->type, local_specular_light_permutation);
			rasterizer_set_texture(0, 0, 3, shader_environment->environment.diffuse.bump_map.index, shader_permutation_index);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

			{
				real_vector4d vsh_constants[3];

			vsh_constants[0].i= shader_environment->environment.diffuse.runtime_bump_map_scale.i;
			vsh_constants[0].j= shader_environment->environment.diffuse.runtime_bump_map_scale.j;
			vsh_constants[0].k= 1.0f;
			vsh_constants[0].l= 1.0f;
			vsh_constants[1].i= 1.0f;
			vsh_constants[1].j= 0.0f;
			vsh_constants[1].k= 0.0f;
			vsh_constants[1].l= 0.0f;
			vsh_constants[2].i= 0.0f;
			vsh_constants[2].j= 1.0f;
			vsh_constants[2].k= 0.0f;
			vsh_constants[2].l= 0.0f;

				shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec, &vsh_constants[1].l, &vsh_constants[2].l);

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
			}

			pixel_shader.definition.PSConstant0[2]= real_alpha_to_pixel32(local_specular_light_brightness*shader_environment->environment.specular.brightness);
			pixel_shader.definition.PSConstant1[2]= real_alpha_to_pixel32(local_specular_light_brightness*shader_environment->environment.specular.brightness);
			pixel_shader.definition.PSConstant0[3]= real_rgb_color_to_pixel32(&shader_environment->environment.specular.view_perpendicular_color);
			pixel_shader.definition.PSConstant1[3]= real_rgb_color_to_pixel32(&shader_environment->environment.specular.view_parallel_color);

			if (TEST_FLAG(shader_environment->environment.flags, _shader_environment_bump_map_is_specular_mask_bit))
			{
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_NEGATIVE_ONE);
				pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			}
			else
			{
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_NEGATIVE_ONE);
				pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			}

			pixel_shader.definition.PSRGBOutputs[4]= TEST_FLAG(shader_environment->environment.specular.flags, _shader_environment_specular_overbright_bit) ?
				PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2 | PS_COMBINEROUTPUT_CD_DOT_PRODUCT) :
				PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);

			if (TEST_FLAG(shader_environment->environment.specular.flags, _shader_environment_specular_extra_shiny_bit))
			{
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSAlphaInputs[6]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaInputs[7]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[6]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
				pixel_shader.definition.PSAlphaOutputs[7]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			}
			else
			{
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSAlphaInputs[6]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaInputs[7]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[6]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
				pixel_shader.definition.PSAlphaOutputs[7]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			}

			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_draw_dynamic_triangles_static_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_74++;
			rasterizer_frame_statistics.unknown_70+= triangle_count;
			rasterizer_frame_statistics.unknown_6C+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
		}
		}
	}
}

void _rasterizer_environment_specular_light_end(
	void)
{
}

void _rasterizer_environment_specular_lights_end(
	void)
{
	rasterizer_profile_end(11);
}

void _rasterizer_environment_specular_lightmaps_begin(
	void)
{
	match_assert(THIS_FILE, 1784, global_d3d_device);

	rasterizer_profile_begin(12);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_specular_lightmaps && !rasterizer_globals.lightmap_mode)
	{
		rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		rasterizer_set_texture_direct(3, global_rasterizer_data->vector_normalization.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= 0x800000ff;
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSConstant0[1]= 0x000000ff;
		pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, PS_COMBINEROUTPUT_SHIFTLEFT_2);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_NEGATIVE_ONE);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0, PS_REGISTER_T1);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1, PS_REGISTER_R0, PS_REGISTER_C0);
		pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSAlphaInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_V1, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
		pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
		pixel_shader.definition.PSRGBInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_CD_DOT_PRODUCT);
		pixel_shader.definition.PSFinalCombinerConstant0= 0x80000000;
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
	}
}

void _rasterizer_environment_specular_lightmap_begin(
	struct bitmap_data const *lightmap)
{
	match_assert(THIS_FILE, 1873, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_specular_lightmaps)
	{
		if (lightmap)
		{
			rasterizer_set_texture_bitmap_data(1, (struct bitmap_data *)lightmap);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			local_lightmap_missing= FALSE;
		}
		else
		{
			local_lightmap_missing= TRUE;
		}
	}
}

void _rasterizer_environment_specular_lightmap_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 1914, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_specular_lightmaps &&
		!rasterizer_globals.lightmap_mode && !local_lightmap_missing)
	{
		struct shader_environment const *shader_environment;

		match_assert(THIS_FILE, 1923, shader);
		shader_environment= (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);

		if (shader_environment->environment.specular.brightness>0.0f &&
			TEST_FLAG(shader_environment->environment.specular.flags, _shader_environment_specular_lightmap_bit))
		{
			rasterizer_set_vertex_shader_permutation(21, vertex_buffer->type, 2);
			rasterizer_set_texture(0, 0, 3, shader_environment->environment.diffuse.bump_map.index, shader_permutation_index);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

			{
				real_vector4d vsh_constants[3];

			vsh_constants[0].i= shader_environment->environment.diffuse.runtime_bump_map_scale.i;
			vsh_constants[0].j= shader_environment->environment.diffuse.runtime_bump_map_scale.j;
			vsh_constants[0].k= 1.0f;
			vsh_constants[0].l= 1.0f;
			vsh_constants[1].i= 1.0f;
			vsh_constants[1].j= 0.0f;
			vsh_constants[1].k= 0.0f;
			vsh_constants[1].l= 0.0f;
			vsh_constants[2].i= 0.0f;
			vsh_constants[2].j= 1.0f;
			vsh_constants[2].k= 0.0f;
			vsh_constants[2].l= 0.0f;

				shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec, &vsh_constants[1].l, &vsh_constants[2].l);

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
			}

			pixel_shader.definition.PSConstant0[2]= real_alpha_to_pixel32(shader_environment->environment.specular.brightness);
			pixel_shader.definition.PSConstant1[2]= real_alpha_to_pixel32(shader_environment->environment.specular.brightness);
			pixel_shader.definition.PSConstant0[3]= real_rgb_color_to_pixel32(&shader_environment->environment.specular.view_perpendicular_color);
			pixel_shader.definition.PSConstant1[3]= real_rgb_color_to_pixel32(&shader_environment->environment.specular.view_parallel_color);

			if (TEST_FLAG(shader_environment->environment.flags, _shader_environment_bump_map_is_specular_mask_bit))
			{
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_NEGATIVE_ONE);
				pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			}
			else
			{
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T1, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_NEGATIVE_ONE);
				pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			}

			pixel_shader.definition.PSRGBOutputs[4]= TEST_FLAG(shader_environment->environment.specular.flags, _shader_environment_specular_overbright_bit) ?
				PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2 | PS_COMBINEROUTPUT_CD_DOT_PRODUCT) :
				PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_CD_DOT_PRODUCT);

			if (TEST_FLAG(shader_environment->environment.specular.flags, _shader_environment_specular_extra_shiny_bit))
			{
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSAlphaInputs[6]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaInputs[7]= PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[6]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
				pixel_shader.definition.PSAlphaOutputs[7]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			}
			else
			{
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
				pixel_shader.definition.PSAlphaInputs[6]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaInputs[7]= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[6]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
				pixel_shader.definition.PSAlphaOutputs[7]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, 0);
			}

			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_draw_dynamic_triangles_static_vertices2(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer, vertex_buffer + 1);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_80++;
			rasterizer_frame_statistics.unknown_7C+= triangle_count;
			rasterizer_frame_statistics.unknown_78+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
		}
		}
	}
}

void _rasterizer_environment_specular_lightmap_end(
	void)
{
}

void _rasterizer_environment_specular_lightmaps_end(
	void)
{
	rasterizer_profile_end(12);
}

void _rasterizer_environment_reflection_lightmap_masks_begin(
	void)
{
	match_assert(THIS_FILE, 2068, global_d3d_device);

	rasterizer_profile_begin(13);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_reflection_lightmap_masks &&
		rasterizer_debug_options.draw_environment_reflections && !rasterizer_globals.lightmap_mode)
	{
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ZERO);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, 0);
		pixel_shader.definition.PSConstant0[0]= 0x0080b050;
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
		pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
	}
}

void _rasterizer_environment_reflection_lightmap_mask_begin(
	struct bitmap_data const *lightmap)
{
	match_assert(THIS_FILE, 2119, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_reflection_lightmap_masks &&
		rasterizer_debug_options.draw_environment_reflections && !rasterizer_globals.lightmap_mode)
	{
		if (lightmap)
		{
			rasterizer_set_texture_bitmap_data(0, (struct bitmap_data *)lightmap);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, rasterizer_debug_options.lightmap_filtering_enabled ? D3DTEXF_LINEAR : D3DTEXF_POINT);
			local_lightmap_missing= FALSE;
		}
		else
		{
			local_lightmap_missing= TRUE;
		}
	}
}

void _rasterizer_environment_reflection_lightmap_mask_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 2162, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_reflection_lightmap_masks &&
		rasterizer_debug_options.draw_environment_reflections && !rasterizer_globals.lightmap_mode && !local_lightmap_missing)
	{
		struct shader_environment const *shader_environment;

		match_assert(THIS_FILE, 2172, shader);
		shader_environment= (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);

		if ((shader_environment->environment.reflection.view_perpendicular_brightness>0.0f ||
			shader_environment->environment.reflection.view_parallel_brightness>0.0f) &&
			shader_environment->environment.reflection.lightmap_brightness_scale<1.0f)
		{
			rasterizer_set_vertex_shader_permutation(58, vertex_buffer->type, 0);

			{
				real_vector4d vsh_constants[3];

			vsh_constants[0].i= shader_environment->environment.diffuse.runtime_bump_map_scale.i;
			vsh_constants[0].j= shader_environment->environment.diffuse.runtime_bump_map_scale.j;
			vsh_constants[0].k= 1.0f;
			vsh_constants[0].l= 1.0f;
			vsh_constants[1].i= 1.0f;
			vsh_constants[1].j= 0.0f;
			vsh_constants[1].k= 0.0f;
			vsh_constants[1].l= 0.0f;
			vsh_constants[2].i= 0.0f;
			vsh_constants[2].j= 1.0f;
			vsh_constants[2].k= 0.0f;
			vsh_constants[2].l= 0.0f;

				shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec, &vsh_constants[1].l, &vsh_constants[2].l);

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
			}

			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSCONSTANT1_0, real_alpha_to_pixel32(shader_environment->environment.reflection.lightmap_brightness_scale));
			rasterizer_draw_dynamic_triangles_static_vertices2(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer, vertex_buffer + 1);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_8C++;
			rasterizer_frame_statistics.unknown_88+= triangle_count;
			rasterizer_frame_statistics.unknown_84+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
		}
		}
	}
}

void _rasterizer_environment_reflection_lightmap_mask_end(
	void)
{
}

void _rasterizer_environment_reflection_lightmap_masks_end(
	void)
{
	rasterizer_profile_end(13);
}

void _rasterizer_environment_reflection_mirrors_begin(
	void)
{
	rasterizer_profile_begin(14);
}

void _rasterizer_environment_reflection_mirror_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 2270, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_reflection_mirrors &&
		global_window_parameters.has_mirror && !global_window_parameters.rasterizer_target)
	{
		struct shader_environment const *shader_environment;

		match_assert(THIS_FILE, 2279, shader);
		shader_environment= (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);

		if (TEST_FLAG(shader_environment->environment.reflection.flags, _shader_environment_reflection_mirror_bit) &&
			(shader_environment->environment.reflection.view_perpendicular_brightness>0.0f ||
			shader_environment->environment.reflection.view_parallel_brightness>0.0f))
		{
			match_assert(THIS_FILE, 2286, vertex_buffer);

			rasterizer_set_texture(0, 0, 3, shader_environment->environment.diffuse.bump_map.index, shader_permutation_index);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_POINT);
			rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_POINT);
			rasterizer_set_target_as_texture(3, 1, 0);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
			rasterizer_set_vertex_shader_permutation(51, vertex_buffer->type, 0);

			{
				real_vector4d vsh_constants[3];

				vsh_constants[0].i= shader_environment->environment.diffuse.runtime_bump_map_scale.i;
				vsh_constants[0].j= shader_environment->environment.diffuse.runtime_bump_map_scale.j;
				vsh_constants[0].k= 320.0f;
				vsh_constants[0].l= 240.0f;
				vsh_constants[1].i= 1.0f;
				vsh_constants[1].j= 0.0f;
				vsh_constants[1].k= 0.0f;
				vsh_constants[1].l= 0.0f;
				vsh_constants[2].i= 0.0f;
				vsh_constants[2].j= 1.0f;
				vsh_constants[2].k= 0.0f;
				vsh_constants[2].l= 0.0f;

				shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec, &vsh_constants[1].l, &vsh_constants[2].l);

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_PROJECT2D);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(5, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);

			if (shader_environment->environment.diffuse.bump_map.index==NONE)
			{
				real_rgb_color color;

				color.red= PIN(0.5f - global_window_parameters.camera.forward.i*0.5f, 0.0f, 1.0f);
				color.green= PIN(0.5f - global_window_parameters.camera.forward.j*0.5f, 0.0f, 1.0f);
				color.blue= PIN(0.5f - global_window_parameters.camera.forward.k*0.5f, 0.0f, 1.0f);
				pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32(&color);
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3, PS_REGISTER_T3);
			}
			else
			{
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3, PS_REGISTER_T3);
			}

			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
			pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
			pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSConstant0[3]= real_a_rgb_color_to_pixel32(shader_environment->environment.reflection.view_perpendicular_brightness, &shader_environment->environment.specular.view_perpendicular_color);
			pixel_shader.definition.PSConstant1[3]= real_a_rgb_color_to_pixel32(shader_environment->environment.reflection.view_parallel_brightness, &shader_environment->environment.specular.view_parallel_color);
			pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1, PS_REGISTER_R0, PS_REGISTER_C0);
			pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_T3);
			pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA,
				TEST_FLAG(shader_environment->environment.flags, _shader_environment_bump_map_is_specular_mask_bit) ? PS_REGISTER_T0 : PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_draw_dynamic_triangles_static_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);

			if (rasterizer_debug_options.statistics_mode==2)
			{
				rasterizer_frame_statistics.unknown_98++;
				rasterizer_frame_statistics.unknown_94+= triangle_count;
				rasterizer_frame_statistics.unknown_90+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
			}
		}
	}
}

void _rasterizer_environment_reflection_mirrors_end(
	void)
{
	rasterizer_profile_end(14);
}

void _rasterizer_environment_reflections_begin(
	void)
{
	rasterizer_profile_begin(15);
}

void _rasterizer_environment_reflection_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 2461, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_reflections)
	{
		struct shader_environment const *shader_environment;
		short reflection_type;

		match_assert(THIS_FILE, 2469, shader);
		shader_environment= (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);
		reflection_type= shader_environment->environment.reflection.type;

		if (reflection_type==0 || reflection_type==2)
		{
			if (TEST_FLAG(shader_environment->environment.flags, _shader_environment_bump_map_is_specular_mask_bit))
			{
				reflection_type= 1;
			}

			if (shader_environment->environment.diffuse.bump_map.index==NONE)
			{
				reflection_type= 1;
			}
		}

		if ((shader_environment->environment.reflection.view_perpendicular_brightness>0.0f ||
			shader_environment->environment.reflection.view_parallel_brightness>0.0f) &&
			shader_environment->environment.reflection.map.index!=NONE)
		{
			match_assert(THIS_FILE, 2494, vertex_buffer);
			match_assert(THIS_FILE, 2495, reflection_type>=0 && reflection_type<NUMBER_OF_SHADER_ENVIRONMENT_REFLECTION_TYPES);

			rasterizer_set_texture(0, 0, 3, shader_environment->environment.diffuse.bump_map.index, shader_permutation_index);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_POINT);
			rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_POINT);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_POINT);
			rasterizer_set_texture(3, 2, 0, shader_environment->environment.reflection.map.index, shader_permutation_index);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
			rasterizer_set_vertex_shader_permutation(42, vertex_buffer->type, reflection_type);

			{
				real_vector4d vsh_constants[3];

				vsh_constants[0].i= shader_environment->environment.diffuse.runtime_bump_map_scale.i;
				vsh_constants[0].j= shader_environment->environment.diffuse.runtime_bump_map_scale.j;
				vsh_constants[0].k= 320.0f;
				vsh_constants[0].l= 240.0f;
				vsh_constants[1].i= 1.0f;
				vsh_constants[1].j= 0.0f;
				vsh_constants[1].k= 0.0f;
				vsh_constants[1].l= 0.0f;
				vsh_constants[2].i= 0.0f;
				vsh_constants[2].j= 1.0f;
				vsh_constants[2].k= 0.0f;
				vsh_constants[2].l= 0.0f;

				shader_environment_texture_animation_evaluate(shader, global_frame_parameters.game_time_sec, &vsh_constants[1].l, &vsh_constants[2].l);

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));

			switch (reflection_type)
			{
			case 1:
				pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_CUBEMAP);
				break;

			case 0:
			case 2:
				pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_RFLCT_DIFF, PS_TEXTUREMODES_DOT_RFLCT_SPEC);
				pixel_shader.definition.PSInputTexture= PS_INPUTTEXTURE(0, 0, 0, 0);
				pixel_shader.definition.PSDotMapping= 0x111;
				break;

			default:
				match_vassert(THIS_FILE, 2591, FALSE, "### ERROR unsupported reflection type");
				break;
			}

			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(5, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);

			if (reflection_type!=0 && reflection_type!=2 && shader_environment->environment.diffuse.bump_map.index!=NONE)
			{
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3, PS_REGISTER_T3);
			}
			else
			{
				real_rgb_color color;

				color.red= PIN(0.5f - global_window_parameters.camera.forward.i*0.5f, 0.0f, 1.0f);
				color.green= PIN(0.5f - global_window_parameters.camera.forward.j*0.5f, 0.0f, 1.0f);
				color.blue= PIN(0.5f - global_window_parameters.camera.forward.k*0.5f, 0.0f, 1.0f);
				pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32(&color);
				pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_T3, PS_REGISTER_T3);
			}

			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
			pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_R1);
			pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_REGISTER_DISCARD, 0);
			pixel_shader.definition.PSConstant0[3]= real_a_rgb_color_to_pixel32(shader_environment->environment.reflection.view_perpendicular_brightness, &shader_environment->environment.specular.view_perpendicular_color);
			pixel_shader.definition.PSConstant1[3]= real_a_rgb_color_to_pixel32(shader_environment->environment.reflection.view_parallel_brightness, &shader_environment->environment.specular.view_parallel_color);
			pixel_shader.definition.PSAlphaInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1, PS_REGISTER_R0, PS_REGISTER_C0);
			pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_R0, PS_REGISTER_T3);
			pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA,
				TEST_FLAG(shader_environment->environment.flags, _shader_environment_bump_map_is_specular_mask_bit) ? PS_REGISTER_T0 : PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_draw_dynamic_triangles_static_vertices2(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer,
				vertex_buffer + (rasterizer_globals.lightmap_mode && reflection_type==2));

			if (rasterizer_debug_options.statistics_mode==2)
			{
				rasterizer_frame_statistics.unknown_98++;
				rasterizer_frame_statistics.unknown_94+= triangle_count;
				rasterizer_frame_statistics.unknown_90+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
			}
		}
	}
}

void _rasterizer_environment_reflections_end(
	void)
{
	rasterizer_profile_end(15);
}

void _rasterizer_environment_transparent_geometry_begin(
	void)
{
	rasterizer_profile_begin(16);
	rasterizer_transparent_geometry_groups_begin();
}

void _rasterizer_environment_transparent_geometry_submit(
	struct shader const *shader,
	short shader_permutation_index,
	struct bitmap_data const *lightmap,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffers,
	real_point3d const *centroid,
	real_plane3d const *plane,
	real_vector3d const *offset,
	struct render_lighting const *render_lighting,
	unsigned long geometry_flags)
{
	match_assert(THIS_FILE, 2698, global_d3d_device);

	if (rasterizer_debug_options.draw_environment_transparent_geometry)
	{
		real_vector3d vector;
		long no_queue;
		struct transparent_geometry_group *group;

		match_assert(THIS_FILE, 2705, shader);
		match_assert(THIS_FILE, 2706, shader->base.type!=_shader_type_environment);
		match_assert(THIS_FILE, 2707, shader_type_is_valid_for_environment(shader->base.type));
		match_assert(THIS_FILE, 2708, centroid);

		vector_from_points3d(&global_window_parameters.camera.position, centroid, &vector);

		if (plane)
		{
			geometry_flags|= FLAG(0);
		}

		if (shader_is_decal(shader))
		{
			geometry_flags|= FLAG(0) | FLAG(_rasterizer_geometry_no_queue_bit) | FLAG(2);
		}

		no_queue= geometry_flags & FLAG(_rasterizer_geometry_no_queue_bit);

		if (no_queue)
		{
			group= &local_group;
			local_group.sorted_index= NONE;
		}
		else
		{
			group= rasterizer_transparent_geometry_new_group();
		}

		if (group)
		{
			real_plane3d zero_plane= { 0.0f, 0.0f, 0.0f, 0.0f };

			group->geometry_flags= geometry_flags;
			group->shader= shader;
			group->shader_permutation_index= shader_permutation_index;
			group->dynamic_triangle_buffer_index= dynamic_triangle_buffer_index;
			group->first_triangle_index= first_triangle_index;
			group->triangle_count= triangle_count;
			group->vertex_buffers= vertex_buffers;
			group->lightmap= lightmap;
			group->object_index= 0;
			group->source_object_index= 0;
			group->effect.type= 0;
			group->triangle_buffer= NULL;
			group->dynamic_vertex_buffer_index= NONE;
			group->z_sort= -dot_product3d(&global_window_parameters.camera.forward, &vector);
			group->centroid= *centroid;
			group->plane= plane ? *plane : zero_plane;
			group->prev_group_presorted_index= NONE;
			group->next_group_presorted_index= NONE;
			group->model_base_map_scale.i= group->model_base_map_scale.j= 1.0f;
			group->active_camouflage_transparent_source_object_index= 0;
			group->cortana_hack= FALSE;
			group->node_matrices= NULL;
			group->node_matrix_count= 0;
			group->lighting= (struct render_lighting const *)rasterizer_memory_alloc_const(render_lighting, sizeof(struct render_lighting));
			group->animation= NULL;

			if (shader->base.type==_shader_type_transparent_water)
			{
				rasterizer_water_set_visibility_for_window(TRUE);
			}

			if (shader->base.type==_shader_type_transparent_water &&
				TEST_FLAG(((struct shader_transparent_water const *)shader_get_and_verify_type(shader, _shader_type_transparent_water))->water.flags, _shader_transparent_water_draw_before_fog_bit))
			{
				match_assert(THIS_FILE, 2773, !TEST_FLAG(geometry_flags, _rasterizer_geometry_no_queue_bit));

				group->geometry_flags|= FLAG(_rasterizer_geometry_no_queue_bit);
				rasterizer_transparent_geometry_group_draw(group, FALSE);
				rasterizer_transparent_geometry_set_group_pending_status(group, TRUE);
				group->geometry_flags&= ~FLAG(_rasterizer_geometry_no_queue_bit);
			}
			else if (no_queue)
			{
				rasterizer_transparent_geometry_group_draw(group, FALSE);
			}

			if (rasterizer_debug_options.statistics_mode==2)
			{
				rasterizer_frame_statistics.unknown_A8++;
				rasterizer_frame_statistics.unknown_A0+= triangle_count;

				if (triangle_count>rasterizer_frame_statistics.unknown_A4)
				{
					rasterizer_frame_statistics.unknown_A4= triangle_count;
				}

				rasterizer_frame_statistics.unknown_9C+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
			}
		}
		else
		{
			static boolean warning_issued= FALSE;

			if (!warning_issued)
			{
				error(_error_silent, "### ERROR too many transparent geometry groups");
				warning_issued= TRUE;
			}
		}
	}
}

void _rasterizer_environment_transparent_geometry_end(
	void)
{
	rasterizer_transparent_geometry_groups_end();
	rasterizer_profile_end(16);
}
