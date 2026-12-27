#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "tag_files/tag_groups.h"

enum
{
	_vehicle_phantom_shape_has_aabb_phantom_bit = 0,
	_vehicle_phantom_shape_has_suspension_bit,
	k_vehicle_phantom_shape_flag_count
};

struct s_vehicle_phantom_shape_definition
{
	byte unknown00[0x6C];
	unsigned long flags;
	long pad[2];
	real_rectangle3d aabb_phantom_rectange;
	byte unknown90[0x310 - 0x90];
};
static_assert(sizeof(s_vehicle_phantom_shape_definition) == 0x310);

bool havok_vehicle_physics_get_phantom_aabb(s_havok_vehicle_physics_definition const *physics, real_rectangle3d *aabb)
{
	bool result = false;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		if (TEST_BIT(phantom_shape_definition->flags, _vehicle_phantom_shape_has_aabb_phantom_bit))
		{
			*aabb = phantom_shape_definition->aabb_phantom_rectange;
			result = true;
		}
	}

	return result;
}

bool havok_vehicle_physics_has_suspension(s_havok_vehicle_physics_definition const *physics)
{
	bool has_suspension = false;

	if (physics->phantom_shapes.count != 0)
	{
		s_vehicle_phantom_shape_definition const *phantom_shape_definition = TAG_BLOCK_GET_ELEMENT(&physics->phantom_shapes, 0, s_vehicle_phantom_shape_definition const);

		has_suspension = TEST_BIT(phantom_shape_definition->flags, _vehicle_phantom_shape_has_suspension_bit);
	}

	return has_suspension;
}
