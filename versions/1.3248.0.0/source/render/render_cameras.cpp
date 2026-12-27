#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_cameras.cpp"

/* the names are guesses */
static real const k_split_screen_tall_field_of_view_scale = 0.8f;
static real const k_split_screen_wide_field_of_view_scale = 0.5f;

/* ---------- globals */

bool debug_no_frustum_clip = false;
bool debug_camera_projection = false;

/* ---------- public code */

void render_view_compute_placement(long view_index, long view_count, long arrangement, point2d const *view_array_size, point2d *out_view_location, point2d *out_view_size)
{
	/* The first view can take up two places. */
	long view_offset = 0;

	match_assert(THIS_FILE, 162, (view_count > 0) && (view_count <= 4));
	match_assert(THIS_FILE, 163, (view_index >= 0) && (view_index < view_count));
	match_assert(THIS_FILE, 164, view_array_size);
	match_assert(THIS_FILE, 165, (view_array_size->x >= 1) && (view_array_size->y >= 1));
	match_assert(THIS_FILE, 166, view_count <= view_array_size->x*view_array_size->y);
	match_assert(THIS_FILE, 167, view_count > (view_array_size->x - 1)*view_array_size->y);
	match_assert(THIS_FILE, 168, view_count > view_array_size->x*(view_array_size->y - 1));
	match_assert(THIS_FILE, 169, out_view_location);
	match_assert(THIS_FILE, 170, out_view_size);

	out_view_size->x = out_view_size->y = 1;

	if (view_count < view_array_size->x * view_array_size->y)
	{
		if (arrangement == _player_window_arrangement_vertical)
		{
			if (view_index == 0)
			{
				out_view_size->x = 2;
			}
			else
			{
				view_offset = 1;
			}
		}
		else
		{
			if (view_index == 0)
			{
				out_view_size->y = 2;
			}
			else
			{
				view_offset = view_index / view_array_size->x;
			}
		}
	}

	out_view_location->x = (short)((view_index + view_offset) % view_array_size->x);
	out_view_location->y = (short)((view_index + view_offset) / view_array_size->x);
}

bool render_camera_build_clipped_frustum_bounds(render_camera const *camera, real_rectangle2d const *clip, real_rectangle2d *frustum_bounds)
{
	bool zero_area = true;

	match_assert(THIS_FILE, 594, camera);
	match_assert(THIS_FILE, 595, clip);
	match_assert(THIS_FILE, 596, frustum_bounds);

	if (!debug_no_frustum_clip && clip->x0 < clip->x1 && clip->y0 < clip->y1)
	{
		real viewport_height_over_width = (real)(camera->viewport_bounds.y1 - camera->viewport_bounds.y0) / (real)(camera->viewport_bounds.x1 - camera->viewport_bounds.x0);
		real y_scale = 1.0f / tangent(camera->vertical_field_of_view * 0.5f);
		real x_scale = y_scale * viewport_height_over_width;

		frustum_bounds->x0 = x_scale * clip->x0;
		frustum_bounds->x1 = x_scale * clip->x1;
		frustum_bounds->y0 = y_scale * clip->y0;
		frustum_bounds->y1 = y_scale * clip->y1;
		zero_area = frustum_bounds->x0 >= frustum_bounds->x1 || frustum_bounds->y0 >= frustum_bounds->y1;
	}

	if (zero_area)
	{
		frustum_bounds->y0 = -1.0f;
		frustum_bounds->x0 = -1.0f;
		frustum_bounds->y1 = 1.0f;
		frustum_bounds->x1 = 1.0f;
	}

	return !zero_area;
}

real render_projection_cube_fraction(render_projection const *projection, real_rectangle3d const *bounds)
{
	real result = 0.0f;

	match_assert(THIS_FILE, 960, projection);
	match_assert(THIS_FILE, 961, bounds);
	match_assert(THIS_FILE, 962, bounds->x0<=bounds->x1);
	match_assert(THIS_FILE, 963, bounds->y0<=bounds->y1);
	match_assert(THIS_FILE, 964, bounds->z0<=bounds->z1);

	if (bounds->z0 >= 0.0f)
	{
		result = 0.0f;
	}
	else if (bounds->z1 >= 0.0f)
	{
		result = 1.0f;
	}
	else
	{
		real_rectangle2d bounds2d;
		real m00 = projection->projection_matrix[0][0];
		real m20 = projection->projection_matrix[2][0];
		real m11 = projection->projection_matrix[1][1];
		real m21 = projection->projection_matrix[2][1];
		real ooz0 = 1.0f / bounds->z0;
		real ooz1 = 1.0f / bounds->z1;

		match_assert(THIS_FILE, 985, projection->projection_matrix[1][0]==0.0f);
		match_assert(THIS_FILE, 986, projection->projection_matrix[3][0]==0.0f);
		match_assert(THIS_FILE, 987, projection->projection_matrix[0][1]==0.0f);
		match_assert(THIS_FILE, 988, projection->projection_matrix[3][1]==0.0f);
		match_assert(THIS_FILE, 989, projection->projection_matrix[0][3]==0.0f);
		match_assert(THIS_FILE, 990, projection->projection_matrix[1][3]==0.0f);
		match_assert(THIS_FILE, 991, projection->projection_matrix[3][3]==0.0f);

		bounds2d.x0 = MAX(MIN((m00 * bounds->x0 + m20 * bounds->z0) * (-ooz0), (m00 * bounds->x0 + m20 * bounds->z1) * (-ooz1)), -1.0f);
		bounds2d.y0 = MAX(MIN((m11 * bounds->y0 + m21 * bounds->z0) * (-ooz0), (m11 * bounds->y0 + m21 * bounds->z1) * (-ooz1)), -1.0f);
		bounds2d.x1 = MIN(MAX((m00 * bounds->x1 + m20 * bounds->z0) * (-ooz0), (m00 * bounds->x1 + m20 * bounds->z1) * (-ooz1)), 1.0f);
		bounds2d.y1 = MIN(MAX((m11 * bounds->y1 + m21 * bounds->z0) * (-ooz0), (m11 * bounds->y1 + m21 * bounds->z1) * (-ooz1)), 1.0f);
		result = MAX((bounds2d.x1 - bounds2d.x0) * (bounds2d.y1 - bounds2d.y0) / 4.0f, 0.0f);
	}

	return result;
}

bool render_camera_world_to_screen(render_camera const *camera, render_projection const *projection, real_point3d const *world_point, real_point2d *screen_point)
{
	real_point3d view_point;

	match_assert(THIS_FILE, 1170, camera);
	match_assert(THIS_FILE, 1171, projection);
	match_assert(THIS_FILE, 1172, world_point);
	match_assert(THIS_FILE, 1173, screen_point);

	matrix4x3_transform_point(&projection->world_to_view, world_point, &view_point);
	return render_camera_view_to_screen(camera, projection, NULL, &view_point, screen_point);
}

bool render_camera_view_to_screen(render_camera const *camera, render_projection const *projection, rectangle2d const *render_pixel_bounds, real_point3d const *view_point, real_point2d *screen_point)
{
	bool on_screen = false;

	match_assert(THIS_FILE, 1188, camera);
	match_assert(THIS_FILE, 1189, projection);
	match_assert(THIS_FILE, 1190, view_point);
	match_assert(THIS_FILE, 1191, screen_point);

	if (render_pixel_bounds == NULL)
	{
		render_pixel_bounds = &camera->viewport_bounds;
	}

	if (view_point->z < 0.0f)
	{
		real width = (real)(render_pixel_bounds->x1 - render_pixel_bounds->x0);
		real height = (real)(render_pixel_bounds->y1 - render_pixel_bounds->y0);
		real oow = -1.0f / view_point->z;

		screen_point->x = (view_point->x * projection->projection_matrix[0][0] + view_point->z * projection->projection_matrix[2][0]) * oow;
		screen_point->y = -oow * (view_point->y * projection->projection_matrix[1][1] + view_point->z * projection->projection_matrix[2][1]);
		if (screen_point->x >= -1.0f && screen_point->x <= 1.0f && screen_point->y >= -1.0f && screen_point->y <= 1.0f)
		{
			on_screen = true;
		}
		screen_point->x = (real)render_pixel_bounds->x0 + (0.5f * screen_point->x + 0.5f) * width;
		screen_point->y = (real)render_pixel_bounds->y0 + (0.5f * screen_point->y + 0.5f) * height;
	}
	else
	{
		screen_point->x = 0.0f;
		screen_point->y = 0.0f;
	}

	return on_screen;
}

void render_camera_screen_to_view(render_camera const *camera, render_projection const *projection, rectangle2d const *viewport_bounds, real_point2d const *screen_point, real_vector3d *view_vector)
{
	match_assert(THIS_FILE, 1235, camera);
	match_assert(THIS_FILE, 1236, projection);
	match_assert(THIS_FILE, 1237, screen_point);
	match_assert(THIS_FILE, 1238, view_vector);

	if (viewport_bounds == NULL)
	{
		viewport_bounds = &camera->viewport_bounds;
	}

	real width = (real)(viewport_bounds->x1 - viewport_bounds->x0);
	real height = (real)(viewport_bounds->y1 - viewport_bounds->y0);
	real_point2d normalized_point;

	normalized_point.x = 2.0f * (screen_point->x / width - (real)viewport_bounds->x0 - 0.5f);
	normalized_point.y = 2.0f * (screen_point->y / height - (real)viewport_bounds->y0 - 0.5f);
	view_vector->i = (normalized_point.x - projection->projection_matrix[2][0]) / projection->projection_matrix[0][0];
	view_vector->j = -(normalized_point.y + projection->projection_matrix[2][1]) / projection->projection_matrix[1][1];
	view_vector->k = -1.0f;
}

void render_debug_camera_projection(void)
{
	if (debug_camera_projection)
	{
		render_camera const *camera = &render.camera;
		render_projection const *projection = &render.projection;
		real_point3d projection_grid[3][3];
		long i;
		long j;

		for (j = 0; j < 3; j++)
		{
			for (i = 0; i < 3; i++)
			{
				set_real_point3d(
					&projection_grid[i][j],
					(real)(i - 1) * tangent(camera->vertical_field_of_view * 0.5f) * (real)(camera->window_bounds.x1 - camera->window_bounds.x0) / (real)(camera->window_bounds.y1 - camera->window_bounds.y0),
					(real)(j - 1) * tangent(camera->vertical_field_of_view * 0.5f),
					-1.0f);
				matrix4x3_transform_point(&projection->view_to_world, &projection_grid[i][j], &projection_grid[i][j]);
			}
		}

		for (j = 0; j < 3; j++)
		{
			for (i = 0; i < 3; i++)
			{
				render_debug_line(true, &projection_grid[i][0], &projection_grid[j][2], global_real_argb_red);
				render_debug_line(true, &projection_grid[0][i], &projection_grid[2][j], global_real_argb_red);
			}
		}
	}
}
