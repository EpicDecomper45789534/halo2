/* ---------- headers */

#include <xtl.h>

#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "main/main.h"
#include "game/game_globals.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_memory_pool.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "render/render.h"
#include "scenario/fog_definitions.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define TEX_2D PS_TEXTUREMODES_PROJECT2D
#define ps_TEXTUREMODES(t0, t1, t2, t3) PS_TEXTUREMODES(t0, t1, t2, t3)

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_environment_fog.c"

enum
{
	MAXIMUM_WINDOWS = 4,
	MAXIMUM_OPAQUE_MODEL_GROUPS = 128,
	MAXIMUM_FOG_SCREEN_LAYERS = 4,

	VSH_CONSTANTS__SCREENPROJ_OFFSET = -68,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5,

	VSH_CONSTANTS__TEXSCALE_OFFSET = -84,
	VSH_CONSTANTS__TEXSCALE_COUNT = 3,

	VSH_CONSTANTS__TEXANIM_OFFSET = -81,
	VSH_CONSTANTS__TEXANIM_COUNT = 8
};

/* ---------- structures */

struct fog_screen_wind
{
	real_vector2d direction;
	real magnitude;
	real_vector2d target_direction;
	real target_magnitude;
	real time;
	real period;
};

struct fog_screen_window
{
	short layer_offset;
	real rotation;
	real zoom;
	real_point2d layer_offsets[MAXIMUM_FOG_SCREEN_LAYERS];
	struct fog_screen_wind wind;
};

/* ---------- prototypes */

static boolean rasterizer_environment_fog_screen_is_active(void);
static void rasterizer_environment_fog_screen_wind_update(struct fog_screen const *screen, struct fog_screen_wind *wind);

/* ---------- globals */

static struct fog_screen_window local_fog_screen_windows[MAXIMUM_WINDOWS];
static real local_fog_eye_density;
static word local_fog_screen_animation_indices[MAXIMUM_FOG_SCREEN_LAYERS];
static real_rgb_color local_fog_screen_layer_colors[MAXIMUM_FOG_SCREEN_LAYERS];
static real_matrix4x3 local_fog_screen_cameras[MAXIMUM_WINDOWS];
static boolean local_fog_screen_first_time= TRUE;
static boolean local_fog_screen_models_enabled;
static boolean local_fog_screen_environment_enabled;
static short local_fog_screen_z_warning_count= 0;
static boolean local_fog_screen_animation_warning_issued= FALSE;
static short local_fog_pass;
boolean local_fog_screen_enabled;
static short local_node_matrix_count;
static real_matrix4x3 const *local_node_matrices;
static struct transparent_geometry_group *local_opaque_model_groups= NULL;
static long local_opaque_model_group_count= 0;
static boolean local_fog_screen_active[MAXIMUM_WINDOWS];
__int64 local_fog_screen_frame_index[MAXIMUM_WINDOWS];
static struct rasterizer_model_begin_parameters const *local_model_parameters= NULL;
static boolean local_node_matrices_copied= FALSE;
struct render_lighting const *local_model_lighting;
struct render_animation const *local_model_animation;
static boolean local_opaque_model_warning_issued= FALSE;

/* ---------- public code */

boolean rasterizer_environment_fog_screen_initialize(
	void)
{
	boolean success= TRUE;

	local_opaque_model_groups= (struct transparent_geometry_group *)match_malloc(THIS_FILE, 229, MAXIMUM_OPAQUE_MODEL_GROUPS*sizeof(struct transparent_geometry_group));
	local_opaque_model_group_count= 0;

	if (!local_opaque_model_groups)
	{
		error(_error_silent, "### ERROR failed to allocate opaque model geometry buffer for environment fog screen");
		success= FALSE;
	}

	return success;
}

void rasterizer_environment_fog_screen_window_begin(
	void)
{
	local_opaque_model_group_count= 0;
}

void rasterizer_environment_fog_screen_window_end(
	void)
{
}

void rasterizer_environment_fog_screen_dispose(
	void)
{
	if (local_opaque_model_groups)
	{
		match_free(THIS_FILE, 260, local_opaque_model_groups);
	}
}

void _rasterizer_environment_fog_begin(
	void)
{
	match_assert(THIS_FILE, 271, global_window_parameters.fog.atmospheric_maximum_distance>0.0f);
	match_assert(THIS_FILE, 272, global_window_parameters.fog.planar_maximum_distance>0.0f);
	match_assert(THIS_FILE, 273, global_window_parameters.fog.planar_maximum_depth>0.0f);
	match_assert(THIS_FILE, 274, global_d3d_device);

	rasterizer_profile_begin(17);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_fog)
	{
		real distance= plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position);
		real atmospheric_eye= PIN(distance/global_window_parameters.fog.atmospheric_maximum_distance, 0.0f, 1.0f);
		real planar_eye= PIN(-(distance/global_window_parameters.fog.planar_maximum_depth), 0.0f, 1.0f);

		if (TEST_FLAG(global_window_parameters.fog.fog_definition_flags, 1))
		{
			atmospheric_eye= 1.0f;

			if (distance<-0.3f && local_fog_screen_z_warning_count<20)
			{
				error(_error_silent, "### WARNING camera went below atmosphere-dominant fog plane");
				local_fog_screen_z_warning_count++;
			}
		}

		rasterizer_set_texture_direct(0, global_rasterizer_data->atmospheric_fog_density.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		rasterizer_set_texture_direct(1, global_rasterizer_data->planar_fog_density.index, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_ONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0]= real_alpha_intensity_to_pixel32(global_window_parameters.fog.atmospheric_maximum_density*atmospheric_eye, global_window_parameters.fog.atmospheric_maximum_density);
		pixel_shader.definition.PSConstant1[0]= real_alpha_intensity_to_pixel32(global_window_parameters.fog.planar_maximum_density*planar_eye, (1.0f - planar_eye)*global_window_parameters.fog.planar_maximum_density);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C1, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_T1);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_T0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSConstant0[1]= real_a_rgb_color_to_pixel32(atmospheric_eye, &global_window_parameters.fog.atmospheric_color);
		pixel_shader.definition.PSConstant1[1]= real_rgb_color_to_pixel32(&global_window_parameters.fog.planar_color);
		pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_C1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_EF_PROD);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
	}
}

void _rasterizer_environment_fog_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 392, global_d3d_device);

	if (!rasterizer_debug_options.drawing_mode && rasterizer_debug_options.draw_environment_fog)
	{
		match_assert(THIS_FILE, 399, shader);
		shader_get_and_verify_type(shader, 3);
		match_assert(THIS_FILE, 404, vertex_buffer);

		rasterizer_set_vertex_shader_permutation(8, vertex_buffer->type, shader_get_vertex_shader_permutation(shader));
		rasterizer_draw_dynamic_triangles_static_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_B4++;
			rasterizer_frame_statistics.unknown_B0+= triangle_count;
			rasterizer_frame_statistics.unknown_AC+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
		}
	}
}

void _rasterizer_environment_fog_end(
	void)
{
	rasterizer_profile_end(17);
}

void _rasterizer_environment_fog_screen_wind_get_vector(
	short window_index,
	real scale,
	real_vector3d *wind_vector)
{
	struct fog_screen_wind *wind= &local_fog_screen_windows[window_index].wind;

	match_assert(THIS_FILE, 453, window_index>=0 && window_index<MAXIMUM_WINDOWS);
	match_assert(THIS_FILE, 454, wind_vector);

	wind_vector->i= wind->magnitude*wind->direction.i*scale;
	wind_vector->j= wind->direction.j*wind->magnitude*scale;
	wind_vector->k= 0.0f;
}

void rasterizer_environment_fog_screen_model_submit(
	struct shader const *shader,
	short shader_permutation_index,
	struct triangle_buffer const *triangle_buffer,
	long dynamic_triangle_buffer_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer,
	long dynamic_vertex_buffer_index)
{
	if (rasterizer_debug_options.draw_environment_fog_screen && !rasterizer_debug_options.drawing_mode)
	{
		if (local_opaque_model_group_count<MAXIMUM_OPAQUE_MODEL_GROUPS)
		{
			struct transparent_geometry_group *group= &local_opaque_model_groups[local_opaque_model_group_count++];

			group->shader= shader;
			group->shader_permutation_index= shader_permutation_index;
			group->dynamic_triangle_buffer_index= dynamic_triangle_buffer_index;
			group->triangle_buffer= triangle_buffer;
			group->first_triangle_index= 0;
			group->triangle_count= triangle_count;
			group->dynamic_vertex_buffer_index= dynamic_vertex_buffer_index;
			group->vertex_buffers= vertex_buffer;
			group->model_base_map_scale= local_model_parameters->base_map_scale;

			if (!local_node_matrices_copied)
			{
				local_node_matrices= (real_matrix4x3 const *)rasterizer_memory_alloc_const(local_model_parameters->skinning.node_matrices, local_model_parameters->skinning.node_matrix_count*sizeof(real_matrix4x3));
				local_node_matrix_count= local_model_parameters->skinning.node_matrix_count;
				local_node_matrices_copied= TRUE;
			}

			group->node_matrices= local_node_matrices;
			group->node_matrix_count= local_node_matrix_count;
			group->lighting= local_model_lighting;
			group->animation= local_model_animation;
		}
		else if (!local_opaque_model_warning_issued)
		{
			error(_error_silent, "### ERROR too many opaque model groups obscuring fog screen (max=#%d)", MAXIMUM_OPAQUE_MODEL_GROUPS);
			local_opaque_model_warning_issued= TRUE;
		}
	}
}

void rasterizer_environment_fog_screen_model_end(
	void)
{
	local_model_parameters= NULL;
}

/* ---------- private code */

static boolean rasterizer_environment_fog_screen_is_active(
	void)
{
	short window_index= global_window_parameters.window_index;

	if (window_index>=0 && window_index<MAXIMUM_WINDOWS)
	{
		local_fog_screen_active[window_index]= FALSE;

		if (rasterizer_globals.frame_index!=local_fog_screen_frame_index[window_index])
		{
			struct fog_screen const *screen;

			match_assert(THIS_FILE, 90, global_window_parameters.fog.planar_maximum_depth!=0.0f);

			if (!rasterizer_debug_options.drawing_mode &&
				rasterizer_debug_options.draw_environment_fog_screen &&
				!global_window_parameters.rasterizer_target &&
				(screen= global_window_parameters.fog.screen)!=NULL &&
				screen->layer_count>0 &&
				screen->map.index!=NONE &&
				screen->far_distance!=0.0f &&
				screen->far_density!=0.0f)
			{
				real distance= plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position);
				real depth= global_window_parameters.fog.planar_maximum_depth;
				real start= screen->start_distance_from_fog_plane;

				if (start==-depth)
				{
					start= 0.0001f - depth;
				}

				local_fog_eye_density= PIN((distance - start)/(-depth - start), 0.0f, 1.0f);

				if (local_fog_eye_density>0.0f)
				{
					local_fog_screen_active[window_index]= TRUE;
				}
			}
		}

		return local_fog_screen_active[window_index];
	}

	return FALSE;
}

static void rasterizer_environment_fog_screen_wind_update(
	struct fog_screen const *screen,
	struct fog_screen_wind *wind)
{
	match_assert(THIS_FILE, 144, screen);
	match_assert(THIS_FILE, 145, wind);

	if (screen->wind_velocity_upper_bound>0.0f)
	{
		scale_vector2d(&wind->direction, 1.0f - screen->wind_acceleration_weight, &wind->direction);
		point_from_line2d((real_point2d const *)&wind->direction, &wind->target_direction, screen->wind_acceleration_weight, (real_point2d *)&wind->direction);

		if (normalize2d(&wind->direction)==0.0f)
		{
			set_real_vector2d(&wind->direction, 1.0f, 0.0f);
		}

		scalars_interpolate(wind->magnitude, wind->target_magnitude, screen->wind_acceleration_weight, &wind->magnitude);

		if (global_frame_parameters.game_time_sec - wind->time>=wind->period)
		{
			real sign;
			real weight= real_local_random();
			real_vector2d perpendicular;

			weight= (real)pow(weight, 1.0f - screen->wind_perpendicular_weight);
			sign= local_random_boolean() ? -1.0f : 1.0f;

			perpendicular2d(&wind->direction, &perpendicular);
			scale_vector2d(&perpendicular, sign*weight, &perpendicular);

			point_from_line2d((real_point2d const *)&perpendicular, &wind->direction, 1.0f - weight, (real_point2d *)&wind->target_direction);

			if (normalize2d(&wind->target_direction)==0.0f)
			{
				set_real_vector2d(&wind->target_direction, 1.0f, 0.0f);
			}

			wind->target_magnitude= real_local_random_range(screen->wind_velocity_lower_bound, screen->wind_velocity_upper_bound);
			wind->time= global_frame_parameters.game_time_sec;
			wind->period= real_local_random_range(screen->wind_period_lower_bound, screen->wind_period_upper_bound);
		}
	}
}

/* ---------- public code */

void _rasterizer_environment_fog_screen_begin(
	short pass)
{
	match_assert(THIS_FILE, 468, pass==0 || pass==1);
	match_assert(THIS_FILE, 469, global_d3d_device);

	local_fog_pass= pass;

	if (pass==0)
	{
		rasterizer_profile_begin(18);
	}

	if (rasterizer_environment_fog_screen_is_active())
	{
		struct fog_screen_window *window= &local_fog_screen_windows[global_window_parameters.window_index];
		struct fog_screen const *screen= global_window_parameters.fog.screen;

		match_assert(THIS_FILE, 483, local_fog_eye_density>0.0f);

		if (pass==0)
		{
			real_matrix4x3 *previous_camera= &local_fog_screen_cameras[global_window_parameters.window_index];
			real_matrix4x3 delta;
			real_vector3d vector;
			real layer_depth;
			real inverse_depth;
			real parallax_scale;
			real aspect_ratio;
			real cosine;
			real sine;
			short layer;

			{
				real_matrix4x3 offset= *global_identity4x3;

				if (local_fog_screen_first_time)
				{
					short window_index;

					tag_get('bitm', screen->map.index);

					for (window_index= 0; window_index<MAXIMUM_WINDOWS; window_index++)
					{
						csmemset(&local_fog_screen_windows[window_index], 0, sizeof(struct fog_screen_window));

						for (layer= 0; layer<screen->layer_count; layer++)
						{
							{
								real y= real_local_random();
								real x= real_local_random();

								set_real_point2d(&local_fog_screen_windows[window_index].layer_offsets[layer], x, y);
							}
						}

						csmemcpy(&local_fog_screen_cameras[window_index], &global_window_parameters.camera, sizeof(real_matrix4x3));
					}

					local_fog_screen_first_time= FALSE;
				}

				rasterizer_environment_fog_screen_wind_update(screen, &window->wind);
				rasterizer_environment_fog_screen_wind_get_vector(global_window_parameters.window_index, global_frame_parameters.dt, &vector);
				offset.position.x= vector.i;
				offset.position.y= vector.j;

				matrix4x3_inverse(previous_camera, &delta);
				matrix4x3_multiply(&offset, &delta, &delta);
				matrix4x3_multiply(&global_window_parameters.frustum.world_to_view, &delta, &delta);
				csmemcpy(&local_fog_screen_cameras[global_window_parameters.window_index], &global_window_parameters.frustum.world_to_view, sizeof(real_matrix4x3));
			}

			layer_depth= (screen->far_distance - screen->near_distance)/screen->layer_count;
			inverse_depth= 1.0f/(screen->far_distance - screen->near_distance);

			{
				short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
				short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;

				aspect_ratio= (real)viewport_height/(real)viewport_width;
				parallax_scale= (screen->map_scale*0.5f)/((real)tan(global_window_parameters.camera.vertical_field_of_view*0.5f)*screen->far_distance*aspect_ratio);

				{
					real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
					{
						{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
						{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f },
						{ 0.0f, 0.0f, 0.0f, 0.5f },
						{ 0.0f, 0.0f, 0.0f, 1.0f },
						{ 0.0f, 0.0f, 0.0f, 1.0f }
					};

					{
						set_real_vector3d(&vector, 1.0f, 0.0f, 0.0f);
						matrix4x3_transform_normal(&delta, &vector, &vector);
						window->rotation-= -(real)atan2(vector.j, vector.i)*screen->rotation_multiplier;
					}
					cosine= (real)cos(window->rotation);
					sine= (real)sin(window->rotation);

					if (screen->far_distance - screen->near_distance>0.01f)
					{
						short layer_advance;

						window->zoom-= screen->zoom_multiplier/layer_depth*delta.position.z;
						layer_advance= (short)fast_ftol((real)floor(window->zoom));

						if (layer_advance>0)
						{
							{
								real y= real_local_random();
								real x= real_local_random();

								set_real_point2d(&window->layer_offsets[(word)(window->layer_offset - 1)%screen->layer_count], x, y);
							}
						}
						else if (layer_advance<0)
						{
							{
								real y= real_local_random();
								real x= real_local_random();

								set_real_point2d(&window->layer_offsets[window->layer_offset], x, y);
							}
						}

						window->layer_offset= (word)(window->layer_offset - layer_advance)%screen->layer_count;
						window->zoom-= layer_advance;

						if (window->zoom<0.0f || window->zoom>=1.0f)
						{
							error(_error_silent, "### ERROR fog_screen: base z failure (near=%f, far=%f, z=%f, offset=%d) -- tell Bernie!",
								screen->near_distance, screen->far_distance, window->zoom, layer_advance);
							return;
						}
					}

					{
						real phases_fraction[MAXIMUM_FOG_SCREEN_LAYERS];
						real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4];

						for (layer= 0; layer<screen->layer_count; layer++)
						{
							real const phases[MAXIMUM_FOG_SCREEN_LAYERS]= { 0.0f, 0.7135f, 0.3422f, 0.5798f };
							struct bitmap_group *bitmap_group= (struct bitmap_group *)tag_get('bitm', screen->map.index);

							match_assert(THIS_FILE, 622, bitmap_group && bitmap_group->bitmaps.count>0);

							if (screen->animation_period>0.0f)
							{
								real t= bitmap_group->bitmaps.count*phases[layer] + global_frame_parameters.game_time_sec/screen->animation_period;
								real animation_time= (real)PIN(t - floor(t), 0.0, 1.0);
								short animation_index;

								phases_fraction[layer]= animation_time;
								animation_index= (short)(fast_ftol((real)floor(t))%bitmap_group->bitmaps.count);

								if (animation_index<0)
								{
									if (!local_fog_screen_animation_warning_issued)
									{
										error(_error_silent, "### ERROR fog screen animation index is invalid -- tell Bernie!!");
										error(_error_silent, "\tindex=%d", animation_index);
										error(_error_silent, "\ttime=%f[%x]", global_frame_parameters.game_time_sec, *(unsigned long *)&global_frame_parameters.game_time_sec);
										error(_error_silent, "\tperiod=%f[%x]", screen->animation_period, *(unsigned long const *)&screen->animation_period);
										error(_error_silent, "\tphase=%f[%x]", phases[layer], *(unsigned long const *)&phases[layer]);
										error(_error_silent, "\tt=%f[%x]", t, *(unsigned long *)&t);
										error(_error_silent, "\tanimation_time=%f[%x]", phases_fraction[layer], *(unsigned long *)&phases_fraction[layer]);
										local_fog_screen_animation_warning_issued= TRUE;
									}

									animation_index= 0;
								}

								match_assert(THIS_FILE, 651, animation_index>=0 && animation_index<bitmap_group->bitmaps.count);

								local_fog_screen_animation_indices[layer]= animation_index;
							}
							else
							{
								phases_fraction[layer]= 0.0f;
								local_fog_screen_animation_indices[layer]= (short)(layer%bitmap_group->bitmaps.count);
							}
						}

						for (layer= 0; layer<screen->layer_count; layer++)
						{
							short offset_index= (word)(window->layer_offset + layer)%screen->layer_count;
							real distance= screen->near_distance + (layer + window->zoom)*layer_depth;
							real fade= (distance - screen->near_distance)*inverse_depth;
							real density= (real)pow(1.0 - pow(fabs(fade*2.0f - 1.0f), 3.0), 2.0)*(local_fog_eye_density*screen->far_density);
							real scale;
							real scale_cosine;
							real scale_sine;
							real_rgb_color *color;

							scale= screen->map_scale/screen->far_distance*distance;
							set_real_point3d((real_point3d *)&vector, 0.0f, 0.0f, -distance);
							matrix4x3_transform_point(&delta, (real_point3d *)&vector, (real_point3d *)&vector);

							window->layer_offsets[offset_index].x-= (vector.j*sine + vector.i*cosine)*screen->strafing_multiplier*parallax_scale;
							window->layer_offsets[offset_index].y-= (vector.j*cosine - vector.i*sine)*screen->strafing_multiplier*parallax_scale;

							color= &local_fog_screen_layer_colors[layer];

						if (screen->animation_period!=0.0f)
							{
								real f= phases_fraction[offset_index];
								real u= 1.0f - f;

								color->red= u*u*density;
								color->green= (f+f)*u*density;
								color->blue= f*f*density;
							}
							else
							{
								color->red= 0.0f;
								color->green= density;
								color->blue= 0.0f;
							}

							scale_cosine= scale*cosine;
							scale_sine= scale*sine;

							set_real_vector4d((real_vector4d *)vsh_constants__texanim[2*layer], scale_cosine*0.5f, scale_sine*aspect_ratio*0.5f, 0.0f, window->layer_offsets[offset_index].x);
							set_real_vector4d((real_vector4d *)vsh_constants__texanim[2*layer+1], scale_sine*-0.5f, scale_cosine*aspect_ratio*0.5f, 0.0f, window->layer_offsets[offset_index].y);
						}

						IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT);
						IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
				}
				}
			}

			if (screen->near_density==screen->far_density)
			{
				local_fog_screen_environment_enabled= FALSE;
				local_fog_screen_models_enabled= FALSE;
				return;
			}

			{
				word flags= global_window_parameters.fog.screen->flags;

				local_fog_screen_environment_enabled= !TEST_FLAG(flags, 0);
				local_fog_screen_models_enabled= !TEST_FLAG(flags, 1) && local_opaque_model_group_count>0;
			}
		}

		if (local_fog_screen_environment_enabled || local_fog_screen_models_enabled)
		{
			boolean success;
			boolean clear_depth= pass==0 &&
				!(TEST_FLAG(screen->flags, 0) && TEST_FLAG(screen->flags, 1)) &&
				(TEST_FLAG(screen->flags, 0) ||
					(TEST_FLAG(screen->flags, 1) && local_opaque_model_group_count>0) ||
					(rasterizer_water_get_visibility_for_window() && rasterizer_debug_options.draw_water));

			IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET_A | (clear_depth ? D3DCLEAR_ZBUFFER : 0), 0, 1.0f, 0);
			success= TRUE;

			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, pass ? D3DCMP_EQUAL : D3DCMP_LESSEQUAL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, pass==0);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

			if (pass==0)
			{
				real scale= 1.0f/(screen->far_distance - screen->near_distance);
				real vsh_constants__texscale_0[VSH_CONSTANTS__TEXSCALE_COUNT][4]=
				{
					{
						global_window_parameters.camera.forward.i*scale,
						global_window_parameters.camera.forward.j*scale,
						global_window_parameters.camera.forward.k*scale,
						-((dot_product3d((real_vector3d const *)&global_window_parameters.camera.position, &global_window_parameters.camera.forward) + screen->near_distance)*scale)
					},
					{ 0.0f, 0.0f, 0.0f, 0.0f },
					{ 0.0f, 0.0f, 0.0f, 0.0f }
				};

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale_0, 1);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));

			if (TEST_FLAG(global_window_parameters.fog.screen->flags, 2))
			{
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_FOG | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO);
			}
			else
			{
				rasterizer_set_texture_direct(0, global_rasterizer_data->planar_fog_density.index, 0);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				match_assert(THIS_FILE, 824, screen->far_density!=0.0f);

				pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
				pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(screen->near_density/screen->far_density);
				pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0, PS_REGISTER_ONE);
				pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
				pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO);
			}

			rasterizer_set_pixel_shader(&pixel_shader);

			if (local_fog_screen_models_enabled)
			{
				short group_index;

				for (group_index= 0; group_index<local_opaque_model_group_count; group_index++)
				{
					struct transparent_geometry_group *group= &local_opaque_model_groups[group_index];
					struct render_skinning skinning;

					if (group->shader->base.type==_shader_type_model)
					{
						struct shader_model const *model= (struct shader_model const *)shader_get_and_verify_type(group->shader, _shader_type_model);

						if (!TEST_FLAG(model->model.flags, 2))
						{
							real vsh_constants__texscale_1[2][4]=
							{
								{ model->model.map_scale.i*group->model_base_map_scale.i, 0.0f, 0.0f, 0.0f },
								{ 0.0f, model->model.map_scale.j*group->model_base_map_scale.j, 0.0f, 0.0f }
							};

							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSTEXTUREMODES, ps_TEXTUREMODES(TEX_2D, TEX_2D, 0, 0)));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_ENABLE));
							rasterizer_set_texture(1, 0, 1, model->model.base_map.index, group->shader_permutation_index);
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET+1, vsh_constants__texscale_1, VSH_CONSTANTS__TEXSCALE_COUNT-1));
						}
						else
						{
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSTEXTUREMODES, ps_TEXTUREMODES(TEX_2D, 0, 0, 0)));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE));
						}
					}
					else if (group->shader->base.type==3 || group->shader->base.type==8)
					{
						IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSTEXTUREMODES, 1);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE));
					}

					rasterizer_set_vertex_shader_permutation(40, (short)(rasterizer_transparent_geometry_get_primary_vertex_type(group)), 0);

					if (group->node_matrices && group->node_matrix_count)
					{
						skinning.node_matrix_count= group->node_matrix_count;
						skinning.node_matrices= (real_matrix4x3 *)group->node_matrices;
					}
					else
					{
						skinning.node_matrix_count= 1;
						skinning.node_matrices= (real_matrix4x3 *)global_identity4x3;
					}

					rasterizer_set_model_skinning(&skinning);

					if (success)
					{
						rasterizer_transparent_geometry_group_draw__internal(group, FALSE);

						if (rasterizer_debug_options.statistics_mode==2)
						{
							rasterizer_frame_statistics.unknown_D0++;
							rasterizer_frame_statistics.unknown_CC+= group->triangle_count;
							rasterizer_frame_statistics.unknown_C8+= rasterizer_frame_statistics_count_static_vertices(group->triangle_buffer, group->vertex_buffers);
						}
					}
				}

				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);

				if (!success)
				{
					error(_error_silent, "### ERROR rasterizer_environment_fog_screen_begin failed");
				}
			}
		}
	}
}

void _rasterizer_environment_fog_screen_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 949, global_d3d_device);

	if (rasterizer_environment_fog_screen_is_active())
	{
		match_assert(THIS_FILE, 953, local_fog_pass==0 || local_fog_pass==1);

		if (local_fog_screen_enabled)
		{
			match_assert(THIS_FILE, 957, global_window_parameters.fog.screen);
			match_assert(THIS_FILE, 958, global_window_parameters.window_index>=0 && global_window_parameters.window_index<MAXIMUM_WINDOWS);

			rasterizer_set_vertex_shader_permutation(10, vertex_buffer->type, shader_get_vertex_shader_permutation(shader));
			rasterizer_draw_dynamic_triangles_static_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);

			if (rasterizer_debug_options.statistics_mode==2)
			{
				rasterizer_frame_statistics.unknown_C0++;
				rasterizer_frame_statistics.unknown_BC+= triangle_count;
				rasterizer_frame_statistics.unknown_B8+= rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
			}
		}
	}
}

void _rasterizer_environment_fog_screen_end(
	void)
{
	boolean success= TRUE;
	match_assert(THIS_FILE, 997, global_d3d_device);

	if (rasterizer_environment_fog_screen_is_active())
	{
		struct fog_screen const *screen= global_window_parameters.fog.screen;
		struct fog_screen_window *window= &local_fog_screen_windows[global_window_parameters.window_index];
		boolean multipass_flag= local_fog_screen_environment_enabled || local_fog_screen_models_enabled;
		short layer_index;

		match_assert(THIS_FILE, 1006, local_fog_pass==0 || local_fog_pass==1);
		match_assert(THIS_FILE, 1008, global_window_parameters.fog.screen);
		match_assert(THIS_FILE, 1009, global_window_parameters.window_index>=0 && global_window_parameters.window_index<MAXIMUM_WINDOWS);

		for (layer_index= 0; layer_index<screen->layer_count; layer_index++)
		{
			rasterizer_set_texture_direct(layer_index, screen->map.index, local_fog_screen_animation_indices[(word)(window->layer_offset + layer_index)%screen->layer_count]);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, layer_index, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, layer_index, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, layer_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, layer_index, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, layer_index, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
		}

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, (local_fog_pass || !multipass_flag) ? _color_channel : _alpha_channel));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, multipass_flag ? D3DBLEND_INVDESTALPHA : D3DBLEND_ONE));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, multipass_flag ? D3DBLEND_ONE : D3DBLEND_SRCALPHA));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_FALSE));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0));
		rasterizer_set_vertex_shader_permutation(0x00, 8, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(
			PS_TEXTUREMODES_PROJECT2D,
			screen->layer_count>1 ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE,
			screen->layer_count>2 ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE,
			screen->layer_count>3 ? PS_TEXTUREMODES_PROJECT2D : PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32(&local_fog_screen_layer_colors[0]);
		pixel_shader.definition.PSConstant1[0]= real_rgb_color_to_pixel32(&local_fog_screen_layer_colors[1]);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSConstant0[1]= real_rgb_color_to_pixel32(&local_fog_screen_layer_colors[2]);
		pixel_shader.definition.PSConstant1[1]= real_rgb_color_to_pixel32(&local_fog_screen_layer_colors[3]);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_T3, PS_REGISTER_C1);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_T3, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_DOT_PRODUCT | PS_COMBINEROUTPUT_CD_DOT_PRODUCT | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_UNSIGNED_INVERT,
			screen->layer_count>1 ? PS_REGISTER_T1 | PS_INPUTMAPPING_UNSIGNED_INVERT : PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(
			screen->layer_count>2 ? PS_REGISTER_T2 | PS_INPUTMAPPING_UNSIGNED_INVERT : PS_REGISTER_ONE,
			screen->layer_count>3 ? PS_REGISTER_T3 | PS_INPUTMAPPING_UNSIGNED_INVERT : PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(
			screen->layer_count>2 ? PS_REGISTER_T2 | PS_INPUTMAPPING_UNSIGNED_INVERT : PS_REGISTER_ONE,
			screen->layer_count>3 ? PS_REGISTER_T3 : PS_REGISTER_ZERO,
			screen->layer_count>2 ? PS_REGISTER_T2 : PS_REGISTER_ZERO,
			PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(
			screen->layer_count>1 ? PS_REGISTER_T1 | PS_INPUTMAPPING_UNSIGNED_INVERT : PS_REGISTER_ONE,
			PS_REGISTER_R0,
			screen->layer_count>1 ? PS_REGISTER_T1 : PS_REGISTER_ZERO,
			PS_REGISTER_ONE);
		pixel_shader.definition.PSFinalCombinerConstant0= screen->color ? screen->color : real_rgb_color_to_pixel32(&global_window_parameters.fog.planar_color);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, -1, +1));
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, -1, 1);
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, +1, +1));
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, 1, 1);
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, +1, -1));
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, 1, -1);
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, -1, -1));
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, -1, -1);
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));

		if (local_fog_pass==0 && multipass_flag)
		{
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_INVDESTALPHA));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE));
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
			rasterizer_set_pixel_shader(&pixel_shader);

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, -1, +1));
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, -1, 1);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, +1, +1));
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, 1, 1);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, +1, -1));
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, 1, -1);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, -1, -1));
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, -1, -1);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
		}

		if (local_fog_pass!=0)
		{
			rasterizer_profile_end(18);
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_environment_fog_screen failed");
	}
}

boolean rasterizer_environment_fog_screen_model_begin(
	struct rasterizer_model_begin_parameters const *parameters)
{
	boolean success= FALSE;

	if (rasterizer_debug_options.draw_environment_fog_screen && !rasterizer_debug_options.drawing_mode &&
		rasterizer_environment_fog_screen_is_active())
	{
		struct fog_screen const *screen= global_window_parameters.fog.screen;
		real_vector3d vector;

		match_assert(THIS_FILE, 1138, parameters);
		match_assert(THIS_FILE, 1139, screen);

		vector_from_points3d(&global_window_parameters.camera.position, &parameters->centroid, &vector);

		if (dot_product3d(&vector, &global_window_parameters.camera.forward)<screen->far_distance)
		{
			local_model_parameters= parameters;
			local_node_matrices_copied= FALSE;
			success= TRUE;

			if (rasterizer_debug_options.statistics_mode==2)
			{
				rasterizer_frame_statistics.unknown_C4++;
			}
		}
	}

	return success;
}
