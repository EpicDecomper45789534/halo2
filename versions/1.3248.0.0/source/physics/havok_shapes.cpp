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

enum
{
	k_scenery_region_index_bits = 5,
	k_scenery_permuration_index_bits = 8
};

static unsigned int const HK_INVALID_SHAPE_KEY = 0xFFFFFFFF;

typedef unsigned int hkShapeKey;
typedef float hkReal;

class hkVector4
{
public:
	void set(hkReal x, hkReal y, hkReal z, hkReal w)
	{
		m_quad[0] = x;
		m_quad[1] = y;
		m_quad[2] = z;
		m_quad[3] = w;
	}

	__declspec(align(16)) hkReal m_quad[4];
};

class hkTransform;
class hkAabb;
class hkSphere;
class hkMoppCode;
class hkShape;

template<typename T>
class hkArray
{
public:
	T *m_data;
	int m_size;
	int m_capacityAndFlags;
};

namespace hkAabbUtil
{
	void calcAabb(hkTransform const &local_to_world, hkVector4 const &half_extents, hkVector4 const &center, hkReal tolerance, hkAabb &out);
}

class hkArrayMemory;
extern hkArrayMemory *g_visibility_query_memory;
class hkArrayMemory
{
public:
	virtual void slot00();
	virtual void slot08();
	virtual void slot10();
	virtual void slot18();
	virtual void slot20();
	virtual void deallocateChunk(void *p, int nbytes, int memClass);
};

class hkBaseObject
{
public:
	virtual ~hkBaseObject()
	{
	}
};

class hkReferencedObject : public hkBaseObject
{
public:
	void setName(char const *name);

	virtual ~hkReferencedObject();

	void addReference() const
	{
		m_referenceCount++;
	}

	short getReferenceCount() const
	{
		return m_referenceCount;
	}

	void removeReference() const;

	static void operator delete(void *p)
	{
		hkReferencedObject *obj = static_cast<hkReferencedObject *>(p);
		g_visibility_query_memory->deallocateChunk(obj, obj->m_memSizeAndFlags, 0x22);
	}

	word m_memSizeAndFlags;
	mutable short m_referenceCount;
};

inline hkReferencedObject::~hkReferencedObject()
{
	if (m_memSizeAndFlags & 0x8000)
	{
		m_memSizeAndFlags &= 0x7FFF;
		setName(NULL);
	}
}

bool halo_managed_memory_address(hkReferencedObject const *object);
void update_physics_referenced_object_to_minimum_reference_count(hkReferencedObject const *object);

inline void hkReferencedObject::removeReference() const
{
	if (--m_referenceCount == 0)
	{
		if (halo_managed_memory_address(this))
		{
			m_referenceCount = 1;
		}
		else
		{
			delete const_cast<hkReferencedObject *>(this);
		}
	}
}

class hkShape : public hkReferencedObject
{
public:
	virtual void unknown_slot_08() const;
	virtual void unknown_slot_10() const;
	virtual void unknown_slot_18() const;
	virtual void unknown_slot_20() const;
	virtual int getType() const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;

	unsigned int m_userData;
};

class hkShapeCollection : public hkShape
{
public:
	typedef byte AllocBuffer[256];

	hkShapeCollection()
	{
		m_referenceCount = 1;
		m_userData = 0;
	}

	hkShapeCollection(bool finish_loaded_object)
	{
		m_referenceCount = 1;
		m_userData = 0;
	}

	virtual void unknown_slot_38() const;
	virtual void unknown_slot_40() const;
	virtual void unknown_slot_48() const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;
};

class hkMoppBvTreeShape : public hkShape
{
public:
	hkMoppBvTreeShape(hkShapeCollection const *collection, hkMoppCode const *code);
	virtual ~hkMoppBvTreeShape();

	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits) const;
	virtual void queryObb(hkTransform const &bounding_volume_to_world, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeKey> &hits) const;
	virtual void queryAabb(hkAabb const &aabb, hkArray<hkShapeKey> &hits) const;

	byte m_mopp_padding[0x10];
};

class c_collision_geometry_shape : public hkShapeCollection
{
public:
	c_collision_geometry_shape(collision_bsp const *bsp, long model_definition_index);
	c_collision_geometry_shape(bool finish_loaded_object, collision_bsp const *bsp);

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;
	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	collision_bsp const *m_bsp;
	__declspec(align(16)) hkVector4 m_center;
	__declspec(align(16)) hkVector4 m_half_extent;
	long m_model_definition_index;
};
static_assert(offsetof(c_collision_geometry_shape, m_bsp) == 0x18);
static_assert(offsetof(c_collision_geometry_shape, m_center) == 0x20);
static_assert(offsetof(c_collision_geometry_shape, m_half_extent) == 0x30);
static_assert(offsetof(c_collision_geometry_shape, m_model_definition_index) == 0x40);
static_assert(sizeof(c_collision_geometry_shape) == 0x50);

class c_environment_mopp_bv_tree_shape : public hkMoppBvTreeShape
{
public:
	c_environment_mopp_bv_tree_shape(c_environment_surface_shape const *environment_surface_shape, hkMoppCode const *code);
	virtual ~c_environment_mopp_bv_tree_shape();

	static c_environment_mopp_bv_tree_shape *get_environment_mopp_bv_tree_shape_singleton();

	void query_sphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits, bool stitch_virtual_poop_surfaces, bool filter) const;
	virtual void querySphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits) const;
	virtual void queryObb(hkTransform const &bounding_volume_to_world, hkVector4 const &extent, hkReal tolerance, hkArray<hkShapeKey> &hits) const;
	virtual void queryAabb(hkAabb const &aabb, hkArray<hkShapeKey> &hits) const;

	static void check_layout();

private:
	c_environment_surface_shape const *m_environment_surface_shape;
	static c_environment_mopp_bv_tree_shape *g_environment_mopp_bv_tree_shape;
};
inline void c_environment_mopp_bv_tree_shape::check_layout()
{
	static_assert(offsetof(c_environment_mopp_bv_tree_shape, m_environment_surface_shape) == 0x28);
	static_assert(sizeof(c_environment_mopp_bv_tree_shape) == 0x30);
}

struct s_havok_shape_globals
{
	long object_indexes_in_mopp[MAXIMUM_SCENERY_DATUMS_PER_SCENARIO];
};

s_havok_shape_globals *g_havok_shape_globals = NULL;
c_environment_surface_shape *c_environment_surface_shape::g_environment_surface_shape = NULL;
c_environment_mopp_bv_tree_shape *c_environment_mopp_bv_tree_shape::g_environment_mopp_bv_tree_shape = NULL;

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

bool object_is_in_mopp_objects_list(long object_index)
{
	bool found = false;

	for (long array_index = 0; array_index < c_environment_surface_shape::get_object_array_count(); array_index++)
	{
		long mopp_object_index = c_environment_surface_shape::get_object_array_index(array_index);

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

__declspec(noinline) long get_bsp_surface_count(collision_bsp const *bsp);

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

long c_environment_surface_shape::get_object_array_index(long array_index)
{
	match_assert(THIS_FILE, 1239, _tmpl_IN_RANGE<long>(array_index, 0, static_cast<long>(NUMBEROF(g_havok_shape_globals->object_indexes_in_mopp))));

	return g_havok_shape_globals->object_indexes_in_mopp[array_index];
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

long encode_scenery_shape_sub_index(long region_index, long permutation_index)
{
	match_assert(HAVOK_SHAPES_H, 274, (((1<<k_scenery_region_index_bits)-1)&region_index)==region_index);
	match_assert(HAVOK_SHAPES_H, 275, (((1<<k_scenery_permuration_index_bits)-1)&permutation_index)==permutation_index);

	return (permutation_index << k_scenery_region_index_bits) | region_index;
}

c_collision_geometry_shape::c_collision_geometry_shape(collision_bsp const *bsp, long model_definition_index) :
	hkShapeCollection(),
	m_bsp(bsp),
	m_model_definition_index(model_definition_index)
{
	update_physics_referenced_object_to_minimum_reference_count(this);

	real_rectangle3d b = *global_null_rectangle3d;

	for (long vertex_index = 0; vertex_index < m_bsp->vertices.count; vertex_index++)
	{
		real_rectangle3d_enclose_point(&b, &TAG_BLOCK_GET_ELEMENT(&m_bsp->vertices, vertex_index, collision_vertex)->point);
	}

	m_center.set((b.x0 + b.x1) * 0.5f, (b.y0 + b.y1) * 0.5f, (b.z0 + b.z1) * 0.5f, 0.0f);
	m_half_extent.set((b.x1 - b.x0) * 0.5f, (b.y1 - b.y0) * 0.5f, (b.z1 - b.z0) * 0.5f, 0.0f);
}

c_collision_geometry_shape::c_collision_geometry_shape(bool finish_loaded_object, collision_bsp const *bsp) :
	hkShapeCollection(finish_loaded_object),
	m_bsp(bsp)
{
	update_physics_referenced_object_to_minimum_reference_count(this);
}

void c_collision_geometry_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	hkAabbUtil::calcAabb(local_to_world, m_half_extent, m_center, tolerance, out);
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

c_environment_mopp_bv_tree_shape::c_environment_mopp_bv_tree_shape(c_environment_surface_shape const *environment_surface_shape, hkMoppCode const *code) :
	hkMoppBvTreeShape(reinterpret_cast<hkShapeCollection const *>(environment_surface_shape), code),
	m_environment_surface_shape(environment_surface_shape)
{
	reinterpret_cast<hkReferencedObject const *>(m_environment_surface_shape)->addReference();

	match_assert(THIS_FILE, 791, g_environment_mopp_bv_tree_shape==NULL);
	g_environment_mopp_bv_tree_shape = this;
}

c_environment_mopp_bv_tree_shape::~c_environment_mopp_bv_tree_shape()
{
	match_assert(THIS_FILE, 799, m_environment_surface_shape!=NULL);
	match_display_assert(THIS_FILE, 800, reinterpret_cast<hkReferencedObject const *>(m_environment_surface_shape)->getReferenceCount()>1, "m_environment_surface_shape->getReferenceCount()>1", true);

	reinterpret_cast<hkReferencedObject const *>(m_environment_surface_shape)->removeReference();
	m_environment_surface_shape = NULL;

	match_assert(THIS_FILE, 805, g_environment_mopp_bv_tree_shape==this);
	g_environment_mopp_bv_tree_shape = NULL;
}

c_environment_mopp_bv_tree_shape *c_environment_mopp_bv_tree_shape::get_environment_mopp_bv_tree_shape_singleton()
{
	match_assert(THIS_FILE, 813, g_environment_mopp_bv_tree_shape!=NULL);

	return g_environment_mopp_bv_tree_shape;
}

void c_environment_mopp_bv_tree_shape::querySphere(hkSphere const &sphere, hkArray<hkShapeKey> &hits) const
{
	query_sphere(sphere, hits, true, true);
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
