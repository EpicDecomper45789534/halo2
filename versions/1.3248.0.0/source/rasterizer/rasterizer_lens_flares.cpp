#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	k_lens_flare_outer_occlusion_attachment_types = FLAG(_rasterizer_occlusion_attachment_type_object) |
		FLAG(_rasterizer_occlusion_attachment_type_effect) |
		FLAG(_rasterizer_occlusion_attachment_type_light) |
		FLAG(_rasterizer_occlusion_attachment_type_sky),
	k_lens_flare_occlusion_attachment_types = k_lens_flare_outer_occlusion_attachment_types |
		FLAG(_rasterizer_occlusion_attachment_type_lens_flare_inner)
};

/* ---------- public code */

void rasterizer_lens_flares_clear_for_frame(void)
{
	rasterizer_occlusion_clear(NONE, k_lens_flare_occlusion_attachment_types, NONE);
}

void rasterizer_lens_flares_clear_for_player_window(long player_window_index)
{
	if (player_window_index != NONE)
	{
		rasterizer_occlusion_clear(player_window_index, k_lens_flare_occlusion_attachment_types, NONE);
	}
}

void rasterizer_lens_flares_clear_for_object(long object_index)
{
	if (object_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_object), DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index));
	}
}

void rasterizer_lens_flares_clear_for_effect(long effect_index)
{
	if (effect_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_effect), DATUM_INDEX_TO_ABSOLUTE_INDEX(effect_index));
	}
}

void rasterizer_lens_flares_clear_for_light(long light_index)
{
	if (light_index != NONE)
	{
		rasterizer_occlusion_clear(NONE, FLAG(_rasterizer_occlusion_attachment_type_light), DATUM_INDEX_TO_ABSOLUTE_INDEX(light_index));
	}
}
