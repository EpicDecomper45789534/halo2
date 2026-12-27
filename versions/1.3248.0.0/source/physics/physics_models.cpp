#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "render/render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include "physics_model_layout.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\physics_models.cpp"

/* ---------- public code */

bool physics_model_instance_new(s_physics_model_instance *instance, long object_index)
{
	bool success = false;
	object_datum *object = object_get(object_index);
	match_assert(THIS_FILE, 38, object);
	object_definition *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 40, object_definition);
	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model = model_definition_get(object_definition->object.model.index);
		if (model->physics_model.index != NONE)
		{
			s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);
			long region_count;
			char *region_permutation_indices;
			long node_matrices_count;
			real_matrix4x3 const *node_matrices;

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);
			node_matrices = object_get_node_matrices(object_index, &node_matrices_count);

			match_assert(THIS_FILE, 56, region_count==model->runtime_regions.count);
			match_assert(THIS_FILE, 57, node_matrices_count==model->runtime_nodes.count);

			instance->object_index = object_index;
			instance->havok_component_index = object->object.havok_component_index;
			object_get_world_matrix(object_index, &instance->object_matrix);
			instance->model_definition_index = object_definition->object.model.index;
			instance->physics_model_definition_index = model->physics_model.index;
			instance->model = model;
			instance->physics_model = physics_model;
			instance->region_permutation_indices = region_permutation_indices;
			instance->matrices = node_matrices;
			success = true;
		}
	}
	return success;
}

char s_physics_model_instance::get_region_permutation_index(long region_index) const
{
	match_assert(THIS_FILE, 82, region_index>=0 && region_index<model->runtime_regions.count);
	return region_permutation_indices[region_index];
}

real_matrix4x3 const *s_physics_model_instance::get_node_matrix(long node_index) const
{
	if (node_index == NONE)
	{
		return &object_matrix;
	}
	else
	{
		match_assert(THIS_FILE, 95, node_index>=0 && node_index<physics_model->nodes.count);
		return &matrices[node_index];
	}
}
