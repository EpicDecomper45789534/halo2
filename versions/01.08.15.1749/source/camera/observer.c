/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/predicted_resources.h"
#include "camera/observer.h"
#include "game/players.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define OBSERVER_SIGNATURE 'rad!'
#define OBSERVER_DEFAULT_FIELD_OF_VIEW (50.0f * _pi / 180.0f)
#define OBSERVER_VELOCITY_SCALE 30.0f

enum
{
	_observer_cartesian_parameters_count = _observer_orientation,
	_observer_cartesian_reals_count = 8,
	_observer_polar_reals_count = 6,
	_observer_polar_velocities_count = 3
};

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\observer.c"

/* ---------- structures */

struct observer_derivative
{
	union
	{
		struct
		{
			real_vector3d focus_position;
			real_vector3d focus_offset;
			real focus_distance;
			real field_of_view;
			real_vector3d rotation;
		};
		real n[NUMBER_OF_OBSERVER_POSITIONS];
	};
};

struct observer
{
	long header_signature;
	struct observer_command *pending_command;
	struct observer_command last_command;
	boolean updated_for_frame;
	boolean first_command;
	struct observer_result result;
	union
	{
		struct
		{
			real_point3d focus_position;
			real_vector3d focus_offset;
			real focus_distance;
			real field_of_view;
			real_vector3d forward;
			real_vector3d up;
		};
		real positions[NUMBER_OF_OBSERVER_POSITIONS];
	};
	struct observer_derivative velocities;
	struct observer_derivative accelerations;
	real a[NUMBER_OF_OBSERVER_VELOCITIES];
	real b[NUMBER_OF_OBSERVER_VELOCITIES];
	real c[NUMBER_OF_OBSERVER_VELOCITIES];
	real d[NUMBER_OF_OBSERVER_VELOCITIES];
	real e[NUMBER_OF_OBSERVER_VELOCITIES];
	real f[NUMBER_OF_OBSERVER_VELOCITIES];
	struct observer_derivative displacements;
	long trailer_signature;
};

struct observer_globals
{
	real dtime;
	struct observer observers[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
};

/* ---------- prototypes */

static struct observer *observer_get(short local_player_index);
static void observer_clear(struct observer *observer);
static void observer_update_command(short local_player_index);
static void observer_pass_time(short local_player_index);
static void observer_update_displacements(short local_player_index);
static void observer_update_polynomial(short local_player_index);
static void observer_update_accelerations(short local_player_index);
static void observer_update_velocities(short local_player_index);
static void observer_update_positions(short local_player_index);
static void observer_find_displacement(real const *position0, real const *position1, struct observer_derivative *displacement);
static void observer_rotational_displacement(real_vector3d const *forward0, real_vector3d const *up0, real_vector3d const *forward1, real_vector3d const *up1, real_vector3d *rotation);
static void observer_postcheck(short local_player_index);
static void observer_apply_rotational_displacement(real_vector3d const *rotational_displacement, real_vector3d *forward, real_vector3d *up);
static void observer_check_penetration(real_point3d *focus_position, real_vector3d const *forward, real_vector3d const *up, real *distance, real safe_distance);
static boolean observer_collision_test_with_t(real_point3d const *p0, real_point3d const *p1, real *t, boolean ignore_media);
static boolean observer_collision_test_differential(real_point3d const *origin, real_point3d const *destination, real_vector3d const *differential_basis, real differential, real *t, boolean ignore_media);

/* ---------- globals */

static short observer_parameter_real_counts[NUMBER_OF_OBSERVER_PARAMETERS] = { 3, 3, 1, 1, 6 };
static short observer_parameter_derivative_real_counts[NUMBER_OF_OBSERVER_PARAMETERS] = { 3, 3, 1, 1, 3 };

static real const observer_maximum_accelerations[NUMBER_OF_OBSERVER_PARAMETERS] =
{
	1500.0f, 1500.0f, 100000.0f, 100000.0f, 100000.0f
};

static struct observer_globals observer_globals;

/* ---------- public code */

static struct observer *observer_get(short local_player_index)
{
	match_assert(THIS_FILE, 114, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	return &observer_globals.observers[local_player_index];
}

void observer_initialize(void)
{
}

static void observer_clear(struct observer *observer)
{
	observer->forward = *global_forward3d;
	observer->up = *global_up3d;
	observer->field_of_view = OBSERVER_DEFAULT_FIELD_OF_VIEW;

	observer->result.position = *global_origin3d;
	observer->result.location.cluster_index = NONE;
	observer->result.location.leaf_index = NONE;
	observer->result.velocity = *global_zero_vector3d;
	observer->result.forward = *global_forward3d;
	observer->result.up = *global_up3d;
	observer->result.field_of_view = OBSERVER_DEFAULT_FIELD_OF_VIEW;

	csmemset(&observer->last_command, 0, sizeof(observer->last_command));
	observer->last_command.forward = observer->forward;
	observer->last_command.up = observer->up;
	observer->last_command.field_of_view = observer->field_of_view;

	observer->trailer_signature = OBSERVER_SIGNATURE;
	observer->header_signature = OBSERVER_SIGNATURE;
	observer->updated_for_frame = TRUE;
	observer->first_command = FALSE;
}

void observer_initialize_for_new_map(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		observer_clear(observer_get(local_player_index));
	}
}

void observer_dispose_from_old_map(void)
{
}

struct observer_result const *observer_get_camera(short local_player_index)
{
	struct observer_result const *result = NULL;

	if (local_player_index != NONE)
	{
		struct observer *observer = observer_get(local_player_index);

		result = &observer->result;

		match_assert(THIS_FILE, 301, observer->result.location.cluster_index>=NONE && observer->result.location.cluster_index<global_structure_bsp_get()->clusters.count);
	}

	return result;
}

boolean observer_command_has_finished(short local_player_index)
{
	short parameter_index;
	struct observer const *observer = observer_get(local_player_index);

	if (observer->last_command.timer != 0.0f)
	{
		return FALSE;
	}

	for (parameter_index = 0; parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; parameter_index++)
	{
		if (observer->last_command.parameter_timers[parameter_index] != 0.0f)
		{
			return FALSE;
		}
	}

	return TRUE;
}

void observer_reconnect_to_structure_bsp(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		if (local_player_get_player_index(local_player_index) != NONE)
		{
			struct observer *observer = observer_get(local_player_index);

			scenario_location_from_point(&observer->result.location, &observer->result.position);
		}
	}
}

static void observer_update_accelerations(short local_player_index)
{
	short parameter_index;
	struct observer *observer = observer_get(local_player_index);

	real *accelerations = observer->accelerations.n;
	real *a = observer->a;
	real *b = observer->b;
	real *c = observer->c;
	real *d = observer->d;
	real *times = observer->last_command.parameter_timers;

	for (parameter_index = 0; parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; parameter_index++)
	{
		real t = *times - observer_globals.dtime;

		if (t > 0.0f)
		{
			short real_index;
			real t2 = t * t;
			real t3 = t2 * t;

			for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
			{
				accelerations[real_index] = 20.0f * a[real_index] * t3 + 12.0f * b[real_index] * t2 + 6.0f * c[real_index] * t + 2.0f * d[real_index];

				if (accelerations[real_index] > observer_maximum_accelerations[parameter_index] || accelerations[real_index] < -observer_maximum_accelerations[parameter_index])
				{
					short other_parameter_index;

					for (other_parameter_index = 0; other_parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; other_parameter_index++)
					{
						if (other_parameter_index != parameter_index && observer->last_command.parameter_timers[other_parameter_index] == *times)
						{
							observer->last_command.parameter_timers[other_parameter_index] = 0.0f;
						}
					}

					*times = 0.0f;
				}
			}
		}
		else
		{
			csmemset(accelerations, 0, observer_parameter_derivative_real_counts[parameter_index] * sizeof(real));
		}

		accelerations += observer_parameter_derivative_real_counts[parameter_index];
		a += observer_parameter_derivative_real_counts[parameter_index];
		b += observer_parameter_derivative_real_counts[parameter_index];
		c += observer_parameter_derivative_real_counts[parameter_index];
		d += observer_parameter_derivative_real_counts[parameter_index];
		times++;
	}
}

static void observer_update_velocities(short local_player_index)
{
	short parameter_index;
	struct observer *observer = observer_get(local_player_index);

	real *velocities = observer->velocities.n;
	real const *displacements = observer->displacements.n;
	real *a = observer->a;
	real *b = observer->b;
	real *c = observer->c;
	real *d = observer->d;
	real *e = observer->e;
	real *times = observer->last_command.parameter_timers;
	byte const *flags = observer->last_command.parameter_flags;
	real one_over_dtime = 1.0 / observer_globals.dtime;

	for (parameter_index = 0; parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; parameter_index++)
	{
		real t = *times - observer_globals.dtime;

		if (t > 0.0f)
		{
			short real_index;
			real t2 = t * t;
			real t3 = t2 * t;
			real t4 = t3 * t;

			for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
			{
				velocities[real_index] = 5.0f * a[real_index] * t4 + 4.0f * b[real_index] * t3 + 3.0f * c[real_index] * t2 + 2.0f * d[real_index] * t + e[real_index];
			}
		}
		else if (TEST_FLAG(observer->last_command.flags, _observer_command_valid_bit)
			&& (TEST_FLAG(*flags, _observer_time_force_bit) || TEST_FLAG(observer->last_command.flags, _observer_command_force_time_bit)))
		{
			csmemset(velocities, 0, observer_parameter_derivative_real_counts[parameter_index] * sizeof(real));
		}
		else if (TEST_FLAG(observer->last_command.flags, _observer_command_valid_bit))
		{
			short real_index;

			for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
			{
				velocities[real_index] = -displacements[real_index] * one_over_dtime;
			}
		}

		displacements += observer_parameter_derivative_real_counts[parameter_index];
		velocities += observer_parameter_derivative_real_counts[parameter_index];
		a += observer_parameter_derivative_real_counts[parameter_index];
		b += observer_parameter_derivative_real_counts[parameter_index];
		c += observer_parameter_derivative_real_counts[parameter_index];
		d += observer_parameter_derivative_real_counts[parameter_index];
		e += observer_parameter_derivative_real_counts[parameter_index];
		times++;
		flags++;
	}
}

void observer_obsolete_position(short local_player_index)
{
	observer_clear(observer_get(local_player_index));
}

void observer_up_from_forward(real_vector3d const *forward, real_vector3d *up)
{
	real_vector3d right;

	right.i = forward->j;
	right.j = -forward->i;
	right.k = 0.0f;

	if (normalize3d(&right) == 0.0f)
	{
		right.i = 1.0f;
		right.j = right.k = 0.0f;
	}

	cross_product3d(&right, forward, up);
}

static void observer_apply_rotational_displacement(real_vector3d const *rotational_displacement, real_vector3d *forward, real_vector3d *up)
{
	real_vector3d axis_of_rotation = *rotational_displacement;
	real theta = normalize3d(&axis_of_rotation);

	if (theta != 0.0f)
	{
		real sine_theta = sine(theta);
		real cosine_theta = cosine(theta);

		rotate_vector_about_axis(forward, &axis_of_rotation, sine_theta, cosine_theta);
		rotate_vector_about_axis(up, &axis_of_rotation, sine_theta, cosine_theta);
	}
}

static boolean observer_collision_test_with_t(real_point3d const *p0, real_point3d const *p1, real *t, boolean ignore_media)
{
	struct collision_result collision;
	unsigned long flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_media_bit) | FLAG(_collision_test_objects_bit)
		| FLAG(_collision_test_objects_scenery_bit);
	boolean result = FALSE;

	if (ignore_media)
	{
		SET_FLAG(flags, _collision_test_media_bit, FALSE);
	}

	global_current_collision_user = _collision_user_observer;

	if (collision_test_line(flags, p0, p1, NONE, &collision))
	{
		*t = collision.t;
		result = TRUE;
	}

	global_current_collision_user = _collision_user_unknown;

	return result;
}

static boolean observer_collision_test_differential(real_point3d const *origin, real_point3d const *destination, real_vector3d const *differential_basis, real differential, real *t, boolean ignore_media)
{
	real_point3d destination_plus_d;

	point_from_line3d(destination, differential_basis, differential, &destination_plus_d);

	return observer_collision_test_with_t(origin, &destination_plus_d, t, ignore_media);
}

void observer_set_camera(short local_player_index, struct observer_command *command)
{
	struct observer *observer = observer_get(local_player_index);

	match_assert_valid_observer_command(THIS_FILE, 233, command);

	observer->pending_command = command;
	observer->updated_for_frame = FALSE;

	if (!observer->first_command)
	{
		observer->first_command = TRUE;
		observer->pending_command->timer = 0.0f;
		SET_FLAG(observer->pending_command->flags, _observer_command_force_time_bit, TRUE);
		csmemset(observer->pending_command->parameter_timers, 0, sizeof(observer->pending_command->parameter_timers));
	}
}

static void observer_update_command(short local_player_index)
{
	short parameter_index;
	struct observer *observer = observer_get(local_player_index);
	real *pending_command_times = observer->pending_command->parameter_timers;
	real const *last_command_times = observer->last_command.parameter_timers;
	byte const *pending_command_flags = observer->pending_command->parameter_flags;

	match_assert_valid_observer_command(THIS_FILE, 370, observer->pending_command);

	if (TEST_FLAG(observer->pending_command->flags, _observer_command_valid_bit))
	{
		for (parameter_index = 0; parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; parameter_index++)
		{
			if (TEST_FLAG(*pending_command_flags, _observer_time_valid_bit))
			{
				if (!TEST_FLAG(*pending_command_flags, _observer_time_force_bit) && *pending_command_times < *last_command_times)
				{
					*pending_command_times = MIN(*last_command_times, 2.0f);
				}
			}
			else if (observer->pending_command->timer < *last_command_times && !TEST_FLAG(observer->pending_command->flags, _observer_command_force_time_bit))
			{
				*pending_command_times = MIN(*last_command_times, 2.0f);
			}
			else
			{
				*pending_command_times = observer->pending_command->timer;
			}

			pending_command_times++;
			last_command_times++;
			pending_command_flags++;
		}

		observer->last_command = *observer->pending_command;
	}
}

static void observer_update_polynomial(short local_player_index)
{
	short parameter_index;
	struct observer *observer = observer_get(local_player_index);

	real const *accelerations = observer->accelerations.n;
	real const *displacements = observer->displacements.n;
	real const *velocities = observer->velocities.n;
	real *a = observer->a;
	real *b = observer->b;
	real *c = observer->c;
	real *d = observer->d;
	real *e = observer->e;
	real *f = observer->f;
	real const *times = observer->last_command.parameter_timers;

	match_assert_valid_observer_command(THIS_FILE, 498, &observer->last_command);

	for (parameter_index = 0; parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; parameter_index++)
	{
		if (TEST_FLAG(observer->last_command.flags, _observer_command_valid_bit) && *times > observer_globals.dtime)
		{
			short real_index;
			real oo_t = 1.0f / *times;
			real oo_t2 = oo_t * oo_t;
			real oo_t3 = oo_t2 * oo_t;
			real oo_t4 = oo_t3 * oo_t;
			real oo_t5 = oo_t4 * oo_t;

			for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
			{
				a[real_index] = -6.0f * oo_t5 * displacements[real_index] + -3.0f * oo_t4 * velocities[real_index] + 0.5f * oo_t3 * accelerations[real_index];
				b[real_index] = 15.0f * oo_t4 * displacements[real_index] + 7.0f * oo_t3 * velocities[real_index] + -1.0f * oo_t2 * accelerations[real_index];
				c[real_index] = -10.0f * oo_t3 * displacements[real_index] + -4.0f * oo_t2 * velocities[real_index] + 0.5f * oo_t * accelerations[real_index];
				d[real_index] = 0.0f;
				e[real_index] = 0.0f;
				f[real_index] = displacements[real_index];

				if (parameter_index == _observer_focus_position)
				{
					real desired_velocity = observer->last_command.focus_velocity.n[real_index] * OBSERVER_VELOCITY_SCALE;

					a[real_index] -= 3.0f * desired_velocity * oo_t4;
					b[real_index] += 8.0f * desired_velocity * oo_t3;
					c[real_index] -= 6.0f * desired_velocity * oo_t2;
					e[real_index] += desired_velocity;
				}
			}
		}

		accelerations += observer_parameter_derivative_real_counts[parameter_index];
		displacements += observer_parameter_derivative_real_counts[parameter_index];
		velocities += observer_parameter_derivative_real_counts[parameter_index];
		a += observer_parameter_derivative_real_counts[parameter_index];
		b += observer_parameter_derivative_real_counts[parameter_index];
		c += observer_parameter_derivative_real_counts[parameter_index];
		d += observer_parameter_derivative_real_counts[parameter_index];
		e += observer_parameter_derivative_real_counts[parameter_index];
		f += observer_parameter_derivative_real_counts[parameter_index];
		times++;
	}
}

static void observer_update_positions(short local_player_index)
{
	short parameter_index;
	struct observer *observer = observer_get(local_player_index);
	struct observer_derivative new_camera_displacements;

	real *positions = observer->positions;
	real *camera_displacements = new_camera_displacements.n;
	real const *velocities = observer->velocities.n;
	real const *command_positions = observer->last_command.parameters;
	real *a = observer->a;
	real *b = observer->b;
	real *c = observer->c;
	real *d = observer->d;
	real *e = observer->e;
	real *f = observer->f;
	real *times = observer->last_command.parameter_timers;

	for (parameter_index = 0; parameter_index < NUMBER_OF_OBSERVER_VELOCITIES; parameter_index++)
	{
		match_assert_valid_real(THIS_FILE, 752, observer->velocities.n[parameter_index]);
	}

	for (parameter_index = 0; parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; parameter_index++)
	{
		real t = *times - observer_globals.dtime;

		if (t > 0.0f || !TEST_FLAG(observer->last_command.flags, _observer_command_valid_bit))
		{
			short real_index;

			if (t > 0.0f)
			{
				real t2 = t * t;
				real t3 = t2 * t;
				real t4 = t3 * t;
				real t5 = t4 * t;

				for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
				{
					camera_displacements[real_index] = a[real_index] * t5 + b[real_index] * t4 + c[real_index] * t3 + d[real_index] * t2 + e[real_index] * t + f[real_index];
				}
			}
			else
			{
				for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
				{
					camera_displacements[real_index] = -velocities[real_index] * observer_globals.dtime;
				}
			}

			if (parameter_index < _observer_cartesian_parameters_count)
			{
				for (real_index = 0; real_index < observer_parameter_derivative_real_counts[parameter_index]; real_index++)
				{
					positions[real_index] += camera_displacements[real_index];
				}
			}
			else
			{
				observer_apply_rotational_displacement(
					(real_vector3d const *)camera_displacements,
					(real_vector3d *)positions,
					(real_vector3d *)(positions + 3));
			}
		}
		else
		{
			short real_index;

			for (real_index = 0; real_index < observer_parameter_real_counts[parameter_index]; real_index++)
			{
				positions[real_index] = command_positions[real_index];
			}
		}

		positions += observer_parameter_real_counts[parameter_index];
		command_positions += observer_parameter_real_counts[parameter_index];
		velocities += observer_parameter_derivative_real_counts[parameter_index];
		camera_displacements += observer_parameter_derivative_real_counts[parameter_index];
		a += observer_parameter_derivative_real_counts[parameter_index];
		b += observer_parameter_derivative_real_counts[parameter_index];
		c += observer_parameter_derivative_real_counts[parameter_index];
		d += observer_parameter_derivative_real_counts[parameter_index];
		e += observer_parameter_derivative_real_counts[parameter_index];
		f += observer_parameter_derivative_real_counts[parameter_index];
		times++;
	}

	positions = &observer->positions[_observer_cartesian_reals_count];

	for (parameter_index = _observer_cartesian_parameters_count; parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; parameter_index++)
	{
		real_vector3d *forward = (real_vector3d *)positions;
		real_vector3d *up = (real_vector3d *)(positions + 3);

		if (!valid_real_vector3d_axes2(forward, up))
		{
			real_vector3d left;

			cross_product3d(up, forward, &left);
			cross_product3d(forward, &left, up);
			normalize3d(forward);
			normalize3d(up);
		}

		positions += observer_parameter_real_counts[parameter_index];
	}
}

static void observer_rotational_displacement(real_vector3d const *forward0, real_vector3d const *up0, real_vector3d const *forward1, real_vector3d const *up1, real_vector3d *rotation)
{
	real_matrix4x3 orientation_matrix0;
	real_matrix4x3 orientation_matrix1;

	match_assert_valid_real_vector3d_axes2(THIS_FILE, 894, forward0, up0);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 895, forward1, up1);

	matrix4x3_rotation_from_vectors(&orientation_matrix0, forward0, up0);
	matrix4x3_rotation_from_vectors(&orientation_matrix1, forward1, up1);
	vector_from_matrices4x3(&orientation_matrix0, &orientation_matrix1, rotation);
}

static void observer_check_penetration(real_point3d *focus_position, real_vector3d const *forward, real_vector3d const *up, real *distance, real safe_distance)
{
	real safe_t = 1.0f;
	real_vector3d camera_ray;
	real_point3d camera_point;
	struct location location;
	boolean underwater;

	scenario_location_from_point(&location, focus_position);
	underwater = scenario_location_underwater(&location, focus_position, NULL);

	camera_ray.i = -((*distance + safe_distance) * forward->i);
	camera_ray.j = -((*distance + safe_distance) * forward->j);
	camera_ray.k = -((*distance + safe_distance) * forward->k);
	camera_point.x = focus_position->x + camera_ray.i;
	camera_point.y = focus_position->y + camera_ray.j;
	camera_point.z = focus_position->z + camera_ray.k;

	observer_collision_test_with_t(focus_position, &camera_point, &safe_t, underwater);

	{
		static real const sine_region_angle = 0.174f;

		real_vector3d camera_region_basis[2];
		short direction_index;
		real minimum_t = safe_t;
		real_vector3d const *minimum_basis_vector = NULL;
		real basis_length = sine_region_angle * *distance;
		real minimum_sign;

		camera_region_basis[0] = *up;
		cross_product3d(up, forward, &camera_region_basis[1]);
		scale_vector3d(&camera_region_basis[0], basis_length, &camera_region_basis[0]);
		scale_vector3d(&camera_region_basis[1], basis_length, &camera_region_basis[1]);

		for (direction_index = 0; direction_index < 4; direction_index++)
		{
			real sign = (direction_index & 2) ? 1 : -1;
			real t;

			if (observer_collision_test_differential(focus_position, &camera_point, &camera_region_basis[direction_index & 1], sign, &t, underwater) && t < minimum_t)
			{
				minimum_t = t;
				minimum_basis_vector = &camera_region_basis[direction_index & 1];
				minimum_sign = sign;
			}
		}

		if (minimum_basis_vector)
		{
			real minimum_differential;
			real near_bound = 0.0f;
			real far_bound = minimum_sign;
			real near_bound_t = safe_t;
			real far_bound_t = minimum_t;
			short bisection_count;

			for (bisection_count = 0; bisection_count < 10; bisection_count++)
			{
				real midpoint = (near_bound + far_bound) * 0.5f;
				real t;
				boolean collided = observer_collision_test_differential(focus_position, &camera_point, minimum_basis_vector, midpoint, &t, underwater);

				if (collided && fabs(t - far_bound_t) < 0.1f)
				{
					far_bound = midpoint;
					far_bound_t = t;
				}
				else
				{
					near_bound = midpoint;
					near_bound_t = collided ? t : 1.0f;
				}
			}

			/* only the last term of the condition is compared with zero */
			minimum_differential = (near_bound_t < far_bound_t ? near_bound : far_bound >= 0.0f) ?
				(near_bound_t < far_bound_t ? near_bound : far_bound) :
				-(near_bound_t < far_bound_t ? near_bound : far_bound);
			safe_t = minimum_differential * safe_t + (1.0f - minimum_differential) * minimum_t;
		}
	}

	*distance = *distance * safe_t;
}

static void observer_find_displacement(real const *position0, real const *position1, struct observer_derivative *displacement)
{
	real *d = displacement->n;
	short parameter_index;

	for (parameter_index = 0; parameter_index < _observer_cartesian_reals_count; parameter_index++)
	{
		*d++ = *position1++ - *position0++;
	}

	for (; parameter_index < NUMBER_OF_OBSERVER_POSITIONS; parameter_index += _observer_polar_reals_count)
	{
		observer_rotational_displacement(
			(real_vector3d const *)position0,
			(real_vector3d const *)(position0 + 3),
			(real_vector3d const *)position1,
			(real_vector3d const *)(position1 + 3),
			(real_vector3d *)d);
		position0 += _observer_polar_reals_count;
		position1 += _observer_polar_reals_count;
		d += _observer_polar_velocities_count;
	}
}

static void observer_postcheck(short local_player_index)
{
	struct observer *observer = observer_get(local_player_index);
	real_point3d focus_position = observer->focus_position;
	real focus_distance = PIN(observer->focus_distance, 0.0f, REAL_MAX);
	real_vector2d camera_horizontal;

	match_assert(THIS_FILE, 939, valid_world_real_point3d(&focus_position));
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 940, &observer->forward, &observer->up);
	match_assert(THIS_FILE, 941, valid_world_real_point3d((real_point3d *) &observer->focus_offset));
	match_assert(THIS_FILE, 942, valid_focus_distance(focus_distance));

	observer->field_of_view = PIN(observer->field_of_view, 0.001f, 0.5f * _pi);
	focus_position.x = PIN(focus_position.x, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	focus_position.y = PIN(focus_position.y, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	focus_position.z = PIN(focus_position.z, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	focus_distance = PIN(focus_distance, 0.0f, MAXIMUM_WORLD_COORDINATE);

	camera_horizontal.i = observer->forward.i;
	camera_horizontal.j = observer->forward.j;
	normalize2d(&camera_horizontal);

	focus_position.x = observer->focus_offset.i * camera_horizontal.i + observer->focus_offset.j * camera_horizontal.j + focus_position.x;
	focus_position.y = observer->focus_offset.i * camera_horizontal.j - observer->focus_offset.j * camera_horizontal.i + focus_position.y;
	focus_position.z = focus_position.z + observer->focus_offset.k;

	if (!TEST_FLAG(observer->last_command.flags, _observer_command_ignore_obstructions_bit) && focus_distance != 0.0f)
	{
		observer_check_penetration(&focus_position, &observer->forward, &observer->up, &focus_distance, 0.02f);
	}

	observer->result.position.x = focus_position.x - focus_distance * observer->forward.i;
	observer->result.position.y = focus_position.y - focus_distance * observer->forward.j;
	observer->result.position.z = focus_position.z - focus_distance * observer->forward.k;

	{
		struct location new_location;

		scenario_location_from_point(&new_location, &observer->result.position);

		if (new_location.cluster_index != NONE)
		{
			if (new_location.cluster_index != observer->result.location.cluster_index)
			{
				predicted_resources_precache(&TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, new_location.cluster_index, struct structure_cluster)->predicted_resources);
			}

			observer->result.location = new_location;
		}
	}

	{
		real water_depth = scenario_location_water_depth(&observer->result.location, &observer->result.position);
		real const water_clearance = 0.05f;

		if (fabs(water_depth) < water_clearance)
		{
			if (water_depth > 0.0f)
			{
				observer->result.position.z = observer->result.position.z - (water_clearance - water_depth);
			}
			else
			{
				observer->result.position.z = water_depth + observer->result.position.z + water_clearance;
			}
		}
	}

	match_assert(THIS_FILE, 1034, valid_world_real_point3d(&observer->result.position));
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1035, &observer->forward, &observer->up);
	match_assert(THIS_FILE, 1036, valid_field_of_view(observer->field_of_view));

	observer->result.position.x = PIN(observer->result.position.x, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	observer->result.position.y = PIN(observer->result.position.y, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);
	observer->result.position.z = PIN(observer->result.position.z, -MAXIMUM_WORLD_COORDINATE, MAXIMUM_WORLD_COORDINATE);

	observer->result.velocity.i = -observer->velocities.focus_position.i;
	observer->result.velocity.j = -observer->velocities.focus_position.j;
	observer->result.velocity.k = -observer->velocities.focus_position.k;
	observer->result.forward = observer->forward;
	observer->result.up = observer->up;
	observer->result.field_of_view = observer->field_of_view;
}

static void observer_update_displacements(short local_player_index)
{
	struct observer *observer = observer_get(local_player_index);

	observer_find_displacement(observer->positions, observer->last_command.parameters, &observer->displacements);
}

static void observer_pass_time(short local_player_index)
{
	short parameter_index;
	struct observer *observer = observer_get(local_player_index);
	real *timers = observer->last_command.parameter_timers;

	if (!TEST_FLAG(observer->pending_command->flags, _observer_command_freeze_camera_bit))
	{
		observer_update_displacements(local_player_index);
		observer_update_polynomial(local_player_index);
		observer_update_accelerations(local_player_index);
		observer_update_velocities(local_player_index);
		observer_update_positions(local_player_index);

		for (parameter_index = 0; parameter_index < NUMBER_OF_OBSERVER_PARAMETERS; parameter_index++, timers++)
		{
			*timers = MAX(*timers - observer_globals.dtime, 0.0f);
		}
	}
}

void observer_update(real seconds_elapsed)
{
	short local_player_index;

	observer_globals.dtime = seconds_elapsed;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		if (local_player_get_player_index(local_player_index) != NONE)
		{
			struct observer *observer = observer_get(local_player_index);

			match_assert(THIS_FILE, 264, observer->header_signature==OBSERVER_SIGNATURE && observer->trailer_signature==OBSERVER_SIGNATURE);
			match_assert(THIS_FILE, 265, !observer->updated_for_frame);

			observer->updated_for_frame = TRUE;

			observer_update_command(local_player_index);

			if (observer_globals.dtime != 0.0f)
			{
				observer_pass_time(local_player_index);
			}

			observer_postcheck(local_player_index);
			match_assert(THIS_FILE, 279, observer->header_signature==OBSERVER_SIGNATURE && observer->trailer_signature==OBSERVER_SIGNATURE);
		}
	}
}
