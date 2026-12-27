#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/sector.h"
#include "ai/sector_environment_objects.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/progress.h"
#include "devices/device_machines.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\sector_environment_objects.cpp"

#define POINT_ON_PLANE_EPSILON 0.005
#define POINT_ON_LINK_EPSILON 0.001
#define VERTEX_WELD_DISTANCE 0.002f
#define MAXIMUM_INTERSECTION_ERROR 0.006f

/* ---------- prototypes */

short environment_object_get_node_count(long runtime_object_index);

/* ---------- public code */

short environment_object_get_node_count(long runtime_object_index)
{
	short result = 0;
	object_datum *object = (object_datum *)object_get_and_verify_type(runtime_object_index, _object_mask_all);
	object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

	if (match_assert_return(THIS_FILE, 2003, object_definition)->object.model.index != NONE)
	{
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		if (model->collision_model.index != NONE)
		{
			collision_model_definition *collision_model = (collision_model_definition *)tag_get(COLLISION_MODEL_DEFINITION_TAG, model->collision_model.index);
			result = (short)collision_model->nodes.count;
		}
	}

	return result;
}
