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

long lights_flying_lighting_at_point(long flags, long object_index, real_point3d const *position, render_radiosity *radiosity);
long lights_distant_lighting_at_point(long flags, long object_index, bool ignore_non_prt_objects, real_point3d const *position, render_radiosity *radiosity, real_vector3d *override_direction);
void real_vector3d_exclude_from_up_by_angle(
	real_vector3d *vector,
	real angle,
	real_vector3d *result);


bool lights_prepare_for_object_static(long object_index, bool ignore_non_prt_objects, render_radiosity *radiosity)
{
	bool failed = false;

	if (rasterizer_lightmaps_available())
	{
		object_datum *object = object_get(object_index);
		object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 285, definition);
		unsigned long flags = 0;
		long result;
		bool lighting_is_current = false;

		if (!object->object.flags.test(_object_static_lighting_recompute_bit))
		{
			lighting_is_current = true;
		}

		match_assert(THIS_FILE, 298, radiosity);

		if (object->object.flags.test(_object_static_lighting_raycast_sideways_bit))
		{
			SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
		}

		if (definition->object.flags.test(_object_searches_lightmaps_on_failure_bit))
		{
			SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
		}

		result = lights_distant_lighting_at_point(flags, object_index, ignore_non_prt_objects, &object->object.bounding_sphere_center, radiosity, NULL);

		if (DISTANT_LIGHTING_FAILED(result))
		{
			failed = true;
		}

		if (failed && TEST_FLAG(flags, _distant_lighting_raycast_sideways_bit))
		{
			SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, false);

			result = lights_distant_lighting_at_point(flags, object_index, ignore_non_prt_objects, &object->object.bounding_sphere_center, radiosity, NULL);

			if (DISTANT_LIGHTING_FAILED(result))
			{
				failed = true;
			}
		}

		if (failed && result != _distant_lighting_result_hit_but_failure)
		{
			bool flying = false;

			if (definition->object.type == _object_type_vehicle)
			{
				vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(object_index, _object_mask_vehicle);
				vehicle_definition *vehicle_definition = (::vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

				if (TEST_MASK(FLAG(vehicle_definition->vehicle.type), FLAG(_vehicle_type_human_plane) | FLAG(_vehicle_type_alien_fighter)))
				{
					flying = true;
				}
			}
			else if (definition->object.type == _object_type_biped)
			{
				if (biped_get_movement_type(object_index) == c_character_physics_component::_mode_flying)
				{
					flying = true;
				}
			}
			else if (definition->object.type == _object_type_creature)
			{
				creature_datum *creature = creature_get(object_index);
				creature_definition *creature_definition = (::creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);

				if (creature_definition->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
				{
					flying = true;
				}
			}

			if (flying)
			{
				result = lights_flying_lighting_at_point(flags, object_index, &object->object.bounding_sphere_center, radiosity);

				if (DISTANT_LIGHTING_FAILED(result))
				{
					failed = true;
				}
				else
				{
					failed = false;
				}
			}
		}
	}

	return !failed;
}

bool lights_get_cluster_data(structure_cluster_data const **cluster_data, geometry_lightmap_lookup const *geometry)
{
	bool result = false;
	structure_bsp *structure = global_structure_bsp_get();
	structure_instanced_geometry_definition *instance_definition = NULL;
	structure_instanced_geometry_instance *instance = NULL;

	match_assert(THIS_FILE, 483, cluster_data);

	if (geometry->instance_index != NONE)
	{
		instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, geometry->instance_index, structure_instanced_geometry_instance);
		match_assert(THIS_FILE, 488, instance);
		instance_definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);
		match_assert(THIS_FILE, 490, instance_definition);

		if (geometry_cache_block_load(&instance_definition->block_info))
		{
			result = true;
			*cluster_data = TAG_BLOCK_GET_ELEMENT(&instance_definition->render_data, 0, structure_cluster_data);
		}
	}
	else if (geometry->object_index != NONE)
	{
	}
	else
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 511, structure)->clusters, geometry->cluster_index, structure_cluster);

		if (geometry_cache_block_load(&cluster->block_info))
		{
			result = true;
			*cluster_data = structure_bsp_cluster_get_cached_data(cluster);
		}
	}

	return result;
}

bool get_chocolate_mountain_lighting(
	long flags,
	long object_type,
	render_radiosity *radiosity,
	render_lighting *lighting,
	real_rgb_color *diffuse_color,
	real_rgb_color *lightmap_color,
	s_global_lighting_variables *global_lighting)
{
	match_assert(THIS_FILE, 1709, radiosity && lighting && diffuse_color && lightmap_color && global_lighting);

	s_lighting_variables const *lighting_model = NULL;
	bool result = false;

	for (long i = 0; i < global_lighting->lighting_variables.count; i++)
	{
		s_lighting_variables const *variables = TAG_BLOCK_GET_ELEMENT(&global_lighting->lighting_variables, i, s_lighting_variables);

		if (TEST_BIT(variables->object_type_flags, object_type + _global_lighting_variables_first_object_type_bit) ||
			TEST_BIT(variables->object_type_flags, _global_lighting_variables_all_objects_bit))
		{
			match_vwarn(THIS_FILE, 1721, !lighting_model, "Two lighting models with same object type\n");
			lighting_model = variables;
		}
	}

	if (lighting_model)
	{
		real_rgb_color local_lightmap_color = *lightmap_color;
		real_vector3d radiosity_normal = radiosity->incident_radiosity_vector;
		real radiosity_accuracy = magnitude3d(&radiosity->incident_radiosity_vector);
		real lightmap_offset = lighting_model->lightmap_brightness_offset;

		lighting->radiosity_accuracy = radiosity_accuracy;
		normalize3d(&radiosity_normal);
		local_lightmap_color.red += lightmap_offset;
		local_lightmap_color.green += lightmap_offset;
		local_lightmap_color.blue += lightmap_offset;

		/* primary light */
		{
			real_rgb_color primary_lightmap_color;

			primary_lightmap_color.red = PIN(local_lightmap_color.red, lighting_model->primary_light.minimum_lightmap_color.red, lighting_model->primary_light.maximum_lightmap_color.red);
			primary_lightmap_color.green = PIN(local_lightmap_color.green, lighting_model->primary_light.minimum_lightmap_color.green, lighting_model->primary_light.maximum_lightmap_color.green);
			primary_lightmap_color.blue = PIN(local_lightmap_color.blue, lighting_model->primary_light.minimum_lightmap_color.blue, lighting_model->primary_light.maximum_lightmap_color.blue);
			lighting->distant_lights[0].color = primary_lightmap_color;
			real_vector3d_exclude_from_up_by_angle(&radiosity_normal, k_degrees_to_radians * lighting_model->primary_light.exclusion_angle_from_up, &lighting->distant_lights[0].direction);
			negate_vector3d(&lighting->distant_lights[0].direction, &lighting->distant_lights[0].direction);
		}

		/* secondary light */
		{
			real squared_accuracy = radiosity_accuracy * radiosity_accuracy;
			real_rgb_color diffuse_modified;
			real_rgb_color secondary_lightmap_color;

			secondary_lightmap_color.red = PIN(local_lightmap_color.red, lighting_model->secondary_light.minimum_lightmap_color.red, lighting_model->secondary_light.maximum_lightmap_color.red);
			secondary_lightmap_color.green = PIN(local_lightmap_color.green, lighting_model->secondary_light.minimum_lightmap_color.green, lighting_model->secondary_light.maximum_lightmap_color.green);
			secondary_lightmap_color.blue = PIN(local_lightmap_color.blue, lighting_model->secondary_light.minimum_lightmap_color.blue, lighting_model->secondary_light.maximum_lightmap_color.blue);
			diffuse_modified.red = PIN(diffuse_color->red, lighting_model->secondary_light.minimum_diffuse_color.red, lighting_model->secondary_light.maximum_diffuse_color.red);
			diffuse_modified.green = PIN(diffuse_color->green, lighting_model->secondary_light.minimum_diffuse_color.green, lighting_model->secondary_light.maximum_diffuse_color.green);
			diffuse_modified.blue = PIN(diffuse_color->blue, lighting_model->secondary_light.minimum_diffuse_color.blue, lighting_model->secondary_light.maximum_diffuse_color.blue);

			lighting->distant_lights[1].color.red = secondary_lightmap_color.red * diffuse_modified.red;
			lighting->distant_lights[1].color.green = secondary_lightmap_color.green * diffuse_modified.green;
			lighting->distant_lights[1].color.blue = secondary_lightmap_color.blue * diffuse_modified.blue;
			lighting->distant_lights[1].color.red = lighting->distant_lights[1].color.red * squared_accuracy;
			lighting->distant_lights[1].color.green = lighting->distant_lights[1].color.green * squared_accuracy;
			lighting->distant_lights[1].color.blue = lighting->distant_lights[1].color.blue * squared_accuracy;
			lighting->distant_lights[1].color.red = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.red + lighting->distant_lights[1].color.red;
			lighting->distant_lights[1].color.green = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.green + lighting->distant_lights[1].color.green;
			lighting->distant_lights[1].color.blue = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.blue + lighting->distant_lights[1].color.blue;
			lighting->distant_lights[1].direction = lighting->distant_lights[0].direction;
			negate_vector3d(&lighting->distant_lights[1].direction, &lighting->distant_lights[1].direction);
			rotate_vector_about_axis(
				&lighting->distant_lights[1].direction,
				global_up3d,
				sine(k_degrees_to_radians * lighting_model->secondary_light.z_axis_rotation),
				cosine(k_degrees_to_radians * lighting_model->secondary_light.z_axis_rotation));
		}

		lighting->ambient_color.red = PIN(local_lightmap_color.red, lighting_model->ambient_light.minimum_lightmap_color.red, lighting_model->ambient_light.maximum_lightmap_color.red);
		lighting->ambient_color.green = PIN(local_lightmap_color.green, lighting_model->ambient_light.minimum_lightmap_color.green, lighting_model->ambient_light.maximum_lightmap_color.green);
		lighting->ambient_color.blue = PIN(local_lightmap_color.blue, lighting_model->ambient_light.minimum_lightmap_color.blue, lighting_model->ambient_light.maximum_lightmap_color.blue);

		/* shadow */
		{
			real shadow_k = -0.75f;
			real brightness;
			real primary_scale;
			real secondary_scale;

			negate_vector3d(&radiosity_normal, &lighting->shadow_vector);
			if (lighting->shadow_vector.k > shadow_k)
			{
				lighting->shadow_vector.k = PIN(lighting->shadow_vector.k, -1.0f, shadow_k);
				normalize3d(&lighting->shadow_vector);
			}

			brightness = (0.3f * lightmap_color->red + 0.59f * lightmap_color->green + 0.11f * lightmap_color->blue) * 2.0f;
			brightness = PIN(brightness, 0.0f, 1.0f);
			lighting->shadow_opacity = lighting_model->lightmap_shadows.function.map_to_output_range(lighting_model->lightmap_shadows.function.evaluate(brightness, 1.0f));

			primary_scale = lighting_model->primary_light.function.map_to_output_range(lighting_model->primary_light.function.evaluate(radiosity_accuracy, 1.0f));
			secondary_scale = lighting_model->secondary_light.function.map_to_output_range(lighting_model->secondary_light.function.evaluate(radiosity_accuracy, 1.0f));
			scale_vector3d((real_vector3d *)&lighting->distant_lights[0].color, primary_scale, (real_vector3d *)&lighting->distant_lights[0].color);
			scale_vector3d((real_vector3d *)&lighting->distant_lights[1].color, secondary_scale, (real_vector3d *)&lighting->distant_lights[1].color);
		}

		/* ambient light */
		{
			real brightness = real_rgb_color_brightness(&local_lightmap_color);
			real ambient_maximum = 1.4f;
			real ambient_scale;
			real multiplier = 1.0f - (radiosity_accuracy * 0.1f + 0.6f);

			ambient_scale = lighting_model->ambient_light.function.map_to_output_range(lighting_model->ambient_light.function.evaluate(brightness, 1.0f));

			multiplier = ambient_scale * ambient_maximum * multiplier;
			scale_vector3d((real_vector3d *)&lighting->ambient_color, multiplier, (real_vector3d *)&lighting->ambient_color);
		}

		result = true;
	}

	return result;
}

void build_distant_lights(
	long flags,
	long object_type,
	render_radiosity *radiosity,
	render_lighting *lighting)
{
	real_vector3d radiosity_normal;
	real_rgb_color lightmap_color;
	real_rgb_color diffuse_color;
	real_rgb_color tiny_grey = { 0.0f, 0.0f, 0.0f };
	real radiosity_accuracy = magnitude3d(&radiosity->incident_radiosity_vector);
	bool character_or_weapon = false;
	scenario *scenario = global_scenario_get();
	bool used_global_lighting = false;
	s_global_lighting_variables *global_lighting = NULL;

	if (object_type == _object_type_biped || object_type == _object_type_vehicle || object_type == _object_type_weapon)
	{
		character_or_weapon = true;
	}

	radiosity_normal = radiosity->incident_radiosity_vector;
	lighting->radiosity_accuracy = normalize3d(&radiosity_normal);
	pixel32_to_real_rgb_color(radiosity->diffuse_color, &diffuse_color);
	pixel32_to_real_rgb_color(radiosity->lightmap_color, &lightmap_color);

	if (scenario->global_lighting.index != NONE)
	{
		global_lighting = (s_global_lighting_variables *)tag_get(GLOBAL_LIGHTING_VARIABLES_TAG, scenario->global_lighting.index);
	}
	else
	{
		global_lighting = (s_global_lighting_variables *)tag_get(GLOBAL_LIGHTING_VARIABLES_TAG, scenario_get_game_globals()->default_global_lighting.index);
	}

	if (global_lighting)
	{
		used_global_lighting = get_chocolate_mountain_lighting(flags, object_type, radiosity, lighting, &diffuse_color, &lightmap_color, global_lighting);
	}

	if (!used_global_lighting)
	{
		lighting->distant_lights[0].color = lightmap_color;
		/* an original bug: the angle is in degrees, the function takes radians; the cosine is negative and the light always gets the same slope, turned upside down */
		real_vector3d_exclude_from_up_by_angle(&radiosity_normal, object_light_primary_exclusion_cone_lower_bound, &lighting->distant_lights[0].direction);
		negate_vector3d(&lighting->distant_lights[0].direction, &lighting->distant_lights[0].direction);

		/* secondary light */
		{
			real const secondary_brightness = 2.0f;
			real const intensity = 1.0f;
			real squared_accuracy = radiosity_accuracy * radiosity_accuracy;
			real_rgb_color diffuse_modified = diffuse_color;

			diffuse_modified.red = PIN(diffuse_modified.red, 0.25, 0.75);
			diffuse_modified.green = PIN(diffuse_modified.green, 0.25, 0.75);
			diffuse_modified.blue = PIN(diffuse_modified.blue, 0.25, 0.75);

			lighting->distant_lights[1].color.red = 2.0f * PIN(intensity * secondary_brightness * lightmap_color.red * diffuse_modified.red, 0.0f, 1.0f);
			lighting->distant_lights[1].color.green = 2.0f * PIN(intensity * secondary_brightness * lightmap_color.green * diffuse_modified.green, 0.0f, 1.0f);
			lighting->distant_lights[1].color.blue = 2.0f * PIN(intensity * secondary_brightness * lightmap_color.blue * diffuse_modified.blue, 0.0f, 1.0f);
			lighting->distant_lights[1].color.red = MAX(lighting->distant_lights[1].color.red, tiny_grey.red);
			lighting->distant_lights[1].color.green = MAX(lighting->distant_lights[1].color.green, tiny_grey.green);
			lighting->distant_lights[1].color.blue = MAX(lighting->distant_lights[1].color.blue, tiny_grey.blue);
			lighting->distant_lights[1].color.red = lighting->distant_lights[1].color.red * squared_accuracy;
			lighting->distant_lights[1].color.green = lighting->distant_lights[1].color.green * squared_accuracy;
			lighting->distant_lights[1].color.blue = lighting->distant_lights[1].color.blue * squared_accuracy;
			lighting->distant_lights[1].color.red = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.red + lighting->distant_lights[1].color.red;
			lighting->distant_lights[1].color.green = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.green + lighting->distant_lights[1].color.green;
			lighting->distant_lights[1].color.blue = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.blue + lighting->distant_lights[1].color.blue;
			lighting->distant_lights[1].direction = lighting->distant_lights[0].direction;
			negate_vector3d(&lighting->distant_lights[1].direction, &lighting->distant_lights[1].direction);
			rotate_vector_about_axis(
				&lighting->distant_lights[1].direction,
				global_up3d,
				sine(k_degrees_to_radians * object_light_secondary_rotation),
				cosine(k_degrees_to_radians * object_light_secondary_rotation));
		}

		lighting->ambient_color = lightmap_color;
		negate_vector3d(&radiosity_normal, &lighting->shadow_vector);
		lighting->shadow_vector.k = lighting->shadow_vector.k * 2.0f;
		normalize3d(&lighting->shadow_vector);

		/* ambient light */
		{
			real ambient_minimum = 0.7f;
			real ambient_maximum = 1.18f;
			real brightness = real_rgb_color_brightness(&lightmap_color);
			real ambient_brightness;
			real multiplier;

			if (!character_or_weapon)
			{
				ambient_minimum = 0.7f;
				ambient_maximum = 0.75f;
			}

			multiplier = 1.0f - (radiosity_accuracy * 0.1f + 0.6f);
			ambient_brightness = (ambient_maximum - ambient_minimum) * brightness + ambient_minimum;
			multiplier = multiplier * ambient_brightness;
			scale_vector3d((real_vector3d *)&lighting->ambient_color, multiplier, (real_vector3d *)&lighting->ambient_color);
		}

		scale_vector3d((real_vector3d *)&lighting->distant_lights[0].color, radiosity_accuracy * 0.05f + 0.4f, (real_vector3d *)&lighting->distant_lights[0].color);
		scale_vector3d((real_vector3d *)&lighting->distant_lights[1].color, 0.4f - radiosity_accuracy * 0.05f, (real_vector3d *)&lighting->distant_lights[1].color);
		lighting->shadow_opacity = 1.0f;
	}

	PIN_REAL_RGB_COLOR(lighting->distant_lights[0].color);
	PIN_REAL_RGB_COLOR(lighting->distant_lights[1].color);
	PIN_REAL_RGB_COLOR(lighting->ambient_color);
}
