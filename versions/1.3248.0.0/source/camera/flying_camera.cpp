#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/flying_camera.h"
#include "camera/observer.h"
#include "editor/editor_flags.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\flying_camera.cpp"

#define FLYING_CAMERA_MAXIMUM_PITCH 1.5676548f

enum
{
	k_flying_camera_collision_test_flags = FLAG(_collision_test_structure_bit)
		| FLAG(_collision_test_instanced_geometry_bit)
		| FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_vehicles_bit)
		| FLAG(_collision_test_objects_scenery_bit)
		| FLAG(_collision_test_objects_machines_bit)
		| FLAG(_collision_test_objects_crates_bit)
};

/* ---------- globals */

long g_current_flag_index = NONE;
real g_camera_field_of_view_scale = 1.0f;

/* ---------- public code */

void flying_camera_new(s_flying_camera *camera)
{
	match_assert(THIS_FILE, 32, sizeof(s_flying_camera)<k_director_camera_data_size);

	camera->position.x = camera->position.y = 0.0f;
	camera->orientation.yaw = 0.0f;
	camera->orientation.pitch = 0.0f;
	camera->roll = 0.0f;
	camera->field_of_view = observer_suggested_field_of_view();
}

void flying_camera_new_from_point_and_vector(s_flying_camera *camera, real_point3d const *focus, real_vector3d const *orientation)
{
	flying_camera_new(camera);
	camera->position = *focus;
	euler_angles2d_from_vector3d(&camera->orientation, orientation);
}
