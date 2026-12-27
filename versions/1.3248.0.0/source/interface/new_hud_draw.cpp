#include "mcc/vista.h"

/*
NEW_HUD_DRAW.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging.h"
#include "interface/new_hud.h"
#include "interface/new_hud_definitions.h"
#include "interface/new_hud_draw.h"
#include "interface/user_interface_text.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/rasterizer_shaders.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "render/shader_extern_info.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\new_hud_draw.cpp"

/* ---------- types */

struct s_new_hud_quad_vertex
{
	real_vector2d position;
	real z;
	real w;
	real_point2d texcoord;
	unsigned long color;
};

/* ---------- globals */

shader_extern_info g_shader_extern_info;
real new_hud_screen_scale = 1.0f;
real new_hud_scale = 0.8f;

/* ---------- code */

/* new in 2007, and so is its name */

bool new_hud_use_elite_hud(long user_index)
{
	long player_index = player_index_from_user_index(user_index);
	bool result = false;

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->configuration.appearance.player_character_type == _player_character_type_dervish ||
			player->configuration.appearance.player_character_type == _player_character_type_elite)
		{
			result = true;
		}
	}

	return result;
}
