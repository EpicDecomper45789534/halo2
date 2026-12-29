/*
OBJECT_LIGHTS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_lights.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps.h"
#include "cache/xbox_texture_cache.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "interface/first_person_weapons.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/light_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_lights.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_render.h"
#include "structures/structure_visibility.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\object_lights.c"

#define _one_over_root2 0.70710677f

enum
{
	MAXIMUM_LIGHTS_PER_MAP = 896,
	MAXIMUM_LIGHTS_PER_SCENE = 128,
	MAXIMUM_LENS_FLARES_PER_SCENE = 8,
	MAXIMUM_LIGHT_CLUSTERS = 512,
	MAXIMUM_LIGHTS_PER_POINT = 2,
	NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS = 4,
	NUMBER_OF_STATIC_LIGHTING_SAMPLES = 4
};

/* point_light.flags */
enum
{
	_point_light_dynamic_bit = 0,
	_point_light_connects_to_map_bit,
	_point_light_connected_to_map_bit,
	_point_light_attached_to_first_person_weapon_bit
};

/* lights_distant_lighting_at_point() */
enum
{
	_distant_lighting_raycast_sideways_bit = 0,
	_distant_lighting_block_on_textures_bit,
	_distant_lighting_artificially_bright_bit
};

/* ---------- macros */

#define add_rgb_colors(result, color) \
	{ \
		(result).red += (color).red; \
		(result).green += (color).green; \
		(result).blue += (color).blue; \
	}

#define scale_rgb_color(color, scale) \
	{ \
		(color).red *= (scale); \
		(color).green *= (scale); \
		(color).blue *= (scale); \
	}

/* ---------- types */

struct point_light
{
	short identifier;
	word flags;
	long definition_index;
	long rasterizer_light_index;
	long marker;
	long first_cluster_reference_index;
	real_rgb_color color;
	real_rgb_color lens_flare_color;
	long object_index;
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real radius;
	long creation_time;                           /* NONE for a light attached to an object */
	union
	{
		struct
		{
			short node_index;
			real_point3d node_relative_position;
			real_vector3d node_relative_forward;
			real scale;
		} unattached;
		struct
		{
			short attachment_index;
			short function_index;
			short change_color_index;
		} attached;
	} source;
};

struct lights_globals_definition
{
	boolean marker_initialized;
	long marker;
	short light_count;
	long light_indices[MAXIMUM_LIGHTS_PER_SCENE];
	struct rasterizer_lens_flare_submit_parameters lens_flares[MAXIMUM_LENS_FLARES_PER_SCENE];
	short lens_flare_count;
};

struct lights_game_globals_definition
{
	boolean render_lights;
	byte pad[3];
};

/* ---------- prototypes */

static boolean should_render_lights(void);
static short light_build_cluster_array(long light_index, short maximum_count, short *cluster_indices);
static real light_attenuation(real radius, real distance);
static void brighten_real_rgb_color(real_rgb_color *color, real fraction);
static long cluster_get_first_light(long *state, short cluster_index);
static long cluster_get_next_light(long *state);
static void light_marker_begin(void);
static boolean light_unmarked(long light_index);
static boolean light_mark(long light_index);
static void light_marker_end(void);
static void render_debug_light(long light_index);
static void find_point_lights_for_object_in_cluster(long object_index, short cluster_index, real_point3d const *point, real radius, long *light_indices, real *light_brightness, real *light_attenuations, short *light_count, short maximum_count);
static void build_distant_lights(long flags, real_vector3d const *surface_normal, real_rgb_color const *diffuse_color, real_vector3d const *radiosity_normal, real radiosity_accuracy, real_rgb_color const *lightmap_color, struct render_lighting *lighting);
static void light_compute_bounding_sphere(long light_index, boolean maximum, real_point3d *position, real *radius, boolean specular, boolean lens_flare);
static void light_get_bounding_sphere(long light_index, real_point3d *position, real *radius);

/* ---------- globals */

real object_light_ambient_base = 0.03f;
real object_light_ambient_scale = 0.4f;
real object_light_secondary_scale = 1.0f;
boolean object_light_interpolate = TRUE;

struct lights_game_globals_definition *lights_game_globals = NULL;

boolean debug_lights;
boolean debug_object_lights;
struct lights_globals_definition lights_globals;
struct cluster_partition light_cluster_partition;
struct data_array *light_data;

static struct render_lighting const default_object_lighting =
{
	{ 0.2f, 0.2f, 0.2f },
	2,
	0,
	{
		{ { 1.0f, 1.0f, 1.0f }, { -0.577f, -0.577f, -0.577f } },
		{ { 0.4f, 0.4f, 0.5f }, { 0.0f, 0.0f, 1.0f } }
	},
	0,
	0,
	{ 0, 0 },
	{ 0.5f, 1.0f, 1.0f, 1.0f },
	{ 0.0f, 0.0f, -1.0f },
	{ 0.0f, 0.0f, 0.0f }
};

static real_vector3d const lightmap_sample_raycast_down = { 0.0f, 0.0f, -10.0f };

static real_vector3d const lightmap_sample_raycast_sideways[NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS] =
{
	{ -10.0f, 0.0f, 0.0f },
	{ 10.0f, 0.0f, 0.0f },
	{ 0.0f, -10.0f, 0.0f },
	{ 0.0f, 10.0f, 0.0f }
};

/* ---------- code */

__inline void sample_lightmap(
	struct structure_material const *material,
	struct bitmap_data const *bitmap,
	struct structure_surface const *surface,
	real s,
	real t,
	real_rgb_color *lightmap_sample)
{
	real_point2d triangle_lightmap_uvs[3];
	real_point2d lightmap_uv;

	match_assert(THIS_FILE, 143, material->lightmap_vertices.type==_rasterizer_vertex_type_environment_lightmap_uncompressed || material->lightmap_vertices.type==_rasterizer_vertex_type_environment_lightmap_compressed);

	environment_lightmap_vertex_compressed_get_texcoord((struct environment_lightmap_vertex_compressed const *)((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + material->vertices.count) + surface->vertex_indices[0], &triangle_lightmap_uvs[0]);
	environment_lightmap_vertex_compressed_get_texcoord((struct environment_lightmap_vertex_compressed const *)((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + material->vertices.count) + surface->vertex_indices[1], &triangle_lightmap_uvs[1]);
	environment_lightmap_vertex_compressed_get_texcoord((struct environment_lightmap_vertex_compressed const *)((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + material->vertices.count) + surface->vertex_indices[2], &triangle_lightmap_uvs[2]);

	shade_vector2d(&triangle_lightmap_uvs[0], &triangle_lightmap_uvs[1], &triangle_lightmap_uvs[2], s, t, &lightmap_uv);
	pixel32_to_real_rgb_color(bitmap_2d_get_pixel(bitmap, &lightmap_uv, 1.0f), lightmap_sample);
}

__inline void sample_diffuse_texture(
	struct structure_material const *material,
	struct bitmap_data const *bitmap,
	struct structure_surface const *surface,
	real s,
	real t,
	real_rgb_color *diffuse_sample)
{
	real_point2d triangle_diffuse_uvs[3];
	real_point2d diffuse_uv;

	match_assert(THIS_FILE, 167, material->vertices.type==_rasterizer_vertex_type_environment_uncompressed || material->vertices.type==_rasterizer_vertex_type_environment_compressed);

	environment_vertex_compressed_get_texcoord((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + surface->vertex_indices[0], &triangle_diffuse_uvs[0]);
	environment_vertex_compressed_get_texcoord((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + surface->vertex_indices[1], &triangle_diffuse_uvs[1]);
	environment_vertex_compressed_get_texcoord((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + surface->vertex_indices[2], &triangle_diffuse_uvs[2]);

	shade_vector2d(&triangle_diffuse_uvs[0], &triangle_diffuse_uvs[1], &triangle_diffuse_uvs[2], s, t, &diffuse_uv);
	pixel32_to_real_rgb_color(bitmap_2d_get_pixel(bitmap, &diffuse_uv, 0.3f), diffuse_sample);
}

static boolean should_render_lights(
	void)
{
	if (lights_game_globals->render_lights && game_engine_allow_dynamic_lighting())
	{
		return TRUE;
	}

	return FALSE;
}

void lights_initialize(
	void)
{
	light_data = game_state_data_new("lights", MAXIMUM_LIGHTS_PER_MAP, sizeof(struct point_light));
	lights_game_globals = (struct lights_game_globals_definition *)game_state_malloc("lights globals", NULL, sizeof(struct lights_game_globals_definition));

	match_assert(THIS_FILE, 194, light_data);
	match_assert(THIS_FILE, 195, lights_game_globals);

	lights_game_globals->render_lights = TRUE;

	if (light_data)
	{
		cluster_partition_new(&light_cluster_partition, "light");
	}
	else
	{
		error(_error_silent, "couldn't allocate memory for object lights.");
	}
}

void lights_dispose(
	void)
{
	cluster_partition_delete(&light_cluster_partition);
}

void lights_initialize_for_new_map(
	void)
{
	data_make_valid(light_data);
	lights_game_globals->render_lights = TRUE;
	cluster_partition_make_valid(&light_cluster_partition);
}

void lights_dispose_from_old_map(
	void)
{
	data_make_invalid(light_data);
	cluster_partition_make_invalid(&light_cluster_partition);
}

boolean lights_enable(
	boolean enable)
{
	lights_game_globals->render_lights = enable;

	return enable;
}

void light_delete(
	long light_index)
{
	struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

	cluster_partition_disconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index);
	datum_delete(light_data, light_index);
}

static short light_build_cluster_array(
	long light_index,
	short maximum_count,
	short *cluster_indices)
{
	struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);
	long reference_index;
	short count = 0;
	short cluster_index;

	for (cluster_index = (short)cluster_partition_get_first_cluster(&light_cluster_partition, &reference_index, light->first_cluster_reference_index);
		count < maximum_count && cluster_index != NONE;
		cluster_index = (short)cluster_partition_get_next_cluster(&light_cluster_partition, &reference_index))
	{
		cluster_indices[count++] = cluster_index;
	}

	return count;
}

real object_get_self_illumination(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	real self_illumination = 0.0f;
	short attachment_index;

	for (attachment_index = 0; attachment_index < definition->object.attachments.count; attachment_index++)
	{
		if (object->object.attachment_types[attachment_index] == _object_attachment_type_light &&
			object->object.attachment_indices[attachment_index] != NONE)
		{
			struct point_light *light = DATUM_GET(light_data, object->object.attachment_indices[attachment_index], struct point_light);

			self_illumination += real_rgb_color_brightness(&light->color);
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

void light_particle(
	real_point3d const *point,
	real_rgb_color *light_color,
	real_rgb_color *diffuse_color,
	boolean block)
{
	real_point3d sample_point;
	short lightmap_index;
	short material_index;
	long surface_index;
	real s;
	real t;

	*light_color = *global_real_rgb_grey;
	*diffuse_color = *global_real_rgb_grey;

	if (structure_test_vector(point, &lightmap_sample_raycast_down, &sample_point, &lightmap_index, &material_index, &surface_index, &s, &t))
	{
		struct structure_bsp *structure = global_structure_bsp_get();
		struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(&structure->lightmaps, lightmap_index, struct structure_lightmap);
		struct structure_material *material = TAG_BLOCK_GET_ELEMENT(&lightmap->materials, material_index, struct structure_material);
		struct shader *shader = (struct shader *)tag_get(SHADER_TAG, material->shader.index);

		if (shader->base.type == _shader_type_environment)
		{
			struct shader_environment *environment = (struct shader_environment *)shader_get_and_verify_type(shader, _shader_type_environment);

			if (structure->lightmap_group.index != NONE &&
				environment->environment.diffuse.base_map.index != NONE &&
				lightmap->bitmap_index != NONE)
			{
				struct bitmap_data *lightmap_bitmap = bitmap_group_try_and_get_bitmap(structure->lightmap_group.index, lightmap->bitmap_index);
				struct bitmap_data *diffuse_bitmap = bitmap_group_try_and_get_bitmap(environment->environment.diffuse.base_map.index,
					(short)(material->permutation_index % bitmap_group_get(environment->environment.diffuse.base_map.index)->bitmaps.count));
				struct structure_surface *surface = NULL;

				if (lightmap_bitmap &&
					((block && texture_cache_bitmap_load(lightmap_bitmap)) || _texture_cache_bitmap_get_hardware_format(lightmap_bitmap, FALSE, FALSE)))
				{
					surface = TAG_BLOCK_GET_ELEMENT(&structure->surfaces, surface_index, struct structure_surface);
					sample_lightmap(material, lightmap_bitmap, surface, s, t, light_color);
					light_color->red = MIN(light_color->red + 0.1f, 1.0f);
					light_color->green = MIN(light_color->green + 0.1f, 1.0f);
					light_color->blue = MIN(light_color->blue + 0.1f, 1.0f);
				}

				if (diffuse_bitmap &&
					((block && texture_cache_bitmap_load(diffuse_bitmap)) || _texture_cache_bitmap_get_hardware_format(diffuse_bitmap, FALSE, FALSE)))
				{
					if (!surface)
					{
						surface = TAG_BLOCK_GET_ELEMENT(&structure->surfaces, surface_index, struct structure_surface);
					}
					sample_diffuse_texture(material, diffuse_bitmap, surface, s, t, diffuse_color);
				}
			}
		}
	}
}

void light_disconnect_from_map(
	long light_index)
{
	struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

	if (TEST_FLAG(light->flags, _point_light_connects_to_map_bit))
	{
		match_assert(THIS_FILE, 1232, TEST_FLAG(light->flags, _point_light_connected_to_map_bit));
		cluster_partition_disconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index);
		SET_FLAG(light->flags, _point_light_connected_to_map_bit, FALSE);
	}
}

void lights_disconnect_from_structure_bsp(
	void)
{
	long light_index;

	for (light_index = data_next_index(light_data, NONE); light_index != NONE; light_index = data_next_index(light_data, light_index))
	{
		struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

		if (TEST_FLAG(light->flags, _point_light_connected_to_map_bit))
		{
			light_disconnect_from_map(light_index);
			SET_FLAG(light->flags, _point_light_connected_to_map_bit, TRUE);
		}
	}
}

static real light_attenuation(
	real radius,
	real distance)
{
	return 1.0f - (distance * distance) / (radius * radius);
}

static void brighten_real_rgb_color(
	real_rgb_color *color,
	real fraction)
{
	real maximum_component = MAX(color->red, MAX(color->green, color->blue));
	real color_scale = 1.0f + fraction;

	if (maximum_component * color_scale > 1.0f)
	{
		color_scale = 1.0f / maximum_component;
	}
	else if (maximum_component * color_scale < fraction)
	{
		color_scale = fraction / maximum_component;
	}

	color->red *= color_scale;
	color->green *= color_scale;
	color->blue *= color_scale;
}

static long cluster_get_first_light(
	long *state,
	short cluster_index)
{
	return cluster_partition_get_first_datum(&light_cluster_partition, state, cluster_index);
}

static long cluster_get_next_light(
	long *state)
{
	return cluster_partition_get_next_datum(&light_cluster_partition, state);
}

static void light_marker_begin(
	void)
{
	match_assert(THIS_FILE, 1636, !lights_globals.marker_initialized);
	lights_globals.marker++;
	lights_globals.marker_initialized = TRUE;
}

static boolean light_unmarked(
	long light_index)
{
	struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

	match_assert(THIS_FILE, 1647, lights_globals.marker_initialized);

	if (light->marker != lights_globals.marker)
	{
		return TRUE;
	}

	return FALSE;
}

static boolean light_mark(
	long light_index)
{
	struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);
	match_assert(THIS_FILE, 1663, lights_globals.marker_initialized);

	if (light->marker != lights_globals.marker)
	{
		light->marker = lights_globals.marker;
		return TRUE;
	}

	return FALSE;
}

static void light_marker_end(
	void)
{
	match_assert(THIS_FILE, 1678, lights_globals.marker_initialized);
	lights_globals.marker_initialized = FALSE;
}

static void render_debug_light(
	long light_index)
{
#ifdef DEBUG
	if (debug_lights)
	{
		struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);
		struct light_definition *definition = light_definition_get(light->definition_index);
		real radius = definition->geometry.radius_modifier_upper_bound * definition->geometry.radius;
		real_argb_color color = *global_real_argb_orange;

		render_debug_sphere(TRUE, &light->position, definition->geometry.lens_flare_radius, global_real_argb_white);
		render_debug_sphere(TRUE, &light->position, light->radius, &color);

		color.red *= 0.8f;
		color.green *= 0.8f;
		color.blue *= 0.8f;

		if (!TEST_FLAG(definition->flags, _light_no_specular_bit))
		{
			radius *= definition->geometry.specular_radius_multiplier;
			render_debug_sphere(TRUE, &light->position, definition->geometry.specular_radius_multiplier * light->radius, &color);

			color.red *= 0.8f;
			color.green *= 0.8f;
			color.blue *= 0.8f;

			render_debug_sphere(TRUE, &light->position, radius, &color);
		}
	}
#endif
}

void lights_queue_lens_flare(
	long definition_index,
	real_point3d const *position,
	real_vector3d const *direction,
	real_vector3d const *up,
	real_rgb_color const *color,
	real scale)
{
	if (lights_globals.lens_flare_count < MAXIMUM_LENS_FLARES_PER_SCENE &&
		(color->red != 0.0f || color->green != 0.0f || color->blue != 0.0f))
	{
		struct rasterizer_lens_flare_submit_parameters *parameters = &lights_globals.lens_flares[lights_globals.lens_flare_count];

		parameters->compressed_light_color = real_a_rgb_color_to_pixel32(1.0f, color);
		parameters->compressed_light_scale = compress_real_to_int8(scale);
		parameters->definition = (struct lens_flare_definition *)tag_get(LENS_FLARE_DEFINITION_TAG, definition_index);
		parameters->position = *position;
		parameters->compressed_direction = compress_real_vector3d_to_int32_clamp(direction);
		parameters->compressed_up = compress_real_vector3d_to_int32_clamp(up);
		parameters->compressed_window_index = (byte)render.window_index;
		parameters->light_index = NONE;
		parameters->light_identifier = NONE;
		parameters->lens_flare_index = lights_globals.lens_flare_count;
		lights_globals.lens_flare_count++;
	}
}

static void find_point_lights_for_object_in_cluster(
	long object_index,
	short cluster_index,
	real_point3d const *point,
	real radius,
	long *light_indices,
	real *light_brightness,
	real *light_attenuations,
	short *light_count,
	short maximum_count)
{
	long light_index;
	long state;

	match_assert(THIS_FILE, 1348, lights_globals.marker_initialized);

	for (light_index = cluster_get_first_light(&state, cluster_index); light_index != NONE; light_index = cluster_get_next_light(&state))
	{
		if (light_unmarked(light_index))
		{
			struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

			if (light->rasterizer_light_index != NONE &&
				(light->object_index != object_index || !TEST_FLAG(light_definition_get(light->definition_index)->flags, _light_ignore_parent_object_bit)))
			{
				real distance = distance3d(&light->position, point);

				if (distance < radius + light->radius)
				{
					real attenuation = light_attenuation(light->radius, distance);
					real brightness = real_rgb_color_brightness(&light->color) * attenuation;
					short slot;

					if (*light_count < maximum_count)
					{
						slot = (*light_count)++;
					}
					else
					{
						short smallest_index = NONE;
						real smallest_brightness = REAL_MAX;

						for (slot = 0; slot < *light_count; slot++)
						{
							if (light_brightness[slot] < smallest_brightness)
							{
								smallest_brightness = light_brightness[slot];
								smallest_index = slot;
							}
						}

						if (smallest_brightness < brightness)
						{
							slot = smallest_index;
						}
					}

					if (slot < maximum_count)
					{
						light_indices[slot] = light_index;
						light_brightness[slot] = brightness;
						light_attenuations[slot] = attenuation;
					}
				}
			}

			light_mark(light_index);
		}
	}
}

static void build_distant_lights(
	long flags,
	real_vector3d const *surface_normal,
	real_rgb_color const *diffuse_color,
	real_vector3d const *radiosity_normal,
	real radiosity_accuracy,
	real_rgb_color const *lightmap_color,
	struct render_lighting *lighting)
{
	real brightness = real_rgb_color_brightness(lightmap_color);

	lighting->ambient_color.red = object_light_ambient_scale * lightmap_color->red + object_light_ambient_base;
	lighting->ambient_color.green = object_light_ambient_scale * lightmap_color->green + object_light_ambient_base;
	lighting->ambient_color.blue = object_light_ambient_scale * lightmap_color->blue + object_light_ambient_base;

	lighting->distant_light_count = 2;

	lighting->distant_lights[0].color = *lightmap_color;
	negate_vector3d(radiosity_normal, &lighting->distant_lights[0].direction);

	lighting->distant_lights[1].color.red = object_light_secondary_scale * diffuse_color->red * brightness;
	lighting->distant_lights[1].color.green = object_light_secondary_scale * brightness * diffuse_color->green;
	lighting->distant_lights[1].color.blue = object_light_secondary_scale * diffuse_color->blue * brightness;
	lighting->distant_lights[1].direction = *surface_normal;

	lighting->reflection_tint_color.alpha = PIN(brightness * 1.5f + 0.25f, 0.0f, 1.0f);
	lighting->reflection_tint_color.red = PIN(diffuse_color->red * 3.0f + 0.5f, 0.0f, 1.0f);
	lighting->reflection_tint_color.green = PIN(diffuse_color->green * 3.0f + 0.5f, 0.0f, 1.0f);
	lighting->reflection_tint_color.blue = PIN(diffuse_color->blue * 3.0f + 0.5f, 0.0f, 1.0f);
	lighting->reflection_tint_color.red *= PIN(lightmap_color->red * 2.0f + 0.25f, 0.0f, 1.0f);
	lighting->reflection_tint_color.green *= PIN(lightmap_color->green * 2.0f + 0.25f, 0.0f, 1.0f);
	lighting->reflection_tint_color.blue *= PIN(lightmap_color->blue * 2.0f + 0.25f, 0.0f, 1.0f);

	{
		real shadow_scale = (real)pow(radiosity_accuracy, 0.25);
		real shadow_length;

		lighting->shadow_vector.i = shadow_scale * lighting->distant_lights[0].direction.i;
		lighting->shadow_vector.j = shadow_scale * lighting->distant_lights[0].direction.j;
		shadow_length = magnitude2d((real_vector2d *)&lighting->shadow_vector);

		if (shadow_length < 0.707f)
		{
			lighting->shadow_vector.k = -square_root(1.0f - shadow_length * shadow_length);
		}
		else
		{
			real scale = 0.707f / shadow_length;

			lighting->shadow_vector.i *= scale;
			lighting->shadow_vector.j *= scale;
			lighting->shadow_vector.k = -0.707f;
		}
	}

	{
		real ambient = (1.0f - radiosity_accuracy) * 0.5f;

		lighting->shadow_color.red = PIN(1.0f - lighting->distant_lights[0].color.red * 1.3f + ambient, object_light_ambient_base, 1.0f);
		lighting->shadow_color.green = PIN(1.0f - lighting->distant_lights[0].color.green * 1.3f + ambient, object_light_ambient_base, 1.0f);
		lighting->shadow_color.blue = PIN(1.0f - lighting->distant_lights[0].color.blue * 1.3f + ambient, object_light_ambient_base, 1.0f);
	}

	if (TEST_FLAG(flags, _distant_lighting_artificially_bright_bit))
	{
		brighten_real_rgb_color(&lighting->ambient_color, 0.2f);
		brighten_real_rgb_color(&lighting->distant_lights[0].color, 0.3f);
		brighten_real_rgb_color(&lighting->distant_lights[1].color, 0.2f);
		brighten_real_rgb_color(&lighting->reflection_tint_color.rgb, 0.5f);
		lighting->reflection_tint_color.alpha = 1.0f;
	}
}

static void light_compute_bounding_sphere(
	long light_index,
	boolean maximum,
	real_point3d *position,
	real *radius,
	boolean specular,
	boolean lens_flare)
{
	struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);
	struct light_definition *definition = light_definition_get(light->definition_index);
	real distance = maximum ? definition->geometry.radius_modifier_upper_bound * definition->geometry.radius : light->radius;

	if (!TEST_FLAG(definition->flags, _light_no_specular_bit) && (specular || maximum))
	{
		distance *= definition->geometry.specular_radius_multiplier;
	}

	if (lens_flare && distance < definition->geometry.lens_flare_radius)
	{
		*position = light->position;
		*radius = definition->geometry.lens_flare_radius;
	}
	else if (definition->geometry.cutoff_angle < _pi / 2.0f)
	{
		if (definition->geometry.cutoff_angle < _pi / 4.0f)
		{
			distance /= definition->geometry.runtime_cosine_cutoff_angle;
			*radius = distance;
			point_from_line3d(&light->position, &light->forward, *radius, position);
		}
		else
		{
			*radius = distance * definition->geometry.runtime_sine_cutoff_angle;
			distance *= definition->geometry.runtime_cosine_cutoff_angle;
			point_from_line3d(&light->position, &light->forward, distance, position);
		}
	}
	else
	{
		*position = light->position;
		*radius = distance;
	}
}

static void light_get_bounding_sphere(
	long light_index,
	real_point3d *position,
	real *radius)
{
				light_compute_bounding_sphere(light_index, TRUE, position, radius, TRUE, TRUE);
}

void lights_render_diffuse(
	void)
{
	short cluster_indices[MAXIMUM_LIGHT_CLUSTERS];
	real_point3d point;
	real radius;
	short scene_light_index;

	rasterizer_environment_diffuse_lights_begin();

	if (should_render_lights())
	{
		for (scene_light_index = 0; scene_light_index < lights_globals.light_count; scene_light_index++)
		{
			struct point_light *light = DATUM_GET(light_data, lights_globals.light_indices[scene_light_index], struct point_light);

			if (TEST_FLAG(light->flags, _point_light_dynamic_bit) && light->rasterizer_light_index != NONE)
			{
				boolean first_person = TEST_FLAG(light->flags, _point_light_attached_to_first_person_weapon_bit) &&
					TEST_FLAG(light_definition_get(light->definition_index)->flags, _light_no_first_person_shadow_bit);
				short cluster_count = 0;

				if (!first_person)
				{
					cluster_count = light_build_cluster_array(lights_globals.light_indices[scene_light_index], MAXIMUM_LIGHT_CLUSTERS, cluster_indices);
				}

				light_compute_bounding_sphere(lights_globals.light_indices[scene_light_index], FALSE, &point, &radius, FALSE, FALSE);
				structure_render_diffuse_light((struct rasterizer_light_submit_parameters const *)light->rasterizer_light_index, &point, radius,
					cluster_count, first_person ? NULL : cluster_indices);
			}
		}
	}

	rasterizer_environment_diffuse_lights_end();
}

void lights_render_specular(
	void)
{
	short cluster_indices[MAXIMUM_LIGHT_CLUSTERS];
	real_point3d point;
	real radius;
	short scene_light_index;

	rasterizer_environment_specular_lights_begin();

	if (should_render_lights())
	{
		for (scene_light_index = 0; scene_light_index < lights_globals.light_count; scene_light_index++)
		{
			struct point_light *light = DATUM_GET(light_data, lights_globals.light_indices[scene_light_index], struct point_light);

			if (TEST_FLAG(light->flags, _point_light_dynamic_bit) && light->rasterizer_light_index != NONE &&
				!TEST_FLAG(light_definition_get(light->definition_index)->flags, _light_no_specular_bit))
			{
				boolean first_person = TEST_FLAG(light->flags, _point_light_attached_to_first_person_weapon_bit) &&
					TEST_FLAG(light_definition_get(light->definition_index)->flags, _light_no_first_person_shadow_bit);
				short cluster_count = 0;

				if (!first_person)
				{
					cluster_count = light_build_cluster_array(lights_globals.light_indices[scene_light_index], MAXIMUM_LIGHT_CLUSTERS, cluster_indices);
				}

				light_compute_bounding_sphere(lights_globals.light_indices[scene_light_index], FALSE, &point, &radius, TRUE, FALSE);
				structure_render_specular_light((struct rasterizer_light_submit_parameters const *)light->rasterizer_light_index, &point, radius,
					cluster_count, first_person ? NULL : cluster_indices);
			}
		}
	}

	rasterizer_environment_specular_lights_end();
}

void lights_illumination_at_point(
	real_point3d const *point,
	struct location const *location,
	real_rgb_color *color)
{
	*color = *global_real_rgb_black;

	{
	real_point3d sample_point;
	short lightmap_index;
	short material_index;
	long surface_index;
	real s;
	real t;


	if (structure_test_vector(point, &lightmap_sample_raycast_down, &sample_point, &lightmap_index, &material_index, &surface_index, &s, &t))
	{
		struct structure_bsp *structure = global_structure_bsp_get();
		struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(&structure->lightmaps, lightmap_index, struct structure_lightmap);
		struct structure_material *material = TAG_BLOCK_GET_ELEMENT(&lightmap->materials, material_index, struct structure_material);

		if (structure->lightmap_group.index != NONE && lightmap->bitmap_index != NONE)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(structure->lightmap_group.index, lightmap->bitmap_index);
			struct structure_surface *surface = TAG_BLOCK_GET_ELEMENT(&structure->surfaces, surface_index, struct structure_surface);

			match_assert(THIS_FILE, 854, material->lightmap_vertices.type==_rasterizer_vertex_type_environment_lightmap_uncompressed || material->lightmap_vertices.type==_rasterizer_vertex_type_environment_lightmap_compressed);

			if (_texture_cache_bitmap_get_hardware_format(bitmap, FALSE, FALSE))
			{
				sample_lightmap(material, bitmap, surface, s, t, color);
			}
		}
	}
	}

	if (location->cluster_index != NONE)
	{
		long light_indices[MAXIMUM_LIGHTS_PER_POINT];
		real light_brightness[MAXIMUM_LIGHTS_PER_POINT];
		real light_attenuations[MAXIMUM_LIGHTS_PER_POINT];
		short light_count = 0;
		short light_number;

		light_marker_begin();
		find_point_lights_for_object_in_cluster(NONE, location->cluster_index, point, 0.0f, light_indices, light_brightness, light_attenuations, &light_count, MAXIMUM_LIGHTS_PER_POINT);
		light_marker_end();

		for (light_number = 0; light_number < light_count; light_number++)
		{
			struct point_light *light = DATUM_GET(light_data, light_indices[light_number], struct point_light);

			if (TEST_FLAG(light->flags, _point_light_dynamic_bit))
			{
				color->red += light->color.red * light_attenuations[light_number];
				color->green += light->color.green * light_attenuations[light_number];
				color->blue += light->color.blue * light_attenuations[light_number];
			}
		}
	}

	color->red = PIN(color->red, 0.0f, 1.0f);
	color->green = PIN(color->green, 0.0f, 1.0f);
	color->blue = PIN(color->blue, 0.0f, 1.0f);
}

void lights_prepare_for_object_dynamic(
	long object_index,
	struct render_lighting *lighting)
{
	real_point3d object_center;
	real object_radius;
	real light_brightness[MAXIMUM_LIGHTS_PER_POINT];
	real light_attenuations[MAXIMUM_LIGHTS_PER_POINT];
	struct object_cluster_iterator iterator;
	short cluster_index;
	short light_number;

	object_get_bounding_sphere(object_index, &object_center, &object_radius);
	lighting->point_light_count = 0;

	light_marker_begin();
	for (cluster_index = object_get_first_cluster(&iterator, object_index); cluster_index != NONE; cluster_index = object_get_next_cluster(&iterator, object_index))
	{
		find_point_lights_for_object_in_cluster(object_index, cluster_index, &object_center, object_radius, lighting->point_light_indices,
			light_brightness, light_attenuations, &lighting->point_light_count, MAXIMUM_LIGHTS_PER_POINT);
	}
	light_marker_end();

	for (light_number = 0; light_number < lighting->point_light_count; light_number++)
	{
		lighting->point_light_indices[light_number] = DATUM_GET(light_data, lighting->point_light_indices[light_number], struct point_light)->rasterizer_light_index;
	}
}

boolean lights_distant_lighting_at_point(
	long flags,
	real_point3d const *position,
	struct render_lighting *lighting)
{
	boolean success = FALSE;
	struct structure_bsp *structure = global_structure_bsp_get();
	real_vector3d const *sample_vectors;
	short vector_count;
	short vector_index;

	if (structure->default_lighting.ambient_color.red != 0.0f)
	{
		*lighting = structure->default_lighting;
		lighting->distant_light_count = 2;
	}
	else
	{
		*lighting = default_object_lighting;
	}

	if (TEST_FLAG(flags, _distant_lighting_raycast_sideways_bit))
	{
		sample_vectors = lightmap_sample_raycast_sideways;
		vector_count = NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS;
	}
	else
	{
		sample_vectors = &lightmap_sample_raycast_down;
		vector_count = 1;
	}

	for (vector_index = 0; vector_index < vector_count; vector_index++)
	{
		real_point3d sample_point;
		short lightmap_index;
		short material_index;
		long surface_index;
		real s;
		real t;

		if (structure_test_vector(position, &sample_vectors[vector_index], &sample_point, &lightmap_index, &material_index, &surface_index, &s, &t))
		{
			struct structure_bsp *structure = global_structure_bsp_get();
			struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(&structure->lightmaps, lightmap_index, struct structure_lightmap);
			struct structure_material *material = TAG_BLOCK_GET_ELEMENT(&lightmap->materials, material_index, struct structure_material);
			struct shader *shader = (struct shader *)tag_get(SHADER_TAG, material->shader.index);

			if (shader->base.type == _shader_type_environment)
			{
				struct shader_environment *environment = (struct shader_environment *)shader_get_and_verify_type(shader, _shader_type_environment);

				if (structure->lightmap_group.index != NONE &&
					lightmap->bitmap_index != NONE &&
					environment->environment.diffuse.base_map.index != NONE)
				{
					struct structure_surface *surface = TAG_BLOCK_GET_ELEMENT(&structure->surfaces, surface_index, struct structure_surface);
					struct bitmap_data *lightmap_bitmap = bitmap_group_try_and_get_bitmap(structure->lightmap_group.index, lightmap->bitmap_index);
					struct bitmap_data *diffuse_bitmap = bitmap_group_try_and_get_bitmap(environment->environment.diffuse.base_map.index,
						(short)(material->permutation_index % bitmap_group_get(environment->environment.diffuse.base_map.index)->bitmaps.count));

					if (lightmap_bitmap && diffuse_bitmap &&
						texture_cache_bitmap_load(lightmap_bitmap) &&
						texture_cache_bitmap_load(diffuse_bitmap))
					{
						real_rgb_color diffuse_color;
						real_rgb_color lightmap_color;
						real_vector3d surface_normal;
						real_vector3d radiosity_normal;
						real_vector3d triangle_normals[3];
						real triangle_accuracies[3];
						real radiosity_accuracy;

						sample_diffuse_texture(material, diffuse_bitmap, surface, s, t, &diffuse_color);
						sample_lightmap(material, lightmap_bitmap, surface, s, t, &lightmap_color);

						environment_vertex_compressed_get_normal((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + surface->vertex_indices[0], &triangle_normals[0]);
						environment_vertex_compressed_get_normal((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + surface->vertex_indices[1], &triangle_normals[1]);
						environment_vertex_compressed_get_normal((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + surface->vertex_indices[2], &triangle_normals[2]);
						shade_vector3d(&triangle_normals[0], &triangle_normals[1], &triangle_normals[2], s, t, &surface_normal);
						normalize3d(&surface_normal);

						environment_lightmap_vertex_compressed_get_incident_radiosity((struct environment_lightmap_vertex_compressed const *)((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + material->vertices.count) + surface->vertex_indices[0], &triangle_normals[0]);
						environment_lightmap_vertex_compressed_get_incident_radiosity((struct environment_lightmap_vertex_compressed const *)((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + material->vertices.count) + surface->vertex_indices[1], &triangle_normals[1]);
						environment_lightmap_vertex_compressed_get_incident_radiosity((struct environment_lightmap_vertex_compressed const *)((struct environment_vertex_compressed const *)material->compressed_vertex_data.address + material->vertices.count) + surface->vertex_indices[2], &triangle_normals[2]);
						triangle_accuracies[0] = normalize3d(&triangle_normals[0]);
						triangle_accuracies[1] = normalize3d(&triangle_normals[1]);
						triangle_accuracies[2] = normalize3d(&triangle_normals[2]);
						shade_vector3d(&triangle_normals[0], &triangle_normals[1], &triangle_normals[2], s, t, &radiosity_normal);
						radiosity_accuracy = shade_scalar(triangle_accuracies[0], triangle_accuracies[1], triangle_accuracies[2], s, t);
						normalize3d(&radiosity_normal);

#ifdef DEBUG
						if (debug_object_lights)
						{
							real_argb_color color;

							color.rgb = lightmap_color;
							color.alpha = 1.0f;
							render_debug_point(TRUE, position, 0.5f, &color);
							render_debug_vector(TRUE, position, &radiosity_normal, radiosity_accuracy, &color);
						}
#endif

						build_distant_lights(flags, &surface_normal, &diffuse_color, &radiosity_normal, radiosity_accuracy, &lightmap_color, lighting);
						success = TRUE;
					}
				}
			}

			break;
		}
	}

	return success;
}

void light_reconnect_to_map(
	long light_index)
{
	struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);
	struct light_definition *definition = light_definition_get(light->definition_index);

	struct object_marker marker;

	if (light->creation_time == NONE)
	{
		object_get_marker_by_name(light->object_index, object_get_attachment_marker_name(light->object_index, light->source.attached.attachment_index), &marker, 1);
		light->position = marker.matrix.position;
		light->forward = marker.matrix.forward;
		light->up = marker.matrix.up;
	}
	else if (object_try_and_get(light->object_index))
	{
		real_matrix4x3 *matrix = object_get_node_matrix(light->object_index, light->source.unattached.node_index);

		matrix4x3_transform_point(matrix, &light->source.unattached.node_relative_position, &light->position);
		matrix4x3_transform_normal(matrix, &light->source.unattached.node_relative_forward, &light->forward);
		perpendicular3d(&light->forward, &light->up);
		normalize3d(&light->up);
	}

	if (TEST_FLAG(light->flags, _point_light_connects_to_map_bit))
	{
		real_point3d center;
		real radius;
		struct location location;

		light_compute_bounding_sphere(light_index, TRUE, &center, &radius, TRUE, TRUE);

		match_assert(THIS_FILE, 1273, !TEST_FLAG(light->flags, _point_light_connected_to_map_bit));

		if (light->object_index != NONE && object_try_and_get(light->object_index))
		{
			object_get_location(light->object_index, &location);
		}
		else
		{
			scenario_location_from_point(&location, &center);
		}

		cluster_partition_reconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index, &center, radius, &location);
		SET_FLAG(light->flags, _point_light_connected_to_map_bit, TRUE);
	}
}

void lights_reconnect_to_structure_bsp(
	void)
{
	long light_index;

	for (light_index = data_next_index(light_data, NONE); light_index != NONE; light_index = data_next_index(light_data, light_index))
	{
		struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

		if (TEST_FLAG(light->flags, _point_light_connected_to_map_bit))
		{
			SET_FLAG(light->flags, _point_light_connected_to_map_bit, FALSE);
			light_reconnect_to_map(light_index);
		}
	}
}

long light_new(
	long definition_index,
	long object_index,
	short attachment_index,
	short primary_function_index,
	short color_function_index)
{
	struct light_definition *definition = light_definition_get(definition_index);
	long light_index = NONE;

	if (TEST_FLAG(definition->flags, _light_dynamic_bit) || definition->lens_flare.reference.index != NONE)
	{
		light_index = datum_new(light_data);
		if (light_index != NONE)
		{
			struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

			light->definition_index = definition_index;
			light->object_index = object_index;
			light->flags = 0;
			light->source.attached.attachment_index = attachment_index;
			light->source.attached.function_index = primary_function_index;
			light->source.attached.change_color_index = color_function_index;
			SET_FLAG(light->flags, _point_light_dynamic_bit, TEST_FLAG(definition->flags, _light_dynamic_bit));
			SET_FLAG(light->flags, _point_light_connects_to_map_bit,
				TEST_FLAG(light->flags, _point_light_dynamic_bit) || definition->lens_flare.reference.index != NONE);
			light->first_cluster_reference_index = NONE;
			light->creation_time = NONE;
			light_reconnect_to_map(light_index);
			light->marker = lights_globals.marker - 1;
		}
	}

	return light_index;
}

long light_new_unattached(
	long definition_index,
	long object_index,
	short node_index,
	real_point3d const *position,
	real_vector3d const *forward,
	real scale)
{
	long light_index = datum_new(light_data);

	if (light_index != NONE)
	{
		struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

		light_definition_get(definition_index);

		light->flags = 0;
		light->creation_time = game_time_get();
		light->definition_index = definition_index;
		light->object_index = object_index;
		light->source.unattached.scale = scale;
		SET_FLAG(light->flags, _point_light_dynamic_bit, TRUE);
		SET_FLAG(light->flags, _point_light_connects_to_map_bit, TRUE);
		light->first_cluster_reference_index = NONE;

		if (object_index == NONE)
		{
			light->position = *position;
			light->forward = *forward;
		}
		else
		{
			light->source.unattached.node_index = node_index;
			light->source.unattached.node_relative_position = *position;
			light->source.unattached.node_relative_forward = *forward;
		}

		light_reconnect_to_map(light_index);
		light->marker = lights_globals.marker - 1;
	}

	return light_index;
}

void lights_preprocess_scene(
	void)
{
	long game_time = game_time_get();

	profile_function_enter(render_lights);
	{
		long light_index;
		short scene_light_index;
		short lens_flare_index;

		debug_rasterizer_light_count = 0;

		for (light_index = data_next_index(light_data, NONE); light_index != NONE; light_index = data_next_index(light_data, light_index))
		{
			struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);

			SET_FLAG(light->flags, _point_light_attached_to_first_person_weapon_bit, FALSE);
			light->rasterizer_light_index = NONE;

			if (light->creation_time != NONE)
			{
				struct light_definition *definition = light_definition_get(light->definition_index);

				if (game_time - light->creation_time > definition->effect.duration)
				{
					light_delete(light_index);
				}
				else if (object_try_and_get(light->object_index))
				{
					light_disconnect_from_map(light_index);
					light_reconnect_to_map(light_index);
				}
			}
		}

		light_marker_begin();
		lights_globals.light_count = structure_visibility_find_objects(lights_globals.light_indices, MAXIMUM_LIGHTS_PER_SCENE,
			cluster_get_first_light, cluster_get_next_light, light_get_bounding_sphere, light_unmarked, light_mark);
		light_marker_end();

		rasterizer_lights_begin();

		for (scene_light_index = 0; scene_light_index < render.rendered_cluster_count; scene_light_index++)
		{
			rasterizer_lens_flare_submit_for_cluster(rendered_cluster_get(scene_light_index)->cluster_index);
		}

		for (scene_light_index = 0; scene_light_index < lights_globals.light_count; scene_light_index++)
		{
			long light_index = lights_globals.light_indices[scene_light_index];
			struct point_light *light = DATUM_GET(light_data, light_index, struct point_light);
			struct light_definition *definition = light_definition_get(light->definition_index);
			real fade = 1.0f;
			struct object_datum *object;
			real scale;
			real one_minus_scale;

			render_debug_light(light_index);

			object = light->object_index != NONE ? object_try_and_get(light->object_index) : NULL;

			if (light->creation_time == NONE)
			{
				match_assert(THIS_FILE, 428, object);

				object_get_function_value(light->object_index, light->source.attached.function_index, &scale);
				rgb_colors_interpolate_and_scale(&light->color, definition->color.interpolation_flags, &definition->color.lower_bound, &definition->color.upper_bound,
					light->source.attached.change_color_index == NONE ? global_real_rgb_white : &object->object.outgoing_change_colors[light->source.attached.change_color_index],
					scale);
			}
			else
			{
				scale = (1.0f - transition_function_evaluate(definition->effect.falloff_function, (game_time - light->creation_time) / definition->effect.duration)) * light->source.unattached.scale;
				rgb_colors_interpolate(&light->color, definition->color.interpolation_flags, &definition->color.lower_bound.rgb, &definition->color.upper_bound.rgb, scale);
			}

			one_minus_scale = 1.0f - scale;

			match_assert(THIS_FILE, 443, light->color.red >=0.0f && light->color.red <=1.0f);
			match_assert(THIS_FILE, 444, light->color.green>=0.0f && light->color.green<=1.0f);
			match_assert(THIS_FILE, 445, light->color.blue >=0.0f && light->color.blue <=1.0f);

			if (object)
			{
				long unit_index = object_get_ultimate_parent(light->object_index);

				if (TEST_FLAG(_object_mask_unit, object_get(unit_index)->object.type))
				{
					struct unit_datum *unit = unit_get(unit_index);

					if (unit->unit.active_camouflage > 0.0f &&
						!TEST_FLAG(light_definition_get(light->definition_index)->flags, _light_dont_fade_active_camouflage_bit))
					{
						fade = 1.0f - unit->unit.active_camouflage;
						light->color.red *= fade;
						light->color.green *= fade;
						light->color.blue *= fade;

						match_assert(THIS_FILE, 465, light->color.red >=0.0f && light->color.red <=1.0f);
						match_assert(THIS_FILE, 466, light->color.green>=0.0f && light->color.green<=1.0f);
						match_assert(THIS_FILE, 467, light->color.blue >=0.0f && light->color.blue <=1.0f);
					}
				}
			}

			if (light->color.red != 0.0f || light->color.green != 0.0f || light->color.blue != 0.0f)
			{
				if (TEST_FLAG(light->flags, _point_light_dynamic_bit))
				{
					light->radius = (one_minus_scale * definition->geometry.radius_modifier_lower_bound + scale * definition->geometry.radius_modifier_upper_bound) * definition->geometry.radius;

					if (light->radius != 0.0f)
					{
						struct rasterizer_light_submit_parameters parameters;

						parameters.definition = light_definition_get(light->definition_index);
						parameters.position = light->position;
						parameters.forward = light->forward;
						parameters.up = light->up;
						parameters.radius = light->radius;
						parameters.color = light->color;

						match_assert(THIS_FILE, 494, light->color.red >=0.0f && light->color.red <=1.0f);
						match_assert(THIS_FILE, 495, light->color.green>=0.0f && light->color.green<=1.0f);
						match_assert(THIS_FILE, 496, light->color.blue >=0.0f && light->color.blue <=1.0f);

						if (light->creation_time == NONE)
						{
							if (TEST_FLAG(definition->flags, _light_is_first_person_flashlight_bit))
							{
								first_person_weapon_center_flashlight(light->object_index, &parameters.position, &parameters.forward, &parameters.up);
								SET_FLAG(light->flags, _point_light_attached_to_first_person_weapon_bit, TRUE);
							}
							else if (object->object.type == _object_type_weapon && object->object.parent_object_index != NONE &&
								first_person_weapon_adjust_light(light->object_index, object_get_attachment_marker_name(light->object_index, light->source.attached.attachment_index),
									&parameters.position, &parameters.forward, &parameters.up))
							{
								SET_FLAG(light->flags, _point_light_attached_to_first_person_weapon_bit, TRUE);
							}
						}

						light->rasterizer_light_index = rasterizer_light_submit(&parameters);
						debug_rasterizer_light_count = (short)light->rasterizer_light_index + 1;
					}
				}
				else
				{
					light->radius = definition->geometry.radius;
				}

				if (definition->lens_flare.reference.index != NONE)
				{
					struct rasterizer_lens_flare_submit_parameters lens_flare_parameters;

					lens_flare_parameters.definition = (struct lens_flare_definition *)tag_get(LENS_FLARE_DEFINITION_TAG, definition->lens_flare.reference.index);
					lens_flare_parameters.compressed_light_color = real_a_rgb_color_to_pixel32(fade, &light->color);
					lens_flare_parameters.compressed_light_scale = compress_real_to_int8(scale);
					lens_flare_parameters.light_index = (short)light_index;
					lens_flare_parameters.compressed_window_index = (byte)render.window_index;
					lens_flare_parameters.light_identifier = (short)DATUM_INDEX_TO_IDENTIFIER(light_index);

					match_assert(THIS_FILE, 540, lens_flare_parameters.light_identifier!=0);

					if (lens_flare_parameters.light_identifier == NONE)
					{
						lens_flare_parameters.light_identifier = 0;
					}

					if (light->creation_time == NONE)
					{
						struct object_marker markers[8];
						char const *marker_name = object_get_attachment_marker_name(light->object_index, light->source.attached.attachment_index);
						short marker_count = 0;

						if (object->object.type == _object_type_weapon && object->object.parent_object_index != NONE)
						{
							marker_count = first_person_weapon_get_marker_by_name_render(light->object_index, marker_name, markers, 8);
							if (marker_count > 0)
							{
								lens_flare_parameters.compressed_window_index |= 0x80;
							}
						}

						if (!marker_count)
						{
							marker_count = object_get_marker_by_name(light->object_index, marker_name, markers, 8);
						}

						for (lens_flare_index = 0; lens_flare_index < marker_count; lens_flare_index++)
						{
							lens_flare_parameters.position = markers[lens_flare_index].matrix.position;
							lens_flare_parameters.compressed_direction = compress_real_vector3d_to_int32_clamp(&markers[lens_flare_index].matrix.forward);
							lens_flare_parameters.compressed_up = compress_real_vector3d_to_int32_clamp(&markers[lens_flare_index].matrix.up);
							lens_flare_parameters.lens_flare_index = lens_flare_index;
							rasterizer_lens_flare_submit(&lens_flare_parameters);
						}
					}
					else
					{
						lens_flare_parameters.position = light->position;
						lens_flare_parameters.compressed_direction = compress_real_vector3d_to_int32_clamp(&light->forward);
						lens_flare_parameters.compressed_up = compress_real_vector3d_to_int32_clamp(&light->up);
						lens_flare_parameters.lens_flare_index = 0;
						rasterizer_lens_flare_submit(&lens_flare_parameters);
					}
				}
			}
		}

		for (lens_flare_index = 0; lens_flare_index < lights_globals.lens_flare_count; lens_flare_index++)
		{
			rasterizer_lens_flare_submit(&lights_globals.lens_flares[lens_flare_index]);
		}
		lights_globals.lens_flare_count = 0;

		rasterizer_lights_end();
	}
	profile_function_exit(render_lights);
}

void lights_prepare_for_object_static(
	long object_index,
	struct render_lighting *lighting)
{
	struct object_datum *object = object_get(object_index);
	long flags = 0;
	boolean success;

	match_assert(THIS_FILE, 970, lighting);

	if (TEST_FLAG(object->object.flags, 15))
	{
		flags = FLAG(_distant_lighting_raycast_sideways_bit);
	}
	if (TEST_FLAG(object_definition_get(object->definition_index)->object.flags, 2))
	{
		flags |= FLAG(_distant_lighting_artificially_bright_bit);
	}

	success = lights_distant_lighting_at_point(flags, &object->object.bounding_sphere_center, lighting);

	if (!TEST_FLAG(object->object.flags, 14))
	{
		short sample_count;
		short sample_index;
		struct render_lighting sample;

		if (success)
		{
			sample_count = 1;
		}
		else
		{
			sample_count = 0;
			csmemset(lighting, 0, sizeof(struct render_lighting));
			lighting->distant_light_count = 2;
		}

		for (sample_index = 0; sample_index < NUMBER_OF_STATIC_LIGHTING_SAMPLES; sample_index++)
		{
			real_point3d sample_point;

			sample_point.x = (TEST_FLAG(sample_index, 0) ? _one_over_root2 : -_one_over_root2) * object->object.bounding_sphere_radius + object->object.bounding_sphere_center.x;
			sample_point.y = (TEST_FLAG(sample_index, 1) ? _one_over_root2 : -_one_over_root2) * object->object.bounding_sphere_radius + object->object.bounding_sphere_center.y;
			sample_point.z = object->object.bounding_sphere_center.z;

			if (lights_distant_lighting_at_point(flags, &sample_point, &sample))
			{
				sample_count++;

				add_rgb_colors(lighting->ambient_color, sample.ambient_color);
				lighting->reflection_tint_color.alpha += sample.reflection_tint_color.alpha;
				add_rgb_colors(lighting->reflection_tint_color.rgb, sample.reflection_tint_color.rgb);
				add_rgb_colors(lighting->distant_lights[0].color, sample.distant_lights[0].color);
				add_vectors3d(&lighting->distant_lights[0].direction, &sample.distant_lights[0].direction, &lighting->distant_lights[0].direction);
				add_rgb_colors(lighting->distant_lights[1].color, sample.distant_lights[1].color);
				add_vectors3d(&lighting->distant_lights[1].direction, &sample.distant_lights[1].direction, &lighting->distant_lights[1].direction);
				add_rgb_colors(lighting->shadow_color, sample.shadow_color);
				add_vectors3d(&lighting->shadow_vector, &sample.shadow_vector, &lighting->shadow_vector);
			}
		}

		if (sample_count > 1)
		{
			real oo_sample_count = 1.0f / sample_count;

			scale_rgb_color(lighting->ambient_color, oo_sample_count);
			lighting->reflection_tint_color.alpha *= oo_sample_count;
			scale_rgb_color(lighting->reflection_tint_color.rgb, oo_sample_count);
			scale_rgb_color(lighting->distant_lights[0].color, oo_sample_count);
			scale_vector3d(&lighting->distant_lights[0].direction, oo_sample_count, &lighting->distant_lights[0].direction);
			normalize3d(&lighting->distant_lights[0].direction);
			scale_rgb_color(lighting->distant_lights[1].color, oo_sample_count);
			scale_vector3d(&lighting->distant_lights[1].direction, oo_sample_count, &lighting->distant_lights[1].direction);
			normalize3d(&lighting->distant_lights[1].direction);
			scale_rgb_color(lighting->shadow_color, oo_sample_count);
			scale_vector3d(&lighting->shadow_vector, oo_sample_count, &lighting->shadow_vector);
			normalize3d(&lighting->shadow_vector);
		}
		else if (sample_count == 0)
		{
			*lighting = sample;
		}
	}
}
