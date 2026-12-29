#ifndef __SHADER_DEFINITIONS_H__
#define __SHADER_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_shader_type_screen = 0,
	_shader_type_effect,
	_shader_type_decal,
	_shader_type_environment,
	_shader_type_model,
	_shader_type_transparent_generic,
	_shader_type_transparent_chicago,
	_shader_type_transparent_water,
	_shader_type_transparent_glass,
	_shader_type_transparent_meter,
	_shader_type_transparent_plasma,
	NUMBER_OF_SHADER_TYPES
};

enum
{
	NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS = 8
};

enum
{
	_shader_radiosity_properties_transparent_lit_bit = 2
};

enum
{
	_shader_environment_reflection_mirror_bit = 0
};

enum
{
	_shader_environment_alpha_tested_bit = 0,
	_shader_environment_bump_map_is_specular_mask_bit,
	_shader_environment_true_atmospheric_fog_bit
};

enum
{
	_shader_environment_specular_overbright_bit = 0,
	_shader_environment_specular_extra_shiny_bit,
	_shader_environment_specular_lightmap_bit
};

enum
{
	_shader_model_two_sided_bit = 1
};

enum
{
	_shader_transparent_water_draw_before_fog_bit= 3
};

enum
{
	NUMBER_OF_SHADER_ENVIRONMENT_REFLECTION_TYPES= 3
};

enum
{
	_shader_environment_diffuse_rescale_detail_maps_bit= 0
};

enum
{
	_shader_environment_self_illumination_unfiltered_bit= 0
};

/* transparent generic and transparent chicago */
enum
{
	_shader_transparent_alpha_tested_bit = 0,
	_shader_transparent_decal_bit,
	_shader_transparent_two_sided_bit,
	_shader_transparent_first_map_in_screen_space_bit,
	_shader_transparent_water_decal_bit,
	_shader_transparent_ignore_effect_bit,
	_shader_transparent_scale_first_map_with_distance_bit,
	_shader_transparent_numeric_bit
};

enum
{
	_shader_radiosity_FILTHY_transparent_lit_bit = 2
};

/* _shader_effect.primary_map_flags and secondary_map_flags */
enum
{
	_shader_effect_map_point_sampled_bit = 0,
	_shader_effect_map_u_clamp_bit,
	_shader_effect_map_v_clamp_bit
};

enum
{
	_shader_transparent_generic_alpha_tested_bit = 0,
	_shader_transparent_generic_two_sided_bit = 2,
	_shader_transparent_generic_map_point_sampled_bit = 0,

	_shader_transparent_chicago_alpha_tested_bit = 0,
	_shader_transparent_chicago_two_sided_bit = 2,
	_shader_transparent_chicago_map_point_sampled_bit = 0,

	_shader_transparent_glass_two_sided_bit = 2,

	_shader_transparent_meter_two_sided_bit = 1,
	_shader_transparent_meter_tint_mode_2_bit = 3
};

enum
{
	NUMBER_OF_SHADER_TRANSPARENT_GENERIC_TYPES = 4,
	NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_TYPES = 4,
	NUMBER_OF_SHADER_TRANSPARENT_GLASS_REFLECTION_TYPES = 3
};

enum
{
	_shader_transparent_first_map_type_2d = 0
};

enum
{
	_shader_transparent_generic_type_2d_map = 0
};

enum
{
	_shader_transparent_chicago_type_2d_map = 0
};

enum
{
	_shader_transparent_generic_stage_color_mux_bit = 0,
	_shader_transparent_generic_stage_alpha_mux_bit
};

enum
{
	NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_CONSTANT_INPUTS = 5,
	NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUTS = 25,
	NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_INPUT_MAPPINGS = 8,
	NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_MAPPINGS = 6
};

enum
{
	_shader_transparent_generic_stage_output_discard = 0,
	_shader_transparent_generic_stage_output_scratch_0,
	_shader_transparent_generic_stage_output_scratch_1,
	_shader_transparent_generic_stage_output_vertex_0_fog,
	_shader_transparent_generic_stage_output_vertex_1,
	_shader_transparent_generic_stage_output_map_0,
	_shader_transparent_generic_stage_output_map_1,
	_shader_transparent_generic_stage_output_map_2,
	_shader_transparent_generic_stage_output_map_3,
	NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUTS
};

enum
{
	_shader_transparent_generic_stage_output_function_multiply = 0,
	_shader_transparent_generic_stage_output_function_dot_product,
	NUMBER_OF_SHADER_TRANSPARENT_GENERIC_STAGE_OUTPUT_FUNCTIONS
};

enum
{
	_shader_transparent_chicago_map_alpha_replicate_bit = 1,
	NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_MAP_FUNCTIONS = 13
};

enum
{
	_shader_transparent_glass_decal_bit = 1
};

enum
{
	_shader_transparent_glass_reflection_type_bumped_cube_map = 0,
	_shader_transparent_glass_reflection_type_flat_cube_map,
	_shader_transparent_glass_reflection_type_mirror
};

enum
{
	_shader_transparent_meter_decal_bit = 0
};

/* ---------- constants */

#define SHADER_TAG 'shdr'

/* ---------- types */

struct shader_radiosity_properties
{
	word flags;
	short detail_level;
	real power;
	real_rgb_color color;
	real_rgb_color tint_color;
};

struct shader_physics_properties
{
	word flags;
	short material_type;
};

struct _shader
{
	struct shader_radiosity_properties radiosity;
	struct shader_physics_properties physics;
	short type;
	word pad;
};

struct shader
{
	struct _shader base;
};

struct shader_environment_diffuse_properties
{
	word flags;
	short type;
	long unused1[6];
	struct tag_reference base_map;
	long unused2[6];
	short detail_map_function;
	short detail_pad;
	real primary_detail_map_scale;
	struct tag_reference primary_detail_map;
	real secondary_detail_map_scale;
	struct tag_reference secondary_detail_map;
	long unused3[6];
	short micro_detail_map_function;
	short micro_detail_pad;
	real micro_detail_map_scale;
	struct tag_reference micro_detail_map;
	real_rgb_color material_color;
	long unused4[3];
	real bump_map_scale;
	struct tag_reference bump_map;
	real_vector2d runtime_bump_map_scale;
	long unused5[4];
	short u_animation_function;
	short u_animation_pad;
	real u_animation_period;
	real u_animation_scale;
	short v_animation_function;
	short v_animation_pad;
	real v_animation_period;
	real v_animation_scale;
	long unused6[6];
};

struct shader_environment_self_illumination_properties
{
	word flags;
	short type;
	long unused1[6];
	real_rgb_color primary_on_color;
	real_rgb_color primary_off_color;
	short primary_animation_function;
	short primary_animation_pad;
	real primary_animation_period;
	real primary_animation_phase;
	long unused2[6];
	real_rgb_color secondary_on_color;
	real_rgb_color secondary_off_color;
	short secondary_animation_function;
	short secondary_animation_pad;
	real secondary_animation_period;
	real secondary_animation_phase;
	long unused3[6];
	real_rgb_color plasma_on_color;
	real_rgb_color plasma_off_color;
	short plasma_animation_function;
	short plasma_animation_pad;
	real plasma_animation_period;
	real plasma_animation_phase;
	long unused4[6];
	real map_scale;
	struct tag_reference map;
	long unused5[6];
};

struct shader_environment_specular_properties
{
	word flags;
	short type;
	long unused1[4];
	real brightness;
	long unused2[5];
	real_rgb_color view_perpendicular_color;
	real_rgb_color view_parallel_color;
	long unused3[4];
};

struct shader_environment_reflection_properties
{
	word flags;
	short type;
	real lightmap_brightness_scale;
	long unused1[7];
	real view_perpendicular_brightness;
	real view_parallel_brightness;
	long unused2[4];
	real mirror_index_of_refraction;
	real mirror_depth;
	long unused3[4];
	struct tag_reference map;
	long unused4[4];
};

struct _shader_environment
{
	word flags;
	short type;
	real lens_flare_spacing;
	struct tag_reference lens_flare;
	long unused[11];
	struct shader_environment_diffuse_properties diffuse;
	struct shader_environment_self_illumination_properties self_illumination;
	struct shader_environment_specular_properties specular;
	struct shader_environment_reflection_properties reflection;
};

struct shader_environment
{
	struct _shader shader;
	struct _shader_environment environment;
};

struct shader_texture_animation
{
	short u_source;
	short u_function;
	real u_period;
	real u_phase;
	real u_scale;
	short v_source;
	short v_function;
	real v_period;
	real v_phase;
	real v_scale;
	short r_source;
	short r_function;
	real r_period;
	real r_phase;
	real r_scale;
	real_point2d r_center;
};

struct _shader_model
{
	word flags;
	short type;
	long unused1[3];
	real translucency;
	long unused2[4];
	short diffuse_change_color_source;
	short pad;
	long unused3[7];
	word self_illumination_flags;
	word self_illumination_pad;
	short self_illumination_color_source;
	short self_illumination_animation_function;
	real self_illumination_animation_period;
	real_rgb_color self_illumination_animation_color_lower_bound;
	real_rgb_color self_illumination_animation_color_upper_bound;
	long unused4[3];
	real_vector2d map_scale;
	struct tag_reference base_map;
	long unused5[2];
	struct tag_reference multipurpose_map;
	long unused6[2];
	short detail_function;
	short detail_mask;
	real detail_map_scale;
	struct tag_reference detail_map;
	real detail_map_v_scale;
	long unused7[3];
	struct shader_texture_animation animation;
	long unused8[2];
	real reflection_falloff_distance;
	real reflection_cutoff_distance;
	real_argb_color reflection_view_perpendicular_color;
	real_argb_color reflection_view_parallel_color;
	struct tag_reference reflection_map;
	long unused9[4];
	real reflection_bump_map_scale;
	struct tag_reference reflection_bump_map;
	long unused10[8];
};

struct shader_model
{
	struct _shader shader;
	struct _shader_model model;
};

struct _shader_effect
{
	word flags;
	short framebuffer_blend_function;
	short framebuffer_fade_mode;
	word primary_map_flags;
	byte unknown_8[0x1C];
	struct tag_reference secondary_map;
	short secondary_map_anchor;
	word secondary_map_flags;
	struct shader_texture_animation animation;
	real secondary_map_radius;
	real secondary_map_radius_scale;
};

struct shader_effect
{
	struct _shader shader;
	struct _shader_effect effect;
};

struct _shader_transparent_generic
{
	byte numeric_counter_limit;
	byte flags;
	short type;
	short framebuffer_blend_function;
	short framebuffer_fade_mode;
	short framebuffer_fade_source;
	short framebuffer_fade_unused;
	real lens_flare_spacing;
	struct tag_reference lens_flare;
	struct tag_block extra_layers;
	struct tag_block maps;
	struct tag_block stages;
};

struct shader_transparent_generic
{
	struct _shader shader;
	struct _shader_transparent_generic generic;
};

struct shader_transparent_generic_map
{
	word flags;
	byte cinematic_layer;
	byte pad;
	real_vector2d scale;
	real_vector2d offset;
	real rotation;
	real mipmap_bias;
	struct tag_reference map;
	struct shader_texture_animation animation;
};

struct shader_transparent_generic_stage
{
	word flags;
	word pad;
	short constant_color0_source;
	short constant_color0_animation_function;
	real constant_color0_animation_period;
	real_argb_color constant_color0_animation_lower_bound;
	real_argb_color constant_color0_animation_upper_bound;
	real_argb_color constant_color1;
	short color_input_A;
	short color_input_A_mapping;
	short color_input_B;
	short color_input_B_mapping;
	short color_input_C;
	short color_input_C_mapping;
	short color_input_D;
	short color_input_D_mapping;
	short color_output_AB;
	short color_output_AB_function;
	short color_output_CD;
	short color_output_CD_function;
	short color_output_AB_CD_mux_sum;
	short color_output_mapping;
	short alpha_input_A;
	short alpha_input_A_mapping;
	short alpha_input_B;
	short alpha_input_B_mapping;
	short alpha_input_C;
	short alpha_input_C_mapping;
	short alpha_input_D;
	short alpha_input_D_mapping;
	short alpha_output_AB;
	short alpha_output_CD;
	short alpha_output_AB_CD_mux_sum;
	short alpha_output_mapping;
};

struct _shader_transparent_chicago
{
	byte numeric_counter_limit;
	byte flags;
	short type;
	short framebuffer_blend_function;
	short framebuffer_fade_mode;
	short framebuffer_fade_source;
	short framebuffer_fade_unused;
	real lens_flare_spacing;
	struct tag_reference lens_flare;
	struct tag_block extra_layers;
	struct tag_block maps;
	long extra_flags;
	long unused[2];
};

struct shader_transparent_chicago
{
	struct _shader shader;
	struct _shader_transparent_chicago chicago;
};

struct shader_transparent_chicago_map
{
	word flags;
	short type;
	long unused1[10];
	short color_function;
	short alpha_function;
	long unused2[9];
	real_vector2d scale;
	real_vector2d offset;
	real rotation;
	real mipmap_bias;
	struct tag_reference map;
	long unused3[10];
	struct shader_texture_animation animation;
};

struct _shader_transparent_glass
{
	word flags;
	short type;
	long unused1[10];
	real_rgb_color tint_color;
	real tint_map_scale;
	struct tag_reference tint_map;
	long unused2[5];
	word reflection_flags;
	short reflection_type;
	real_argb_color reflection_view_perpendicular_color;
	real_argb_color reflection_view_parallel_color;
	struct tag_reference reflection_map;
	real reflection_bump_map_scale;
	struct tag_reference reflection_bump_map;
	long unused3[32];
	word diffuse_flags;
	word diffuse_pad;
	real diffuse_map_scale;
	struct tag_reference diffuse_map;
	real diffuse_detail_map_scale;
	struct tag_reference diffuse_detail_map;
	long diffuse_unused[7];
	word specular_flags;
	word specular_pad;
	real specular_map_scale;
	struct tag_reference specular_map;
	real specular_detail_map_scale;
	struct tag_reference specular_detail_map;
	long specular_unused[7];
};

struct shader_transparent_glass
{
	struct _shader shader;
	struct _shader_transparent_glass glass;
};

struct _shader_transparent_meter
{
	word flags;
	short type;
	long unused1[8];
	struct tag_reference map;
	long unused2[8];
	real_rgb_color gradient_min_color;
	real_rgb_color gradient_max_color;
	real_rgb_color background_color;
	real_rgb_color flash_color;
	real_rgb_color tint_color;
	real meter_transparency;
	real background_transparency;
	long unused3[6];
	short meter_brightness_source;
	short flash_brightness_source;
	short value_source;
	short gradient_source;
	short flash_extension_source;
	word pad;
	long unused4[8];
};

struct shader_transparent_meter
{
	struct _shader shader;
	struct _shader_transparent_meter meter;
};

struct _shader_transparent_plasma
{
	word flags;
	short type;
	short intensity_source;
	word intensity_pad;
	real intensity_exponent;
	short offset_source;
	word offset_pad;
	real offset_amount;
	real offset_exponent;
	long unused1[8];
	real_argb_color view_perpendicular_color;
	real_argb_color view_parallel_color;
	short tint_color_source;
	word tint_color_pad;
	long unused2[8];
	short thickness;
	word pad;
	long unused3[4];
	real mipmap_lod_bias;
	long primary_noise_map_animation_unused;
	real primary_noise_map_animation_period;
	real_vector3d primary_noise_map_animation_direction;
	real primary_noise_map_scale;
	struct tag_reference primary_noise_map;
	long unused4[8];
	long secondary_noise_map_animation_unused;
	real secondary_noise_map_animation_period;
	real_vector3d secondary_noise_map_animation_direction;
	real secondary_noise_map_scale;
	struct tag_reference secondary_noise_map;
	long unused5[8];
};

struct shader_transparent_plasma
{
	struct _shader shader;
	struct _shader_transparent_plasma plasma;
};

struct _shader_transparent_water
{
	word flags;
	short type;
	long unused1[8];
	struct tag_reference base_map;
	long unused2[4];
	real_argb_color view_perpendicular_tint_color;
	real_argb_color view_parallel_tint_color;
	long unused3[4];
	struct tag_reference reflection_map;
	long unused4[4];
	real ripple_animation_angle;
	real ripple_animation_velocity;
	real ripple_scale;
	struct tag_reference ripple_maps;
	short ripple_mipmap_levels;
	short pad2;
	real ripple_mipmap_fade_factor;
	real ripple_mipmap_lod_bias;
	long unused5[16];
	struct tag_block ripples;
	long unused6[4];
};

struct shader_transparent_water
{
	struct _shader shader;
	struct _shader_transparent_water water;
};

struct shader_transparent_water_ripple
{
	word flags;
	short type;
	real contibution_factor;
	long unused1[8];
	real animation_angle;
	real animation_velocity;
	real_vector2d map_offset;
	short map_repeats;
	short map_index;
	long unused2[4];
};

/* ---------- prototypes */

struct render_animation;

#ifdef DEBUG
struct shader *shader_get_and_verify_type(struct shader const *shader, short shader_type);
#else
#define shader_get_and_verify_type(tag_shader, shader_type) ((struct shader *)(tag_shader))
#endif

#endif
