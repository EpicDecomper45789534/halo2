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
