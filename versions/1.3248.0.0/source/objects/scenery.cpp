#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "ai/sector.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "hs/hs.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/havok.h"
#include "physics/physics_models.h"
#include "scenario/scenario.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\scenery.cpp"

/* __fallthrough of sal.h, an empty loop in 2007 */
#define fall_through do {} while (0)

/* ---------- prototypes */

bool scenery_animation_start_private(long scenery_index, long animation_graph_index, string_id animation_name_id, short frame_index, long relative_object_index, bool custom_animation, bool enable_looping);

/* ---------- public code */

bool scenery_new(long object_index, object_placement_data *data, bool *out_of_memory);

void scenery_detach_from_physics(long scenery_index);

void scenery_preprocess_root_node_matrix(long object_index, real_matrix4x3 *node_matrix)
{
	scenery_datum const *scenery = scenery_get(object_index);

	match_assert(THIS_FILE, 236, node_matrix);

	if (scenery->scenery.animation_relative_object_index != NONE)
	{
		object_datum const *relative_object = (object_datum *)object_try_and_get_and_verify_type(scenery->scenery.animation_relative_object_index, _object_mask_all);

		if (relative_object != NULL)
		{
			real_matrix4x3 const *relative_node_matrix = object_get_node_matrix(scenery->scenery.animation_relative_object_index, 0);

			matrix4x3_multiply(relative_node_matrix, node_matrix, node_matrix);
		}
	}
}

void scenery_animation_start(long scenery_index, long animation_graph_index, string_id animation_name_id)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, 0, NONE, true, false);
}

void scenery_animation_start_relative(long scenery_index, long animation_graph_index, string_id animation_name_id, long relative_object_index)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, 0, relative_object_index, true, false);
}

void scenery_animation_start_loop(long scenery_index, long animation_graph_index, string_id animation_name_id)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, 0, NONE, true, true);
}

void scenery_animation_start_relative_loop(long scenery_index, long animation_graph_index, string_id animation_name_id, long relative_object_index)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, 0, relative_object_index, true, true);
}

void scenery_animation_start_at_frame(long scenery_index, long animation_graph_index, string_id animation_name_id, short frame_index)
{
	scenery_animation_start_private(scenery_index, animation_graph_index, animation_name_id, frame_index, NONE, true, false);
}

bool scenery_has_physics_model(long scenery_index)
{
	s_physics_model_instance instance;

	return physics_model_instance_new(&instance, scenery_index);
}

/* ---------- private code */

bool scenery_animation_start_private(long scenery_index, long animation_graph_index, string_id animation_name_id, short frame_index, long relative_object_index, bool custom_animation, bool enable_looping)
{
	bool success = false;

	if (scenery_index != NONE && animation_graph_index != NONE && animation_name_id != _string_id_empty_string)
	{
		scenery_datum *scenery = scenery_get(scenery_index);

		if (object_has_animation_manager(scenery_index))
		{
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(scenery_index, scenery, &match_assert_return(THIS_FILE, 495, scenery)->object.animation_manager);
			scenery_definition const *scenery_definition = (::scenery_definition *)tag_get(SCENERY_DEFINITION_TAG, scenery->definition_index);

			if (animation_manager->compare_graph_indices(animation_graph_index)
				|| animation_manager->reset_graph(animation_graph_index, match_assert_return(THIS_FILE, 499, scenery_definition)->object.model.index, true))
			{
				c_animation_id animation_id = animation_manager->find_animation(animation_name_id);

				if (animation_id.valid())
				{
					long playback_flags = FLAG(_animation_playback_autoplay_bit);

					if (custom_animation)
					{
						playback_flags |= FLAG(_animation_playback_custom_animation_bit);
					}
					else
					{
						playback_flags |= k_animation_playback_default_flags;
					}

					if (enable_looping)
					{
						playback_flags |= FLAG(_animation_playback_loop_bit);
					}
					else
					{
						playback_flags &= ~FLAG(_animation_playback_loop_bit);
					}

					if (animation_manager->set_custom_goal(animation_id, playback_flags))
					{
						real animation_time = (real)frame_index / k_animation_frames_per_second;

						success = true;
						animation_manager->set_state_animation_time(animation_time);
						SET_BIT(scenery->scenery.flags, _scenery_self_animated_idle_bit, false);
						object_activate(scenery_index);
						scenery->scenery.animation_relative_object_index = relative_object_index;

						if (relative_object_index != NONE)
						{
							object_stop_having_parent(scenery_index);
							if (scenery->object.physics_flags.test(_object_connected_to_physics_bit))
							{
								object_disconnect_from_physics(scenery_index);
							}

							object_set_position(scenery_index, global_origin3d, global_forward3d, global_up3d, NULL);
							object_wake(scenery_index);
							object_set_in_limbo(scenery_index, false);
							object_activate(scenery_index);
						}

						object_set_at_rest(scenery_index, true);
						object_compute_node_matrices(scenery_index);
					}
				}
			}
		}
		else
		{
			error(_error_silent, "scenery object is not animated, cannot play an animation from the graph '%s'", tag_get_name(animation_graph_index));
		}
	}

	return success;
}
