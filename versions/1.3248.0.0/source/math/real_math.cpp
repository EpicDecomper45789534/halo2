#include "cseries/cseries.h"
#include "math/real_math.h"

bool point_in_rectangle2d(real_point2d const *point, real_rectangle2d const *bounds)
{
	return point->n[0] >= bounds->n[0] && point->n[0] <= bounds->n[1]
		&& point->n[1] >= bounds->n[2] && point->n[1] <= bounds->n[3];
}

bool point_in_rectangle3d(real_point3d const *point, real_rectangle3d const *bounds)
{
	return point->n[0] >= bounds->n[0] && point->n[0] <= bounds->n[1]
		&& point->n[1] >= bounds->n[2] && point->n[1] <= bounds->n[3]
		&& point->n[2] >= bounds->n[4] && point->n[2] <= bounds->n[5];
}

real real_rectangle2d_area(real_rectangle2d const *bounds)
{
	return (bounds->x1 - bounds->x0) * (bounds->y1 - bounds->y0);
}

real real_rectangle3d_volume(real_rectangle3d const *bounds)
{
	return (bounds->x1 - bounds->x0) * (bounds->y1 - bounds->y0) * (bounds->z1 - bounds->z0);
}

void real_rectangle2d_clamp_bounds(real_rectangle2d *clampee, real_rectangle2d const *clamper)
{
	for (long n = 0; n < 4; n++)
	{
		if (n & 1)
		{
			if (clamper->n[n] < clampee->n[n])
			{
				clampee->n[n] = clamper->n[n];
			}
		}
		else
		{
			if (clamper->n[n] > clampee->n[n])
			{
				clampee->n[n] = clamper->n[n];
			}
		}
	}
}

real_rectangle2d *real_rectangle2d_enclose_rectangle(real_rectangle2d *bounds, real_rectangle2d const *rectangle)
{
	for (long dimension_index = 0; dimension_index < 2; dimension_index++)
	{
		bounds->m[dimension_index][0] = MIN(bounds->m[dimension_index][0], rectangle->m[dimension_index][0]);
		bounds->m[dimension_index][1] = MAX(bounds->m[dimension_index][1], rectangle->m[dimension_index][1]);
	}

	return bounds;
}

real_rectangle3d *real_rectangle3d_enclose_rectangle(real_rectangle3d *bounds, real_rectangle3d const *rectangle)
{
	for (long dimension_index = 0; dimension_index < 3; dimension_index++)
	{
		bounds->m[dimension_index][0] = MIN(bounds->m[dimension_index][0], rectangle->m[dimension_index][0]);
		bounds->m[dimension_index][1] = MAX(bounds->m[dimension_index][1], rectangle->m[dimension_index][1]);
	}

	return bounds;
}

real_vector3d *reflect_vector3d(real_vector3d const *incident, real_vector3d const *normal, real_vector3d *reflection)
{
	real incident_dot_normal = dot_product3d(incident, normal);
	real twice_incident_dot_normal = incident_dot_normal + incident_dot_normal;

	reflection->i = incident->i - twice_incident_dot_normal * normal->i;
	reflection->j = incident->j - twice_incident_dot_normal * normal->j;
	reflection->k = incident->k - twice_incident_dot_normal * normal->k;

	return reflection;
}

void component_vectors_from_direction3d(real_vector3d const *vector, real_vector3d const *direction, real_vector3d *parallel, real_vector3d *perpendicular)
{
	real dd = direction->i * direction->i + direction->j * direction->j + direction->k * direction->k;

	if (dd != 0.0f)
	{
		real vd_dd = (vector->i * direction->i + vector->j * direction->j + vector->k * direction->k) / dd;

		parallel->i = vd_dd * direction->i;
		parallel->j = vd_dd * direction->j;
		parallel->k = vd_dd * direction->k;
		perpendicular->i = vector->i - parallel->i;
		perpendicular->j = vector->j - parallel->j;
		perpendicular->k = vector->k - parallel->k;
	}
	else
	{
		parallel->i = 0.0f;
		parallel->j = 0.0f;
		parallel->k = 0.0f;
		*perpendicular = *vector;
	}
}

real quaternions_dot(real_quaternion const *q0, real_quaternion const *q1)
{
	return (q0->v.i * q1->v.i) + (q0->v.j * q1->v.j) + (q0->v.k * q1->v.k) + (q0->w * q1->w);
}

bool circle_intersects_rectangle2d(real_point2d const *center, real radius, real_rectangle2d const *bounds)
{
	real_vector2d v;

	v.i = center->x <= bounds->x1 ? (center->x < bounds->x0 ? bounds->x0 - center->x : 0.0f) : center->x - bounds->x1;
	v.j = center->y <= bounds->y1 ? (center->y < bounds->y0 ? bounds->y0 - center->y : 0.0f) : center->y - bounds->y1;

	return magnitude_squared2d(&v) <= radius * radius;
}

bool sphere_intersects_rectangle3d(real_point3d const *center, real radius, real_rectangle3d const *bounds)
{
	real_vector3d v;

	v.i = center->x <= bounds->x1 ? (center->x < bounds->x0 ? bounds->x0 - center->x : 0.0f) : center->x - bounds->x1;
	v.j = center->y <= bounds->y1 ? (center->y < bounds->y0 ? bounds->y0 - center->y : 0.0f) : center->y - bounds->y1;
	v.k = center->z <= bounds->z1 ? (center->z < bounds->z0 ? bounds->z0 - center->z : 0.0f) : center->z - bounds->z1;

	return magnitude_squared3d(&v) < radius * radius;
}

bool find_closest_point_on_1plane(real_point3d const *point, real_plane3d const *plane0, real *out_d, real_point3d *result)
{
	double_point3d double_point;
	double_point.x = point->x;
	double_point.y = point->y;
	double_point.z = point->z;

	double d = plane0->n.i * double_point.x + plane0->n.j * double_point.y + plane0->n.k * double_point.z - plane0->d;

	result->x = (real)(point->x - plane0->n.i * d);
	result->y = (real)(point->y - plane0->n.j * d);
	result->z = (real)(point->z - plane0->n.k * d);

	if (out_d)
	{
		*out_d = (real)d;
	}

	return true;
}
