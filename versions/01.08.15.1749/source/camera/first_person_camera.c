/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/observer.h"
#include "game/player_control.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define FIRST_PERSON_CAMERA_FIELD_OF_VIEW_CHANGE_TIME 0.18f

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\first_person_camera.c"

/* ---------- prototypes */

static void first_person_camera_for_unit_and_vector(long unit_index, real_vector3d const *forward, struct observer_command *result);

/* ---------- public code */

void first_person_camera_new(struct first_person_camera *camera)
{
	match_assert(THIS_FILE, 24, camera);

	camera->last_field_of_view = 0.0f;
}

void first_person_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward)
{
	struct unit_datum *unit = unit_get(unit_index);

	unit_get_camera_position(unit_index, position);
	*forward = unit->unit.aiming_vector;

	if (unit->object.parent_object_index != NONE)
	{
		struct object_datum *vehicle = (struct object_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

		if (vehicle)
		{
			struct vehicle_definition *definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

			if (TEST_FLAG(seat->flags, _unit_seat_slave_first_person_camera_bit))
			{
				struct object_marker marker;

				if (object_get_marker_by_name(unit->object.parent_object_index, "primary trigger", &marker, 1))
				{
					*position = marker.matrix.position;
					*forward = marker.matrix.forward;
				}
			}
		}
	}
}

void first_person_camera_fake(long unit_index, struct observer_command *result)
{
	struct unit_datum *unit = unit_get(unit_index);

	first_person_camera_for_unit_and_vector(unit_index, &unit->unit.aiming_vector, result);
}

void first_person_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result)
{
	struct first_person_camera *camera = (struct first_person_camera *)camera_data;
	long unit_index = player_control_get_unit_index(controls->local_player_index);
	real_vector3d forward;

	match_assert(THIS_FILE, 157, camera);
	match_assert(THIS_FILE, 158, result);

	player_control_get_facing_direction(controls->local_player_index, &forward);
	first_person_camera_for_unit_and_vector(unit_index, &forward, result);

	result->field_of_view = player_control_get_field_of_view(controls->local_player_index);
	if (result->field_of_view != camera->last_field_of_view)
	{
		result->field_of_view_timer = FIRST_PERSON_CAMERA_FIELD_OF_VIEW_CHANGE_TIME;
		result->field_of_view_flags = FLAG(_observer_time_valid_bit);
		camera->last_field_of_view = result->field_of_view;
	}
}

/* ---------- private code */

static void first_person_camera_for_unit_and_vector(long unit_index, real_vector3d const *forward, struct observer_command *result)
{
	result->timer = 0.0f;
	result->flags = 0;
	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = 0.0f;
	result->forward = *forward;
	result->field_of_view = 70.0f * _pi / 180.0f;
	observer_up_from_forward(&result->forward, &result->up);
	match_assert(THIS_FILE, 82, valid_real_vector3d_axes2(&result->forward, &result->up));

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		unit_get_camera_position(unit_index, &result->focus_position);
		object_get_velocities(unit_index, &result->focus_velocity, NULL);

		if (unit->object.parent_object_index != NONE)
		{
			struct object_datum *vehicle = (struct object_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

			if (vehicle)
			{
				struct vehicle_definition *definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
				struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

				if (TEST_FLAG(seat->flags, _unit_seat_slave_first_person_camera_bit))
				{
					struct object_marker marker;

					if (object_get_marker_by_name(unit->object.parent_object_index, "primary trigger", &marker, 1))
					{
						result->focus_position = marker.matrix.position;
						result->forward = marker.matrix.forward;
						result->up = marker.matrix.up;
					}
				}
				else
				{
					real_matrix4x3 matrix;

					matrix4x3_from_point_and_vectors(&matrix, &vehicle->object.position, &vehicle->object.forward, &vehicle->object.up);
					matrix4x3_inverse_transform_normal(&matrix, &result->forward, &result->forward);
					observer_up_from_forward(&result->forward, &result->up);
					matrix4x3_transform_normal(&matrix, &result->forward, &result->forward);
					matrix4x3_transform_normal(&matrix, &result->up, &result->up);
				}
			}
		}

		result->flags = FLAG(_observer_command_valid_bit);
	}

	match_assert_valid_observer_command(THIS_FILE, 133, result);
}
