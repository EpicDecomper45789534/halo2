#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "effects/contrail_definitions.h"
#include "effects/contrails.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynavobgeom.h"
#include "render/render.h"
#include "render/render_contrails.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_contrails.cpp"

/* ---------- types */

struct s_contrail_vertex
{
	c_vertex_fragment_real_vector3d position;
	c_vertex_fragment_real_vector2d texcoord;
	c_vertex_fragment_color color;
};

struct s_contrail_submit_context
{
	contrail_datum *contrail;
	contrail_definition *definition;
	short instance_index;
	shader_effect *shader;
	bool compute_normals;
	long vertex_count;
	long bitmap_group_index;
	long bitmap_index;
};

/* ---------- prototypes */

void render_contrail_begin_proc(byte *context);

/* ---------- private code */

void render_contrail_begin_proc(byte *context)
{
	s_contrail_submit_context *submit_context = (s_contrail_submit_context *)context;

	rasterizer_submit_legacy_shader((shader const *)submit_context->shader, submit_context->bitmap_group_index, submit_context->bitmap_index, 0, 0);
}
