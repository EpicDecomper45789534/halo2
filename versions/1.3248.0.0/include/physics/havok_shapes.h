#pragma once
#include "cseries/cseries.h"
#include "game/materials.h"

/* A shape key has the index in its low bits, then the sub index, then the identifier. */
enum
{
	k_shape_key_index_bits = 16,
	k_shape_key_sub_index_bits = 13,
	k_shape_key_identifier_bits = 3
};

#define HAVOK_SHAPES_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_shapes.h"

class hkVector4;
class hkTransform;
class hkAabb;
class hkCdVertex;
class hkSphere;
class hkSphereRepShape
{
public:
	struct hkCollisionSpheresInfo;
};
enum hkShapeType;
struct collision_bsp;
struct real_matrix4x3;

struct s_collision_surface_vertex
{
	dword x, y, z, id;
};
static_assert(sizeof(s_collision_surface_vertex) == 0x10);

class __declspec(align(16)) c_collision_surface_shape
{
public:
	void *operator new(size_t, void *buffer) noexcept { return buffer; }
	void operator delete(void *, void *) noexcept {}
	c_collision_surface_shape(collision_bsp const *bsp, bool structure_bsp_surface, long model_definition_index, long surface_index, real_matrix4x3 const *transform, long user_data);

	// Partial list of the game-defined virtual functions.
	virtual hkShapeType getType() const;
	virtual void getAabb(hkTransform const &local_to_world, real tolerance, hkAabb &out) const;
	virtual void getCollisionSpheresInfo(hkSphereRepShape::hkCollisionSpheresInfo &info) const;
	virtual hkSphere const *getCollisionSpheres(hkSphere *sphere_buffer) const;
	virtual void convertVertexIdsToVertices(unsigned short const *ids, int id_count, hkCdVertex *vertices_out) const;
	virtual void getFirstVertex(hkVector4 &vertex) const;

	bool is_structure_bsp_surface() const;
	long get_surface_index() const;
	c_global_material_type get_global_material_type() const;
	byte get_collision_surface_flags() const;
	long get_vertex_count() const;
	hkVector4 const *get_vertex(long vertex_index) const;

private:
	byte unknown08[0x20 - 8];
	long m_surface_index;
	long m_point_count;
	short m_material_index;
	byte m_collision_surface_flags;
	bool m_structure_bsp_surface;
	long m_model_definition_index;
	s_collision_surface_vertex m_points[8];
};

class c_environment_surface_shape
{
public:
	enum e_identifier_key
	{
		_identified_key_first = 1,
		_identifier_key_surface = _identified_key_first,
		_identifier_key_poop,
		_identifier_key_physics_model,
		_identifier_key_collision_model,
		_identifier_key_virtual_poop_surface,
		_identified_key_last = _identifier_key_virtual_poop_surface
	};

	virtual void getAabb(hkTransform const &local_to_world, real tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;
	virtual unsigned int getFirstKey() const;
	virtual unsigned int getNextKey(unsigned int old_key) const;
	bool is_key_alive(unsigned int key) const;
	static c_environment_surface_shape *get_environement_surface_shape_singleton();
	static long get_object_array_count();
	static long get_object_array_index(long array_index);
	__declspec(noinline) static void set_object_array_index(long array_index, long object_index);
	static void notify_mopp_object_deleted(long object_index, long havok_mopp_index);
	static void notify_mopp_object_created(long object_index, long havok_mopp_index);

private:
	static long get_next_valid_scenery_sub_index(long object_index, long sub_index);
	__declspec(noinline) static long get_next_valid_scenery_index(long index);
	static long get_shapes_in_mopp_count_for_scenery_index(long object_index);

	static c_environment_surface_shape *g_environment_surface_shape;
	byte unknown08[0x18];
	byte m_center[0x10];
	byte m_half_extent[0x10];
};

void havok_shapes_initialize();
void havok_shapes_dispose();
void havok_shapes_initialize_for_new_map();
void havok_shapes_dispose_from_old_map();

bool object_is_in_mopp_objects_list(long object_index);

inline unsigned int shape_key_from_values(long index_value, long sub_index_value, long identifier_value);
inline void values_from_shape_key(long *index_value, long *sub_index_value, long *identifier_value, unsigned int key)
{
	match_assert(HAVOK_SHAPES_H, 248, (index_value!=NULL) && (identifier_value!=NULL));

	*index_value = key & ((1 << k_shape_key_index_bits) - 1);
	*sub_index_value = (key >> k_shape_key_index_bits) & ((1 << k_shape_key_sub_index_bits) - 1);
	*identifier_value = (key >> (k_shape_key_index_bits + k_shape_key_sub_index_bits)) & ((1 << k_shape_key_identifier_bits) - 1);

#ifdef DEBUG
	{
		static bool recursion_lock = false;
		if (!recursion_lock)
		{
			recursion_lock = true;
			match_assert(HAVOK_SHAPES_H, 261, shape_key_from_values(*index_value, *sub_index_value, *identifier_value)==key);
			recursion_lock = false;
		}
	}
#endif
}

inline unsigned int shape_key_from_values(long index_value, long sub_index_value, long identifier_value)
{
	match_assert(HAVOK_SHAPES_H, 218, IN_RANGE(identifier_value, c_environment_surface_shape::_identified_key_first, c_environment_surface_shape::_identified_key_last));
	match_assert(HAVOK_SHAPES_H, 220, index_value>=0);
	match_assert(HAVOK_SHAPES_H, 221, sub_index_value>=0);
	match_assert(HAVOK_SHAPES_H, 222, identifier_value>=0);

	unsigned int shape_key = index_value | (sub_index_value << k_shape_key_index_bits) | (identifier_value << (k_shape_key_index_bits + k_shape_key_sub_index_bits));

	{
		long index_value_test;
		long sub_index_value_test;
		long identifier_value_test;

		values_from_shape_key(&index_value_test, &sub_index_value_test, &identifier_value_test, shape_key);
		match_assert(HAVOK_SHAPES_H, 233, index_value_test==index_value);
		match_assert(HAVOK_SHAPES_H, 234, sub_index_value_test==sub_index_value);
		match_assert(HAVOK_SHAPES_H, 235, identifier_value_test==identifier_value);
	}

	return shape_key;
}
