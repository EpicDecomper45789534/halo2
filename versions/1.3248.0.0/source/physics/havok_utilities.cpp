#include "mcc/vista.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "physics/havok_utilities.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

static real const k_havok_minimum_rigid_body_mass = 0.1f;
static real const k_havok_maximum_rigid_body_mass = 80000.0f;
static real const k_havok_internal_mass_scale = 1.0f;
static real const k_havok_maximum_mass_scale = 16.0f;
static real const k_havok_maximum_mass_scale_inverse = 1.0f / k_havok_maximum_mass_scale;

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_utilities.cpp"

void calculate_model_region_and_permutation_from_physics_model_region_and_permutation(long object_index, long model_definition_index, long physics_model_region_index, long physics_model_permutation_index, long *model_region_index, long *model_perumtation_index)
{
	match_assert(THIS_FILE, 206, model_region_index!=NULL);
	match_assert(THIS_FILE, 207, model_perumtation_index!=NULL);

	s_model_definition *model = model_definition_get(model_definition_index);
	long region_count;
	char *region_permutation_indices;

	match_assert(THIS_FILE, 210, model);

	object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

	*model_region_index = NONE;
	*model_perumtation_index = NONE;

	for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
	{
		s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);
		if (region->physics_region_index == physics_model_region_index)
		{
			*model_region_index = region_index;
			if (IN_RANGE(region_index, 0, region_count - 1) && region_permutation_indices[region_index] != NONE)
			{
				s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, region_permutation_indices[region_index], s_model_permutation);
				if (permutation->physics_permutation_index == physics_model_permutation_index)
				{
					*model_perumtation_index = region_permutation_indices[region_index];
					break;
				}
			}
			break;
		}
	}
}

bool calculate_conveyor_surface_velocity(long material_index, real_vector3d *surface_velocity)
{
	structure_collision_material const *material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 252, global_structure_bsp_get())->collision_materials, material_index, structure_collision_material);
	bool result = false;

	match_assert(THIS_FILE, 255, surface_velocity!=NULL);
	match_assert(THIS_FILE, 257, material);

	if (material->conveyor_surface_index != NONE && global_structure_bsp_get()->conveyor_surfaces.count > material->conveyor_surface_index)
	{
		structure_conveyor_surface const *conveyor = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 262, global_structure_bsp_get())->conveyor_surfaces, material->conveyor_surface_index, structure_conveyor_surface);
		real u_animation;
		real v_animation;
		real_vector3d u_vector;
		real_vector3d v_vector;

		result = shader_get_bitmap_2D_animation_slope(material->shader.index, _shader_bitmap_property_diffuse_map, &u_animation, &v_animation);
		if (!result)
		{
			result = shader_get_bitmap_2D_animation_slope(material->shader.index, _shader_bitmap_property_lightmap_emissive_map, &u_animation, &v_animation);
		}

		if (result)
		{
			match_assert(THIS_FILE, 277, valid_real(u_animation));
			match_assert(THIS_FILE, 278, valid_real(v_animation));
			match_assert_valid_real_vector3d(THIS_FILE, 279, &conveyor->u);
			match_assert_valid_real_vector3d(THIS_FILE, 280, &conveyor->v);

			scale_vector3d(&conveyor->u, -u_animation, &u_vector);
			scale_vector3d(&conveyor->v, -v_animation, &v_vector);
			add_vectors3d(&u_vector, &v_vector, surface_velocity);
		}
	}

	return result;
}

bool havok_masses_out_of_range(real mass_a, real mass_b)
{
	bool out_of_range = false;

	if (mass_a < 0.001f || mass_b < 0.001f)
	{
		out_of_range = false;
	}
	else
	{
		real ratio = mass_a / mass_b;
		out_of_range = PIN(ratio, k_havok_maximum_mass_scale_inverse, k_havok_maximum_mass_scale) != ratio;
	}

	return out_of_range;
}

real havok_masses_get_maximum_scale(void)
{
	return k_havok_maximum_mass_scale;
}

real havok_compute_runtime_mass_from_definition_mass(real definition_mass)
{
	return PIN(definition_mass * k_havok_internal_mass_scale, k_havok_internal_mass_scale * k_havok_minimum_rigid_body_mass, k_havok_internal_mass_scale * k_havok_maximum_rigid_body_mass);
}

// Partial tag layouts. The rigid body block starts at 0x38 and has 0xA0-byte entries.
struct s_physics_model_definition
{
	byte unknown00[0x38];
	tag_block rigid_bodies;
};

struct s_physics_model_rigid_body
{
	short node_index;
	byte unknown02[0xA0 - 2];
};
static_assert(sizeof(s_physics_model_rigid_body) == 0xA0);

#define physics_model_definition_get(index) ((struct s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, index))

long havok_object_compute_rigid_body_index_of_node(long object_index, long node_index)
{
	long best_parent_node_index = NONE;
	long best_parent_rigid_body_index = NONE;

	if (node_index != NONE)
	{
		object_datum *object = object_get(object_index);
		match_assert(THIS_FILE, 1509, object);
		object_definition *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 1511, object_definition);
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
		s_physics_model_definition *physics_model_definition = physics_model_definition_get(model_definition->physics_model.index);
		c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);

		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			for (long physics_model_rigid_body_iterator_index = 0; physics_model_rigid_body_iterator_index < havok_component->get_physics_model_rigid_body_index_count(rigid_body_index); physics_model_rigid_body_iterator_index++)
			{
				long physics_model_rigid_body_index = havok_component->get_physics_model_rigid_body_index(rigid_body_index, physics_model_rigid_body_iterator_index);
				s_physics_model_rigid_body *definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);

				if (definition_rigid_body->node_index != NONE &&
					(best_parent_node_index == NONE || (definition_rigid_body->node_index <= node_index && definition_rigid_body->node_index > best_parent_node_index)))
				{
					best_parent_node_index = definition_rigid_body->node_index;
					best_parent_rigid_body_index = rigid_body_index;
				}
			}
		}
	}

	return best_parent_rigid_body_index;
}

void real_vector3d_from_hkVector4(real_vector3d *v, hkVector4 const *w)
{
	match_assert(THIS_FILE, 379, v && w);

	real const *components = reinterpret_cast<real const *>(w);
	set_real_vector3d(v, components[0], components[1], components[2]);
	match_assert_valid_real_vector3d(THIS_FILE, 383, v);
}
