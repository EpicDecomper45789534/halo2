/*
RENDER_CAMERAS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\render_cameras.c"

enum
{
	MAXIMUM_RENDER_CAMERA_WARNING_CONDITIONS = 64
};

#define RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH 640
#define RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT 480

/* ---------- prototypes */

static void render_camera_warn_once(short id, real value);

/* ---------- globals */

boolean debug_no_frustum_clip = FALSE;
boolean render_camera_debug_this_fucking_frustum = FALSE;

/* ---------- private code */

static void render_camera_warn_once(
	short id,
	real value)
{
	static real warning_values[MAXIMUM_RENDER_CAMERA_WARNING_CONDITIONS];
	static boolean initialized = FALSE;

	match_assert(THIS_FILE, 135, id>=0 && id<MAXIMUM_RENDER_CAMERA_WARNING_CONDITIONS);

	if (!initialized)
	{
		csmemset(warning_values, 0, sizeof(warning_values));
		initialized = TRUE;
	}

	if (value>=0.05f && value>warning_values[id])
	{
		error(2, "### ERROR cameras: frustum-integrity condition #%d violated by %f", id, value);
		warning_values[id] = value;
	}

	return;
}

/* ---------- public code */

void render_camera_new(
	struct render_camera *camera)
{
	csmemset(camera, 0, sizeof(struct render_camera));

	return;
}

void render_camera_hack_frustum_z(
	struct render_frustum *frustum,
	real z_near,
	real z_far)
{
	static real saved_projection_z[4];

	match_assert(THIS_FILE, 271, frustum && frustum->projection_valid);

	if (z_near==-1.0f && z_far==-1.0f)
	{
		saved_projection_z[0] = frustum->projection_matrix[0][2];
		saved_projection_z[1] = frustum->projection_matrix[1][2];
		saved_projection_z[2] = frustum->projection_matrix[2][2];
		saved_projection_z[3] = frustum->projection_matrix[3][2];
	}
	else if (z_near==0.0f && z_far==0.0f)
	{
		frustum->projection_matrix[0][2] = saved_projection_z[0];
		frustum->projection_matrix[1][2] = saved_projection_z[1];
		frustum->projection_matrix[2][2] = saved_projection_z[2];
		frustum->projection_matrix[3][2] = saved_projection_z[3];
	}
	else
	{
		frustum->projection_matrix[0][2] = 0.0f;
		frustum->projection_matrix[1][2] = 0.0f;
		frustum->projection_matrix[2][2] = -((z_near+z_far)/(z_far-z_near));
		frustum->projection_matrix[3][2] = z_near*z_far*-2.0f/(z_far-z_near);
	}

	return;
}

void render_camera_build_frustum_bounds(
	struct render_camera const *camera,
	real_rectangle2d *frustum_bounds)
{
	rectangle2d const *viewport_bounds;
	rectangle2d const *window_bounds;
	real viewport_height_over_width;
	real window_scale;
	real temporary_y;

	match_assert(THIS_FILE, 305, camera);
	match_assert(THIS_FILE, 306, frustum_bounds);

	viewport_bounds = &camera->viewport_bounds;
	window_bounds = &camera->window_bounds;
	viewport_height_over_width = (real)(viewport_bounds->y1-viewport_bounds->y0)/(viewport_bounds->x1-viewport_bounds->x0);
	window_scale = 1.0f/(window_bounds->y1-window_bounds->y0);

	frustum_bounds->x0 = (2*viewport_bounds->x0-window_bounds->x1-window_bounds->x0)*window_scale;
	frustum_bounds->x1 = (2*viewport_bounds->x1-window_bounds->x1-window_bounds->x0)*window_scale;
	frustum_bounds->y0 = (2*viewport_bounds->y0-window_bounds->y0-window_bounds->y1)*window_scale;
	frustum_bounds->y1 = (2*viewport_bounds->y1-window_bounds->y0-window_bounds->y1)*window_scale;

	frustum_bounds->x0 *= viewport_height_over_width;
	frustum_bounds->x1 *= viewport_height_over_width;

	temporary_y = frustum_bounds->y0;
	frustum_bounds->y0 = -frustum_bounds->y1;
	frustum_bounds->y1 = -temporary_y;

	return;
}

real render_frustum_sphere_diameter_in_pixels(
	struct render_frustum const *frustum,
	real_point3d const *point,
	real radius)
{
	real z = point->x*frustum->world_to_view.forward.k
		+ point->y*frustum->world_to_view.left.k
		+ point->z*frustum->world_to_view.up.k
		+ frustum->world_to_view.position.z;

	z = ABS(z);
	z = MAX(z, 0.1f);

	return 2.0f*radius*frustum->projection_world_to_screen.j/z;
}

real render_frustum_cube_view_fraction(
	struct render_frustum const *frustum,
	real_rectangle3d const *bounds)
{
	real result;

	match_assert(THIS_FILE, 876, frustum);
	match_assert(THIS_FILE, 877, bounds);
	match_assert(THIS_FILE, 878, bounds->x0<=bounds->x1);
	match_assert(THIS_FILE, 879, bounds->y0<=bounds->y1);
	match_assert(THIS_FILE, 880, bounds->z0<=bounds->z1);

	if (bounds->z0>=0.0f)
	{
		result = 0.0f;
	}
	else if (bounds->z1>=0.0f)
	{
		result = 1.0f;
	}
	else
	{
		real_rectangle2d bounds2d;
		real m00 = frustum->projection_matrix[0][0];
		real m20 = frustum->projection_matrix[2][0];
		real m11 = frustum->projection_matrix[1][1];
		real m21 = frustum->projection_matrix[2][1];
		real ooz0 = 1.0f/bounds->z0;
		real ooz1 = 1.0f/bounds->z1;

		match_assert(THIS_FILE, 900, frustum->projection_valid);
		match_assert(THIS_FILE, 903, frustum->projection_matrix[1][0]==0.0f);
		match_assert(THIS_FILE, 904, frustum->projection_matrix[3][0]==0.0f);
		match_assert(THIS_FILE, 905, frustum->projection_matrix[0][1]==0.0f);
		match_assert(THIS_FILE, 906, frustum->projection_matrix[3][1]==0.0f);
		match_assert(THIS_FILE, 907, frustum->projection_matrix[0][3]==0.0f);
		match_assert(THIS_FILE, 908, frustum->projection_matrix[1][3]==0.0f);
		match_assert(THIS_FILE, 909, frustum->projection_matrix[2][3]==-1.0f);
		match_assert(THIS_FILE, 910, frustum->projection_matrix[3][3]==0.0f);

		bounds2d.x0 = MAX(MIN((m00*bounds->x0+m20*bounds->z0)*(-ooz0), (m00*bounds->x0+m20*bounds->z1)*(-ooz1)), -1.0f);
		bounds2d.y0 = MAX(MIN((m11*bounds->y0+m21*bounds->z0)*(-ooz0), (m11*bounds->y0+m21*bounds->z1)*(-ooz1)), -1.0f);
		bounds2d.x1 = MIN(MAX((m00*bounds->x1+m20*bounds->z0)*(-ooz0), (m00*bounds->x1+m20*bounds->z1)*(-ooz1)), 1.0f);
		bounds2d.y1 = MIN(MAX((m11*bounds->y1+m21*bounds->z0)*(-ooz0), (m11*bounds->y1+m21*bounds->z1)*(-ooz1)), 1.0f);

		result = MAX((bounds2d.x1-bounds2d.x0)*(bounds2d.y1-bounds2d.y0)*0.25f, 0.0f);
	}

	return result;
}

void render_frustum_get_projection_bounds(
	struct render_frustum const *frustum,
	real_rectangle2d *bounds)
{
	real x_offset;
	real y_offset;
	real x_scale;
	real y_scale;

	match_assert(THIS_FILE, 935, frustum && frustum->projection_valid);
	match_assert(THIS_FILE, 936, bounds);

	x_offset = -frustum->projection_matrix[2][0];
	y_offset = -frustum->projection_matrix[2][1];
	x_scale = -1.0f/frustum->projection_matrix[0][0];
	y_scale = -1.0f/frustum->projection_matrix[1][1];

	bounds->x0 = (x_offset-1.0f)*x_scale;
	bounds->x1 = (x_offset+1.0f)*x_scale;
	bounds->y0 = (y_offset-1.0f)*y_scale;
	bounds->y1 = (y_offset+1.0f)*y_scale;

	return;
}

boolean render_camera_view_to_screen(
	struct render_camera const *camera,
	struct render_frustum const *frustum,
	real_point3d const *view_point,
	real_point2d *screen_point)
{
	boolean result = FALSE;

	match_assert(THIS_FILE, 978, camera);
	match_assert(THIS_FILE, 979, frustum);
	match_assert(THIS_FILE, 980, view_point);
	match_assert(THIS_FILE, 981, screen_point);

	if (view_point->z<0.0f)
	{
		real inverse_z = -1.0f/view_point->z;

		match_assert(THIS_FILE, 988, frustum->projection_valid);

		screen_point->x = (frustum->projection_matrix[0][0]*view_point->x+frustum->projection_matrix[2][0]*view_point->z)*inverse_z;
		screen_point->y = -((frustum->projection_matrix[1][1]*view_point->y+frustum->projection_matrix[2][1]*view_point->z)*inverse_z);

		if (screen_point->x>=-1.0f && screen_point->x<=1.0f && screen_point->y>=-1.0f && screen_point->y<=1.0f)
		{
			real height = (real)(camera->viewport_bounds.y1-camera->viewport_bounds.y0);
			real width = (real)(camera->viewport_bounds.x1-camera->viewport_bounds.x0);

			screen_point->x = width*((screen_point->x+1.0f)*0.5f)+camera->viewport_bounds.x0;
			screen_point->y = height*((screen_point->y+1.0f)*0.5f)+camera->viewport_bounds.y0;
			result = TRUE;
		}
	}

	return result;
}

void render_camera_screen_to_view(
	struct render_camera const *camera,
	struct render_frustum const *frustum,
	real_point2d const *screen_point,
	real_vector3d *view_vector)
{
	match_assert(THIS_FILE, 1018, camera);
	match_assert(THIS_FILE, 1019, frustum);
	match_assert(THIS_FILE, 1020, screen_point);
	match_assert(THIS_FILE, 1021, view_vector);
	match_assert(THIS_FILE, 1028, frustum->projection_valid);

	view_vector->i = (screen_point->x-frustum->projection_matrix[2][0])/frustum->projection_matrix[0][0];
	view_vector->j = -((frustum->projection_matrix[2][1]+screen_point->y)/frustum->projection_matrix[1][1]);
	view_vector->k = -1.0f;

	return;
}

void render_camera_screen_to_world(
	struct render_camera const *camera,
	struct render_frustum const *frustum,
	real_point2d const *screen_point,
	real_point3d *world_point,
	real_vector3d *world_vector)
{
	real_vector3d view_vector;

	match_assert(THIS_FILE, 1052, camera);
	match_assert(THIS_FILE, 1053, frustum);
	match_assert(THIS_FILE, 1054, screen_point);
	match_assert(THIS_FILE, 1055, world_point);
	match_assert(THIS_FILE, 1056, world_vector);
	match_assert(THIS_FILE, 1058, frustum->projection_valid);

	render_camera_screen_to_view(camera, frustum, screen_point, &view_vector);
	*world_point = camera->position;
	matrix4x3_transform_vector(&frustum->view_to_world, &view_vector, world_vector);

	return;
}

real render_camera_get_adjusted_field_of_view_tangent(
	real field_of_view)
{
	return tangent(field_of_view*0.5f)*0.85f;
}

boolean render_camera_build_clipped_frustum_bounds(
	struct render_camera const *camera,
	real_rectangle2d const *clip,
	real_rectangle2d *frustum_bounds)
{
	boolean zero_area = TRUE;

	match_assert(THIS_FILE, 342, camera);
	match_assert(THIS_FILE, 343, clip);
	match_assert(THIS_FILE, 344, frustum_bounds);

	if (!debug_no_frustum_clip && clip->x0<clip->x1 && clip->y0<clip->y1)
	{
		real y_scale = 1.0f/tangent(camera->vertical_field_of_view*0.5f);
		real viewport_height_over_width = (real)(camera->viewport_bounds.y1-camera->viewport_bounds.y0)/(camera->viewport_bounds.x1-camera->viewport_bounds.x0);
		real x_scale = y_scale*viewport_height_over_width;

		frustum_bounds->x0 = x_scale*clip->x0;
		frustum_bounds->x1 = x_scale*clip->x1;
		frustum_bounds->y0 = y_scale*clip->y0;
		frustum_bounds->y1 = y_scale*clip->y1;
		zero_area = frustum_bounds->x0>=frustum_bounds->x1 || frustum_bounds->y0>=frustum_bounds->y1;
	}

	if (zero_area)
	{
		frustum_bounds->x1 = frustum_bounds->y1 = 1.0f;
		frustum_bounds->x0 = frustum_bounds->y0 = -1.0f;
	}

	return !zero_area;
}

boolean render_camera_triangle_frontfacing(
	real_point3d const *p0,
	real_point3d const *p1,
	real_point3d const *p2,
	real_point3d const *camera_point)
{
	real_vector3d edge0;
	real_vector3d edge1;
	real_vector3d view;
	real_vector3d normal;

	vector_from_points3d(p0, p1, &edge0);
	vector_from_points3d(p1, p2, &edge1);
	vector_from_points3d(p2, camera_point, &view);

	return dot_product3d(&edge0, cross_product3d(&edge1, &view, &normal))>-_real_epsilon;
}

__inline short render_frustum_build_point_flags(
	struct render_frustum const *frustum,
	real_point3d const *point)
{
	short flags;

	flags = (plane3d_distance_to_point(&frustum->world_planes[0], point)>0.0f ? FLAG(0) : 0);
	flags |= (plane3d_distance_to_point(&frustum->world_planes[1], point)>0.0f ? FLAG(1) : 0);
	flags |= (plane3d_distance_to_point(&frustum->world_planes[2], point)>0.0f ? FLAG(3) : 0);
	flags |= (plane3d_distance_to_point(&frustum->world_planes[3], point)>0.0f ? FLAG(2) : 0);

	return flags;
}

boolean render_frustum_triangle_visible(
	struct render_frustum const *frustum,
	real_point3d const *p0,
	real_point3d const *p1,
	real_point3d const *p2)
{
	short and_flags = MASK(6);
	short flags;

	if ((flags = render_frustum_build_point_flags(frustum, p0))==0)
	{
		return TRUE;
	}
	and_flags &= flags;
	if ((flags = render_frustum_build_point_flags(frustum, p1))==0)
	{
		return TRUE;
	}
	and_flags &= flags;
	if ((flags = render_frustum_build_point_flags(frustum, p2))==0)
	{
		return TRUE;
	}
	and_flags &= flags;

	return !and_flags;
}

short render_frustum_cube_visible(
	struct render_frustum const *frustum,
	real_rectangle3d const *bounds,
	boolean use_frustum_vertices)
{
	real_point3d vertices[8];
	short and_flags;
	short or_flags;
	short vertex_index;

	if (frustum->world_bounds.x1<bounds->x0)
	{
		return 0;
	}
	if (frustum->world_bounds.y1<bounds->y0)
	{
		return 0;
	}
	if (frustum->world_bounds.z1<bounds->z0)
	{
		return 0;
	}
	if (frustum->world_bounds.x0>bounds->x1)
	{
		return 0;
	}
	if (frustum->world_bounds.y0>bounds->y1)
	{
		return 0;
	}
	if (frustum->world_bounds.z0>bounds->z1)
	{
		return 0;
	}

	vertices[0].x = vertices[2].x = vertices[4].x = vertices[6].x = bounds->x0;
	vertices[1].x = vertices[3].x = vertices[5].x = vertices[7].x = bounds->x1;
	vertices[0].y = vertices[1].y = vertices[4].y = vertices[5].y = bounds->y0;
	vertices[2].y = vertices[3].y = vertices[6].y = vertices[7].y = bounds->y1;
	vertices[0].z = vertices[1].z = vertices[2].z = vertices[3].z = bounds->z0;
	vertices[4].z = vertices[5].z = vertices[6].z = vertices[7].z = bounds->z1;

	and_flags = MASK(6);
	or_flags = 0;
	for (vertex_index = 0; vertex_index<8; vertex_index++)
	{
		short flags = render_frustum_build_point_flags(frustum, &vertices[vertex_index]);

		and_flags &= flags;
		or_flags |= flags;
	}

	if (!or_flags)
	{
		return 2;
	}
	if (and_flags)
	{
		return 0;
	}

	if (use_frustum_vertices)
	{
		and_flags = MASK(6);
		for (vertex_index = 0; vertex_index<5; vertex_index++)
		{
			real_point3d const *vertex = &frustum->world_vertices[vertex_index];
			short flags;

			flags = (vertex->x<=bounds->x0 ? FLAG(0) : 0);
			flags |= (vertex->x>=bounds->x1 ? FLAG(1) : 0);
			flags |= (vertex->y<=bounds->y0 ? FLAG(3) : 0);
			flags |= (vertex->y>=bounds->y1 ? FLAG(2) : 0);
			flags |= (vertex->z<=bounds->z0 ? FLAG(4) : 0);
			flags |= (vertex->z>=bounds->z1 ? FLAG(5) : 0);
			and_flags &= flags;
		}

		if (and_flags)
		{
			return 0;
		}
	}

	return 1;
}

short render_frustum_sphere_visible(
	struct render_frustum const *frustum,
	real_point3d const *center,
	real radius)
{
	real distance0;
	real distance1;
	real distance2;
	real distance3;
	real distance5;

	if (center->x-radius>frustum->world_bounds.x1)
	{
		return 0;
	}
	if (center->y-radius>frustum->world_bounds.y1)
	{
		return 0;
	}
	if (center->z-radius>frustum->world_bounds.z1)
	{
		return 0;
	}
	if (radius+center->x<frustum->world_bounds.x0)
	{
		return 0;
	}
	if (radius+center->y<frustum->world_bounds.y0)
	{
		return 0;
	}
	if (radius+center->z<frustum->world_bounds.z0)
	{
		return 0;
	}
	distance0 = plane3d_distance_to_point(&frustum->world_planes[0], center);
	if (distance0>radius)
	{
		return 0;
	}
	distance1 = plane3d_distance_to_point(&frustum->world_planes[1], center);
	if (distance1>radius)
	{
		return 0;
	}
	distance2 = plane3d_distance_to_point(&frustum->world_planes[2], center);
	if (distance2>radius)
	{
		return 0;
	}
	distance3 = plane3d_distance_to_point(&frustum->world_planes[3], center);
	if (distance3>radius)
	{
		return 0;
	}
	if (plane3d_distance_to_point(&frustum->world_planes[4], center)>radius)
	{
		return 0;
	}
	distance5 = plane3d_distance_to_point(&frustum->world_planes[5], center);
	if (distance5>radius)
	{
		return 0;
	}

	if (distance0<-radius && distance1<-radius && distance2<-radius && distance3<-radius && distance5<-radius)
	{
		return 2;
	}

	return 1;
}

boolean render_camera_world_to_screen(
	struct render_camera const *camera,
	struct render_frustum const *frustum,
	real_point3d const *world_point,
	real_point2d *screen_point)
{
	real_point3d view_point;

	match_assert(THIS_FILE, 961, camera);
	match_assert(THIS_FILE, 962, frustum);
	match_assert(THIS_FILE, 963, world_point);
	match_assert(THIS_FILE, 964, screen_point);

	matrix4x3_transform_point(&frustum->world_to_view, world_point, &view_point);

	return render_camera_view_to_screen(camera, frustum, &view_point, screen_point);
}

void render_camera_debug_frustum(
	struct render_camera const *camera,
	struct render_frustum const *frustum)
{
#ifdef DEBUG
	if (render_camera_debug_this_fucking_frustum)
	{
		real_point3d points[3][3];
		short x;
		short y;

		match_assert(THIS_FILE, 1083, camera);
		match_assert(THIS_FILE, 1084, frustum);

		for (y = 0; y<3; y++)
		{
			for (x = 0; x<3; x++)
			{
				set_real_point3d(&points[x][y],
					(x-1)*tangent(camera->vertical_field_of_view*0.5f)*(camera->window_bounds.x1-camera->window_bounds.x0)/(camera->window_bounds.y1-camera->window_bounds.y0),
					(y-1)*tangent(camera->vertical_field_of_view*0.5f),
					-1.0f);
				matrix4x3_transform_point(&frustum->view_to_world, &points[x][y], &points[x][y]);
			}
		}

		for (y = 0; y<3; y++)
		{
			for (x = 0; x<3; x++)
			{
				render_debug_line(TRUE, &points[x][0], &points[y][2], global_real_argb_red);
				render_debug_line(TRUE, &points[0][x], &points[2][y], global_real_argb_red);
			}
		}
	}

	return;
#endif
}

void render_camera_mirror(
	struct render_camera const *camera,
	struct render_mirror const *mirror,
	struct render_camera *result)
{
	real_plane3d plane = mirror->plane;

	*result = *camera;

	if (mirror->index_of_refraction==0.0f)
	{
		real_plane3d adjusted_plane;

		if (fabs(dot_product3d(&plane.n, &camera->forward))<0.0125f)
		{
			real_vector3d adjusted_normal;
			real_point3d point;

			point_from_line3d(&camera->position, &plane.n, -plane3d_distance_to_point(&plane, &camera->position), &point);
			point_from_line3d((real_point3d const *)&plane.n, &camera->forward, 0.005859375f, (real_point3d *)&adjusted_normal);
			normalize3d(&adjusted_normal);
			plane3d_from_point_and_normal(&adjusted_plane, &point, &adjusted_normal);
			match_assert(THIS_FILE, 207, valid_real_plane3d(&adjusted_plane));
		}
		else
		{
			adjusted_plane = plane;
		}

		reflect_vector3d(&camera->forward, &adjusted_plane.n, &result->forward);
		reflect_vector3d(&camera->up, &adjusted_plane.n, &result->up);
		match_assert(THIS_FILE, 217, valid_real_vector3d(&result->forward));
		match_assert(THIS_FILE, 218, valid_real_vector3d(&result->up));

		point_from_line3d(&camera->position, &adjusted_plane.n, plane3d_distance_to_point(&adjusted_plane, &camera->position)*-2.0f, &result->position);
		result->mirrored = !camera->mirrored;
		negate_vector3d(&result->up, &result->up);
	}
	else
	{
		real eye_displacement;

		{
			real incident_magnitude = magnitude3d(&camera->forward);
			real one_over_incident_magnitude = 1.0f/incident_magnitude;
			real sine_incident = cross_product_magnitude3d(&camera->forward, &plane.n)*one_over_incident_magnitude;
			real sine_refraction = mirror->index_of_refraction*sine_incident;

			eye_displacement = sine_incident!=0.0f ?
				-mirror->depth*(sine_refraction*(dot_product3d(&camera->forward, &plane.n)*one_over_incident_magnitude))/(square_root(1.0f-sine_refraction*sine_refraction)*sine_incident) :
				0.0f;
		}

		point_from_line3d(&camera->position, &plane.n, eye_displacement, &result->position);
	}

	result->z_near = 0.0f;
	result->mirror_plane = plane;

	return;
}

void render_camera_build_frustum(
	struct render_camera const *camera,
	real_rectangle2d const *frustum_bounds,
	struct render_frustum *frustum,
	boolean projection)
{
	real viewport_width = (real)(camera->viewport_bounds.x1-camera->viewport_bounds.x0);
	real viewport_height = (real)(camera->viewport_bounds.y1-camera->viewport_bounds.y0);
	real half_width;
	real half_height;
	real center_x;
	real center_y;
	real half_tangent;
	real x_scale;
	real y_scale;
	short vertex_index;
	short warning_id;

	if (frustum_bounds)
	{
		frustum->frustum_bounds = *frustum_bounds;
	}
	else
	{
		frustum->frustum_bounds.x0 = frustum->frustum_bounds.y0 = -1.0f;
		frustum->frustum_bounds.x1 = frustum->frustum_bounds.y1 = 1.0f;
	}

	half_width = (frustum->frustum_bounds.x1-frustum->frustum_bounds.x0)*0.5f;
	half_height = (frustum->frustum_bounds.y1-frustum->frustum_bounds.y0)*0.5f;
	center_x = (frustum->frustum_bounds.x0+frustum->frustum_bounds.x1)/half_width*-0.5f;
	center_y = (frustum->frustum_bounds.y0+frustum->frustum_bounds.y1)/half_height*-0.5f;
	half_tangent = tangent(camera->vertical_field_of_view*0.5f);
	half_width *= viewport_width/viewport_height;
	x_scale = 1.0f/(half_width*half_tangent);
	y_scale = 1.0f/(half_height*half_tangent);

	match_assert(THIS_FILE, 430, camera->vertical_field_of_view<_pi - _real_epsilon);
	match_vassert(THIS_FILE, 432, camera->vertical_field_of_view>_real_epsilon,
		csprintf(temporary, "### FATAL ERROR: field of view set to %f (0x%x)", camera->vertical_field_of_view, *(long *)&camera->vertical_field_of_view));
	match_assert(THIS_FILE, 433, camera->z_near>=0.0f);
	match_assert(THIS_FILE, 434, camera->z_far>camera->z_near);
	match_assert(THIS_FILE, 435, camera->viewport_bounds.x0<camera->viewport_bounds.x1);
	match_assert(THIS_FILE, 436, camera->viewport_bounds.y0<camera->viewport_bounds.y1);

	{
		real_vector3d x_axis;
		real_vector3d y_axis;
		real_vector3d z_axis;

		cross_product3d(&camera->forward, &camera->up, &x_axis);
		cross_product3d(&x_axis, &camera->forward, &y_axis);
		negate_vector3d(&camera->forward, &z_axis);
		normalize3d(&x_axis);
		normalize3d(&y_axis);
		normalize3d(&z_axis);
		frustum->view_to_world.forward = x_axis;
		frustum->view_to_world.left = y_axis;
		frustum->view_to_world.up = z_axis;
		frustum->view_to_world.position = camera->position;
		frustum->view_to_world.scale = 1.0f;
		matrix4x3_inverse(&frustum->view_to_world, &frustum->world_to_view);
		match_assert(THIS_FILE, 458, valid_real_matrix4x3(&frustum->world_to_view));
		match_assert(THIS_FILE, 459, valid_real_matrix4x3(&frustum->view_to_world));
	}

	{
		real_vector3d normal;
		real_plane3d plane;

		set_real_vector3d(&normal, -x_scale, 0.0f, center_x+1.0f);
		normalize3d(&normal);
		plane3d_from_point_and_normal(&plane, global_origin3d, &normal);
		matrix4x3_transform_plane(&frustum->view_to_world, &plane, &frustum->world_planes[0]);

		set_real_vector3d(&normal, x_scale, 0.0f, 1.0f-center_x);
		normalize3d(&normal);
		plane3d_from_point_and_normal(&plane, global_origin3d, &normal);
		matrix4x3_transform_plane(&frustum->view_to_world, &plane, &frustum->world_planes[1]);

		set_real_vector3d(&normal, 0.0f, -y_scale, center_y+1.0f);
		normalize3d(&normal);
		plane3d_from_point_and_normal(&plane, global_origin3d, &normal);
		matrix4x3_transform_plane(&frustum->view_to_world, &plane, &frustum->world_planes[2]);

		set_real_vector3d(&normal, 0.0f, y_scale, 1.0f-center_y);
		normalize3d(&normal);
		plane3d_from_point_and_normal(&plane, global_origin3d, &normal);
		matrix4x3_transform_plane(&frustum->view_to_world, &plane, &frustum->world_planes[3]);

		set_real_vector3d(&plane.n, 0.0f, 0.0f, 1.0f);
		plane.d = -camera->z_near;
		matrix4x3_transform_plane(&frustum->view_to_world, &plane, &frustum->world_planes[4]);

		set_real_vector3d(&plane.n, 0.0f, 0.0f, -1.0f);
		plane.d = camera->z_far;
		matrix4x3_transform_plane(&frustum->view_to_world, &plane, &frustum->world_planes[5]);
	}

	frustum->z_near = camera->z_near;
	frustum->z_far = camera->z_far;

	{
		real far_x = -camera->z_far/x_scale;
		real far_y = -camera->z_far/y_scale;
		real middle_z = (camera->z_far+camera->z_near)*0.5f;
		real_rectangle2d far_bounds;
		real_point3d point;
		real_point3d midpoint;

		far_bounds.x0 = (center_x+1.0f)*far_x;
		far_bounds.x1 = (center_x-1.0f)*far_x;
		far_bounds.y0 = (center_y+1.0f)*far_y;
		far_bounds.y1 = (center_y-1.0f)*far_y;

		set_real_point3d(&point, far_bounds.x0, far_bounds.y0, -camera->z_far);
		matrix4x3_transform_point(&frustum->view_to_world, &point, &frustum->world_vertices[0]);
		set_real_point3d(&point, far_bounds.x1, far_bounds.y0, -camera->z_far);
		matrix4x3_transform_point(&frustum->view_to_world, &point, &frustum->world_vertices[1]);
		set_real_point3d(&point, far_bounds.x0, far_bounds.y1, -camera->z_far);
		matrix4x3_transform_point(&frustum->view_to_world, &point, &frustum->world_vertices[2]);
		set_real_point3d(&point, far_bounds.x1, far_bounds.y1, -camera->z_far);
		matrix4x3_transform_point(&frustum->view_to_world, &point, &frustum->world_vertices[3]);
		frustum->world_vertices[4] = camera->position;

		set_real_point3d(&midpoint, -middle_z*center_x/x_scale, -middle_z*center_y/y_scale, -middle_z);
		matrix4x3_transform_point(&frustum->view_to_world, &midpoint, &frustum->world_midpoint);
	}

	frustum->world_bounds.x0 = frustum->world_bounds.x1 = frustum->world_vertices[0].x;
	frustum->world_bounds.y0 = frustum->world_bounds.y1 = frustum->world_vertices[0].y;
	frustum->world_bounds.z0 = frustum->world_bounds.z1 = frustum->world_vertices[0].z;
	for (vertex_index = 1; vertex_index<5; vertex_index++)
	{
		frustum->world_bounds.x0 = MIN(frustum->world_bounds.x0, frustum->world_vertices[vertex_index].x);
		frustum->world_bounds.y0 = MIN(frustum->world_bounds.y0, frustum->world_vertices[vertex_index].y);
		frustum->world_bounds.z0 = MIN(frustum->world_bounds.z0, frustum->world_vertices[vertex_index].z);
		frustum->world_bounds.x1 = MAX(frustum->world_bounds.x1, frustum->world_vertices[vertex_index].x);
		frustum->world_bounds.y1 = MAX(frustum->world_bounds.y1, frustum->world_vertices[vertex_index].y);
		frustum->world_bounds.z1 = MAX(frustum->world_bounds.z1, frustum->world_vertices[vertex_index].z);
	}

	if (projection)
	{
		real_plane3d clip_plane;

		if (camera->z_near==0.0f)
		{
			matrix4x3_transform_plane(&frustum->world_to_view, &camera->mirror_plane, &clip_plane);
		}
		else
		{
			clip_plane.n.i = 0.0f;
			clip_plane.n.j = 0.0f;
			clip_plane.n.k = 1.0f;
			clip_plane.d = -camera->z_near;
		}

		{
			real zn = -clip_plane.d/clip_plane.n.k;
			real zf = camera->z_far;
			real z_scale = zf/((zf-zn)*(1.0f+fabs(clip_plane.n.i/clip_plane.n.k)+fabs(clip_plane.n.j/clip_plane.n.k)));

			clip_plane.n.i = z_scale*clip_plane.n.i/clip_plane.n.k;
			clip_plane.n.j = z_scale*clip_plane.n.j/clip_plane.n.k;
			clip_plane.n.k = z_scale;
			clip_plane.d = -z_scale*zn;
			if (clip_plane.d>0.0f && camera->z_near==0.0f)
			{
				clip_plane.n.i = -clip_plane.n.i;
				clip_plane.n.j = -clip_plane.n.j;
				clip_plane.n.k = -clip_plane.n.k;
				clip_plane.d = -clip_plane.d;
			}
		}

		csmemset(frustum->projection_matrix, 0, sizeof(frustum->projection_matrix));
		frustum->projection_matrix[0][0] = x_scale;
		frustum->projection_matrix[0][2] = -clip_plane.n.i;
		frustum->projection_matrix[1][1] = y_scale;
		frustum->projection_matrix[1][2] = -clip_plane.n.j;
		frustum->projection_matrix[2][0] = -center_x;
		frustum->projection_matrix[2][1] = -center_y;
		frustum->projection_matrix[2][2] = -clip_plane.n.k;
		frustum->projection_matrix[2][3] = -1.0f;
		frustum->projection_matrix[3][2] = clip_plane.d;
		frustum->projection_valid = TRUE;
		frustum->projection_world_to_screen.i = x_scale*viewport_width*0.5f;
		frustum->projection_world_to_screen.j = y_scale*viewport_height*0.5f;
	}
	else
	{
		csmemset(frustum->projection_matrix, 0, sizeof(frustum->projection_matrix));
		csmemset(&frustum->projection_world_to_screen, 0, sizeof(frustum->projection_world_to_screen));
		frustum->projection_valid = FALSE;
	}

	warning_id = 0;
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[0], &frustum->world_vertices[0])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[0], &frustum->world_vertices[2])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[0], &frustum->world_vertices[4])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[1], &frustum->world_vertices[1])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[1], &frustum->world_vertices[3])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[1], &frustum->world_vertices[4])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[2], &frustum->world_vertices[0])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[2], &frustum->world_vertices[1])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[2], &frustum->world_vertices[4])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[3], &frustum->world_vertices[2])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[3], &frustum->world_vertices[3])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[3], &frustum->world_vertices[4])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[5], &frustum->world_vertices[0])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[5], &frustum->world_vertices[1])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[5], &frustum->world_vertices[2])));
	render_camera_warn_once(warning_id++, fabs(plane3d_distance_to_point(&frustum->world_planes[5], &frustum->world_vertices[3])));
	render_camera_warn_once(warning_id++, plane3d_distance_to_point(&frustum->world_planes[0], &frustum->world_midpoint));
	render_camera_warn_once(warning_id++, plane3d_distance_to_point(&frustum->world_planes[1], &frustum->world_midpoint));
	render_camera_warn_once(warning_id++, plane3d_distance_to_point(&frustum->world_planes[2], &frustum->world_midpoint));
	render_camera_warn_once(warning_id++, plane3d_distance_to_point(&frustum->world_planes[3], &frustum->world_midpoint));
	render_camera_warn_once(warning_id++, plane3d_distance_to_point(&frustum->world_planes[4], &frustum->world_midpoint));
	render_camera_warn_once(warning_id++, plane3d_distance_to_point(&frustum->world_planes[5], &frustum->world_midpoint));

	return;
}
