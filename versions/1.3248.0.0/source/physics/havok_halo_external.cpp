#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "main/console.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "objects/object_early_movers.h"
#include "physics/havok_component.h"
#include "havok_entity_layout.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_halo_external.cpp"

void __cdecl halo_external_breakpoint()
{
	match_vassert(THIS_FILE, 23, false, "havok breakpoint :-)");
}

void __cdecl halo_external_message_error(char const *string)
{
	char buffer[1024];

	match_assert(THIS_FILE, 34, string);
	match_vassert(THIS_FILE, 36, false, csnzprintf(buffer, sizeof(buffer), "havok error: %s", string));
}

void __cdecl halo_external_message_message(char const *string)
{
	match_assert(THIS_FILE, 45, string);
	console_printf("havok message: %s", string);
}

void __cdecl halo_external_message_warning(char const *string)
{
	match_assert(THIS_FILE, 84, string);
}

bool __cdecl havok_should_sweep_rigid_body_vertices(hkRigidBody *rigid_body)
{
	long havok_component_index = havok_entity_get_havok_component_index(rigid_body);
	bool result = true;

	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		object_datum *object = object_get(havok_component->get_object_index());
		if (object->object.physics_flags.test(_object_was_in_local_physics_bit) || object->object.physics_flags.test(_object_in_local_physics_bit))
		{
			result = !object_is_valid_early_mover(object->object.local_physics_space_object_index, false);
		}
	}

	return result;
}

void havok_notify_rigid_bodies_backstepped(hkRigidBody const *rigid_body_a, hkRigidBody const *rigid_body_b)
{
	long havok_component_index_a = havok_entity_get_havok_component_index(rigid_body_a);
	long havok_component_index_b = havok_entity_get_havok_component_index(rigid_body_b);

	if (havok_component_index_a != NONE)
	{
		havok_component_get(havok_component_index_a)->notify_back_stepped();
	}
	if (havok_component_index_b != NONE)
	{
		havok_component_get(havok_component_index_b)->notify_back_stepped();
	}
}

enum { k_minimum_physics_model_shape_reference_count = 128 };

__declspec(noinline) bool __cdecl halo_managed_memory_address(hkReferencedObject const *object)
{
	byte *base = (byte *)tag_address_from_offset(0);
	return _tmpl_IN_RANGE<byte const *>((byte const *)object, base, base + g_tags_working_set.size);
}

void halo_verify_reference_count(hkReferencedObject const *object, long new_reference_count)
{
	if (!halo_managed_memory_address(object))
	{
		return;
	}

	match_assert(THIS_FILE, 289, new_reference_count>=k_minimum_physics_model_shape_reference_count);
}
