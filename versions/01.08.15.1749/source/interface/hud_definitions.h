#ifndef __HUD_DEFINITIONS_H__
#define __HUD_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define HUD_GLOBALS_DEFINITION_TAG 'hudg'
#define HUD_NUMBER_DEFINITION_TAG 'hud#'
#define WEAPON_HUD_INTERFACE_DEFINITION_TAG 'wphi'
#define UNIT_HUD_INTERFACE_DEFINITION_TAG 'unhi'
#define GRENADE_HUD_INTERFACE_DEFINITION_TAG 'grhi'

/* ---------- types */

struct hud_absolute_placement_definition
{
	short corner;
	short pad;
	long unused[8];
};

struct hud_placement_definition
{
	point2d offset;
	real_vector2d scale;
	short multiplayer_scaling_flags;
	short pad;
	long unused0[5];
};

struct hud_color_definition
{
	unsigned long color;
	unsigned long flash_color;
	real flash_period;
	real flash_delay;
	short number_of_flashes;
	word flash_flags;
	real flash_length;
	unsigned long disabled_color;
	union
	{
		byte custom[4];
		struct
		{
			short up_ticks;
			short fade_ticks;
		} objective;
	};
};

struct hud_messaging_parameters_definition
{
	struct hud_absolute_placement_definition absolute_placement;
	struct hud_placement_definition placement;
	struct tag_reference single_player_font;
	struct tag_reference multi_player_font;
	real up_time;
	real fade_time;
	real_argb_color state_color;
	real_argb_color text_color;
	real spacing;
	struct tag_reference hud_item_messages;
	struct tag_reference messaging_icons;
	struct tag_reference alternate_icon_text;
	struct tag_block button_icons;
	struct hud_color_definition color;
	struct tag_reference hud_messages;
	struct hud_color_definition objective_color;
};

struct hud_waypoint_arrow
{
	char name[32];
	long unused0[2];
	unsigned long color;
	real opacity;
	real fade;
	short sequence_indices[3];
	short pad;
	long unused1[4];
	unsigned long flags;
	long unused2[6];
};

struct hud_waypoint_definition
{
	real top_offset;
	real bottom_offset;
	real left_offset;
	real right_offset;
	long unused0[8];
	struct tag_reference arrow_bitmap;
	struct tag_block arrows;
	long unused1[20];
};

struct hud_multiplayer_parameters_definition
{
	real hud_scale;
	long unused[64];
};

struct hud_defaults_definition
{
	struct tag_reference default_weapon_hud;
	real motion_sensor_range;
	real motion_sensor_velocity_sensitivity;
	real motion_sensor_scale;
	rectangle2d default_title_bounds;
	long unused[11];
};

struct hud_damage_indicators_definition
{
	short top_offset;
	short bottom_offset;
	short left_offset;
	short right_offset;
	long unused[8];
	struct tag_reference indicator_bitmap;
	short sequence_index;
	short multiplayer_sequence_index;
	unsigned long color;
	long unused2[4];
};

struct hud_timer_definition
{
	struct hud_color_definition color;
	struct hud_color_definition time_up_color;
	long unused[10];
};

struct hud_globals_definition
{
	struct hud_messaging_parameters_definition messaging;
	struct hud_waypoint_definition waypoint;
	struct hud_multiplayer_parameters_definition multiplayer;
	struct hud_defaults_definition defaults;
	struct hud_damage_indicators_definition damage_indicators;
	struct hud_timer_definition timer_definition;
	struct tag_reference carnage_report_bitmap;
	short loading_begin_index;
	short loading_end_index;
	short checkpoint_begin_index;
	short checkpoint_end_index;
	struct tag_reference checkpoint_sound;
	long unused2[24];
};

struct hud_number_definition
{
	struct tag_reference number_bitmap;
	char character_width;
	char screen_width;
	char x_offset;
	char y_offset;
	char decimal_point_width;
	char colon_width;
	short pad;
	long unused[19];
};

struct weapon_flash_state_definition
{
	short flags;
	short pad;
	short total_ammo;
	short loaded_ammo;
	short heat;
	short age;
	long unused[8];
};

struct icon_hud_element_definition
{
	short sequence_index;
	short width_offset;
	point2d offset;
	unsigned long color;
	char frame_rate;
	byte flags;
	short text_index;
};

struct weapon_hud_interface_definition
{
	struct tag_reference parent_hud;
	struct weapon_flash_state_definition flash_cutoffs;
	struct hud_absolute_placement_definition absolute_placement;
	struct tag_block statics;
	struct tag_block meters;
	struct tag_block numbers;
	struct tag_block crosshairs;
	struct tag_block overlays;
	unsigned long valid_crosshair_types_flags;
	struct tag_block warning_sounds;
	struct tag_block screen_effects;
	long unused1[33];
	struct icon_hud_element_definition messaging_icon;
	long unused2[12];
};

struct static_hud_element_definition
{
	struct hud_placement_definition placement;
	struct tag_reference interface_bitmap;
	struct hud_color_definition colors;
	short sequence_index;
	short pad;
	struct tag_block multitexture_overlays;
	long unused0[1];
};

struct meter_hud_element_definition
{
	struct hud_placement_definition placement;
	struct tag_reference meter_bitmap;
	unsigned long min_color;
	unsigned long max_color;
	unsigned long flash_color;
	unsigned long empty_color;
	byte meter_flags;
	byte minimum_value;
	short sequence_index;
	byte alpha_multiplier;
	byte alpha_bias;
	short value_scale;
	real opacity;
	real fade;
	unsigned long disabled_color;
	struct tag_block multitexture_overlays;
	long unused0[1];
};

struct metered_panel_definition
{
	struct static_hud_element_definition background;
	struct meter_hud_element_definition meter;
	union
	{
		byte extras[16];
		struct
		{
			unsigned long color;
			real high_cutoff;
			real low_cutoff;
		} health_extras;
		struct
		{
			real min_cutoff;
		} aux_extras;
	};
	long unused[4];
};

struct motion_sensor_panel_definition
{
	struct static_hud_element_definition background;
	struct static_hud_element_definition foreground;
	long unused[8];
};

struct auxilary_panel_definition
{
	struct hud_absolute_placement_definition absolute_placement;
	struct tag_block auxilary_overlays;
	long unused[4];
};

struct unit_hud_interface_definition
{
	struct hud_absolute_placement_definition absolute_placement;
	struct static_hud_element_definition background;
	struct metered_panel_definition shield_meter;
	struct metered_panel_definition health_meter;
	struct motion_sensor_panel_definition motion_sensor;
	struct hud_placement_definition blip_placement;
	struct auxilary_panel_definition auxilary_panel;
	struct tag_block warning_sounds;
	struct tag_block auxilary_meters;
	long unused1[89];
	long unused2[12];
};

struct number_hud_element_definition
{
	struct hud_placement_definition placement;
	struct hud_color_definition colors;
	char digits;
	byte number_flags;
	char fractional_digits;
	byte pad;
	long unused1[3];
};

struct grenade_count_panel_definition
{
	struct static_hud_element_definition background;
	struct number_hud_element_definition numbers;
	short flash_cutoff;
	short pad;
};

struct weapon_hud_overlay_definition
{
	struct tag_reference bitmap;
	struct tag_block items;
};

struct grenade_hud_interface_definition
{
	struct hud_absolute_placement_definition absolute_placement;
	struct static_hud_element_definition background;
	struct grenade_count_panel_definition grenade_count_panel;
	struct weapon_hud_overlay_definition overlays;
	struct tag_block warning_sounds;
	long unused0[17];
	struct tag_reference messaging_icon_bitmap;
	long unused2[12];
};

struct auxilary_meter_definition
{
	short type;
	short pad;
	long unused0[4];
	struct metered_panel_definition panel;
	long unused1[16];
};

struct auxilary_overlay_definition
{
	struct static_hud_element_definition static_element;
	short type;
	word flags;
	long unused0[6];
};

struct hud_screen_effect_definition
{
	long unused1[1];
	word mask_flags;
	word mask_pad;
	long mask_unused[4];
	struct tag_reference mask_fullscreen;
	struct tag_reference mask_splitscreen;
	long unused2[2];
	word convolution_flags;
	word convolution_pad;
	real convolution_radius_in_bounds[2];
	real convolution_radius_out_bounds[2];
	long unused3[6];
	word light_enhancement_flags;
	word light_enhancement_script_source;
	real light_enhancement_intensity;
	long unused4[6];
	word desaturation_flags;
	word desaturation_script_source;
	real desaturation_intensity;
	real_rgb_color desaturation_tint;
	long unused5[6];
};

struct multitexture_overlay_hud_element_definition
{
	word flags;
	short type;
	short framebuffer_blend_function;
	word pad1;
	long unused1[8];
	word map_flags[3];
	short map_blending_function[2];
	short pad2;
	real_vector2d map_scale[3];
	real_vector2d map_offset[3];
	struct tag_reference map[3];
	short map_clamp[3];
	short pad3;
	long unused2[46];
	struct tag_block functions;
	long unused3[32];
};

struct multitexture_overlay_hud_element_effector_definition
{
	long unused1[16];
	short destination_type;
	short destination;
	short source;
	word pad1;
	real in_bounds[2];
	real out_bounds[2];
	long unused2[16];
	real_rgb_color tint_color_lower_bounds;
	real_rgb_color tint_color_upper_bounds;
	short periodic_function;
	word pad2;
	real periodic_function_period;
	real periodic_function_phase;
	long unused3[8];
};

struct sound_hud_element_definition
{
	struct tag_reference sound;
	long type_flags;
	real scale;
	long unused[3];
	byte pad0;
	byte pad[3];
	long unused2[4];
};

struct weapon_hud_crosshair_definition
{
	struct tag_reference bitmap;
	struct tag_block items;
};

struct weapon_hud_crosshair_item
{
	struct hud_placement_definition placement;
	struct hud_color_definition colors;
	short frame_rate;
	short sequence_index;
	long flags;
	long unused[8];
};

struct weapon_hud_crosshairs_element
{
	short crosshair_type;
	short runtime_flags;
	short use_on_map_type;
	short pad;
	long unused[7];
	struct weapon_hud_crosshair_definition crosshairs;
	long unused2[10];
};

struct weapon_hud_element_header
{
	short state_type;
	short runtime_flags;
	short use_on_map_type;
	short pad;
	long unused[7];
};

struct weapon_hud_meter_element
{
	struct weapon_hud_element_header header;
	struct meter_hud_element_definition meter_element;
	long unused[10];
};

struct weapon_hud_number_element
{
	struct weapon_hud_element_header header;
	struct number_hud_element_definition number_element;
	word weapon_flags;
	short pad;
	long unused[9];
};

struct weapon_hud_overlay_item
{
	struct hud_placement_definition placement;
	struct hud_color_definition colors;
	short frame_rate;
	short pad;
	short sequence_index;
	short type;
	long flags;
	long unused[14];
};

struct weapon_hud_overlays_element
{
	short state_type;
	short runtime_flags;
	short use_on_map_type;
	short pad;
	long unused[7];
	struct weapon_hud_overlay_definition overlays;
	long unused2[10];
};

struct weapon_hud_static_element
{
	struct weapon_hud_element_header header;
	struct static_hud_element_definition static_element;
	long unused[10];
};

extern struct hud_globals_definition *hud_globals;
extern char const *global_hud_anchor_names[5];

#endif
