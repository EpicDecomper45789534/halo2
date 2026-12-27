#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_utilities.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/loading.h"
#include "main/main_game.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_globals.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "shaders/shader_definitions.h"
#include "sound/game_sound.h"
#include "sound/game_sound_deterministic.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"

#include <math.h>
#include <windows.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_utilities.cpp"

enum e_ui_error_flags
{
	_ui_error_fullscreen_dialog_bit = 0
};

/* ---------- types */

struct s_key_string
{
	string_id id;
	wchar_t const *string;
};

struct s_ui_error_entry
{
	e_ui_error error;
	short flags;
	c_enum<e_default_error_button, byte, _default_error_button_none, k_default_error_button_count> default_button;
	string_id title;
	string_id message;
	string_id ok;
	string_id cancel;
};

struct s_ui_error_category
{
	byte name[0x4];
	short flags;
	c_enum<e_default_error_button, byte, _default_error_button_none, k_default_error_button_count> default_button;
	tag_reference string_list;
	string_id title;
	string_id message;
	string_id ok;
	string_id cancel;
	tag_block entries;
};

/* ---------- prototypes */

static void user_interface_test_error_display(short error_code, bool ok_cancel, bool confirmation);

/* ---------- public code */

void center_rectangle2d_horizontal(rectangle2d *a, rectangle2d const *b)
{
	short wa = a->x1 - a->x0;
	short wb = b->x1 - b->x0;

	a->x0 = b->x0 + (wb >> 1) - (wa >> 1);
	a->x1 = a->x0 + wa;
}

void center_rectangle2d_vertical(rectangle2d *a, rectangle2d const *b)
{
	short ha = a->y1 - a->y0;
	short hb = b->y1 - b->y0;

	a->y0 = b->y0 + (hb >> 1) - (ha >> 1);
	a->y1 = a->y0 + ha;
}

void center_rectangle2d(rectangle2d *a, rectangle2d const *b)
{
	center_rectangle2d_horizontal(a, b);
	center_rectangle2d_vertical(a, b);
}

void frame_rectangle2d(rectangle2d const *rect, real z, real_argb_color const *color, rectangle2d const *viewport_bounds)
{
	point2d points[5];
	real_point3d top_left;
	real_point3d top_right;
	real_point3d bottom_left;
	real_point3d bottom_right;

	top_left.x = (real)rect->x0;
	top_left.y = (real)rect->y0;
	top_left.z = z;
	top_right.x = (real)rect->x1;
	top_right.y = (real)rect->y0;
	top_right.z = z;
	bottom_left.x = (real)rect->x0;
	bottom_left.y = (real)rect->y1;
	bottom_left.z = z;
	bottom_right.x = (real)rect->x1;
	bottom_right.y = (real)rect->y1;
	bottom_right.z = z;

	user_interface_transform_real_point3d(&top_left, viewport_bounds);
	user_interface_transform_real_point3d(&top_right, viewport_bounds);
	user_interface_transform_real_point3d(&bottom_left, viewport_bounds);
	user_interface_transform_real_point3d(&bottom_right, viewport_bounds);

	points[0].x = (short)top_left.x;
	points[0].y = (short)top_left.y;
	points[1].x = (short)bottom_left.x;
	points[1].y = (short)bottom_left.y;
	points[2].x = (short)bottom_right.x;
	points[2].y = (short)bottom_right.y;
	points[3].x = (short)top_right.x;
	points[3].y = (short)top_right.y;
	points[4].x = (short)top_left.x;
	points[4].y = (short)top_left.y;

	rasterizer_debug_begin_screenspace();
	rasterizer_debug_linestrip_screenspace(points, NUMBEROF(points), color);
	rasterizer_debug_end_screenspace();
}

void user_interface_transform_real_point3d(real_point3d *point, rectangle2d const *viewport_bounds);

/* The characters of the keys that the string list does not have. The name is a guess. */

bool user_interface_error_display_allowed(void)
{
	bool error_display_allowed = true;

	if (cinematic_in_progress())
	{
		error_display_allowed = false;
	}

	if (game_in_progress() && game_is_ui_shell())
	{
		error_display_allowed = true;
	}

	return error_display_allowed;
}

void user_interface_test_error_ok(short error_code)
{
	user_interface_test_error_display(error_code, false, false);
}

void user_interface_test_error_ok_cancel(short error_code)
{
	user_interface_test_error_display(error_code, true, false);
}

void user_interface_test_confirmation(short error_code)
{
	user_interface_test_error_display(error_code, false, true);
}

/* ---------- private code */

static void user_interface_test_error_display(short error_code, bool ok_cancel, bool confirmation)
{
	if (error_code >= 0 && error_code < k_ui_error_count)
	{
		e_ui_error ui_error = (e_ui_error)error_code;

		console_printf("error code #%d= '%s'", ui_error, user_interface_get_error_string(ui_error));

		if (confirmation)
		{
			display_confirmation_dialog(_user_interface_channel_game_error, _console_window, NONE, NULL, ui_error);
		}
		else if (ok_cancel)
		{
			display_error_dialog_ok_cancel(_user_interface_channel_game_error, ui_error, _console_window, NONE, NULL, NULL, NULL);
		}
		else
		{
			display_error_dialog_ok(_user_interface_channel_game_error, ui_error, _console_window, NONE, NULL, NULL);
		}
	}
	else
	{
		error(_error_silent, "error code must be between 0 & %d", k_ui_error_count - 1);
	}
}

/* From pixels with the origin in the upper left corner to the coordinates of the widgets, whose origin is the middle of the screen. */
void user_interface_screen_point_to_widget_point(point2d *coords);

void user_interface_screen_rectangle_to_widget_rectangle(rectangle2d *rect)
{
	point2d point;

	point.x = rect->x1;
	point.y = rect->y1;
	user_interface_screen_point_to_widget_point(&point);
	rect->x1 = point.x;
	rect->y1 = point.y;
	point.x = rect->x0;
	point.y = rect->y0;
	user_interface_screen_point_to_widget_point(&point);
	rect->x0 = point.x;
	rect->y0 = point.y;
}
