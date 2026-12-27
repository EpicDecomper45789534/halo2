#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "objects/crates.h"
#include "objects/objects.h"
#include "physics/havok_component.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\crates.cpp"

/* ---------- public code */

bool crate_update(long crate_index)
{
	crate_datum *crate = crate_get(crate_index);
	bool awake = false;

	if (crate->object.physics_flags.test(_object_has_havok_shape_phantoms_bit))
	{
		if (crate->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(crate->object.havok_component_index);

			havok_component->update_phantoms(1.0f);
			awake = true;
		}
	}

	if (!crate->object.physics_flags.test(_object_at_rest_bit))
	{
		crate->object.last_motion_time = game_time_get();
		awake = true;
	}

	return awake;
}

bool crate_compute_function_value(long crate_index, string_id function, real *value, bool *active)
{
	bool result = false;
	crate_datum *crate = crate_get(crate_index);

	if (crate->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(crate->object.havok_component_index);

		match_assert(THIS_FILE, 123, active!=NULL);

		if (havok_component->compute_function_value(function, value, active))
		{
			result = true;
		}
	}

	return result;
}
