#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "networking/network_utilities.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "render/render_section_visibility.h"
#include "render/render_visible_geometry.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "units/unit_animation.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_model_block.cpp"

enum
{
	k_maximum_model_scene_objects = 32,
	k_maximum_model_scene_lights = 8
};

/* ---------- types */

struct s_ui_model_scene_name_reference
{
	char name[32];
};

/* ---------- public code */

c_model_widget::c_model_widget(s_ui_model_scene_reference *tag_block) :
	c_user_interface_widget(_widget_type_model, 0),
	m_tag_block(tag_block)
{
	match_assert(THIS_FILE, 45, m_tag_block != NULL);
	m_animation_index = tag_block->animation_index - 1;
	set_bounds(&tag_block->bounds);
	set_render_depth_bias(tag_block->render_depth_bias);
}

void c_model_widget::initialize()
{
	c_user_interface_widget::initialize();
	set_biped_animation_state_by_name(_string_id_ui);
}

void c_model_widget::set_biped_animation_state_by_name(string_id seat_name)
{
	if (m_tag_block != NULL && m_tag_block->objects.count > 0)
	{
		scenario *current_scenario = global_scenario_get();

		for (long i = 0; i < m_tag_block->objects.count; i++)
		{
			s_ui_model_scene_name_reference *object_reference = TAG_BLOCK_GET_ELEMENT(&m_tag_block->objects, i, s_ui_model_scene_name_reference);
			if (object_reference->name[0] != '\0')
			{
				short name_index = scenario_object_name_index_from_string(current_scenario, object_reference->name);
				if (name_index != NONE)
				{
					long object_index = object_index_from_name_index(name_index);
					if (object_index != NONE)
					{
						e_object_type object_type = object_get_type(object_index);
						if (object_type == _object_type_biped)
						{
							match_vassert(
								THIS_FILE,
								265,
								current_scenario->type == _scenario_type_main_menu,
								"cannot have character models on ui that is not in the main menu scenario, because its animations touch the global random seed");
							random_seed_allow_use();
							long unit_index = object_index;
							bool success = unit_animation_set_seat_and_state(unit_index, seat_name, _string_id_current, 0.0f, 2);
							random_seed_disallow_use();
						}
					}
				}
			}
		}
	}
}

void c_model_widget::set_object_base_change_color_by_index(long color_index, real_rgb_color const *color)
{
	scenario *current_scenario = global_scenario_get();

	match_assert(THIS_FILE, 294, color!=NULL);

	for (long i = 0; i < m_tag_block->objects.count; i++)
	{
		s_ui_model_scene_name_reference *object_reference = TAG_BLOCK_GET_ELEMENT(&m_tag_block->objects, i, s_ui_model_scene_name_reference);
		if (object_reference->name[0] != '\0')
		{
			short name_index = scenario_object_name_index_from_string(current_scenario, object_reference->name);
			if (name_index != NONE)
			{
				long object_index = object_index_from_name_index(name_index);
				if (object_index != NONE)
				{
					e_object_type object_type = object_get_type(object_index);
					if (object_type == _object_type_biped)
					{
						bool success = object_set_base_change_color_by_index(object_index, color_index, color);
						object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);
						object_definition *obj_def = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
						SET_FLAG(obj_def->object.runtime_flags, _object_does_not_cast_shadow_bit, true);
					}
				}
			}
		}
	}
}

void c_model_widget::set_object_emblem_info(s_emblem_info const *emblem_info)
{
	scenario *current_scenario = global_scenario_get();

	match_assert(THIS_FILE, 344, emblem_info!=NULL);

	for (long i = 0; i < m_tag_block->objects.count; i++)
	{
		s_ui_model_scene_name_reference *object_reference = TAG_BLOCK_GET_ELEMENT(&m_tag_block->objects, i, s_ui_model_scene_name_reference);
		if (object_reference->name[0] != '\0')
		{
			short name_index = scenario_object_name_index_from_string(current_scenario, object_reference->name);
			if (name_index != NONE)
			{
				long object_index = object_index_from_name_index(name_index);
				if (object_index != NONE)
				{
					e_object_type object_type = object_get_type(object_index);
					if (object_type == _object_type_biped)
					{
						object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);
						object->object.emblem_info = *emblem_info;
					}
				}
			}
		}
	}
}

void c_model_widget::set_appearance(s_player_appearance const *appearance, e_player_character_type character_type)
{
	bool visible = false;

	if (appearance != NULL)
	{
		visible = (appearance->player_character_type == character_type);
	}

	set_visible(visible);

	if (visible)
	{
		real_rgb_color colors[4];

		network_get_player_colors(NONE, false, appearance, colors);
		set_object_emblem_info(&appearance->emblem_info);
		set_object_base_change_color_by_index(0, &colors[0]);
		set_object_base_change_color_by_index(1, &colors[1]);
		set_object_base_change_color_by_index(2, &colors[2]);
		set_object_base_change_color_by_index(3, &colors[3]);
	}
}

long c_model_widget::get_intro_animation_delay_milliseconds()
{
	return m_tag_block != NULL ?
		m_tag_block->intro_animation_delay_milliseconds :
		c_user_interface_widget::get_intro_animation_delay_milliseconds();
}
