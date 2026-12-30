/* ---------- headers */

#include "cseries/cseries.h"
#include <float.h>
#include "objects/object_definitions.h"
#include "objects/object_shadows.h"
#include "objects/objects.h"

/* ---------- private code */

static void build_collision_model_shadow(
	long object_index,
	void *matrix,
	struct object_shadow *shadow)
{
	struct object_datum *object = object_get(object_index);
}

static void build_family_shadow(
	long object_index,
	void *matrix,
	struct object_shadow *shadow)
{
	while (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);

		build_collision_model_shadow(object_index, matrix, shadow);
		build_family_shadow(object->object.first_child_object_index, matrix, shadow);
		object_index = object->object.next_object_index;
	}
}

/* ---------- public code */

boolean object_build_shadow(
	long object_index,
	void *matrix,
	struct object_shadow *shadow)
{
	boolean result = FALSE;
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	shadow->bounding_radius = definition->object.bounding_radius;
	shadow->bounds.x0 = FLT_MAX;
	shadow->bounds.x1 = -FLT_MAX;
	shadow->bounds.y0 = FLT_MAX;
	shadow->bounds.y1 = -FLT_MAX;
	shadow->bounds.z0 = FLT_MAX;
	shadow->bounds.z1 = -FLT_MAX;
	shadow->model_count = 0;
	shadow->unknown_1E = 0;

	build_collision_model_shadow(object_index, matrix, shadow);
	build_family_shadow(object->object.first_child_object_index, matrix, shadow);

	if (shadow->model_count > 0)
	{
		result = TRUE;
	}

	return result;
}
