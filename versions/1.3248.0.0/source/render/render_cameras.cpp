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
