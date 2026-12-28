#pragma once

#include "physics/havok_array.h"
#include <math.h>

// Partial MCC declarations for the entity property array and the external
// entry points used by these Halo wrappers. Each property has a 16-byte stride.
union s_entity_property_value
{
	long asInt;
	void *asPtr;
};

struct s_entity_property
{
	long key;
	s_entity_property_value value;
};

class hkBool
{
public:
	hkBool() {}
	hkBool(bool boolean) : value(boolean) {}
	operator bool() const { return value != 0; }

	byte value;
};

struct s_removed_property
{
	s_removed_property();
	s_entity_property_value value;
};

// The motion types that slot 6 of the motion returns.
enum hkMotionType
{
	MOTION_INVALID = 0,
	MOTION_DYNAMIC,
	MOTION_SPHERE_INERTIA,
	MOTION_STABILIZED_SPHERE_INERTIA,
	MOTION_BOX_INERTIA,
	MOTION_STABILIZED_BOX_INERTIA,
	MOTION_KEYFRAMED,
	MOTION_FIXED
};

// Only the fields accessed by the game wrappers are known here.
class hkVector4;
class hkTransform;
class hkMatrix3;
class hkTransform;
struct s_motion_velocity_layout
{
	// Slot 6 returns the motion type for is_keyframed and should_backstep.
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual void unknown_slot_28() = 0;
	virtual long get_motion_type() const = 0;

	virtual void unknown_slot_38() = 0;
	virtual void unknown_slot_40() = 0;
	virtual void get_inertia_local(hkMatrix3 &inertia) const = 0;
	virtual void unknown_slot_50() = 0;
	virtual void unknown_slot_58() = 0;
	virtual void set_inverse_inertia_local(hkMatrix3 const &inverse_inertia) = 0;
	virtual void get_inverse_inertia_local(hkMatrix3 &inertia) const = 0;
	virtual void unknown_slot_70() = 0;
	virtual void unknown_slot_78() = 0;
	virtual void unknown_slot_80() = 0;
	virtual void unknown_slot_88() = 0;
	virtual void unknown_slot_90() = 0;
	virtual void unknown_slot_98() = 0;
	virtual void set_linear_velocity(hkVector4 const &velocity) = 0;
	virtual void set_angular_velocity(hkVector4 const &velocity) = 0;
	virtual void get_point_velocity(hkVector4 const &point, hkVector4 &result) const = 0;

	byte unknown08[0x3C - 8];
	real inverse_mass;
	byte unknown40[0x10];
	byte linear_velocity[0x10];
	byte angular_velocity[0x10];
	byte unknown70[0x10];
	byte center_of_mass[0x10];
	byte transform[0x30];
	byte position[0x10];
};

static_assert(offsetof(s_motion_velocity_layout, inverse_mass) == 0x3C);
static_assert(offsetof(s_motion_velocity_layout, linear_velocity) == 0x50);
static_assert(offsetof(s_motion_velocity_layout, angular_velocity) == 0x60);

class c_world_entity_listener;
class hkShape;
class hkPhantom;
class hkConstraint;
class hkSimulationIsland;
class hkCollidable;
class hkWorld;
class hkWorldDeletionListener;
class hkWorldPairwiseBackstepFilter;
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
	hkReferencedObject()
	{
		reference_count = 1;
	}

	void setName(char const *name);

	virtual ~hkReferencedObject()
	{
		if (memory_size_and_flags & 0x8000)
		{
			memory_size_and_flags &= 0x7FFF;
			setName(NULL);
		}
	}

	short getReferenceCount() const
	{
		return reference_count;
	}

	void addReference() const
	{
		reference_count++;
	}

	void removeReference() const;

	word memory_size_and_flags;
	mutable short reference_count;
};

// Referenced objects remember the size of their allocation.
#define HAVOK_REFERENCED_OBJECT_ALLOCATOR(memory_class) \
	static void *operator new(size_t size) \
	{ \
		hkReferencedObject *object = static_cast<hkReferencedObject *>(g_visibility_query_memory->chunkAllocate(static_cast<long>(size), memory_class)); \
		object->memory_size_and_flags = static_cast<word>(size); \
		return object; \
	} \
	static void operator delete(void *object) \
	{ \
		g_visibility_query_memory->chunkFree(object, static_cast<hkReferencedObject *>(object)->memory_size_and_flags, memory_class); \
	}

bool halo_managed_memory_address(hkReferencedObject const *object);

inline void hkReferencedObject::removeReference() const
{
	if (--reference_count == 0)
	{
		if (halo_managed_memory_address(this))
		{
			reference_count = 1;
		}
		else
		{
			delete const_cast<hkReferencedObject *>(this);
		}
	}
}

enum
{
	k_havok_memory_class_listener = 0x10
};

// The base of the classes without a name: only the size of the allocation and the count.
class hkCountedObject : public hkBaseObject
{
public:
	HAVOK_REFERENCED_OBJECT_ALLOCATOR(k_havok_memory_class_listener)

	hkCountedObject()
	{
		reference_count = 1;
	}

	short getReferenceCount() const
	{
		return reference_count;
	}

	void addReference() const
	{
		reference_count++;
	}

	void removeReference() const;

	word memory_size_and_flags;
	mutable short reference_count;
};

inline void hkCountedObject::removeReference() const
{
	if (--reference_count == 0)
	{
		if (halo_managed_memory_address(reinterpret_cast<hkReferencedObject const *>(this)))
		{
			reference_count = 1;
		}
		else
		{
			delete const_cast<hkCountedObject *>(this);
		}
	}
}

enum
{
	k_havok_memory_class_entity = 0x28,
	k_havok_memory_class_phantom = 0x2C
};

/* The header of an allocated object has its size, for the release of the memory. */
inline void *havok_allocate_referenced_object(size_t size, long memory_class)
{
	hkReferencedObject *object = (hkReferencedObject *)g_visibility_query_memory->chunkAllocate((long)size, memory_class);
	object->memory_size_and_flags = (word)size;
	return object;
}

inline void havok_free_referenced_object(void *object, long memory_class)
{
	g_visibility_query_memory->chunkFree(object, ((hkReferencedObject *)object)->memory_size_and_flags, memory_class);
}

class hkEntity : public hkReferencedObject
{
public:
	byte unknown10[8];
	hkShape const *shape;
	byte unknown20[0x58 - 0x20];
	s_entity_property *properties;
	long property_count;
	byte opaque_after_count[4];
	s_motion_velocity_layout *motion;
	byte fixed;
	byte opaque_after_fixed[7];
	hkSimulationIsland *simulation_island;

	s_removed_property removeProperty(long key);
	void addProperty(long key, s_entity_property_value value);
	hkBool isActive() const;
	void activate();
	void forceDeactivate();
	void addCollisionListener(c_world_entity_listener *listener);
	void removeCollisionListener(c_world_entity_listener *listener);
};

class hkMaterial
{
public:
	enum ResponseType
	{
		RESPONSE_INVALID = 0,
		RESPONSE_SIMPLE_CONTACT
	};

	ResponseType getResponseType() const
	{
		return static_cast<ResponseType>(m_response_type);
	}

	static real getCombinedFriction(real friction_a, real friction_b)
	{
		return sqrtf(friction_a * friction_b);
	}

	static real getCombinedRestitution(real restitution_a, real restitution_b)
	{
		return sqrtf(restitution_a * restitution_b);
	}

private:
	char m_response_type;
	real m_friction;
	real m_restitution;
};
static_assert(sizeof(hkMaterial) == 0xC);

enum hkRigidBodyDeactivatorType
{
	DEACTIVATOR_INVALID = 0,
	DEACTIVATOR_NEVER,
	DEACTIVATOR_SPATIAL
};

class hkRigidBodyDeactivator;
class hkRigidBodyCinfo;
class hkRigidBody : public hkEntity
{
public:
	static void *operator new(size_t size)
	{
		return havok_allocate_referenced_object(size, k_havok_memory_class_entity);
	}

	static void operator delete(void *rigid_body)
	{
		havok_free_referenced_object(rigid_body, k_havok_memory_class_entity);
	}

	hkRigidBody(hkRigidBodyCinfo const &construction_info);

	hkTransform const &getTransform() const
	{
		return *reinterpret_cast<hkTransform const *>(motion->transform);
	}

	hkMaterial const &getMaterial() const
	{
		return m_material;
	}

	long getMotionType() const
	{
		return motion->get_motion_type();
	}

	hkBool isFixed() const
	{
		return hkBool(fixed != 0);
	}

	hkRigidBodyDeactivator *getDeactivator() const
	{
		return m_deactivator;
	}

	void getCinfo(hkRigidBodyCinfo &construction_info) const;
	void setDeactivator(hkRigidBodyDeactivatorType type);

	hkMaterial m_material;
	hkRigidBodyDeactivator *m_deactivator;
	byte unknown98[0xF8 - 0x98];
};
static_assert(sizeof(hkRigidBody) == 0xF8);

static_assert(offsetof(hkEntity, reference_count) == 0xA);
static_assert(offsetof(hkEntity, shape) == 0x18);
static_assert(offsetof(hkEntity, properties) == 0x58);
static_assert(offsetof(hkEntity, motion) == 0x68);
static_assert(offsetof(hkEntity, simulation_island) == 0x78);

// Inferred from the active and inactive island lists in the MCC entity iterator.
class hkSimulationIsland
{
public:
	byte unknown00[0x30];
	hkWorld *world;
	byte unknown38[0x50 - 0x38];
	hkEntity **entities;
	long entity_count;

	hkWorld *getWorld() const
	{
		return world;
	}

	hkArray<hkEntity *> const &getEntities() const
	{
		return *reinterpret_cast<hkArray<hkEntity *> const *>(&entities);
	}
};

struct hkStepInfo
{
	real m_deltaTime;
	real m_invDeltaTime;
};

class hkWorld
{
public:
	byte opaque[0x10];
	hkSimulationIsland **active_islands;
	long active_island_count;
	byte unknown[4];
	hkSimulationIsland **inactive_islands;
	long inactive_island_count;

	void simulate(hkStepInfo const &step);
	void addEntity(hkEntity *entity);
	hkBool removeEntity(hkEntity *entity);
	hkPhantom *addPhantom(hkPhantom *phantom);
	void removePhantom(hkPhantom *phantom);
	void addConstraint(hkConstraint *constraint);
	hkBool removeConstraint(hkConstraint *constraint);
	hkWorldPairwiseBackstepFilter *getPairwiseBackstepFilter();
	hkRigidBody *getFixedRigidBody();
	void addWorldDeletionListener(hkWorldDeletionListener *listener);
	void removeWorldDeletionListener(hkWorldDeletionListener *listener);
};

long havok_entity_get_havok_component_index(hkEntity const *entity);

// The contact event supplies two body pointers at +0x10 and +0x18.
class hkCdBody
{
public:
	hkShape const *shape;
	unsigned int shape_key;
	void const *motion;
	hkCdBody const *parent;

	hkCollidable const *getRootCollidable() const;

	// The transform is a part of the motion state.
	hkTransform const &getTransform() const
	{
		return *reinterpret_cast<hkTransform const *>(static_cast<byte const *>(motion) + 0x20);
	}
};
static_assert(offsetof(hkCdBody, shape_key) == 8);
static_assert(offsetof(hkCdBody, parent) == 0x18);

class hkBroadPhaseHandle
{
public:
	byte unknown00[0xC];
};

class hkTypedBroadPhaseHandle : public hkBroadPhaseHandle
{
public:
	long type;
	unsigned long collision_filter_info;
};

class hkCollidable : public hkCdBody, public hkTypedBroadPhaseHandle
{
public:
	hkRigidBody *rigid_body;
};
static_assert(offsetof(hkCollidable, type) == 0x2C);
static_assert(offsetof(hkCollidable, collision_filter_info) == 0x30);
static_assert(offsetof(hkCollidable, rigid_body) == 0x38);

inline hkCollidable const *hkCdBody::getRootCollidable() const
{
	hkCdBody const *body = this;

	while (body->parent != NULL)
	{
		body = body->parent;
	}

	return static_cast<hkCollidable const *>(body);
}

inline hkRigidBody *hkGetRigidBody(hkCollidable const *collidable)
{
	return collidable->type == 1 ? collidable->rigid_body : NULL;
}

class hkDynamicsContactMgr;
class hkContactPointProperties;
struct hkContactPoint;

enum hkContactPointAccept
{
	HK_CONTACT_POINT_ACCEPT,
	HK_CONTACT_POINT_REJECT
};

struct hkContactPointAddedEvent
{
	unsigned short contact_point_id;
	hkDynamicsContactMgr *contact_manager;
	hkCdBody const *body_a;
	hkCdBody const *body_b;
	hkEntity *callback_fired_from;
	hkContactPoint const *contact_point;
	hkContactPointProperties *contact_point_properties;
	byte unknown38[4];
	hkContactPointAccept status;
};
static_assert(offsetof(hkContactPointAddedEvent, status) == 0x3C);

struct hkContactPointRemovedEvent
{
	unsigned short contact_point_id;
	void *unknown08;
	hkEntity *entity_a;
	hkEntity *entity_b;
	hkEntity *callback_fired_from;
};

struct hkContactProcessEvent
{
	void *unknown00;
	hkCollidable const *collidable_a;
	hkCollidable const *collidable_b;
	void *unknown18;
	hkEntity *callback_fired_from;
};
static_assert(offsetof(hkContactPointRemovedEvent, callback_fired_from) == 0x20);
static_assert(offsetof(hkContactProcessEvent, callback_fired_from) == 0x20);

long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity);
