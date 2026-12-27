#include "mcc/vista.h"

/* ---------- headers */

#include <stddef.h>
#include <stdio.h>

#include "cseries/cseries.h"
#undef memset
#undef memcpy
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

short object_get_markers_by_string_id_render(long object_index, string_id name, object_marker *markers, short maximum_marker_count);

static void transparent_section_part_node_draw(byte *user_data);
void render_submit_decorators(void);
void render_submit_object_attachments(short collection_type, c_visibility_collection *collection);
void render_submit_object_attachments_recurse(short collection_type, long object_index, unsigned long flags);
static void active_camo_group_render_callback_function(byte *user_data);
void render_submit_hologram_groups(long section_flags);
static void hologram_group_render_callback_function(byte *user_data);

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

void render_submit_profile_reset(void)
{
	memset(g_render_submit_profile, 0, sizeof(g_render_submit_profile));
}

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
#ifndef TAG_BUILD
		interface_set_bitmap_text_draw_mode(0, _text_style_plain, _text_justification_left, 0, 5, 0);
#endif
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

void render_submit_lens_flares_and_light_volumes(short collection_type, long object_index)
{
	if (collection_type == _visibility_collection_type_camera)
	{
		object_datum *object = object_get(object_index);
		object_definition const *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 742, object_definition);
		long lens_flare_marker_index = 0;

		for (long attachment_index = 0; attachment_index < object_definition->object.attachments.count; attachment_index++)
		{
			object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 756, object_definition)->object.attachments, attachment_index, object_attachment_definition);

			if ((attachment->type.group_tag == LENS_FLARE_DEFINITION_TAG ||
				attachment->type.group_tag == LIGHT_VOLUME_DEFINITION_TAG ||
				attachment->type.group_tag == LIQUID_DEFINITION_TAG) &&
				attachment->type.index != NONE)
			{
				object_marker markers[k_maximum_markers_per_attachment];
				long object_marker_count = object_get_markers_by_string_id_render(object_index, attachment->marker_name, markers, NUMBEROF(markers));
				real primary_scale = attachment_get_primary_scale(object_index, attachment_index);
				real_rgb_color attachment_color = *global_real_rgb_white;

				if (attachment->change_color_reference)
				{
					object_get_change_color(object_index, attachment->change_color_reference, &attachment_color);
				}

				for (long marker_index = 0; marker_index < object_marker_count; marker_index++)
				{
					object_marker const *marker = &markers[marker_index];

					if (attachment->type.group_tag == LENS_FLARE_DEFINITION_TAG)
					{
						if (lens_flare_marker_index < k_maximum_lens_flares_per_object)
						{
							s_lens_flare_definition const *lens_flare = (s_lens_flare_definition const *)tag_get(LENS_FLARE_DEFINITION_TAG, attachment->type.index);
							real lens_flare_scale = 1.0f;

							if (TEST_FLAG(lens_flare->flags, _lens_flare_scale_by_marker_bit))
							{
								lens_flare_scale = marker->matrix.scale;
							}

							rasterizer_lens_flare_submit(
								attachment->type.index,
								render_object_is_first_person(object_index),
								_rasterizer_occlusion_attachment_type_object,
								DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index),
								lens_flare_marker_index,
								&marker->matrix.position,
								&marker->matrix.forward,
								&attachment_color,
								1.0f,
								primary_scale,
								lens_flare_scale);
							lens_flare_marker_index++;
						}
						else
						{
							static bool warned = false;

							if (!warned)
							{
								error(_error_silent, "### WARNING object '%s' has too many lens flares (MAX= %d)", tag_get_name(object->definition_index), k_maximum_lens_flares_per_object);
								warned = true;
							}
							break;
						}
					}
					else if (attachment->type.group_tag == LIGHT_VOLUME_DEFINITION_TAG)
					{
						s_light_volume_definition const *light_volume = (s_light_volume_definition const *)tag_get(LIGHT_VOLUME_DEFINITION_TAG, attachment->type.index);
						real scale = 1.0f;

						if (light_volume->volumes.count > 0)
						{
							s_light_volume const *volume = TAG_BLOCK_GET_ELEMENT(&light_volume->volumes, 0, s_light_volume);

							if (TEST_FLAG(volume->flags, _light_volume_scaled_by_marker_bit))
							{
								scale = marker->matrix.scale;
							}
						}

						render_submit_light_volume(
							object_index,
							attachment->type.index,
							&marker->matrix.position,
							&marker->matrix.forward,
							&marker->matrix.up,
							scale,
							primary_scale,
							&attachment_color);
					}
					else if (attachment->type.group_tag == LIQUID_DEFINITION_TAG)
					{
						render_submit_liquid(
							false,
							object_index,
							attachment->type.index,
							NONE,
							&marker->matrix.position,
							NULL,
							&marker->matrix.forward,
							&marker->matrix.up,
							1.0f);
					}
				}
			}
		}
	}
}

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

void render_submit_light_volume(
	long object_index,
	long definition_index,
	real_point3d const *position,
	real_vector3d const *forward,
	real_vector3d const *up,
	real scale,
	real intensity,
	real_rgb_color const *color)
{
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	if (node)
	{
		s_light_volume_render_func_data *data = (s_light_volume_render_func_data *)node->render_func_data;
		real_vector3d eye_to_node;

		data->object_index = object_index;
		data->definition_index = definition_index;
		data->position = *position;
		data->direction = *forward;
		data->up = *up;
		data->scale = scale;
		data->brightness = intensity;
		data->color = *color;

		vector_from_points3d(&render.camera.position, position, &eye_to_node);
		node->sort_layer = _transparent_sort_layer_default;
		node->sort_order = 0;
		node->render_func = rasterizer_light_volume_draw;
		node->z_sort = -dot_product3d(&render.camera.forward, &eye_to_node);
		node->centroid = *position;

		if (rasterizer_debug_options.karma_events_detailed)
		{
			csnzprintf(node->name, sizeof(node->name), "light volume");
		}
	}
}

void render_submit_liquid(
	bool first_person,
	long object_index,
	long liquid_definition_index,
	long liquid_index,
	real_point3d const *position,
	real_point3d const *target,
	real_vector3d const *forward,
	real_vector3d const *up,
	real scale)
{
	s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

	if (node)
	{
		s_liquid_render_data *data = (s_liquid_render_data *)node->render_func_data;
		real_vector3d eye_to_node;

		data->low_detail = first_person;
		data->object_index = object_index;
		data->definition_index = liquid_definition_index;
		data->liquid_index = liquid_index;
		data->origin = *position;

		real_point3d const *target_position = target ? target : position;

		data->destination = *target_position;
		data->direction = *forward;
		data->up = *up;
		data->alpha = PIN((long)(scale * 256.0f), 0, UNSIGNED_CHAR_MAX);

		vector_from_points3d(&render.camera.position, position, &eye_to_node);
		node->sort_layer = _transparent_sort_layer_default;
		node->sort_order = 0;
		node->render_func = rasterizer_liquid_draw;
		node->z_sort = -dot_product3d(&render.camera.forward, &eye_to_node);
		node->centroid = *position;

		if (rasterizer_debug_options.karma_events_detailed)
		{
			csnzprintf(node->name, sizeof(node->name), "liquid");
		}
	}
}

void render_submit_dynamic_geometry(
	short render_primitive_list_index,
	long shader_index,
	real screen_pixels,
	long level_of_detail_bias,
	long part_type,
	unsigned long layer_mask,
	unsigned long additional_layers,
	render_primitive_build_function build_func,
	render_primitive_render_function render_func,
	long user_data)
{
	if (render_primitive_list_index != NONE)
	{
		match_assert(THIS_FILE, 141, render_primitive_list_index>=0 && render_primitive_list_index<k_primitive_list_types_count);

		c_render_primitive_list *primitive_list = c_render_primitive_list::get_primitive_list_by_type(render_primitive_list_index);
		long level_of_detail_index;

		match_assert(THIS_FILE, 146, primitive_list!=NULL);

		static long debug_shader_index = shader_index;

		if (render_debug_single_shader)
		{
			level_of_detail_bias = 0;
			shader_index = debug_shader_index;
		}
		else if (render_debug_simple_shader)
		{
			s_game_globals_rasterizer_data const *data = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), rasterizer_data, 0, s_game_globals_rasterizer_data);
			match_assert(THIS_FILE, 158, data);

			level_of_detail_bias = 0;
			if (data->default_shader.index != NONE)
			{
				shader_index = data->default_shader.index;
			}
		}

		if (rasterizer_get_shader_level_of_detail(shader_index, screen_pixels, level_of_detail_bias, &level_of_detail_index))
		{
			primitive_list->add_primitive(shader_index, level_of_detail_index, part_type, layer_mask, additional_layers, build_func, render_func, user_data, 0);
		}
	}
}

void render_submit_create_visible_render_primitives(long render_pass)
{
	long section_flags = render_pass == _render_pass_all ? NONE :
		(render_pass == _render_pass_second ? FLAG(_render_visible_section_second_pass_bit) : FLAG(_render_visible_section_first_pass_bit));
	e_collection_type collection_type = render_section_visibility_get_collection()->get_collection_type();

	c_render_primitive_list::reset_primitive_list(collection_type);
	render_submit_object_attachments((short)collection_type, render_section_visibility_get_collection());
	render_section_visibility_create_section_render_primitives(collection_type, section_flags, k_render_visible_section_model_group_none);

	if (collection_type == _visibility_collection_type_camera)
	{
		if (!game_is_ui_shell())
		{
			effects_render(render.player_window_index);
			c_particle_system::submit_systems(false);
		}
		else
		{
			effects_ui_render(render.player_window_index);
		}

		render_submit_active_camo_groups(section_flags, false);
		render_submit_hologram_groups(section_flags);
		render_submit_decorators();
	}
}
