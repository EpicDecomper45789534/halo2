#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/observer.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "objects/chocolate_mountain.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_prt.h"
#include "render/render_sky.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
/* The original sees a type aligned to 16 here, so that cl passes no parameter in ebx; which of its headers brings it is not known. */
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\object_lights.cpp"

enum
{
	NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS = 5
};

enum
{
	_fake_lightprobe_axis_forward = 0,
	_fake_lightprobe_axis_backward,
	_fake_lightprobe_axis_left,
	_fake_lightprobe_axis_right,
	k_number_of_fake_lightprobe_axes
};

/* ---------- macros */

#define PIN_REAL_RGB_COLOR(color) \
	(color).red = PIN((color).red, 0.0f, 1.0f); \
	(color).green = PIN((color).green, 0.0f, 1.0f); \
	(color).blue = PIN((color).blue, 0.0f, 1.0f)

#define DISTANT_LIGHTING_FAILED(result) \
	((result) == _distant_lighting_result_temporary_failure || \
	(result) == _distant_lighting_result_failure || \
	(result) == _distant_lighting_result_hit_but_failure)

/* ---------- types */

struct compressed_uv
{
	short u;
	short v;
};

struct compressed_vertex_color
{
	byte red;
	byte green;
	byte blue;
	byte alpha;
};

/* ---------- structures */

/* An original bug: this file reads the compressed weights in steps of ten bytes, render_model_definitions.cpp writes twelve. The name is a guess. */
struct s_compressed_pca_vertex_old
{
	short cluster_index;
	short weights[k_pca_weights_per_vertex];
};

/* ---------- prototypes */

inline bool sample_lightmap(geometry_lightmap_lookup const &geometry, real_rgb_color *lightmap_sample, real *fake_sun);

/* ---------- globals */

render_lighting const default_object_lighting =
{
	{ 0.2f, 0.2f, 0.2f },
	{ 0.0f, 0.0f, -1.0f },
	1.0f,
	1.0f,
	{
		{ { 1.0f, 1.0f, 1.0f }, { -0.577f, -0.577f, -0.577f } },
		{ { 0.4f, 0.4f, 0.5f }, { 0.0f, 0.0f, 1.0f } }
	}
};

static real_vector3d const lightmap_sample_raycast_down = { 0.0f, 0.0f, -10.0f };

static real_vector3d const lightmap_sample_raycast_sideways[NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS] =
{
	{ -10.0f, 0.0f, 0.0f },
	{ 10.0f, 0.0f, 0.0f },
	{ 0.0f, -10.0f, 0.0f },
	{ 0.0f, 10.0f, 0.0f },
	{ 0.0f, 0.0f, -40.0f }
};

real object_light_ambient_base = 0.03f;
real object_light_distant_light_base = 0.5f / 255.0f;
real object_light_ambient_scale = 0.8f;
real object_light_secondary_scale = 2.0f;
real object_light_secondary_direction_lerp = 0.5f;
real object_light_accuracy_lower_bound = 0.05f;
real object_light_accuracy_upper_bound = 0.95f;
real object_light_accuracy_exponent = 0.5f;
bool object_light_interpolate = true;
real_rgb_color object_light_fake_sun_color = { 0.4f, 0.4f, 0.36f };
bool object_light_new = true;
real object_light_ambient_brightness = 0.4f;
real object_light_primary_brightness = 0.8f;
real object_light_secondary_brightness = 0.8f;
real object_light_primary_exclusion_cone_lower_bound = 15.0f;
real object_light_primary_exclusion_cone_upper_bound = 30.0f;
real object_light_secondary_exclusion_cone_lower_bound = 15.0f;
real object_light_secondary_exclusion_cone_upper_bound = 80.0f;
real object_light_secondary_rotation = 5.0f;

static profile_section profile_section_distant_lighting_at_point_tv = { "distant_lighting_at_point_tv", NONE, true };
static profile_section profile_section_distant_lighting_at_point = { "distant_lighting_at_point", NONE, true };

bool debug_lightmap_sampling = false;
bool debug_object_lights = false;

/* ---------- code */

real object_get_self_illumination(long object_index)
{
	object_datum const *object = object_get(object_index);
	real self_illumination = 0.0f;
	s_object_attachment *object_attachment_references;
	long attachment_count;

	object_attachment_references = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 206, object)->object.attachments, sizeof(s_object_attachment), &attachment_count);

	for (long attachment_index = 0; attachment_index < attachment_count; attachment_index++)
	{
		if (object_attachment_references[attachment_index].attachment_type == _object_attachment_type_light && object_attachment_references[attachment_index].attachment_index != NONE)
		{
			light_datum *light = DATUM_GET(light_data, object_attachment_references[attachment_index].attachment_index, light_datum);

			self_illumination += real_rgb_color_brightness(&light->state.diffuse_color);
		}
	}

	if (object->object.first_child_object_index != NONE)
	{
		self_illumination += object_get_self_illumination(object->object.first_child_object_index);
	}

	if (object->object.next_object_index != NONE)
	{
		self_illumination += object_get_self_illumination(object->object.next_object_index);
	}

	return self_illumination;
}

long lights_distant_lighting_from_geometry(geometry_lightmap_lookup &geometry, render_radiosity *radiosity, unsigned long flags, bool ignore_transparent_surfaces);

inline bool sample_lightmap(
	geometry_lightmap_lookup const &geometry,
	real_rgb_color *lightmap_sample,
	real *fake_sun);

long lights_distant_lighting_from_collision(
	collision_result const *collision,
	render_radiosity *radiosity)
{
	long lighting_result = _distant_lighting_result_failure;
	geometry_lightmap_lookup geometry;
	bool success = structure_get_geometry(collision, &geometry);

	if (success)
	{
		lighting_result = lights_distant_lighting_from_geometry(geometry, radiosity, 0, false);
	}

	return lighting_result;
}

void object_lights_debug_render(void)
{
	if (debug_lightmap_sampling)
	{
		render_debug_spray(lightmap_sample_debug_spray_proc, FLAG(_collision_test_structure_bit), 20, 20, NULL);
	}
}

void lightmap_sample_debug_spray_proc(
	collision_result *collision,
	void *userdata);

bool lightmap_sample_at_collision(
	collision_result const *collision,
	real_rgb_color *lightmap_color)
{
	geometry_lightmap_lookup geometry;
	bool success = false;
	real fake_sun;

	match_assert(THIS_FILE, 2240, collision);
	match_assert(THIS_FILE, 2241, lightmap_color);

	*lightmap_color = global_real_argb_black->rgb;
	fake_sun = 0.0f;

	if (global_structure_lightmap_get() && structure_render_surface_from_point_and_leaf(collision, &geometry, false))
	{
		/* an original bug: the result is not kept, so the function always returns false and decals never take the brightness of the lightmap */
		sample_lightmap(geometry, lightmap_color, &fake_sun);
	}

	return success;
}
