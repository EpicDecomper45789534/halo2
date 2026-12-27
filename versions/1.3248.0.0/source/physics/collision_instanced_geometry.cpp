#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_utilities.h"
#include "structures/structures.h"
#include "havok_shape_layout.h"
#include "havok_entity_layout.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\collision_instanced_geometry.cpp"

// Partial declarations of the input, output and body fields used by
// the Halo instance callbacks. Unused external vtable slots are omitted.
class hkAabb;
struct hkShapeRayCastInput;
typedef unsigned int hkShapeKey;
typedef real hkReal;
static hkShapeKey const HK_INVALID_SHAPE_KEY = NONE;
static hkShapeType const HK_SHAPE_ALL = static_cast<hkShapeType>(NONE);

struct hkShapeRayCastOutput
{
	real normal_i, normal_j, normal_k, normal_w;
	long unknown10;
	real hit_fraction;
	void *unknown18; // Opaque final slot. Its type is provisional.
};

class hkRayHitCollector
{
public:
	virtual void addRayHit(hkCdBody const &body, hkShapeRayCastOutput const &output) = 0;

protected:
	real m_earlyOutHitFraction;
	long unknown0C;
};

class c_cluster_instanced_geometry_shape
{
public:
	virtual int getNumChildShapes() const;
	virtual hkShapeKey getFirstKey() const;
	virtual hkShapeKey getNextKey(hkShapeKey old_key) const;

protected:
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;
};

class c_instanced_geometry_shape
{
public:
	virtual hkReal getMaximumProjection(hkVector4 const &direction) const;
	virtual void castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const;

protected:
	virtual hkShapeType getType() const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;

	byte unknown08[0x10];
	structure_bsp const *m_structure_bsp;
	long m_instance_index;
};

class c_instanced_geometry_ray_hit_collector :
	public hkRayHitCollector
{
public:
	unsigned long m_flags;
	unsigned long m_bsp_flags;
	real_point3d const *m_point;
	real_vector3d const *m_vector;
	bool m_hit;
	collision_result *m_collision;

protected:
	virtual void addRayHit(hkCdBody const &body, hkShapeRayCastOutput const &output);
};

hkBool c_cluster_instanced_geometry_shape::castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const
{
	match_unreachable(THIS_FILE, 73);
	hkBool result;
	result.value = false;
	return result;
}

void c_cluster_instanced_geometry_shape::castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const
{
	match_unreachable(THIS_FILE, 74);
}

void c_cluster_instanced_geometry_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	match_unreachable(THIS_FILE, 75);
}

hkReal c_cluster_instanced_geometry_shape::getMaximumProjection(hkVector4 const &direction) const
{
	match_unreachable(THIS_FILE, 76);
	return -k_real_max;
}

hkShapeType c_instanced_geometry_shape::getType() const
{
	match_unreachable(THIS_FILE, 93);
	return HK_SHAPE_ALL;
}

void c_instanced_geometry_shape::getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const
{
	match_unreachable(THIS_FILE, 94);
}

hkBool c_instanced_geometry_shape::castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const
{
	match_unreachable(THIS_FILE, 95);
	hkBool result;
	result.value = false;
	return result;
}

int c_cluster_instanced_geometry_shape::getNumChildShapes() const
{
	int child_shape_count = 0;

	match_unreachable(THIS_FILE, 386);

	return child_shape_count;
}

hkShapeKey c_cluster_instanced_geometry_shape::getFirstKey() const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;

	match_unreachable(THIS_FILE, 408);

	return key;
}

hkShapeKey c_cluster_instanced_geometry_shape::getNextKey(hkShapeKey old_key) const
{
	hkShapeKey key = HK_INVALID_SHAPE_KEY;

	match_unreachable(THIS_FILE, 441);

	return key;
}

hkReal c_instanced_geometry_shape::getMaximumProjection(hkVector4 const &direction) const
{
	real projection = -k_real_max;

	match_unreachable(THIS_FILE, 483);

	return projection;
}

void c_instanced_geometry_shape::castRayWithCollector(hkShapeRayCastInput const &input, hkCdBody const &body, hkRayHitCollector &collector) const
{
	hkShapeRayCastOutput output;
	output.hit_fraction = 1.0f;

	match_vassert(THIS_FILE, 496, body.shape_key == m_instance_index, "instance_index_from_key(body.getShapeKey())==m_instance_index");

	collector.addRayHit(body, output);
}

void c_instanced_geometry_ray_hit_collector::addRayHit(hkCdBody const &body, hkShapeRayCastOutput const &output)
{
	long instance_index = body.shape_key;

	if (structure_instanced_geometry_mark(instance_index))
	{
		collision_log_begin_function(_collision_function_vector_bounds_instance);

		if (instanced_geometry_test_vector_internal(instance_index, m_flags, m_bsp_flags, m_point, m_vector, m_collision))
		{
			if (TEST_BIT(m_flags, _collision_test_allow_early_out_bit))
			{
				m_earlyOutHitFraction = 0.0f;
			}
			else
			{
				m_earlyOutHitFraction = MIN(m_earlyOutHitFraction, m_collision->t);
			}
			m_hit = true;
		}

		collision_log_end_function(_collision_function_vector_bounds_instance);
	}
}
