#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "editor/editor_stubs.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "objects/scenery_definitions.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_shapes.h"
#include "havok_shape_layout.h"
#include "physics_model_layout.h"
#include "physics/physics_models.h"
#include "physics/havok_component.h"
#include "physics/breakable_surfaces.h"
#include <new>
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include <string.h>
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_shapes.cpp"

enum
{
	MAXIMUM_SCENERY_DATUMS_PER_SCENARIO = 2000
};

static unsigned int const HK_INVALID_SHAPE_KEY = 0xFFFFFFFF;
struct s_havok_shape_globals
{
	long object_indexes_in_mopp[MAXIMUM_SCENERY_DATUMS_PER_SCENARIO];
};

s_havok_shape_globals *g_havok_shape_globals = NULL;
c_environment_surface_shape *c_environment_surface_shape::g_environment_surface_shape = NULL;

static bool g_scenery_placements_dirty = false;

void havok_shapes_initialize()
{
	if (g_havok_shape_globals == NULL)
	{
		g_havok_shape_globals = (s_havok_shape_globals *)game_state_malloc("havok shape globals", NULL, sizeof(s_havok_shape_globals));
	}
}

void havok_shapes_dispose()
{
	match_assert(THIS_FILE, 77, g_havok_shape_globals!=NULL);
}

void havok_shapes_clear_mopp_object_index_array()
{
	match_assert(THIS_FILE, 85, g_havok_shape_globals!=NULL);
	match_assert(THIS_FILE, 86, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);

	memset(g_havok_shape_globals, NONE, sizeof(s_havok_shape_globals));
}

void havok_shapes_initialize_for_new_map()
{
	match_assert(THIS_FILE, 96, g_havok_shape_globals!=NULL);
	match_assert(THIS_FILE, 97, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);

	memset(g_havok_shape_globals, NONE, sizeof(s_havok_shape_globals));

}

void havok_shapes_dispose_from_old_map()
{
}

void havok_shapes_dispose_from_old_bsp()
{
	match_assert(THIS_FILE, 134, g_havok_shape_globals!=NULL);
	match_assert(THIS_FILE, 135, c_environment_surface_shape::get_environement_surface_shape_singleton()==NULL);
}

void havok_shapes_initialize_mopp_object_index_array()
{
	struct scenario const *scenario = global_scenario_get();
	c_data_iterator<object_header_datum> object_header_iterator;

	memset(g_havok_shape_globals, NONE, sizeof(s_havok_shape_globals));
	object_header_iterator.begin(object_header_data);

	match_assert(THIS_FILE, 150, IN_RANGE(scenario->scenery.count, 0, MAXIMUM_SCENERY_DATUMS_PER_SCENARIO));

	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (object_header->cluster_index != NONE && TEST_BIT(_object_mask_scenery, object_header->type) && !TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
		{
			scenery_datum *scenery = scenery_get(object_index);
			if (scenery->object.scenario_datum_index != NONE)
			{
				s_scenario_scenery *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 200, scenario)->scenery, scenery->object.scenario_datum_index, s_scenario_scenery);

				if (scenario_object_can_be_placed_in_active_bsp(_object_type_scenery, (s_scenario_object const *)scenario_scenery, 1))
				{
					long havok_mopp_index = scenario_scenery->scenery.havok_mopp_index - 1;

					if (havok_mopp_index != NONE)
					{
						match_assert(THIS_FILE, 227, c_environment_surface_shape::get_object_array_index(havok_mopp_index)==NONE);
						c_environment_surface_shape::set_object_array_index(havok_mopp_index, object_index);
					}
				}
			}
		}
	}

#ifdef DEBUG
	g_scenery_placements_dirty = false;
#endif
}

void havok_shapes_dispose_mopp_object_index_array()
{
}

// Keep the short scenario accessors inlined where the original caller expands them.
static __forceinline long scenario_scenery_object_count();
static __forceinline long scenario_scenery_object_index(long array_index);

bool object_is_in_mopp_objects_list(long object_index)
{
	bool found = false;

	for (long array_index = 0; array_index < scenario_scenery_object_count(); array_index++)
	{
		long mopp_object_index = scenario_scenery_object_index(array_index);

		if (mopp_object_index == object_index)
		{
			found = true;
			break;
		}
	}

	return found;
}

void havok_shapes_notify_scenery_placements_dirty()
{
	match_assert(THIS_FILE, 275, game_in_editor());

	g_scenery_placements_dirty = true;
}

long havok_environment_shape_object_index_from_shape_key(unsigned int environment_shape_key)
{
	match_assert(THIS_FILE, 342, environment_shape_key!=HK_INVALID_SHAPE_KEY);

	long object_index = NONE;
	long index_value;
	long sub_index_value;
	long identifier_value;

	values_from_shape_key(&index_value, &sub_index_value, &identifier_value, environment_shape_key);

	if (identifier_value == c_environment_surface_shape::_identifier_key_physics_model || identifier_value == c_environment_surface_shape::_identifier_key_collision_model)
	{
		object_index = c_environment_surface_shape::get_object_array_index(index_value);
	}

	return object_index;
}

long havok_environment_surface_index_from_shape_key_index(unsigned int environment_shape_key)
{
	match_assert(THIS_FILE, 363, environment_shape_key!=HK_INVALID_SHAPE_KEY);

	long index_value;
	long sub_index_value;
	long identifier_value;

	values_from_shape_key(&index_value, &sub_index_value, &identifier_value, environment_shape_key);

	return identifier_value == c_environment_surface_shape::_identifier_key_surface ? index_value : NONE;
}

__declspec(noinline) long get_bsp_surface_count(collision_bsp const *bsp)
{
	match_assert(THIS_FILE, 377, bsp != NULL);

	long surface_count = bsp->surfaces.count;

	if (bsp->surfaces.count > 0)
	{
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, bsp->surfaces.count - 1, collision_surface);

		if (TEST_BIT(surface->flags, _collision_surface_invalid_bit))
		{
			surface_count--;
		}
	}

	return surface_count;
}

bool c_collision_surface_shape::is_structure_bsp_surface() const
{
	return m_structure_bsp_surface;
}

long c_collision_surface_shape::get_surface_index() const
{
	return m_surface_index;
}

c_global_material_type c_collision_surface_shape::get_global_material_type() const
{
	c_global_material_type global_material_type = k_global_material_type_default;

	if (m_model_definition_index != NONE)
	{
		s_model_definition const *model = model_definition_get(m_model_definition_index);
		s_model_material const *material = TAG_BLOCK_GET_ELEMENT(&model->materials, m_material_index, s_model_material);

		global_material_type = material->runtime_material_type;
	}
	else if (m_material_index != NONE)
	{
		structure_collision_material const *collision_material = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 675, global_structure_bsp_get())->collision_materials, m_material_index, structure_collision_material);

		global_material_type = collision_material->runtime_global_material_type;
	}

	return global_material_type;
}

byte c_collision_surface_shape::get_collision_surface_flags() const
{
	return m_collision_surface_flags;
}

long c_collision_surface_shape::get_vertex_count() const
{
	match_assert(THIS_FILE, 692, IN_RANGE(m_point_count, 0, MAXIMUM_VERTICES_PER_COLLISION_SURFACE));

	return m_point_count;
}

c_environment_surface_shape *c_environment_surface_shape::get_environement_surface_shape_singleton()
{
	return g_environment_surface_shape;
}

static __forceinline long scenario_scenery_object_count()
{
	long scenario_scenery_datum_element_size;
	tag_block *scenario_scenery_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), _object_type_scenery, &scenario_scenery_datum_element_size);

	match_assert(THIS_FILE, 1231, _tmpl_IN_RANGE<long>(scenario_scenery_datums->count, 0, static_cast<long>(NUMBEROF(g_havok_shape_globals->object_indexes_in_mopp))));

	return scenario_scenery_datums->count;
}

long c_environment_surface_shape::get_object_array_count()
{
	return scenario_scenery_object_count();
}

static __forceinline long scenario_scenery_object_index(long array_index)
{
	match_assert(THIS_FILE, 1239, _tmpl_IN_RANGE<long>(array_index, 0, static_cast<long>(NUMBEROF(g_havok_shape_globals->object_indexes_in_mopp))));

	return g_havok_shape_globals->object_indexes_in_mopp[array_index];
}

long c_environment_surface_shape::get_object_array_index(long array_index)
{
	return scenario_scenery_object_index(array_index);
}

void c_environment_surface_shape::set_object_array_index(long array_index, long object_index)
{
	match_assert(THIS_FILE, 1248, _tmpl_IN_RANGE<long>(array_index, 0, static_cast<long>(NUMBEROF(g_havok_shape_globals->object_indexes_in_mopp))));

	g_havok_shape_globals->object_indexes_in_mopp[array_index] = object_index;
}

void c_environment_surface_shape::notify_mopp_object_deleted(long object_index, long havok_mopp_index)
{
	set_object_array_index(havok_mopp_index, NONE);
}

void c_environment_surface_shape::notify_mopp_object_created(long object_index, long havok_mopp_index)
{
	set_object_array_index(havok_mopp_index, object_index);
}

void verify_mopp_objects_list()
{
	for (long array_index = 0; array_index < scenario_scenery_object_count(); array_index++)
	{
		long object_index = c_environment_surface_shape::get_object_array_index(array_index);

		if (object_index != NONE)
		{
			object_header_datum *object_header = object_header_get(object_index);

			match_assert(THIS_FILE, 293, TEST_BIT(_object_mask_scenery, object_header->type));
		}
	}

	struct scenario const *scenario = global_scenario_get();
	c_data_iterator<object_header_datum> object_header_iterator;
	c_static_flags<MAXIMUM_SCENERY_DATUMS_PER_SCENARIO> scenery_mopp_indexes_in_use_bit_vector;

	memset(&scenery_mopp_indexes_in_use_bit_vector, 0, sizeof(scenery_mopp_indexes_in_use_bit_vector));
	object_header_iterator.begin(object_header_data);

	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (TEST_BIT(_object_mask_scenery, object_header->type) && !TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
		{
			scenery_datum *scenery = scenery_get(object_index);
			if (scenery->object.scenario_datum_index != NONE)
			{
				s_scenario_scenery *scenario_scenery = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 316, scenario)->scenery, scenery->object.scenario_datum_index, s_scenario_scenery);
				long havok_mopp_index = scenario_scenery->scenery.havok_mopp_index - 1;

				if (havok_mopp_index != NONE && c_environment_surface_shape::get_object_array_index(havok_mopp_index) == NONE)
				{
					if (scenery_mopp_indexes_in_use_bit_vector.test(havok_mopp_index))
					{
						match_vassert(THIS_FILE, 327, false, csnzprintf(temporary, sizeof(temporary), "found at least two objects with the same havok_mopp_index {%d: %s}", object_index, object_describe(object_index)));
					}

					scenery_mopp_indexes_in_use_bit_vector.set(havok_mopp_index, true);
				}
			}
		}
	}
}

hkVector4 const *c_collision_surface_shape::get_vertex(long vertex_index) const
{
	match_assert(THIS_FILE, 700, _tmpl_IN_RANGE<long>(vertex_index, 0, get_vertex_count()-1));

	return reinterpret_cast<hkVector4 const *>(&m_points[vertex_index]);
}

// Game shape wrappers over the external collection slots. The BSP and
// model fields are read at 0x18 and 0x40 by both child accessors.
typedef unsigned int hkShapeKey;

class c_collision_geometry_shape : public hkShapeCollection
{
public:
	virtual void getAabb(hkTransform const &local_to_world, real tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;
	hkShape const *get_child_shape(hkShapeKey key, AllocBuffer &buffer, real_matrix4x3 const *transform, long user_data) const;

	byte unknown08[0x10];
	collision_bsp const *m_bsp;
	byte m_center[0x10];
	byte m_half_extent[0x10];
	long m_model_definition_index;
};

static_assert(offsetof(c_collision_geometry_shape, m_bsp) == 0x18);
static_assert(offsetof(c_collision_geometry_shape, m_model_definition_index) == 0x40);
static_assert(sizeof(c_collision_surface_shape) == 0xB0);

class c_environment_mopp_bv_tree_shape
{
public:
	static c_environment_mopp_bv_tree_shape *get_environment_mopp_bv_tree_shape_singleton();

private:
	static c_environment_mopp_bv_tree_shape *g_environment_mopp_bv_tree_shape;
};
c_environment_mopp_bv_tree_shape *c_environment_mopp_bv_tree_shape::g_environment_mopp_bv_tree_shape = NULL;

hkShapeType c_collision_surface_shape::getType() const
{
	return HK_SHAPE_COLLISION_SURFACE;
}

hkSphere const *c_collision_surface_shape::getCollisionSpheres(hkSphere *sphere_buffer) const
{
	match_unreachable(THIS_FILE, 504);

	return NULL;
}

void c_collision_surface_shape::getCollisionSpheresInfo(hkSphereRepShape::hkCollisionSpheresInfo &info) const
{
	match_unreachable(THIS_FILE, 523);
}

// Preserve all four 32-bit fields, including the encoded vertex ID.
static void copy_surface_vertex(s_collision_surface_vertex &out, s_collision_surface_vertex const &point)
{
	out.x = point.x;
	out.y = point.y;
	out.z = point.z;
	out.id = point.id;
}

void c_collision_surface_shape::getFirstVertex(hkVector4 &vertex) const
{
	match_vassert(THIS_FILE, 596, m_points[0].id == 0, "m_points[0].getInt24W()==0");

	copy_surface_vertex(reinterpret_cast<s_collision_surface_vertex &>(vertex), m_points[0]);
}

void c_collision_surface_shape::convertVertexIdsToVertices(unsigned short const *ids, int id_count, hkCdVertex *vertices_out) const
{
	for (long id_index = id_count - 1; id_index >= 0; id_index--)
	{
		long vertex_id = ids[id_index];

		match_assert(THIS_FILE, 639, IN_RANGE(vertex_id, 0, m_point_count-1));
		match_vassert(THIS_FILE, 640, m_points[vertex_id].id == vertex_id, "m_points[vertex_id].getInt24W()==vertex_id");
		copy_surface_vertex(reinterpret_cast<s_collision_surface_vertex *>(vertices_out)[id_index], m_points[vertex_id]);
	}
}

int c_environment_surface_shape::getNumChildShapes() const
{
	match_unreachable(THIS_FILE, 1517);

	return 0;
}

hkShapeKey c_environment_surface_shape::getFirstKey() const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;

	match_unreachable(THIS_FILE, 1561);

	return key;
}

int c_collision_geometry_shape::getNumChildShapes() const
{
	return get_bsp_surface_count(m_bsp);
}

hkShapeKey c_collision_geometry_shape::getFirstKey() const
{
	return getNumChildShapes() > 0 ? 0 : HK_INVALID_SHAPE_KEY;
}

hkShapeKey c_collision_geometry_shape::getNextKey(hkShapeKey old_key) const
{
	return old_key != HK_INVALID_SHAPE_KEY && old_key < getNumChildShapes() - 1 ? old_key + 1 : HK_INVALID_SHAPE_KEY;
}

hkShape const *c_collision_geometry_shape::getChildShape(hkShapeKey key, AllocBuffer &buffer) const
{
	static_assert(sizeof(c_collision_surface_shape) <= sizeof(buffer));

	return reinterpret_cast<hkShape const *>(new (buffer) c_collision_surface_shape(m_bsp, false, m_model_definition_index, key, NULL, 0));
}

hkShape const *c_collision_geometry_shape::get_child_shape(hkShapeKey key, AllocBuffer &buffer, real_matrix4x3 const *transform, long user_data) const
{
	static_assert(sizeof(c_collision_surface_shape) <= sizeof(buffer));

	return reinterpret_cast<hkShape const *>(new (buffer) c_collision_surface_shape(m_bsp, false, m_model_definition_index, key, transform, user_data));
}

c_environment_mopp_bv_tree_shape *c_environment_mopp_bv_tree_shape::get_environment_mopp_bv_tree_shape_singleton()
{
	match_assert(THIS_FILE, 813, g_environment_mopp_bv_tree_shape!=NULL);

	return g_environment_mopp_bv_tree_shape;
}

// External API declarations for the bounding-box queries.
class __declspec(align(16)) hkVector4
{
public:
	hkVector4();
	void setTransformedPos(hkTransform const &transform, hkVector4 const &point);
	real values[4];
};

class hkAabbUtil
{
public:
	static void calcAabb(hkTransform const &transform, hkVector4 const &half_extent, hkVector4 const &center, real tolerance, hkAabb &out);
	static void calcAabb(real const *vertices, int count, int stride, hkAabb &out);
};

void c_collision_surface_shape::getAabb(hkTransform const &local_to_world, real tolerance, hkAabb &out) const
{
	hkVector4 transformed_vertices[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];

	match_assert(THIS_FILE, 487, IN_RANGE(m_point_count, 0, MAXIMUM_VERTICES_PER_COLLISION_SURFACE));

	for (long point_index = 0; point_index < m_point_count; point_index++)
	{
		transformed_vertices[point_index].setTransformedPos(local_to_world, reinterpret_cast<hkVector4 const &>(m_points[point_index]));
	}

	hkAabbUtil::calcAabb(transformed_vertices[0].values, m_point_count, sizeof(hkVector4), out);
}

void c_collision_geometry_shape::getAabb(hkTransform const &local_to_world, real tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, *reinterpret_cast<hkVector4 const *>(m_half_extent), *reinterpret_cast<hkVector4 const *>(m_center), tolerance, out);
}

void c_environment_surface_shape::getAabb(hkTransform const &local_to_world, real tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, *reinterpret_cast<hkVector4 const *>(m_half_extent), *reinterpret_cast<hkVector4 const *>(m_center), tolerance, out);
}

enum
{
	k_scenery_region_index_bits = 5,
	k_scenery_permuration_index_bits = 8
};

inline long encode_scenery_shape_sub_index(long region_index, long permutation_index)
{
	match_assert(HAVOK_SHAPES_H, 274, (((1<<k_scenery_region_index_bits)-1)&region_index)==region_index);
	match_assert(HAVOK_SHAPES_H, 275, (((1<<k_scenery_permuration_index_bits)-1)&permutation_index)==permutation_index);

	return region_index | (permutation_index << k_scenery_region_index_bits);
}

inline void decode_scenery_shape_sub_index(long sub_index, long *region_index, long *permutation_index)
{
	match_assert(HAVOK_SHAPES_H, 285, region_index!=NULL);
	match_assert(HAVOK_SHAPES_H, 286, permutation_index!=NULL);

	*region_index = sub_index & ((1 << k_scenery_region_index_bits) - 1);
	*permutation_index = (sub_index >> k_scenery_region_index_bits) & ((1 << k_scenery_permuration_index_bits) - 1);
	match_assert(HAVOK_SHAPES_H, 291, encode_scenery_shape_sub_index(*region_index, *permutation_index)==sub_index);
}

inline long c_environment_surface_shape::get_next_valid_scenery_sub_index(long object_index, long sub_index)
{
	long next_sub_index = NONE;
	long region_index;
	long permutation_index;

	if (sub_index == NONE)
	{
		region_index = 0;
		permutation_index = NONE;
	}
	else
	{
		decode_scenery_shape_sub_index(sub_index, &region_index, &permutation_index);
	}

	if (scenery_has_physics_model(object_index))
	{
		s_physics_model_instance instance;
		bool result = false;

		result = physics_model_instance_new(&instance, object_index);

		match_assert(THIS_FILE, 1592, result);

		for (; next_sub_index == NONE && region_index < instance.model->runtime_regions.count; region_index++)
		{
			s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&instance.model->runtime_regions, region_index, s_model_region);

			if (region->physics_region_index != NONE)
			{
				for (permutation_index++; next_sub_index == NONE && permutation_index < region->permutations.count; permutation_index++)
				{
					s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

					if (permutation->physics_permutation_index != NONE)
					{
						s_physics_model_region const *physics_region = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->regions, region->physics_region_index, s_physics_model_region);
						s_physics_model_permutation const *physics_model_permutation = TAG_BLOCK_GET_ELEMENT(&physics_region->permutations, permutation->physics_permutation_index, s_physics_model_permutation);

						if (physics_model_permutation->rigid_body_indices.count > 0)
						{
							short rigid_body_index = *TAG_BLOCK_GET_ELEMENT(&physics_model_permutation->rigid_body_indices, 0, short);
							s_physics_model_rigid_body const *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

							if (rigid_body->rigid_body_size > _rigid_body_size_tiny)
							{
								next_sub_index = encode_scenery_shape_sub_index(region_index, permutation_index);
							}
						}
					}
				}
			}

			permutation_index = NONE;
		}
	}
	else
	{
		scenery_datum *scenery = scenery_get(object_index);
		object_definition const *scenery_definition = (object_definition const *)tag_get(SCENERY_DEFINITION_TAG, scenery->definition_index);
		s_model_definition const *model = model_definition_get(scenery_definition->object.model.index);

		for (; next_sub_index == NONE && region_index < model->runtime_regions.count; region_index++)
		{
			s_model_region const *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);

			if (region->collision_region_index != NONE)
			{
				for (permutation_index++; next_sub_index == NONE && permutation_index < region->permutations.count; permutation_index++)
				{
					s_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, s_model_permutation);

					if (permutation->collision_permutation_index != NONE)
					{
						next_sub_index = encode_scenery_shape_sub_index(region_index, permutation_index);
						break;
					}
				}
			}

			permutation_index = NONE;
		}
	}

	return next_sub_index;
}

inline long c_environment_surface_shape::get_shapes_in_mopp_count_for_scenery_index(long object_index)
{
	long shape_count = 0;

	if (scenery_is_fixed_rigid_body(object_index))
	{
		scenery_datum *scenery = scenery_get(object_index);
		object_definition const *scenery_definition = (object_definition const *)tag_get(SCENERY_DEFINITION_TAG, scenery->definition_index);
		s_model_definition const *model = model_definition_get(scenery_definition->object.model.index);

		if (model->runtime_regions.count > 0)
		{
			for (long sub_index = get_next_valid_scenery_sub_index(object_index, NONE); sub_index != NONE; sub_index = get_next_valid_scenery_sub_index(object_index, sub_index))
			{
				shape_count++;
			}
		}
	}

	return shape_count;
}

long c_environment_surface_shape::get_next_valid_scenery_index(long index)
{
	index++;

	match_assert(THIS_FILE, 1769, index>=0);

	if (index < get_object_array_count())
	{
		while ((get_object_array_index(index) == NONE || get_shapes_in_mopp_count_for_scenery_index(get_object_array_index(index)) == 0 || object_header_get(get_object_array_index(index))->cluster_index == NONE) &&
			index + 1 < scenario_scenery_object_count())
		{
			index++;
		}
	}

	if (index >= scenario_scenery_object_count() || scenario_scenery_object_index(index) == NONE || get_shapes_in_mopp_count_for_scenery_index(get_object_array_index(index)) == 0 || object_header_get(get_object_array_index(index))->cluster_index == NONE)
	{
		index = NONE;
	}

	return index;
}

hkShapeKey c_environment_surface_shape::getNextKey(hkShapeKey old_key) const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;
	long surface_count = get_bsp_surface_count(global_collision_bsp_get());
	long index_key;
	long sub_index_key;
	long identifier_key;
	bool found = false;

	values_from_shape_key(&index_key, &sub_index_key, &identifier_key, old_key);

	if (identifier_key == _identifier_key_surface)
	{
		match_assert(THIS_FILE, 1672, index_key<surface_count);

		if (index_key < surface_count - 1)
		{
			key = shape_key_from_values(index_key + 1, 0, _identifier_key_surface);
			match_assert(THIS_FILE, 1677, key!=HK_INVALID_SHAPE_KEY);
			found = true;
		}

		if (!found)
		{
			identifier_key++;
			index_key = NONE;
			sub_index_key = NONE;
		}
	}

	if (identifier_key == _identifier_key_poop)
	{
		match_assert(THIS_FILE, 1691, index_key<global_structure_bsp_get()->instanced_geometry_instances.count);

		if (global_structure_bsp_get()->instanced_geometry_instances.count > 0)
		{
			while (index_key < global_structure_bsp_get()->instanced_geometry_instances.count - 1)
			{
				structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_key + 1, structure_instanced_geometry_instance);
				structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
				match_assert(THIS_FILE, 1699, instanced_geometry_definition);

				if (instanced_geometry_definition->bsp.surfaces.count > 0)
				{
					key = shape_key_from_values(index_key + 1, 0, _identifier_key_poop);
					match_assert(THIS_FILE, 1704, key!=HK_INVALID_SHAPE_KEY);
					found = true;
					break;
				}

				index_key++;
			}
		}

		if (!found)
		{
			identifier_key++;
			index_key = NONE;
			sub_index_key = NONE;
		}
	}

	if (!found)
	{
		match_assert(THIS_FILE, 1724, index_key < get_object_array_count());

		bool found_sub_index = false;

		if (index_key != NONE && scenario_scenery_object_index(index_key) != NONE)
		{
			long object_index = get_object_array_index(index_key);

			sub_index_key = get_next_valid_scenery_sub_index(object_index, sub_index_key);
			if (sub_index_key != NONE)
			{
				key = shape_key_from_values(index_key, sub_index_key, scenery_has_physics_model(object_index) ? _identifier_key_physics_model : _identifier_key_collision_model);
				match_assert(THIS_FILE, 1738, key != HK_INVALID_SHAPE_KEY);
				found_sub_index = true;
			}
		}

		if (!found_sub_index)
		{
			long next_index_key = get_next_valid_scenery_index(index_key);

			if (next_index_key != NONE)
			{
				long object_index = get_object_array_index(next_index_key);

				sub_index_key = get_next_valid_scenery_sub_index(object_index, NONE);
				match_assert(THIS_FILE, 1753, sub_index_key!=NONE);

				key = shape_key_from_values(next_index_key, sub_index_key, scenery_has_physics_model(object_index) ? _identifier_key_physics_model : _identifier_key_collision_model);
				match_assert(THIS_FILE, 1756, key != HK_INVALID_SHAPE_KEY);
			}
		}
	}

	return key;
}

bool c_environment_surface_shape::is_key_alive(hkShapeKey key) const
{
	long index_key;
	long sub_index_key;
	long identifier_key;
	bool alive = true;

	values_from_shape_key(&index_key, &sub_index_key, &identifier_key, key);

	switch (identifier_key)
	{
	case _identifier_key_virtual_poop_surface:
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();
		structure_instanced_geometry_instance const *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, index_key, structure_instanced_geometry_instance);
		match_assert(THIS_FILE, 1271, instanced_geometry_instance);
		structure_instanced_geometry_definition const *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.surfaces, sub_index_key, collision_surface);

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit))
		{
			if (!breakable_surface_extant(index_key, surface->breakable_surface_index))
			{
				alive = false;
			}
		}
	}
	break;
	case _identifier_key_poop:
		break;
	case _identifier_key_surface:
	{
		collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, index_key, collision_surface);
		match_assert(THIS_FILE, 1296, surface);

		if (TEST_BIT(surface->flags, _collision_surface_breakable_bit))
		{
			if (!breakable_surface_extant(NONE, surface->breakable_surface_index))
			{
				alive = false;
			}
		}
	}
	break;
	case _identifier_key_physics_model:
	case _identifier_key_collision_model:
	{
		long object_index = get_object_array_index(index_key);

#ifdef DEBUG
		match_assert(THIS_FILE, 1310, !g_scenery_placements_dirty||game_in_editor());

		if (g_scenery_placements_dirty)
		{
			alive = false;
			break;
		}
#endif

		if (object_index == NONE || TEST_BIT(object_header_get(object_index)->flags, _object_header_being_deleted_bit))
		{
			alive = false;
		}
		else
		{
			long region_count;
			char *region_permutation_indices;
			long region_index;
			long permutation_index;

			match_assert(THIS_FILE, 1331, index_key==scenery_get_mopp_index(object_index));

			decode_scenery_shape_sub_index(sub_index_key, &region_index, &permutation_index);
			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			match_assert(THIS_FILE, 1342, IN_RANGE(region_index, 0, region_count-1));

			if (region_permutation_indices[region_index] != permutation_index)
			{
				alive = false;
			}
		}
	}
	break;
	default:
		match_unreachable(THIS_FILE, 1354);
		break;
	}

	return alive;
}
