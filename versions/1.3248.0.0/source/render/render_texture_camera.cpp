#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_texture_camera.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_texture_camera.cpp"

/* ---------- types */

struct s_render_texture_camera_globals
{
	long object_index;
	char object_name[32];
	string_id marker_name;
	real vertical_field_of_view_degrees;
	bool warned_about_missing_marker;
	bool warned_about_multiple_markers;
};

/* ---------- globals */

real g_render_texture_camera_scale = 1.0f;
s_render_texture_camera_globals render_texture_camera_globals;
bool g_render_texture_camera_view;

/* ---------- code */

bool render_texture_camera_is_active(void)
{
	return render_texture_camera_globals.object_index != NONE && render_texture_camera_globals.object_index != 0;
}
