#include "mcc/vista.h"

/* ---------- headers */

#include <stddef.h>
#include <stdio.h>

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "decorators/decorators.h"
#include "effects/effects.h"
#include "effects/lens_flare_definitions.h"
#include "effects/light_volume_definitions.h"
#include "effects/particle_system.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_light_volumes.h"
#include "rasterizer/rasterizer_liquid.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_decorators.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "render/render_objects.h"
#include "render/render_primitive.h"
#include "render/render_section_visibility.h"
#include "render/render_submit.h"
#include "render/render_visible_geometry.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_collection_collection.h"
#include "visibility/visibility_projections_and_volumes.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_submit.cpp"

enum
{
	k_maximum_lens_flares_per_object = 64,
	k_maximum_markers_per_attachment = k_maximum_lens_flares_per_object + 1
};

/* The layers of a shader that are not transparent. */
#define OPAQUE_LAYERS_MASK \
	(FLAG(_render_layer_texaccum) | FLAG(_render_layer_overlay) | FLAG(_render_layer_lightmap_indirect) | \
	FLAG(_render_layer_sh_prt) | FLAG(_render_layer_water_alpha) | FLAG(_render_layer_decal))

/* The layers of a shader that an active camouflage shows. */
#define ACTIVE_CAMO_LAYERS_MASK \
	(FLAG(_render_layer_texaccum) | FLAG(_render_layer_overlay) | FLAG(_render_layer_lightmap_indirect) | \
	FLAG(_render_layer_selfillumination) | FLAG(_render_layer_environment_map) | FLAG(_render_layer_fog) | FLAG(_render_layer_decal))

/* ---------- types */

/* The user data of a transparent node that draws a part with a shader. */
struct s_transparent_shader_user_data
{
	long shader_index;
	long user_data;
};

/* The user data of a transparent node that draws a hologram. */
struct s_hologram_group_user_data
{
	long model_group_index;
	long section_flags;
};

/* ---------- prototypes */

void render_submit_object_attachments_recurse(short collection_type, long object_index, unsigned long flags);

/* ---------- globals */

bool render_submit_opaque = true;
bool render_submit_transparent = true;
bool render_decorators = true;
bool render_debug_decorator_visibility = false;
bool render_debug_decorator_octree = false;
bool render_debug_decorator_group_visibility = false;
bool render_debug_decorators = false;
bool render_debug_single_shader = false;
bool render_debug_simple_shader = false;
bool render_submit_profile_enabled = false;

char const *render_scene_type_names[k_renders_submit_profile_type_count] =
{
	"VISIBLE",
	"LIT",
	"SHADOWING"
};

char const *geometry_type_names[k_render_submit_geometry_type_count] =
{
	"MODELS",
	"ENVIRONMENT",
	"INSTANCES",
	"TRANSPARENT",
	"PARTICLES",
	"SKY"
};

unsigned long g_render_submit_profile[k_renders_submit_profile_type_count][k_render_submit_geometry_type_count][k_render_submit_attribute_count];

/* ---------- code */

void render_submit_profile_increment(short list_index, long geom_type, long attribute)
{
	match_assert(THIS_FILE, 225, list_index>=0 && list_index<k_renders_submit_profile_type_count);
	match_assert(THIS_FILE, 226, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 227, attribute>=0 && attribute<k_render_submit_attribute_count);

	g_render_submit_profile[list_index][geom_type][attribute] += 1;
}

void render_submit_profile_add(short list_index, long geom_type, long attribute, long amount)
{
	match_assert(THIS_FILE, 238, list_index>=0 && list_index<k_renders_submit_profile_type_count);
	match_assert(THIS_FILE, 239, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 240, attribute>=0 && attribute<k_render_submit_attribute_count);
	match_assert(THIS_FILE, 241, amount>= 0);

	g_render_submit_profile[list_index][geom_type][attribute] += amount;
}

unsigned long render_submit_profile_get(short list_index, long geom_type, long attribute)
{
	match_assert(THIS_FILE, 251, list_index>=0 && list_index<k_renders_submit_profile_type_count);
	match_assert(THIS_FILE, 252, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 253, attribute>=0 && attribute<k_render_submit_attribute_count);

	return g_render_submit_profile[list_index][geom_type][attribute];
}

void render_submit_profile_render(void)
{
	char buffer[8192];
	unsigned long totals[k_render_submit_attribute_count] = { 0, 0, 0, 0 };

	if (render_submit_profile_enabled)
	{
		interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
		csstrnzcpy(buffer, "", sizeof(buffer));

		for (short list_index = 0; list_index < k_renders_submit_profile_type_count; list_index++)
		{
			csnzappendf(buffer, sizeof(buffer), "%s|n", render_scene_type_names[list_index]);
			csnzappendf(buffer, sizeof(buffer), "%12s % 8s% 8s% 8s% 8s|n", "", "count", "prims", "calls", "indices");
			for (long geom_type = 0; geom_type < k_render_submit_geometry_type_count; geom_type++)
			{
				if (list_index > _render_submit_profile_type_visible && geom_type > _render_submit_geometry_type_instances)
				{
					continue;
				}

				csnzappendf(buffer, sizeof(buffer), "%12s ", geometry_type_names[geom_type]);
				for (long attribute = 0; attribute < k_render_submit_attribute_count; attribute++)
				{
					csnzappendf(buffer, sizeof(buffer), "% 8d", render_submit_profile_get(list_index, geom_type, attribute));
					totals[attribute] += render_submit_profile_get(list_index, geom_type, attribute);
				}
				csnzappendf(buffer, sizeof(buffer), "|n");
			}
			csnzappendf(buffer, sizeof(buffer), "|n");
		}

		csnzappendf(buffer, sizeof(buffer), "%12s % 8s% 8s% 8s% 8s|n", "", "count", "prims", "calls", "indices");
		csnzappendf(buffer, sizeof(buffer), "%12s ", "TOTALS");
		for (long attribute = 0; attribute < k_render_submit_attribute_count; attribute++)
		{
			csnzappendf(buffer, sizeof(buffer), "% 8d", totals[attribute]);
		}
		csnzappendf(buffer, sizeof(buffer), "|n");

		rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
	}
}

void render_submit_lens_flares_and_light_volumes(short collection_type, long object_index);

void render_submit_object_attachments_recurse(short collection_type, long object_index, unsigned long flags)
{
	object_datum *object = object_get(object_index);

	widgets_submit(collection_type, object_index, flags);
	render_submit_lens_flares_and_light_volumes(collection_type, object_index);

	if (object->object.first_child_object_index != NONE)
	{
		render_submit_object_attachments_recurse(collection_type, object->object.first_child_object_index, flags);
	}
	if (object->object.next_object_index != NONE)
	{
		render_submit_object_attachments_recurse(collection_type, object->object.next_object_index, flags);
	}
}
