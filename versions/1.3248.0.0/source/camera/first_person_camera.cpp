#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/flying_camera.h"
#include "camera/observer.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "game/players.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\first_person_camera.cpp"

#define DEFAULT_HORIZONTAL_FIELD_OF_VIEW_CHANGE_TIME 0.18f

/* ---------- prototypes */

void first_person_camera_for_unit_and_vector(long unit_index, real_vector3d const *forward, s_observer_command *result);

/* ---------- code */

void first_person_camera_new(s_first_person_camera *camera)
{
	match_assert(THIS_FILE, 41, camera);

	camera->last_field_of_view = 0.0f;
	camera->unknown4 = 0.0f;
}

void first_person_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward)
{
	unit_datum const *unit = unit_get(unit_index);

	unit_get_camera_position(unit_index, position);
	*forward = unit->unit.aiming_vector;

	if (unit->object.parent_object_index != NONE)
	{
		object_datum const *vehicle = (object_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

		if (vehicle)
		{
			vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
			unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 68, vehicle_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

			if (seat->flags.test(_unit_seat_slave_first_person_camera_bit))
			{
				object_marker marker;

				if (object_get_markers_by_string_id(unit->object.parent_object_index, _string_id_primary_trigger, &marker, 1))
				{
					*position = marker.matrix.origin;
					*forward = marker.matrix.matrix3x3.forward;
				}
			}
		}
	}
}

void first_person_camera_fake(long unit_index, s_observer_command *result)
{
	unit_datum const *unit = unit_get(unit_index);

	first_person_camera_for_unit_and_vector(unit_index, &unit->unit.aiming_vector, result);
}
