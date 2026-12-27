#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/lights.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_projections_and_volumes.h"

/* ---------- code */

bool rasterizer_light_visible(long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry)
{
	bool visible = true;

	if (TEST_BIT(definition->flags, _light_only_in_dynamic_environment_map_bit) && global_window_parameters.rasterizer_target != _rasterizer_target_dynamic_environment_map)
	{
		visible = false;
	}

	return visible;
}
