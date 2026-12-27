#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_debug_structure.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_debug_structure.cpp"

enum
{
	_render_debug_structure_mode_off = 0,
	_render_debug_structure_mode_cluster_visibility,
	_render_debug_structure_mode_cluster_fog,
	_render_debug_structure_mode_fog_plane,
	_render_debug_structure_mode_fog_plane_infinite_extent,
	_render_debug_structure_mode_fog_zone,
	_render_debug_structure_mode_fog_zone_floodfill,
	_render_debug_structure_mode_all_fog_planes,
	_render_debug_structure_mode_all_cluster_errors,
	k_render_debug_structure_mode_count
};

enum
{
	_render_debug_structure_setting_off = 0,
	_render_debug_structure_setting_static,
	_render_debug_structure_setting_continuous,
	k_render_debug_structure_setting_count
};

static bool const k_render_debug_structure_overrides_automatic = true;

/* ---------- types */

struct s_render_debug_structure_color
{
	real_argb_color const *primary;
	real_argb_color const *secondary;
};

struct s_render_debug_structure_draw_info
{
	unsigned long cluster_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	unsigned long fog_plane_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
	unsigned long fog_zone_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
};

struct s_render_debug_structure_globals
{
	long mode;
	long setting;
	long static_cluster_index;
	real line_opacity_range[2];
	real line_distance_range[2];
	real text_opacity_range[2];
	real text_distance_range[2];
	bool display_new_info_flag;
	bool non_occluded_fog_planes_flag;
};

/* ---------- prototypes */

static void render_debug_structure_internal(long mode, long setting);
void render_debug_structure_draw_line(s_structure_debug_info_render_line const *render_line, real_argb_color const *color, real opacity_scale, bool non_occluded);
static long render_debug_get_current_camera_cluster_index(void);

/* ---------- globals */

static real const k_render_debug_structure_default_line_opacity = 1.0f;
static real const k_render_debug_structure_default_text_opacity = 1.0f;
static real const k_render_debug_structure_occluded_opacity_scale = 0.25f;

static s_render_debug_structure_globals render_debug_structure_globals;
static s_render_debug_structure_color const k_render_debug_structure_color_grey = { global_real_argb_grey, global_real_argb_grey };
static s_render_debug_structure_color const k_render_debug_structure_color_white = { global_real_argb_white, global_real_argb_white };
static s_render_debug_structure_color const k_render_debug_structure_color_black = { global_real_argb_black, global_real_argb_black };
static s_render_debug_structure_color const k_render_debug_structure_color_yellow = { global_real_argb_yellow, global_real_argb_yellow };
static s_render_debug_structure_color const k_render_debug_structure_color_orange = { global_real_argb_orange, global_real_argb_orange };
static s_render_debug_structure_color const k_render_debug_structure_color_cyan_blue = { global_real_argb_cyan, global_real_argb_blue };
static s_render_debug_structure_color const k_render_debug_structure_color_red_orange = { global_real_argb_red, global_real_argb_orange };
static s_render_debug_structure_color const k_render_debug_structure_color_orange_yellow = { global_real_argb_orange, global_real_argb_yellow };
static s_render_debug_structure_color const k_render_debug_structure_color_aqua = { global_real_argb_aqua, global_real_argb_aqua };
static s_render_debug_structure_color const k_render_debug_structure_color_green = { global_real_argb_green, global_real_argb_green };
static s_render_debug_structure_color const k_render_debug_structure_color_darkgreen = { global_real_argb_darkgreen, global_real_argb_darkgreen };
static s_render_debug_structure_color const k_render_debug_structure_color_white_grey = { global_real_argb_white, global_real_argb_grey };

/* ---------- public code */

void render_debug_structure_cluster_visibility(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_cluster_visibility, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_cluster_fog(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_cluster_fog, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_fog_plane(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_fog_plane, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_fog_plane_infinite_extent(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_fog_plane_infinite_extent, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_fog_zone(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_fog_zone, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_fog_zone_floodfill(long setting)
{
	render_debug_structure_internal(_render_debug_structure_mode_fog_zone_floodfill, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_all_fog_planes(bool enabled)
{
	long setting = enabled ? _render_debug_structure_setting_static : _render_debug_structure_setting_off;
	render_debug_structure_internal(_render_debug_structure_mode_all_fog_planes, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_all_cluster_errors(bool enabled)
{
	long setting = enabled ? _render_debug_structure_setting_static : _render_debug_structure_setting_off;
	render_debug_structure_internal(_render_debug_structure_mode_all_cluster_errors, setting);
	if (k_render_debug_structure_overrides_automatic)
	{
		debug_structure_automatic = false;
	}
}

void render_debug_structure_line_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance)
{
	render_debug_structure_globals.line_opacity_range[0] = CLAMP(min_opacity, 0.0f, 1.0f);
	render_debug_structure_globals.line_opacity_range[1] = CLAMP(max_opacity, 0.0f, 1.0f);
	render_debug_structure_globals.line_distance_range[0] = MAX(min_distance, 0.0f);
	render_debug_structure_globals.line_distance_range[1] = MAX(max_distance, 0.0f);
}

void render_debug_structure_text_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance)
{
	render_debug_structure_globals.text_opacity_range[0] = CLAMP(min_opacity, 0.0f, 1.0f);
	render_debug_structure_globals.text_opacity_range[1] = CLAMP(max_opacity, 0.0f, 1.0f);
	render_debug_structure_globals.text_distance_range[0] = MAX(min_distance, 0.0f);
	render_debug_structure_globals.text_distance_range[1] = MAX(max_distance, 0.0f);
}

void render_debug_structure_opacity(real min_opacity, real max_opacity, real min_distance, real max_distance)
{
	render_debug_structure_line_opacity(min_opacity, max_opacity, min_distance, max_distance);
	render_debug_structure_text_opacity(min_opacity, max_opacity, min_distance, max_distance);
}

/* ---------- private code */

static void render_debug_structure_internal(long mode, long setting)
{
	if (mode == _render_debug_structure_mode_off || setting == _render_debug_structure_setting_off)
	{
		render_debug_structure_globals.mode = _render_debug_structure_mode_off;
		render_debug_structure_globals.setting = _render_debug_structure_setting_off;
		render_debug_structure_globals.static_cluster_index = NONE;
	}
	else if (setting >= 0 && setting < k_render_debug_structure_setting_count)
	{
		render_debug_structure_globals.mode = mode;
		render_debug_structure_globals.setting = setting;
		if (setting == _render_debug_structure_setting_static)
		{
			long cluster_index = render_debug_get_current_camera_cluster_index();

			render_debug_structure_globals.static_cluster_index = cluster_index;
			render_debug_structure_globals.display_new_info_flag = true;
		}
		else
		{
			render_debug_structure_globals.static_cluster_index = NONE;
		}
	}
	else
	{
		error(_error_silent, "### invalid render debug setting, expected [0,%d]", k_render_debug_structure_setting_count - 1);
	}
}

void render_debug_structure_draw_line(s_structure_debug_info_render_line const *render_line, real_argb_color const *color, real opacity_scale, bool non_occluded)
{
	match_assert(THIS_FILE, 1410, render_line);
	if (color != NULL)
	{
		real_argb_color temp_color = *color;
		real opacity = k_render_debug_structure_default_line_opacity;

		if (render_debug_structure_globals.line_distance_range[0] != render_debug_structure_globals.line_distance_range[1])
		{
			real_vector3d render_line_vector;
			real distance;

			vector_from_points3d(&render_line->points[0], &render_line->points[1], &render_line_vector);
			distance = point_to_line_distance3d(&render.camera.position, &render_line->points[0], &render_line_vector);
			opacity = CLAMP((distance - render_debug_structure_globals.line_distance_range[1]) / (render_debug_structure_globals.line_distance_range[0] - render_debug_structure_globals.line_distance_range[1]), 0.0f, 1.0f);
			opacity = CLAMP((render_debug_structure_globals.line_opacity_range[1] - render_debug_structure_globals.line_opacity_range[0]) * opacity + render_debug_structure_globals.line_opacity_range[0], 0.0f, 1.0f);
		}
		temp_color.alpha = opacity * opacity_scale * temp_color.alpha;
		temp_color.alpha = CLAMP(temp_color.alpha, 0.0f, 1.0f);
		temp_color.red = CLAMP(temp_color.red, 0.0f, 1.0f);
		temp_color.green = CLAMP(temp_color.green, 0.0f, 1.0f);
		temp_color.blue = CLAMP(temp_color.blue, 0.0f, 1.0f);
		if (render_line->pad_thai == 0)
		{
			if (non_occluded)
			{
				render_debug_line(true, &render_line->points[0], &render_line->points[1], &temp_color);
				temp_color.alpha *= k_render_debug_structure_occluded_opacity_scale;
				render_debug_line_non_occluded(true, &render_line->points[0], &render_line->points[1], &temp_color);
			}
			else
			{
				render_debug_line(true, &render_line->points[0], &render_line->points[1], &temp_color);
			}
		}
		else
		{
			real_rectangle3d box;

			box.x0 = render_line->points[0].x;
			box.y0 = render_line->points[0].y;
			box.z0 = render_line->points[0].z;
			box.x1 = render_line->points[1].x;
			box.y1 = render_line->points[1].y;
			box.z1 = render_line->points[1].z;
			render_debug_box_outline(true, &box, &temp_color);
		}
	}
}

static long render_debug_get_current_camera_cluster_index(void)
{
	return render.camera_cluster_index;
}
