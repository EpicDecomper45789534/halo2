#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/system_headers.h"
#include "cutscene/cinematics.h"
#include "game/game_globals.h"
#ifndef TAG_BUILD
#include "interface/new_hud.h"
#endif
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/dx11/rasterizer_dx11.h"
#include "rasterizer/dx11/rasterizer_dx11_constants.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_lens_flares.h"
#include "rasterizer/dx9/rasterizer_dx9_pixel_shader.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_shaders.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_texture_camera.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_shader_submit_new.cpp"

enum e_state_constant_parameter_type
{
	_state_constant_parameter_type_color = 0,
	_state_constant_parameter_type_real,
	_state_constant_parameter_type_long,
	k_state_constant_parameter_type_count
};

enum
{
	k_state_constant_render_state_count = 7,
	k_state_constant_texture_state_count = 10
};

/* What happens to a value on its way into a constant. */
enum e_shader_value_function
{
	_shader_value_function_identity = 0,
	_shader_value_function_one_minus,
	_shader_value_function_cosine,
	_shader_value_function_one_minus_cosine,
	_shader_value_function_sine,
	_shader_value_function_one_minus_sine,
	k_shader_value_function_count
};

enum
{
	/* The components of a color, and all three of them. */
	k_number_of_shader_pass_pixel_shader_constant_component_masks = _shader_component_mask_xyz_rgb_color + 1
};

enum
{
	/* Where these begin in the constants of the vertex shader. */
	k_first_cn_constant = 18,
	k_first_vn_constant = 192,

	k_pixel_constant_count = 32,
	k_screenshot_stage_count = 4,
	NUMBER_OF_SHADER_SUBMIT_SHADERS = 1
};

enum
{
	/* textures with this flag are always set with the most detailed mipmap level */
	_shader_bitmap_state_highest_detail_bit = 0
};

/* Textures are set again when they need a more detailed level than the one they have, which lies between these. */
static real const k_minimum_mipmap_lod = 0.0f;
static real const k_maximum_mipmap_lod = 2.0f;
static real const k_maximum_desired_mipmap_lod = 4.0f;
static real const k_mipmap_lod_bias = 0.5f;
/* an original bug: natural logarithms are multiplied by this to get base 2, they should be divided;
   the levels of detail come out at half their value and more detailed mipmaps than needed are loaded */
static real const k_natural_log_2 = 0.6931472f;

enum
{
	MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL = 20000,
	MAXIMUM_SHADER_SUBMITS_PER_FRAME = 14336,
	k_shader_submit_record_level_of_detail_count = 4
};

/* s_shader_pass_postprocess_texture_new.flags */
enum
{
	_shader_pass_texture_linear_dimensions_bit = 1
};

/* ---------- macros */

/* The alpha of one pixel32 and the color of another. */
#define PIXEL32_FROM_ALPHA_AND_COLOR(a, c) ((((a) >> 24) << 24) | ((((c) >> 16) & 0xff) << 16) | ((((c) >> 8) & 0xff) << 8) | ((c) & 0xff))

/* ---------- types */

/* A render state or texture stage state that shaders can change. */
struct s_state_constant
{
	word state;
	byte state_index;
	byte parameter_type;
};

/* A bitmap of a shader or of a texture stage, and how it is transformed. */
struct s_shader_bitmap_state
{
	long bitmap_group_index;
	unsigned long flags;
	long width;
	long height;
	real mipmap_lod;
	real log_bitmap_dimension;
	union
	{
		real transform[10];
		struct
		{
			real bitmap_index;
			real_vector3d scale;
			real_vector3d translation;
			real rotation;
		};
	};
};

class c_shader_submission_interface_new
{
public:
	~c_shader_submission_interface_new()
	{
		set_pixel_shader(NULL);
	}

	void submit(long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, real lod_screen_pixels);
	void signal_object_has_changed();
	void signal_light_has_changed();
	void signal_object_lighting_has_changed();
	void signal_view_has_changed();
	void signal_extern_shader_has_changed(long extern_shader_index);
	void reset();
	void get_pixel_shader_code(void **code, long *code_size) const { *code = m_unknown1A80; *code_size = m_unknown1A88; }

private:
	void submit_bitmaps(s_tag_block_index const &bitmaps);
	void submit_vertex_constants(s_tag_block_index const &vertex_constants);
	void submit_pixel_constants(s_tag_block_index const &pixel_constants);
	void submit_shader_volatile_state(long level_of_detail_index, long layer_index, long pass_index, long implementation_index);
	void submit_shader_volatile_bitmap_state(long level_of_detail_index, long layer_index, long pass_index, long implementation_index);
	void submit_volatile_bitmaps(s_tag_block_index const &parameter_references);
	void submit_volatile_pixel_constants(s_tag_block_index const &parameter_references);
	void submit_volatile_vertex_constants(s_tag_block_index const &parameter_references);
	void submit_volatile_render_states(s_tag_block_index const &parameter_references);
	void submit_volatile_texture_states(s_tag_block_index const &parameter_references);
	void submit_render_states(s_tag_block_index const &render_states);
	unsigned long get_supported_filter(unsigned long stage, unsigned long filter);
	void submit_texture_states(s_tag_block_index const &texture_states);
	void submit_textures(s_tag_block_index const &textures);
	void submit_dirty_vn_constants();
	void submit_dirty_cn_constants();
	void submit_dirty_pixel_shader_constants();
	void submit_extern_texture(long stage, long texture_extern_index, long *res_x, long *res_y);
	void submit_pass_vertex_constants(s_tag_block_index const &externs);
	void submit_pass_pixel_constants(s_tag_block_index const &externs);
	void submit_pass_render_states(s_tag_block_index const &externs);
	void submit_pass_texture_states(s_tag_block_index const &externs);
	void dirty_shader_externs();
	void update_dirty_externs();
	void submit_pixel_shader();
	void submit_dirty_bitmaps();
	real evaluate_base_overlay(c_function_definition const *function, string_id input_name, string_id range_name, real time_period);
	bool build_extern_constant(real_vector4d *constant, long extern_index, long destination_mask, long texture_stage_index, long value_function);
	real apply_value_function(long value_function, real input);
	bool build_constant(s_shader_postprocess_overlay_new const *overlay, long destination_mask, long value_function, real_vector4d *constant);
	bool build_bitmap_constant(long bitmap_index, long destination_mask, long texture_stage_index, real_vector4d *constant);
	void build_pixel_shader();
	void set_pixel_shader(ID3D11PixelShader *pixel_shader);
	real calculate_desired_mipmap_lod(real log_bitmap_dimension);

	long m_shader_index;
	long m_previous_shader_index;
	long m_extern_shader_index;
	s_shader_postprocess_definition_new const *m_shader_definition;
	s_shader_template_postprocess_definition_new const *m_template_definition;
	s_shader_template_postprocess_level_of_detail_new const *m_template_level_of_detail;
	s_shader_template_postprocess_pass_new const *m_template_pass;
	s_shader_template_postprocess_implementation_new const *m_template_implementation;
	s_shader_pass_postprocess_definition_new const *m_shader_pass_definition;
	s_shader_pass_postprocess_implementation_new const *m_shader_pass_implementation;
	real m_mipmap_scale;
	real m_log_mipmap_scale;
	unsigned long m_dirty_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long m_dirty_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long m_dirty_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	unsigned long m_active_value_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long m_active_color_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long m_active_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	unsigned long m_updated_switch_externs[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];
	real m_value_externs[k_shader_value_extern_count];
	real_rgb_color m_color_externs[k_shader_color_extern_count];
	long m_switch_externs[k_shader_switch_extern_count];
	s_shader_bitmap_state m_bitmaps[64];
	s_shader_bitmap_state m_textures[8];
	bool m_dirty_textures[8];
	s_pixel_shader_definition m_pixel_shader; /* of the Xbox; not used */
	bool m_pixel_shader_is_new;
	char m_fragment_first_stages[16]; /* not used */
	real_vector4d m_vn_constants[16];
	real_vector4d m_cn_constants[16];
	unsigned long m_dirty_vn_constants;
	unsigned long m_dirty_cn_constants;
	unsigned long m_unknown1834[2]; /* 0x1834 */
	ID3D11PixelShader *m_current_pixel_shader;
	long m_pixel_shader_index;
	unsigned long m_dirty_pixel_constants;
	real_argb_color m_pixel_constants[k_pixel_constant_count];
	long m_submitted_level_of_detail;
	long m_submitted_layer_index;
	long m_submitted_pass_index;
	long m_submitted_implementation_index;
	void *m_unknown1A80;
	long m_unknown1A88;
};

struct s_shader_submit_record_globals
{
	unsigned long layer_flags[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL];
	byte maximum_level_of_detail[MAXIMUM_SIMULTANEOUS_TAG_INSTANCES_TOTAL];
	long submit_count;
	long level_of_detail_counts[k_shader_submit_record_level_of_detail_count];
	long shader_change_count;
	long implementation_change_count;
};

/* ---------- prototypes */

static void rasterizer_shader_submit_profile_mode(long profile_mode, long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, long lod_screen_pixels);
unsigned long FtoDW(real value);

/* ---------- globals */

/* the compiled pixel shader, which is not here */

static char const *render_layer_names[k_number_of_render_layers] =
{
	"",
	"texaccum",
	"overlay",
	"lightmap",
	"",
	"sh prt",
	"water alpha",
	"selfillumination",
	"environment_map",
	"stencil_shadow",
	"shadow_buffer_generate",
	"shadow_buffer_apply",
	"lightaccum_diffuse",
	"lightaccum_specular",
	"lightaccum_albedo",
	"transparent",
	"fog",
	"selfibloomination",
	"active_camo",
	"active_camo_stencil",
	"decal",
	"hologram",
	"error_report",
	"",
	""
};

static s_shader_submit_record_globals shader_submit_record_globals;

static s_state_constant render_state_constants[k_state_constant_render_state_count] =
{
	{ D3DRS_BLENDFACTOR, 0, _state_constant_parameter_type_color },
	{ D3DRS_BLENDFACTOR, 1, _state_constant_parameter_type_color },
	{ D3DRS_ALPHAREF, 2, _state_constant_parameter_type_long },
	{ D3DRS_SLOPESCALEDEPTHBIAS, 3, _state_constant_parameter_type_real },
	{ D3DRS_DEPTHBIAS, 4, _state_constant_parameter_type_real },
	{ 0, 0, _state_constant_parameter_type_color },
	{ D3DRS_FOGCOLOR, 6, _state_constant_parameter_type_color }
};

/* The third and the fourth one have state and index the wrong way round. */
static s_state_constant texture_state_constants[k_state_constant_texture_state_count] =
{
	{ D3DSAMP_MIPMAPLODBIAS, 0, _state_constant_parameter_type_real },
	{ 0, 0, _state_constant_parameter_type_color },
	{ 2, D3DSAMP_BORDERCOLOR, _state_constant_parameter_type_color },
	{ 3, D3DSAMP_BORDERCOLOR, _state_constant_parameter_type_color }
};

/* What Direct3D 9 has of them. The name is made up. */
static bool texture_state_supported[k_state_constant_texture_state_count] = { true, false, true, true };

/* The parts of a color that a component mask writes to. */
static unsigned long component_masks[k_shader_component_mask_count] =
{
	0x00ff0000,
	0x0000ff00,
	0x000000ff,
	0xff000000,
	0x00ffffff,
	0x00ff0000,
	0x0000ff00,
	0x000000ff,
	0xff000000,
	0x00ffff00,
	0xff0000ff,
	0x00ffff00,
	0xff0000ff,
	0xffffffff,
	0xffffff00,
	0xffffff00,
	0x00ffffff,
	0x00ffffff,
	0xffffffff,
	0xffffffff,
	0xffffffff
};

static long shader_submit_record_frame_index = NONE;

static real const shader_level_of_detail_bias_scales[8] = { 1.0f, 0.25f, 0.5f, 2.0f, 4.0f, 0.0f, 1.0f, 0.0f };

static bool shader_submit_initialize_pending = true;
static profile_section rasterizer_shader_submit_initialize_profile = { "rasterizer_shader_submit_initialize", NONE, true };
static profile_section rasterizer_shader_submit_profile = { "rasterizer_shader_submit", NONE, true };

static real window_level_of_detail_scales[8];
static IUnknown *shader_submit_new_pixel_shaders[NUMBER_OF_SHADER_SUBMIT_SHADERS];
static bool g_shader_submit_crap_pixel_shader;
static bool shader_submit_shaders_created;
long g_rasterizer_z_target_mode;
c_shader_submission_interface_new g_shader_submit_interface;
static bool g_shader_submit_report; /* the name is made up */

/* ---------- code */

void c_shader_submission_interface_new::submit_bitmaps(s_tag_block_index const &bitmap_indices)
{
	if (bitmap_indices.count != 0)
	{
		s_shader_postprocess_bitmap_new const *bitmaps = m_shader_definition->get_bitmap(0);
		s_shader_template_postprocess_remapping_new const *remapping = m_template_definition->get_remapping(bitmap_indices.start_index);

		for (long i = 0; i < bitmap_indices.count; i++)
		{
			match_assert(THIS_FILE, 722, bitmaps && remapping);

			s_shader_bitmap_state *bitmap_state = &m_bitmaps[remapping->bitmap.transform_index];

			if (bitmaps[remapping->bitmap.source_index].bitmap_group_index != NONE)
			{
				s_shader_postprocess_bitmap_new const *bitmap = &bitmaps[remapping->bitmap.source_index];

				bitmap_state->bitmap_group_index = bitmap->bitmap_group_index;
				bitmap_state->bitmap_index = (real)bitmap->bitmap_index;
				bitmap_state->log_bitmap_dimension = bitmap->log_bitmap_dimension;
			}
			else
			{
				bitmap_state->bitmap_group_index = global_rasterizer_data->default_textures[_bitmap_type_2d].index;
				bitmap_state->bitmap_index = 0.0f;
				bitmap_state->log_bitmap_dimension = 0.0f;
			}

			bitmap_state->mipmap_lod = k_maximum_mipmap_lod + 1.0f;
			remapping++;
		}
	}
}

void c_shader_submission_interface_new::submit_vertex_constants(s_tag_block_index const &vertex_constants)
{
	if (vertex_constants.count != 0)
	{
		real_vector4d *dest_constants[2] = { m_vn_constants, m_cn_constants };
		unsigned long *dirty_constants[2] = { &m_dirty_vn_constants, &m_dirty_cn_constants };
		real_vector4d const *shader_constants = m_shader_definition->get_vertex_constant(0);
		s_shader_template_postprocess_remapping_new const *remapping = m_template_definition->get_remapping(vertex_constants.start_index);

		for (long i = 0; i < vertex_constants.count; i++)
		{
			real_vector4d *destination = &dest_constants[remapping->info.vertex_constant.register_bank][remapping->info.vertex_constant.constant_index];
			real_vector4d const *source = &shader_constants[remapping->source_index];

			SET_FLAG(*dirty_constants[remapping->info.vertex_constant.register_bank], remapping->info.vertex_constant.constant_index, true);

			switch (remapping->info.vertex_constant.component_mask)
			{
			case _shader_component_mask_x_value:
			case _shader_component_mask_x_uniform_scale:
				destination->i = source->i;
				break;
			case _shader_component_mask_y_value:
			case _shader_component_mask_y_uniform_scale:
				destination->j = source->j;
				break;
			case _shader_component_mask_z_value:
			case _shader_component_mask_z_uniform_scale:
				destination->k = source->k;
				break;
			case _shader_component_mask_w_value:
			case _shader_component_mask_w_uniform_scale:
				destination->l = source->l;
				break;
			case _shader_component_mask_xyz_rgb_color:
			case _shader_component_mask_xyz_3d_scale:
			case _shader_component_mask_xyz_3d_translation:
				destination->i = source->i;
				destination->j = source->j;
				destination->k = source->k;
				break;
			case _shader_component_mask_xy_2d_scale:
			case _shader_component_mask_xy_2d_translation:
				destination->i = source->i;
				destination->j = source->j;
				break;
			case _shader_component_mask_zw_2d_scale:
			case _shader_component_mask_zw_2d_translation:
				destination->k = source->k;
				destination->l = source->l;
				break;
			case _shader_component_mask_xyzw_2d_simple_transform:
			case _shader_component_mask_xyzw_row1_3d_affine_transform:
			case _shader_component_mask_xyzw_row2_3d_affine_transform:
			case _shader_component_mask_xyzw_row3_3d_affine_transform:
				*destination = *source;
				break;
			case _shader_component_mask_xyw_row1_2d_affine_transform:
			case _shader_component_mask_xyw_row2_2d_affine_transform:
				destination->i = source->i;
				destination->j = source->j;
				destination->l = source->l;
				break;
			}

			remapping++;
		}
	}
}

bool render_layer_is_current(long layer_index);
void *shell_get_game_engine(void);

void c_shader_submission_interface_new::submit_pixel_constants(s_tag_block_index const &pixel_constants)
{
	if (pixel_constants.count != 0)
	{
		unsigned long const *shader_constants = m_shader_definition->get_pixel_constant(0);
		s_shader_template_postprocess_remapping_new const *remapping = m_template_definition->get_remapping(pixel_constants.start_index);

		for (long i = 0; i < pixel_constants.count; i++)
		{
			s_pixel_shader_constant_info const *pixel_constant = &remapping->info.pixel_constant;

			SET_FLAG(m_dirty_pixel_constants, pixel_constant->constant_index, true);

			unsigned long mask = component_masks[pixel_constant->component_mask];
			unsigned long constant = shader_constants[remapping->source_index];

			if (render_layer_is_current(24))
			{
				void *game_engine = shell_get_game_engine();
				if (game_engine != NULL)
				{
					typedef unsigned long (*t_override)(void *, long, unsigned long);
					long user_index = render.user_index;
					constant = ((t_override)(*(void ***)game_engine)[0x308 / sizeof(void *)])(game_engine, user_index, constant);
				}
			}

			real_argb_color thecolor;

			pixel32_to_real_argb_color(constant, &thecolor);

			if (mask & 0xFF000000)
			{
				real value = apply_value_function(pixel_constant->value_function, thecolor.alpha);
				m_pixel_constants[pixel_constant->constant_index].alpha = value;
			}

			if (mask & 0x00FF0000)
			{
				real value = apply_value_function(pixel_constant->value_function, thecolor.red);
				m_pixel_constants[pixel_constant->constant_index].red = value;
			}

			if (mask & 0x0000FF00)
			{
				real value = apply_value_function(pixel_constant->value_function, thecolor.green);
				m_pixel_constants[pixel_constant->constant_index].green = value;
			}

			if (mask & 0x000000FF)
			{
				real value = apply_value_function(pixel_constant->value_function, thecolor.blue);
				m_pixel_constants[pixel_constant->constant_index].blue = value;
			}

			remapping++;
		}
	}
}

void c_shader_submission_interface_new::submit_shader_volatile_state(long level_of_detail_index, long layer_index, long pass_index, long implementation_index)
{
	if (level_of_detail_index < m_shader_definition->levels_of_detail.count)
	{
		s_shader_postprocess_level_of_detail_new const *level_of_detail = m_shader_definition->get_level_of_detail(level_of_detail_index);

		if ((level_of_detail->available_layer_flags & FLAG(layer_index)) && layer_index < level_of_detail->layers.count)
		{
			s_tag_block_index const *layer = m_shader_definition->get_layer(level_of_detail->layers.start_index + layer_index);
			match_assert(THIS_FILE, 907, layer);

			if (pass_index < layer->count)
			{
				s_tag_block_index const *pass = m_shader_definition->get_pass(layer->start_index + pass_index);
				match_assert(THIS_FILE, 912, pass);

				if (implementation_index < pass->count)
				{
					s_shader_postprocess_implementation_new const *implementation = m_shader_definition->get_implementation(pass->start_index + implementation_index);

					submit_volatile_pixel_constants(implementation->pixel_constants);
					submit_volatile_vertex_constants(implementation->vertex_constants);
					submit_volatile_render_states(implementation->render_states);
					submit_volatile_texture_states(implementation->texture_states);
				}
			}
		}
	}
}

void c_shader_submission_interface_new::submit_shader_volatile_bitmap_state(long level_of_detail_index, long layer_index, long pass_index, long implementation_index)
{
	if (level_of_detail_index < m_shader_definition->levels_of_detail.count)
	{
		s_shader_postprocess_level_of_detail_new const *level_of_detail = m_shader_definition->get_level_of_detail(level_of_detail_index);

		if ((level_of_detail->available_layer_flags & FLAG(layer_index)) && layer_index < level_of_detail->layers.count)
		{
			s_tag_block_index const *layer = m_shader_definition->get_layer(level_of_detail->layers.start_index + layer_index);

			if (pass_index < layer->count)
			{
				s_tag_block_index const *pass = m_shader_definition->get_pass(layer->start_index + pass_index);

				if (implementation_index < pass->count)
				{
					s_shader_postprocess_implementation_new const *implementation = m_shader_definition->get_implementation(pass->start_index + implementation_index);

					submit_volatile_bitmaps(implementation->bitmap_transforms);
				}
			}
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_bitmaps(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->bitmap.parameter_index);
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);

			for (long j = 0; j < parameter->overlay_references.count; j++)
			{
				s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);

				overlay_value = overlay->function.map_to_output_range(overlay_value);
				m_bitmaps[reference->bitmap.transform_index].transform[overlay_reference->type] = overlay_value;
				overlay_reference++;
			}

			reference++;
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_pixel_constants(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_pixel_shader_constant_info const *pcr = &reference->info.pixel_constant;
			match_assert(THIS_FILE, 1000, pcr);

			SET_FLAG(m_dirty_pixel_constants, pcr->constant_index, true);

			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->parameter_index);
			match_assert(THIS_FILE, 1006, parameter);

			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);
			match_assert(THIS_FILE, 1008, overlay_reference);

			s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
			real_vector4d constant = { 0.0f, 0.0f, 0.0f, 0.0f };

			build_constant(overlay, reference->info.pixel_constant.component_mask, reference->info.pixel_constant.value_function, &constant);
			constant.i = PIN(constant.i, 0.0f, 1.0f);
			constant.j = PIN(constant.j, 0.0f, 1.0f);
			constant.k = PIN(constant.k, 0.0f, 1.0f);
			constant.l = PIN(constant.l, 0.0f, 1.0f);

			if (render_layer_is_current(24))
			{
				void *game_engine = shell_get_game_engine();
				if (game_engine != NULL)
				{
					typedef unsigned long (*t_override)(void *, long, unsigned long);
					unsigned long r = (unsigned long)(unsigned long long)(long long)(constant.i * 255.0f);
					unsigned long g = (unsigned long)(unsigned long long)(long long)(constant.j * 255.0f);
					unsigned long b = (unsigned long)(unsigned long long)(long long)(constant.k * 255.0f);
					unsigned long packed = ((((0xFFFFFF00u | r) << 8) | g) << 8) | b;
					packed = ((t_override)(*(void ***)game_engine)[0x308 / sizeof(void *)])(game_engine, render.user_index, packed);
					constant.i = (real)((packed >> 16) & 0xFF) / 255.0f;
					constant.j = (real)((packed >> 8) & 0xFF) / 255.0f;
					constant.k = (real)(packed & 0xFF) / 255.0f;
				}
			}

			unsigned long mask = component_masks[pcr->component_mask];

			/* every time the same */
			for (long component_index = 0; component_index < 4; component_index++)
			{
				if (mask & 0xFF000000)
				{
					m_pixel_constants[pcr->constant_index].alpha = constant.l;
				}

				if (mask & 0x00FF0000)
				{
					m_pixel_constants[pcr->constant_index].red = constant.i;
				}

				if (mask & 0x0000FF00)
				{
					m_pixel_constants[pcr->constant_index].green = constant.j;
				}

				if (mask & 0x000000FF)
				{
					m_pixel_constants[pcr->constant_index].blue = constant.k;
				}
			}

			reference++;
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_vertex_constants(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);
		real_vector4d *dest_constants[2] = { m_vn_constants, m_cn_constants };
		unsigned long *dirty_constants[2] = { &m_dirty_vn_constants, &m_dirty_cn_constants };

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->parameter_index);
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);
			s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
			real_vector4d *constant = &dest_constants[reference->info.vertex_constant.register_bank][reference->info.vertex_constant.constant_index];

			if (reference->info.vertex_constant.component_mask < _shader_component_mask_x_uniform_scale)
			{
				build_constant(overlay, reference->info.vertex_constant.component_mask, 0, constant);
			}
			else
			{
				build_bitmap_constant(reference->info.vertex_constant.transform_index, reference->info.vertex_constant.component_mask, reference->info.vertex_constant.texture_stage_index, constant);
			}

			match_vassert(THIS_FILE, 1204, reference->info.vertex_constant.register_bank >= 0 && reference->info.vertex_constant.register_bank < _countof(dirty_constants), "reference->vertex_constant.register_bank >= 0 && reference->vertex_constant.register_bank < _countof(dirty_constants)");
			SET_FLAG(*dirty_constants[reference->info.vertex_constant.register_bank], reference->info.vertex_constant.constant_index, true);
			reference++;
		}
	}
}

unsigned long rasterizer_get_sampler_state(unsigned long stage, unsigned long state);
void rasterizer_get_shader_color_extern(long extern_index, real_rgb_color *color);

void c_shader_submission_interface_new::submit_volatile_render_states(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->parameter_index);
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);
			s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
			s_state_constant const *state_constant = &render_state_constants[reference->info.render_state.render_state];

			match_vassert(THIS_FILE, 1121, state_constant->state_index==reference->info.render_state.render_state, "state_constant->state_index==reference->render_state.render_state");

			if (reference->info.render_state.parameter_type == _shader_parameter_type_value)
			{
				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);

				overlay_value = overlay->function.map_to_output_range(overlay_value);

				switch (state_constant->parameter_type)
				{
				case _state_constant_parameter_type_real:
					rasterizer_submit_renderstate(state_constant->state, *(unsigned long *)&overlay_value);
					break;
				case _state_constant_parameter_type_color:
				{
					unsigned long color = real_alpha_to_pixel32(overlay_value);
					unsigned long previous_value = rasterizer_get_renderstate(state_constant->state);

					rasterizer_submit_renderstate(state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(color, previous_value));
					break;
				}
				case _state_constant_parameter_type_long:
					rasterizer_submit_renderstate(state_constant->state, real_to_long_round(overlay_value));
					break;
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1154, reference->info.render_state.parameter_type==_shader_parameter_type_color, "reference->render_state.parameter_type==_shader_parameter_type_color");
				match_assert(THIS_FILE, 1155, state_constant->parameter_type==_state_constant_parameter_type_color);

				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);
				unsigned long color = overlay->function.evaluate_color(overlay_value);
				unsigned long previous_value = rasterizer_get_renderstate(state_constant->state);

				rasterizer_submit_renderstate(state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(previous_value, color));
			}

			reference++;
		}
	}
}

void c_shader_submission_interface_new::submit_volatile_texture_states(s_tag_block_index const &parameter_references)
{
	if (parameter_references.count > 0)
	{
		s_shader_postprocess_animated_parameter_reference const *reference = m_shader_definition->get_parameter_reference(parameter_references.start_index);

		for (long i = 0; i < parameter_references.count; i++)
		{
			s_shader_postprocess_animated_parameter const *parameter = m_shader_definition->get_parameter(reference->parameter_index);
			s_shader_postprocess_overlay_reference const *overlay_reference = m_shader_definition->get_overlay_reference(parameter->overlay_references.start_index);
			s_shader_postprocess_overlay_new const *overlay = m_shader_definition->get_overlay(overlay_reference->overlay_index);
			s_state_constant const *state_constant = &texture_state_constants[reference->info.texture_state.texture_state];

			if (!texture_state_supported[reference->info.texture_state.texture_state])
			{
				continue;
			}

			match_vassert(THIS_FILE, 1187, state_constant->state_index==reference->info.texture_state.texture_state, "state_constant->state_index==reference->texture_state.texture_state");

			if (reference->info.texture_state.parameter_type == _shader_parameter_type_value)
			{
				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);

				overlay_value = overlay->function.map_to_output_range(overlay_value);

				switch (state_constant->parameter_type)
				{
				case _state_constant_parameter_type_real:
					rasterizer_submit_sampler_state(reference->info.texture_state.texture_stage_index, state_constant->state, *(unsigned long *)&overlay_value);
					break;
				case _state_constant_parameter_type_color:
				{
					unsigned long color = real_alpha_to_pixel32(overlay_value);
					unsigned long original_color = rasterizer_get_sampler_state(reference->info.texture_state.texture_stage_index, state_constant->state);

					rasterizer_submit_sampler_state(reference->info.texture_state.texture_stage_index, state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(color, original_color));
					break;
				}
				case _state_constant_parameter_type_long:
					rasterizer_submit_sampler_state(reference->info.texture_state.texture_stage_index, state_constant->state, real_to_long_round(overlay_value));
					break;
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1218, reference->info.texture_state.parameter_type==_shader_parameter_type_color, "reference->texture_state.parameter_type==_shader_parameter_type_color");
				match_assert(THIS_FILE, 1219, state_constant->parameter_type==_state_constant_parameter_type_color);

				real overlay_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);
				unsigned long color = overlay->function.evaluate_color(overlay_value);
				unsigned long original_color = rasterizer_get_sampler_state(reference->info.texture_state.texture_stage_index, state_constant->state);

				rasterizer_submit_sampler_state(reference->info.texture_state.texture_stage_index, state_constant->state, PIXEL32_FROM_ALPHA_AND_COLOR(original_color, color));
			}

			reference++;
		}
	}
}

__declspec(noinline) void c_shader_submission_interface_new::submit_render_states(s_tag_block_index const &render_state_indices)
{
	if (render_state_indices.count != 0)
	{
		s_render_state const *render_states = m_shader_pass_definition->get_render_state(render_state_indices.start_index);

		for (long i = 0; i < render_state_indices.count; i++)
		{
			match_assert(THIS_FILE, 1243, render_states);

			if (render_states->state_index == D3DRS_DEPTHBIAS)
			{
				global_rasterizer_state.shader_pass_depth_bias = *(real const *)&render_states->value;
			}
			else if (render_states->state_index == D3DRS_SLOPESCALEDEPTHBIAS)
			{
				global_rasterizer_state.shader_pass_slope_scale_depth_bias = *(real const *)&render_states->value;
			}
			else
			{
				rasterizer_submit_renderstate(render_states->state_index, render_states->value);
			}

			render_states++;
		}
	}
}

/* Nothing calls it; its name is a guess. */
unsigned long c_shader_submission_interface_new::get_supported_filter(unsigned long stage, unsigned long filter)
{
	if (filter == 3)
	{
		filter = 2;
	}

	return filter;
}

void c_shader_submission_interface_new::submit_texture_states(s_tag_block_index const &texture_states)
{
	if (texture_states.count != 0)
	{
		s_shader_pass_postprocess_texture_state const *texture_state = m_shader_pass_definition->get_texture_state(texture_states.start_index);

		for (long i = 0; i < texture_states.count; i++)
		{
			unsigned long stage = i;

			match_assert(THIS_FILE, 1285, texture_state);

			rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, texture_state->address_u);
			rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, texture_state->address_v);
			rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSW, texture_state->address_w);
			rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, texture_state->magnification_filter);
			rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, texture_state->minification_filter);
			rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, texture_state->mipmap_filter);
			rasterizer_submit_sampler_state(stage, D3DSAMP_MIPMAPLODBIAS, *(unsigned long *)&texture_state->mipmap_lod_bias);
			rasterizer_submit_sampler_state(stage, D3DSAMP_MAXMIPLEVEL, texture_state->maximum_mipmap_level);
			rasterizer_submit_sampler_state(stage, D3DSAMP_MAXANISOTROPY, texture_state->maximum_anisotropy);
			rasterizer_submit_sampler_state(stage, D3DSAMP_BORDERCOLOR, texture_state->border_color);
			texture_state++;
		}
	}
}

void c_shader_submission_interface_new::submit_dirty_vn_constants()
{
	unsigned long dirty_constants = m_dirty_vn_constants;

	while (dirty_constants)
	{
		long constant_index = lowest_bit_set(dirty_constants);
		real v[4] = { m_vn_constants[constant_index].i, m_vn_constants[constant_index].j, m_vn_constants[constant_index].k, m_vn_constants[constant_index].l };

		g_vertex_shader_constants.set(constant_index + k_first_vn_constant, v, 1);
		SET_BIT(dirty_constants, constant_index, false);
		SET_BIT(m_dirty_vn_constants, constant_index, false);
	}
}

void c_shader_submission_interface_new::submit_dirty_cn_constants()
{
	unsigned long dirty_constants = m_dirty_cn_constants;

	while (dirty_constants)
	{
		long constant_index = lowest_bit_set(dirty_constants);

		g_vertex_shader_constants.set(constant_index + k_first_cn_constant, &m_cn_constants[constant_index], 1);
		SET_BIT(dirty_constants, constant_index, false);
		SET_BIT(m_dirty_cn_constants, constant_index, false);
	}
}

void c_shader_submission_interface_new::submit_dirty_pixel_shader_constants()
{
	long i;
	real values[k_pixel_constant_count * 4];
	long first_index = NONE;
	long last_index = NONE;

	for (i = 0; i < k_pixel_constant_count; i++)
	{
		if (!TEST_FLAG(m_dirty_pixel_constants, i))
		{
			continue;
		}

		if (first_index == NONE)
		{
			first_index = i;
		}
		last_index = i;
	}

	if (first_index != NONE)
	{
		for (i = first_index; i <= last_index; i++)
		{
			values[i * 4 + 0] = m_pixel_constants[i].red;
			values[i * 4 + 1] = m_pixel_constants[i].green;
			values[i * 4 + 2] = m_pixel_constants[i].blue;
			values[i * 4 + 3] = m_pixel_constants[i].alpha;
		}

		g_pixel_shader_constants.set(first_index, &values[first_index * 4], last_index - first_index + 1);
	}
}

void c_shader_submission_interface_new::submit_pass_vertex_constants(s_tag_block_index const &externs)
{
	if (externs.count != 0)
	{
		real_vector4d *dest_constants[2] = { m_vn_constants, m_cn_constants };
		unsigned long *dirty_constants[2] = { &m_dirty_vn_constants, &m_dirty_cn_constants };
		s_shader_pass_postprocess_extern_new const *pass_extern = m_shader_pass_definition->get_extern(externs.start_index);

		for (long i = 0; i < externs.count; i++)
		{
			match_assert(THIS_FILE, 1799, pass_extern);

			build_extern_constant(
				&dest_constants[pass_extern->info.vertex_constant.register_bank][pass_extern->info.vertex_constant.constant_index],
				pass_extern->extern_index,
				pass_extern->info.vertex_constant.component_mask,
				pass_extern->info.vertex_constant.texture_stage_index,
				0);
			SET_BIT(*dirty_constants[pass_extern->info.vertex_constant.register_bank], pass_extern->info.vertex_constant.constant_index, true);
			pass_extern++;
		}
	}
}

void c_shader_submission_interface_new::submit_pass_pixel_constants(s_tag_block_index const &externs)
{
	if (externs.count != 0)
	{
		s_shader_pass_postprocess_extern_new const *pass_extern = m_shader_pass_definition->get_extern(externs.start_index);
		real_vector4d data = { 0.0f, 0.0f, 0.0f, 0.0f };

		for (long i = 0; i < externs.count; i++)
		{
			s_pixel_shader_constant_info const *pixel_constant = &pass_extern->info.pixel_constant;

			SET_FLAG(m_dirty_pixel_constants, pixel_constant->constant_index, true);

			unsigned long mask = component_masks[pixel_constant->component_mask];

			build_extern_constant(&data, pass_extern->extern_index, pass_extern->info.pixel_constant.component_mask, 0, pass_extern->info.pixel_constant.value_function);

			if (pass_extern->info.pixel_constant.scale_bias)
			{
				data.i = data.i * 0.5f + 0.5f;
				data.j = data.j * 0.5f + 0.5f;
				data.k = data.k * 0.5f + 0.5f;
				data.l = data.l * 0.5f + 0.5f;
			}

			data.i = PIN(data.i, 0.0f, 1.0f);
			data.j = PIN(data.j, 0.0f, 1.0f);
			data.k = PIN(data.k, 0.0f, 1.0f);
			data.l = PIN(data.l, 0.0f, 1.0f);

			if (mask & 0xFF000000)
			{
				m_pixel_constants[pixel_constant->constant_index].alpha = data.l;
			}

			if (mask & 0x00FF0000)
			{
				m_pixel_constants[pixel_constant->constant_index].red = data.i;
			}

			if (mask & 0x0000FF00)
			{
				m_pixel_constants[pixel_constant->constant_index].green = data.j;
			}

			if (mask & 0x000000FF)
			{
				m_pixel_constants[pixel_constant->constant_index].blue = data.k;
			}

			pass_extern++;
		}
	}
}

void c_shader_submission_interface_new::submit_pass_render_states(s_tag_block_index const &externs)
{
	if (externs.count > 0)
	{
		s_shader_pass_postprocess_extern_new const *extern_state = m_shader_pass_definition->get_extern(externs.start_index);

		for (long i = 0; i < externs.count; i++)
		{
			s_state_constant const *state_constant = &render_state_constants[extern_state->info.render_state.render_state];

			match_vassert(THIS_FILE, 1889, state_constant->state_index==extern_state->info.render_state.render_state, "state_constant->state_index==extern_state->render_state.render_state");

			if (extern_state->info.render_state.parameter_type == _shader_parameter_type_value)
			{
				real value = m_value_externs[extern_state->extern_index];

				switch (state_constant->parameter_type)
				{
				case _state_constant_parameter_type_real:
					rasterizer_submit_renderstate(state_constant->state, *(unsigned long *)&value);
					break;

				case _state_constant_parameter_type_color:
					{
						unsigned long pixel = real_alpha_to_pixel32(value);
						unsigned long old_pixel = rasterizer_get_renderstate(state_constant->state);

						rasterizer_submit_renderstate(
							state_constant->state,
							PIXEL32_FROM_ALPHA_AND_COLOR(pixel, old_pixel));
					}
					break;

				case _state_constant_parameter_type_long:
					rasterizer_submit_renderstate(state_constant->state, real_to_long_round(value));
					break;
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1921, extern_state->info.render_state.parameter_type==_shader_parameter_type_color, "extern_state->render_state.parameter_type==_shader_parameter_type_color");
				match_assert(THIS_FILE, 1922, state_constant->parameter_type==_state_constant_parameter_type_color);

				unsigned long pixel = real_rgb_color_to_pixel32(&m_color_externs[extern_state->extern_index]);
				unsigned long old_pixel = rasterizer_get_renderstate(state_constant->state);

				rasterizer_submit_renderstate(
					state_constant->state,
					PIXEL32_FROM_ALPHA_AND_COLOR(old_pixel, pixel));
			}

			extern_state++;
		}
	}
}

void c_shader_submission_interface_new::submit_pass_texture_states(s_tag_block_index const &externs)
{
	if (externs.count > 0)
	{
		s_shader_pass_postprocess_extern_new const *extern_state = m_shader_pass_definition->get_extern(externs.start_index);

		for (long i = 0; i < externs.count; i++)
		{
			s_state_constant const *state_constant = &texture_state_constants[extern_state->info.texture_state.texture_state];

			if (!texture_state_supported[extern_state->info.texture_state.texture_state])
			{
				continue;
			}

			match_vassert(THIS_FILE, 1947, state_constant->state_index==extern_state->info.texture_state.texture_state, "state_constant->state_index==extern_state->texture_state.texture_state");

			if (extern_state->info.texture_state.parameter_type == _shader_parameter_type_value)
			{
				real value = m_value_externs[extern_state->extern_index];

				switch (state_constant->parameter_type)
				{
				case _state_constant_parameter_type_real:
					rasterizer_submit_sampler_state(extern_state->info.texture_state.texture_stage_index, state_constant->state, *(unsigned long *)&value);
					break;

				case _state_constant_parameter_type_color:
					{
						unsigned long pixel = real_alpha_to_pixel32(value);
						unsigned long original_color = rasterizer_get_sampler_state(extern_state->info.texture_state.texture_stage_index, state_constant->state);

						rasterizer_submit_sampler_state(
							extern_state->info.texture_state.texture_stage_index,
							state_constant->state,
							PIXEL32_FROM_ALPHA_AND_COLOR(pixel, original_color));
					}
					break;

				case _state_constant_parameter_type_long:
					rasterizer_submit_sampler_state(extern_state->info.texture_state.texture_stage_index, state_constant->state, real_to_long_round(value));
					break;
				}
			}
			else
			{
				match_vassert(THIS_FILE, 1977, extern_state->info.texture_state.parameter_type==_shader_parameter_type_color, "extern_state->texture_state.parameter_type==_shader_parameter_type_color");
				match_assert(THIS_FILE, 1978, state_constant->parameter_type==_state_constant_parameter_type_color);

				unsigned long pixel = real_rgb_color_to_pixel32(&m_color_externs[extern_state->extern_index]);
				unsigned long original_color = rasterizer_get_sampler_state(extern_state->info.texture_state.texture_stage_index, state_constant->state);

				rasterizer_submit_sampler_state(
					extern_state->info.texture_state.texture_stage_index,
					state_constant->state,
					PIXEL32_FROM_ALPHA_AND_COLOR(original_color, pixel));
			}

			extern_state++;
		}
	}
}

void c_shader_submission_interface_new::update_dirty_externs()
{
	unsigned long updated_values[BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count)];
	unsigned long updated_colors[BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count)];
	unsigned long updated_switches[BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count)];

	memset(m_updated_switch_externs, 0, sizeof(m_updated_switch_externs));

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		updated_values[vector_index] = m_dirty_value_externs[vector_index] & m_active_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		updated_colors[vector_index] = m_dirty_color_externs[vector_index] & m_active_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		updated_switches[vector_index] = m_dirty_switch_externs[vector_index] & m_active_switch_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		unsigned long dirty_flags = updated_values[vector_index];

		while (dirty_flags != 0)
		{
			long dirty_bit = lowest_bit_set(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			m_value_externs[extern_index] = rasterizer_get_shader_value_extern(extern_index);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2057, m_dirty_value_externs), extern_index, false);
		}
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		unsigned long dirty_flags = updated_colors[vector_index];

		while (dirty_flags != 0)
		{
			long dirty_bit = lowest_bit_set(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			rasterizer_get_shader_color_extern(extern_index, &m_color_externs[extern_index]);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2074, m_dirty_color_externs), extern_index, false);
		}
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		unsigned long dirty_flags = updated_switches[vector_index];

		while (dirty_flags != 0)
		{
			long dirty_bit = lowest_bit_set(dirty_flags);
			long extern_index = vector_index * LONG_BITS + dirty_bit;

			m_switch_externs[extern_index] = rasterizer_get_shader_switch_extern(extern_index, m_template_level_of_detail->available_layer_flags);
			SET_FLAG(dirty_flags, dirty_bit, false);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2091, m_dirty_switch_externs), extern_index, false);
			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2092, m_updated_switch_externs), extern_index, true);
		}
	}
}

/* the debug command of the same name */
void rasterizer_debug_crap_pixel_shader(bool enable)
{
	g_shader_submit_crap_pixel_shader = enable;
}

extern void const *shader_submit_new_pixel_shader_bytecode[NUMBER_OF_SHADER_SUBMIT_SHADERS];

#ifndef TAG_BUILD
#pragma auto_inline(off)
#endif
void c_shader_submission_interface_new::submit_pixel_shader()
{
	if (!g_shader_submit_crap_pixel_shader)
	{
		rasterizer_get_context()->PSSetShader(m_current_pixel_shader, NULL, 0);
	}
	else
	{
		rasterizer_get_context()->PSSetShader(lens_flare_pixel_shaders[_shader_sun_texture], NULL, 0);
	}

	m_pixel_shader_is_new = false;
}
#ifndef TAG_BUILD
#pragma auto_inline(on)
#endif

void c_shader_submission_interface_new::submit_dirty_bitmaps()
{
	match_assert(THIS_FILE, 2132, m_shader_pass_implementation!=NULL);

	for (unsigned long stage = 0; stage < NUMBEROF(m_dirty_textures); stage++)
	{
		if (!m_dirty_textures[stage])
		{
			continue;
		}

		s_shader_bitmap_state *texture = &m_textures[stage];

		if (texture->bitmap_group_index != NONE)
		{
			long bitmap_index = 0;
			real mipmap_lod = 0.0f;
			long mipmap_index;

			if (texture->bitmap_index >= 1.0f)
			{
				bitmap_group *group = (bitmap_group *)tag_get(BITMAP_GROUP_TAG, texture->bitmap_group_index);
				match_assert(THIS_FILE, 2155, group);

				bitmap_index = real_to_long_floor(fmodf(texture->bitmap_index, (real)group->bitmaps.count));
			}

			if (!TEST_FLAG(texture->flags, _shader_bitmap_state_highest_detail_bit))
			{
				mipmap_lod = calculate_desired_mipmap_lod(texture->log_bitmap_dimension);
			}

			mipmap_index = real_to_long_floor(mipmap_lod);
			mipmap_index = (long)PIN((real)mipmap_index, k_minimum_mipmap_lod, k_maximum_mipmap_lod);

			if ((real)mipmap_index < texture->mipmap_lod)
			{
				rasterizer_set_texture_direct((short)stage, texture->bitmap_group_index, (short)bitmap_index, mipmap_lod);
				texture->mipmap_lod = (real)mipmap_index;
			}
		}

		m_dirty_textures[stage] = false;
	}
}

real c_shader_submission_interface_new::evaluate_base_overlay(c_function_definition const *function, string_id input_name, string_id range_name, real time_period)
{
	real input = 0.0f;
	real range = 0.0f;

	if (global_rasterizer_state.extern_info != NULL)
	{
		real (*context_interface)(void *, string_id) = (real (*)(void *, string_id))global_rasterizer_state.extern_info->context_interface;
		if (context_interface != NULL)
		{
			input = context_interface(*(void *const *)&global_rasterizer_state.extern_info->context, input_name);
			range = ((real (*)(void *, string_id))global_rasterizer_state.extern_info->context_interface)(*(void *const *)&global_rasterizer_state.extern_info->context, range_name);
		}
	}

	match_assert(THIS_FILE, 2356, function!=NULL);

	if (input_name == _string_id_empty_string)
	{
		input = (real)(global_frame_parameters.time / (double)time_period);

		if (function->get_function_type() != c_function_definition::_function_type_periodic)
		{
			input = fmodf(input, 1.0f);
		}
	}

	return function->evaluate(input, range);
}

/* What these two are called is not known, and in the tools they do nothing. main_game.cpp calls the first one between "before shader preload" and "after shader preload",
   again and again until it returns false: every call creates the shaders of the next template of the map. */

/* In 2004 this stood in build_constant; its name is a guess. */
__declspec(noinline) real c_shader_submission_interface_new::apply_value_function(long value_function, real input)
{
	real value = input;

	switch (value_function)
	{
	case _shader_value_function_identity:
		break;
	case _shader_value_function_one_minus:
		value = 1.0f - value;
		break;
	case _shader_value_function_cosine:
		value = PIN(cosine(value * k_2pi) * 0.5f + 0.5f, 0.0f, 1.0f);
		break;
	case _shader_value_function_one_minus_cosine:
		value = PIN(0.5f - cosine(value * k_2pi) * 0.5f, 0.0f, 1.0f);
		break;
	case _shader_value_function_sine:
		value = PIN(sine(value * k_2pi) * 0.5f + 0.5f, 0.0f, 1.0f);
		break;
	case _shader_value_function_one_minus_sine:
		value = PIN(0.5f - sine(value * k_2pi) * 0.5f, 0.0f, 1.0f);
		break;
	}

	return value;
}

__declspec(noinline) bool c_shader_submission_interface_new::build_constant(s_shader_postprocess_overlay_new const *overlay, long destination_mask, long value_function, real_vector4d *constant)
{
	match_assert(THIS_FILE, 2560, overlay);

	real normalized_value = evaluate_base_overlay(&overlay->function, overlay->input_name, overlay->range_name, overlay->time_period);

	match_assert(THIS_FILE, 2564, destination_mask<k_number_of_shader_pass_pixel_shader_constant_component_masks);

	if (destination_mask != _shader_component_mask_xyz_rgb_color)
	{
		real value = overlay->function.map_to_output_range(normalized_value);

		value = apply_value_function(value_function, value);

		switch (destination_mask)
		{
		case _shader_component_mask_x_value:
			constant->i = value;
			break;
		case _shader_component_mask_y_value:
			constant->j = value;
			break;
		case _shader_component_mask_z_value:
			constant->k = value;
			break;
		case _shader_component_mask_w_value:
			constant->l = value;
			break;
		default:
			match_assert(THIS_FILE, 2586, false);
		}
	}
	else
	{
		real_rgb_color color;

		overlay->function.evaluate_color(normalized_value, &color);
		constant->i = color.red;
		constant->j = color.green;
		constant->k = color.blue;
	}

	return true;
}

bool c_shader_submission_interface_new::build_bitmap_constant(long bitmap_index, long destination_mask, long texture_stage_index, real_vector4d *constant)
{
	s_shader_bitmap_state const *transform = &m_bitmaps[bitmap_index];
	real sin_theta = 0.0f;
	real cos_theta = 1.0f;
	real_matrix4x3 xform;
	real scale_x = transform->scale.i;
	real scale_y = transform->scale.j;

	memset(&xform, 0, sizeof(xform));

	if (!((real)fabs(transform->rotation - 0.0f) < 0.0001f))
	{
		sin_theta = sine(transform->rotation * k_2pi);
		cos_theta = cosine(transform->rotation * k_2pi);
	}

	xform.forward.i = scale_x * cos_theta;
	xform.left.i = -scale_x * sin_theta;
	xform.position.x = (1.0f - cos_theta + sin_theta) * scale_x * 0.5f + transform->translation.i;
	xform.forward.j = scale_y * sin_theta;
	xform.left.j = scale_y * cos_theta;
	xform.position.y = (1.0f - cos_theta - sin_theta) * scale_y * 0.5f + transform->translation.j;
	xform.up.k = transform->scale.k;
	xform.position.z = transform->translation.k;

	switch (destination_mask)
	{
	case _shader_component_mask_x_uniform_scale:
		constant->i = xform.forward.i;
		break;
	case _shader_component_mask_y_uniform_scale:
		constant->j = xform.forward.i;
		break;
	case _shader_component_mask_z_uniform_scale:
		constant->k = xform.forward.i;
		break;
	case _shader_component_mask_w_uniform_scale:
		constant->l = xform.forward.i;
		break;
	case _shader_component_mask_xy_2d_scale:
		constant->i = xform.forward.i;
		constant->j = xform.left.j;
		break;
	case _shader_component_mask_zw_2d_scale:
		constant->k = xform.forward.i;
		constant->l = xform.left.j;
		break;
	case _shader_component_mask_xy_2d_translation:
		constant->i = xform.position.x;
		constant->j = xform.position.y;
		break;
	case _shader_component_mask_zw_2d_translation:
		constant->k = xform.position.x;
		constant->l = xform.position.y;
		break;
	case _shader_component_mask_xyzw_2d_simple_transform:
		constant->i = xform.forward.i;
		constant->j = xform.left.j;
		constant->k = xform.position.x;
		constant->l = xform.position.y;
		break;
	case _shader_component_mask_xyw_row1_2d_affine_transform:
		constant->i = xform.forward.i;
		constant->j = xform.left.i;
		constant->k = 0.0f;
		constant->l = xform.position.x;
		break;
	case _shader_component_mask_xyw_row2_2d_affine_transform:
		constant->i = xform.forward.j;
		constant->j = xform.left.j;
		constant->k = 0.0f;
		constant->l = xform.position.y;
		break;
	case _shader_component_mask_xyz_3d_scale:
		constant->i = xform.forward.i;
		constant->j = xform.left.j;
		constant->k = xform.up.k;
		break;
	case _shader_component_mask_xyz_3d_translation:
		constant->i = xform.position.x;
		constant->j = xform.position.y;
		constant->k = xform.position.z;
		break;
	case _shader_component_mask_xyzw_row1_3d_affine_transform:
		constant->i = xform.forward.i;
		constant->j = xform.left.i;
		constant->k = xform.up.i;
		constant->l = xform.position.x;
		break;
	case _shader_component_mask_xyzw_row2_3d_affine_transform:
		constant->i = xform.forward.j;
		constant->j = xform.left.j;
		constant->k = xform.up.j;
		constant->l = xform.position.y;
		break;
	case _shader_component_mask_xyzw_row3_3d_affine_transform:
		constant->i = xform.forward.k;
		constant->j = xform.left.k;
		constant->k = xform.up.k;
		constant->l = xform.position.z;
		break;
	default:
		match_unreachable(THIS_FILE, 2716);
	}

	return true;
}

void c_shader_submission_interface_new::build_pixel_shader()
{
	tag_block const *extern_maps = &m_shader_pass_implementation->pixel_shader_extern_map;
	long permutation_index = 0;

	for (long i = 0; i < extern_maps->count; i++)
	{
		s_pixel_shader_extern_map const *extern_map = ((s_shader_pass_postprocess_implementation_new *)m_shader_pass_implementation)->get_pixel_shader_extern_map(i);
		match_assert(THIS_FILE, 2735, extern_map->switch_parameter_index < (sizeof(m_switch_externs)/sizeof(m_switch_externs[0])));

		long switch_value = m_switch_externs[extern_map->switch_parameter_index];

		permutation_index += extern_map->case_scale * switch_value;
	}

	m_pixel_shader_index = 0;

	if (m_shader_pass_implementation->pixel_shader_indices.count != 0)
	{
		s_pixel_shader_index const *pixel_shader_index = ((s_shader_pass_postprocess_implementation_new *)m_shader_pass_implementation)->get_pixel_shader_index(permutation_index);

		m_pixel_shader_index = pixel_shader_index->shader_index;
	}

	struct s_pixel_shader_mcc
	{
		ID3D11PixelShader *runtime_shaders[4];
		tag_data code[3];
	};
	s_pixel_shader_mcc *ps_shader = TAG_BLOCK_GET_ELEMENT(&m_shader_pass_implementation->pixel_shaders, m_pixel_shader_index, s_pixel_shader_mcc);
	match_assert(THIS_FILE, 2751, ps_shader);

	void *compiled_code = tag_data_get_pointer(&ps_shader->code[g_rasterizer_z_target_mode], 0, ps_shader->code[g_rasterizer_z_target_mode].size);

	if (!ps_shader->runtime_shaders[g_rasterizer_z_target_mode])
	{
		ID3D11PixelShader *shader_ptr = NULL;
		HRESULT result = global_d3d->CreatePixelShader(compiled_code, ps_shader->code[g_rasterizer_z_target_mode].size, NULL, &shader_ptr);
		bool success = SUCCEEDED(result);
		if (!success)
		{
			rasterizer_dx11_error(result, "global_d3d->CreatePixelShader(compiled_code, ps_shader->compiled_code[g_pixel_shader_variant].size, NULL, &shader_ptr)");
		}

		ps_shader->runtime_shaders[g_rasterizer_z_target_mode] = shader_ptr;
		match_assert(THIS_FILE, 2761, success);
	}

	m_unknown1A80 = compiled_code;
	m_unknown1A88 = ps_shader->code[g_rasterizer_z_target_mode].size;
	m_current_pixel_shader = ps_shader->runtime_shaders[g_rasterizer_z_target_mode];
	if (m_current_pixel_shader == NULL)
	{
		m_unknown1A80 = NULL;
		m_unknown1A88 = 0;
	}
}

real c_shader_submission_interface_new::calculate_desired_mipmap_lod(real log_bitmap_dimension)
{
	real mipmap_lod = 0.0f;

	if (!render.force_highest_level_of_detail)
	{
		mipmap_lod = log_bitmap_dimension + m_log_mipmap_scale - k_mipmap_lod_bias;
		mipmap_lod = PIN(mipmap_lod, 0.0f, k_maximum_desired_mipmap_lod);
	}

	return mipmap_lod;
}

__declspec(noinline) void c_shader_submission_interface_new::reset()
{
	if (m_shader_pass_implementation != NULL)
	{
		submit_render_states(m_shader_pass_implementation->default_render_states);
	}

	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);

	m_shader_index = NONE;
	m_shader_definition = NULL;
	m_template_definition = NULL;
	m_template_level_of_detail = NULL;
	m_template_pass = NULL;
	m_template_implementation = NULL;
	m_shader_pass_definition = NULL;
	m_shader_pass_definition = NULL;
	m_shader_pass_implementation = NULL;
	memset(m_dirty_switch_externs, NONE, sizeof(m_dirty_switch_externs));
	m_submitted_level_of_detail = NONE;
	m_submitted_layer_index = NONE;
	m_submitted_pass_index = NONE;
	m_submitted_implementation_index = NONE;

	for (long i = 0; i < NUMBEROF(m_textures); i++)
	{
		m_textures[i].bitmap_group_index = NONE;
		m_textures[i].mipmap_lod = k_maximum_mipmap_lod + 1.0f;
	}

	set_pixel_shader(NULL);
	m_pixel_shader_index = 0;
}

void rasterizer_shader_submit_reset(void)
{
	shader_submit_initialize_pending = true;
	g_shader_submit_interface.reset();

	if (!shader_submit_shaders_created)
	{
		for (long i = 0; i < NUMBER_OF_SHADER_SUBMIT_SHADERS; i++)
		{
			global_d3d->CreatePixelShader(shader_submit_new_pixel_shader_bytecode[i], 0x484, NULL, (ID3D11PixelShader **)&shader_submit_new_pixel_shaders[i]);
		}

		shader_submit_shaders_created = true;
	}
}

/* The new HUD calls this after it has drawn with shaders of its own; the name is a guess. */
void rasterizer_shader_submit_invalidate(void)
{
	shader_submit_initialize_pending = true;
}

/* Nothing calls this; the name is a guess. */
void rasterizer_shader_submit_get_pixel_shader_code(void **code, long *code_size)
{
	g_shader_submit_interface.get_pixel_shader_code(code, code_size);
}

void rasterizer_shader_submit_dispose(void)
{
	if (shader_submit_shaders_created)
	{
		shader_submit_initialize_pending = true;
		g_shader_submit_interface.reset();

		for (long i = 0; i < NUMBER_OF_SHADER_SUBMIT_SHADERS; i++)
		{
			if (shader_submit_new_pixel_shaders[i])
			{
				shader_submit_new_pixel_shaders[i]->Release();
				shader_submit_new_pixel_shaders[i] = NULL;
			}
		}

		shader_submit_shaders_created = false;
	}
}

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

void rasterizer_shader_submit(long shader_index, long level_of_detail, long layer_index, long pass_index, long implementation_index, real lod_screen_pixels)
{
	static long previous_implementation_index = NONE;
	static long previous_pass_index = NONE;
	static long previous_layer_index = NONE;
	static long previous_level_of_detail = NONE;
	static long previous_shader_index = NONE;
	bool shader_index_changed = shader_index != previous_shader_index;
	bool level_of_detail_changed = level_of_detail != previous_level_of_detail;
	bool layer_index_changed = layer_index != previous_layer_index;
	bool pass_index_changed = pass_index != previous_pass_index;
	bool implementation_index_changed = implementation_index != previous_implementation_index;

	previous_shader_index = shader_index;
	previous_level_of_detail = level_of_detail;
	previous_layer_index = layer_index;
	previous_pass_index = pass_index;
	previous_implementation_index = implementation_index;

	profile_enter(L"rasterizer_shader_submit");

	if (shader_submit_initialize_pending)
	{
		profile_enter(L"rasterizer_shader_submit_initialize");
		g_shader_submit_interface.reset();
		global_rasterizer_state.shader_pass_depth_bias = 0.0f;
		global_rasterizer_state.shader_pass_slope_scale_depth_bias = 0.0f;
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CW);
		for (long stage = 0; stage < 8; stage++)
		{
			rasterizer_submit_texture(stage, NULL);
		}
		shader_submit_initialize_pending = false;
		profile_exit();
	}

	global_rasterizer_state.shader_specular_type = 0;
	global_rasterizer_state.shader_lightmap_type = 0;
	global_rasterizer_state.shader_lightmap_specular_brightness = 0.0f;
	global_rasterizer_state.shader_lightmap_ambient_bias = 0.0f;
	global_rasterizer_state.shader_depth_bias = 0.0f;
	global_rasterizer_state.shader_slope_scale_depth_bias = 0.0f;

	if (shader_index != NONE)
	{
		switch (tag_get_group_tag(shader_index))
		{
		case SHADER_DEFINITION_TAG:
			{
				s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
				match_assert(THIS_FILE, 2897, shader);

				global_rasterizer_state.shader_specular_type = shader->specular_type;
				global_rasterizer_state.shader_lightmap_type = shader->lightmap_type;
				global_rasterizer_state.shader_lightmap_specular_brightness = shader->lightmap_specular_brightness;
				global_rasterizer_state.shader_lightmap_ambient_bias = shader->lightmap_ambient_bias;
				global_rasterizer_state.shader_depth_bias = shader->added_depth_bias_offset;
				global_rasterizer_state.shader_slope_scale_depth_bias = shader->added_depth_bias_slope_scale;
			}
			break;
		}
	}

	g_shader_submit_interface.submit(shader_index, level_of_detail, layer_index, pass_index, implementation_index, lod_screen_pixels);

	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, FtoDW(global_rasterizer_state.shader_depth_bias + global_rasterizer_state.shader_pass_depth_bias + global_rasterizer_state.shadow_generation_depth_bias));
	rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, FtoDW(global_rasterizer_state.shader_slope_scale_depth_bias + global_rasterizer_state.shader_pass_slope_scale_depth_bias + global_rasterizer_state.shadow_generation_slope_scale_depth_bias));

	profile_exit();
}

void rasterizer_shader_signal_new_extern_info(shader_extern_info const *info)
{
	if (global_rasterizer_state.extern_info != info || info == NULL)
	{
		global_rasterizer_state.extern_info = info;
		g_shader_submit_interface.signal_object_has_changed();
		g_shader_submit_interface.signal_object_lighting_has_changed();
	}
}

void rasterizer_shader_signal_new_extern_shader(long extern_shader_index)
{
	g_shader_submit_interface.signal_extern_shader_has_changed(extern_shader_index);
}

void rasterizer_shader_signal_new_view(void)
{
	g_shader_submit_interface.signal_view_has_changed();
}

void rasterizer_shader_signal_new_light(void)
{
	g_shader_submit_interface.signal_light_has_changed();
}

void rasterizer_xbox_setup_window_level_of_detail_constants(void)
{
	for (long i = 0; i < 8; i++)
	{
		window_level_of_detail_scales[i] = shader_level_of_detail_bias_scales[i] / 480.0f;
	}

	if (cinematic_in_progress())
	{
		window_level_of_detail_scales[_shader_level_of_detail_bias_cinematic] *= 2.0f;
	}
}

bool rasterizer_get_shader_level_of_detail(long shader_index, real screen_pixels, long shader_level_of_detail_bias, long *level_of_detail)
{
	long i = 0;
	long level_of_detail_count = shader_get_level_of_detail_count(shader_index);

	match_vassert(THIS_FILE, 3034, shader_level_of_detail_bias>=0 && shader_level_of_detail_bias<8, "shader_level_of_detail_bias>=0 && shader_level_of_detail_bias<k_shader_level_of_detail_bias_count");

	if (render.force_highest_level_of_detail)
	{
		screen_pixels *= 2.0f;
	}

	if (shader_level_of_detail_bias != _shader_level_of_detail_bias_never)
	{
		real projected_height_percentage = screen_pixels * window_level_of_detail_scales[shader_level_of_detail_bias];

		for (i = 0; i < level_of_detail_count; i++)
		{
			s_shader_template_postprocess_level_of_detail_new const *definition = shader_get_level_of_detail(shader_index, i);

			if (definition && projected_height_percentage >= definition->projected_height_percentage)
			{
				break;
			}
		}
	}

	*level_of_detail = i;
	*level_of_detail = PIN(*level_of_detail, 0, level_of_detail_count - 1);

	return *level_of_detail < level_of_detail_count;
}

void rasterizer_shader_submit_prepare_offscreen_textures(long shader_index, long layer_index)
{
	if (shader_index != NONE)
	{
		s_shader_definition const *shader = (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		match_assert(THIS_FILE, 3091, shader);

		if (shader->shader_template.index != NONE)
		{
			s_shader_template_definition const *shader_template = (s_shader_template_definition const *)tag_get(SHADER_TEMPLATE_DEFINITION_TAG, shader->shader_template.index);
			bool target_changed = false;

			if (shader_template->auxiliary1_shader.index != NONE && shader_postprocess_layer_to_render_layer(shader_template->auxiliary1_layer) == layer_index)
			{
				rasterizer_shader_submit_and_render_to_target(shader_template->auxiliary1_shader.index, layer_index, NONE, 0, 13, true);
				target_changed = true;
			}

			if (shader_template->auxiliary2_shader.index != NONE && shader_postprocess_layer_to_render_layer(shader_template->auxiliary2_layer) == layer_index)
			{
				rasterizer_shader_submit_and_render_to_target(shader_template->auxiliary2_shader.index, layer_index, NONE, 0, 17, true);
				target_changed = true;
			}

			if (target_changed)
			{
				if (global_rasterizer_state.layer_target != NONE)
				{
					rasterizer_set_target((short)global_rasterizer_state.layer_target, 0, true);
				}
				else
				{
					rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
				}

				rasterizer_shader_submit_reset();
			}
		}
	}
}

/* The body is gone. */

/* The render states take the bits of a real. */
unsigned long FtoDW(real value)
{
	return *(unsigned long *)&value;
}

void c_shader_submission_interface_new::signal_object_has_changed()
{
	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); i++)
	{
		m_dirty_value_externs[i] = m_dirty_value_externs[i] | k_object_value_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); i++)
	{
		m_dirty_color_externs[i] = m_dirty_color_externs[i] | k_object_color_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); i++)
	{
		m_dirty_switch_externs[i] = m_dirty_switch_externs[i] | k_object_switch_externs[i];
	}
}

void c_shader_submission_interface_new::signal_light_has_changed()
{
	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); i++)
	{
		m_dirty_value_externs[i] = m_dirty_value_externs[i] | k_light_value_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); i++)
	{
		m_dirty_color_externs[i] = m_dirty_color_externs[i] | k_light_color_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); i++)
	{
		m_dirty_switch_externs[i] = m_dirty_switch_externs[i] | k_light_switch_externs[i];
	}
}

void c_shader_submission_interface_new::signal_object_lighting_has_changed()
{
	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); i++)
	{
		m_dirty_value_externs[i] = m_dirty_value_externs[i] | k_object_lighting_value_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); i++)
	{
		m_dirty_color_externs[i] = m_dirty_color_externs[i] | k_object_lighting_color_externs[i];
	}

	for (long i = 0; i < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); i++)
	{
		m_dirty_switch_externs[i] = m_dirty_switch_externs[i] | k_object_lighting_switch_externs[i];
	}
}

void c_shader_submission_interface_new::signal_view_has_changed()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_view_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_view_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_view_switch_externs[vector_index];
	}
}

void c_shader_submission_interface_new::signal_extern_shader_has_changed(long extern_shader_index)
{
	m_extern_shader_index = extern_shader_index;
}

void c_shader_submission_interface_new::dirty_shader_externs()
{
	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_value_extern_count); vector_index++)
	{
		m_dirty_value_externs[vector_index] |= k_shader_value_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_color_extern_count); vector_index++)
	{
		m_dirty_color_externs[vector_index] |= k_shader_color_externs[vector_index];
	}

	for (long vector_index = 0; vector_index < BIT_VECTOR_SIZE_IN_LONGS(k_shader_switch_extern_count); vector_index++)
	{
		m_dirty_switch_externs[vector_index] |= k_shader_switch_externs[vector_index];
	}
}

bool c_shader_submission_interface_new::build_extern_constant(real_vector4d *constant, long extern_index, long destination_mask, long texture_stage_index, long value_function)
{
	bool result = true;

	if (destination_mask < _shader_component_mask_xyz_rgb_color)
	{
		real value = m_value_externs[extern_index];

		switch (value_function)
		{
		case _shader_value_function_identity:
			break;
		case _shader_value_function_one_minus:
			value = 1.0f - value;
			break;
		case _shader_value_function_cosine:
			value = PIN(cosine(value * k_2pi) * 0.5f + 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_one_minus_cosine:
			value = PIN(0.5f - cosine(value * k_2pi) * 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_sine:
			value = PIN(sine(value * k_2pi) * 0.5f + 0.5f, 0.0f, 1.0f);
			break;
		case _shader_value_function_one_minus_sine:
			value = PIN(0.5f - sine(value * k_2pi) * 0.5f, 0.0f, 1.0f);
			break;
		}

		switch (destination_mask)
		{
		case _shader_component_mask_x_value:
			constant->i = value;
			break;
		case _shader_component_mask_y_value:
			constant->j = value;
			break;
		case _shader_component_mask_z_value:
			constant->k = value;
			break;
		case _shader_component_mask_w_value:
			constant->l = value;
			break;
		}
		result = true;
	}
	else if (destination_mask == _shader_component_mask_xyz_rgb_color)
	{
		constant->i = m_color_externs[extern_index].red;
		constant->j = m_color_externs[extern_index].green;
		constant->k = m_color_externs[extern_index].blue;
	}
	else
	{
		real scale_x = 1.0f;
		real scale_y = 1.0f;

		result = true;

		if (texture_stage_index != 0)
		{
			scale_x *= m_textures[texture_stage_index - 1].width;
			scale_y *= m_textures[texture_stage_index - 1].height;
		}

		switch (destination_mask)
		{
		case _shader_component_mask_x_uniform_scale:
			constant->i = scale_x;
			break;
		case _shader_component_mask_y_uniform_scale:
			constant->j = scale_x;
			break;
		case _shader_component_mask_z_uniform_scale:
			constant->k = scale_x;
			break;
		case _shader_component_mask_w_uniform_scale:
			constant->l = scale_x;
			break;
		case _shader_component_mask_xy_2d_scale:
			constant->i = scale_x;
			constant->j = scale_y;
			break;
		case _shader_component_mask_zw_2d_scale:
			constant->k = scale_x;
			constant->l = scale_y;
			break;
		case _shader_component_mask_xy_2d_translation:
			constant->i = 0.0f;
			constant->j = 0.0f;
			break;
		case _shader_component_mask_zw_2d_translation:
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyzw_2d_simple_transform:
			constant->i = scale_x;
			constant->j = scale_y;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyw_row1_2d_affine_transform:
			constant->i = scale_x;
			constant->j = 0.0f;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyw_row2_2d_affine_transform:
			constant->i = 0.0f;
			constant->j = scale_y;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyz_3d_scale:
			constant->i = scale_x;
			constant->j = scale_y;
			constant->k = 1.0f;
			break;
		case _shader_component_mask_xyz_3d_translation:
			constant->i = 0.0f;
			constant->j = 0.0f;
			constant->k = 0.0f;
			break;
		case _shader_component_mask_xyzw_row1_3d_affine_transform:
			constant->i = scale_x;
			constant->j = 0.0f;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyzw_row2_3d_affine_transform:
			constant->i = 0.0f;
			constant->j = scale_y;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		case _shader_component_mask_xyzw_row3_3d_affine_transform:
			constant->i = 0.0f;
			constant->j = 0.0f;
			constant->k = 0.0f;
			constant->l = 0.0f;
			break;
		default:
			match_unreachable(THIS_FILE, 2520);
		}
	}

	return result;
}

inline void c_shader_submission_interface_new::set_pixel_shader(ID3D11PixelShader *pixel_shader)
{
	m_current_pixel_shader = pixel_shader;
	m_unknown1A80 = NULL;
	m_unknown1A88 = 0;
}
