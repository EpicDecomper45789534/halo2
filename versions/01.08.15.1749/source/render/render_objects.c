/*
RENDER_OBJECTS.C
*/

/* ---------- headers */

#include <float.h>
#include <stdio.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "bitmaps/bitmap_utilities.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "cutscene/cinematics.h"
#include "editor/editor_stubs.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/models.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_lights.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "saved_games/game_state.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "structures/structure_render.h"
#include "structures/structure_visibility.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\render_objects.c"

enum
{
	MAXIMUM_CACHED_OBJECT_RENDER_STATES = 256,
	MAXIMUM_RENDERED_OBJECTS = 256
};

enum
{
	_render_object_effect_none = 0,
	_render_object_effect_active_camouflage,
	_render_object_effect_super_camouflage
};

/* ---------- structures */

struct cached_object_render_state
{
	short identifier;
	word pad;
	long object_index;
	long refresh_frame_index;
	long render_scene_index;
	long render_frame_index;
	struct render_lighting lighting;
	struct render_lighting desired_lighting;
	real level_of_detail_pixels;
};

struct object_render_data
{
	long object_index;
	struct render_lighting *lighting;
	boolean shadow;
	boolean no_planar_fog;
	real_matrix4x3 shadow_matrix;
	real shadow_bounding_radius;
	long rasterizer_bitmap_cookie;
};

/* ---------- prototypes */

static boolean object_is_first_person_camera(long object_index);
static void find_rendered_objects(void);
static real object_get_level_of_detail_pixels(long object_index);
static void render_object_list(struct object_render_data *data, struct render_model_effect const *parent_model_effect, long object_index);
static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color const *desired, real maximum_speed);
static void interpolate_real_argb_color(real_argb_color *current, real_argb_color const *desired, real maximum_speed);
static void interpolate_normal(real_vector3d *current, real_vector3d const *desired, real maximum_speed);
static boolean render_object_shadow_begin(struct object_render_data *data, real shadow_fade);
static void bounding_planes_from_point_and_normal(real_plane3d *plane, real_vector3d const *normal, real_plane3d *negative_plane, real_point3d const *point);
static void render_object_shadow_end(struct object_render_data *data);
static void object_render_state_refresh(long cache_index, long object_index, real level_of_detail_pixels, boolean dirty);
static long object_get_cached_render_state(long object_index, real level_of_detail_pixels);
static void render_object(struct object_render_data *data);
static void process_rendered_objects(struct object_render_data *data);

/* ---------- globals */

boolean render_shadows = TRUE;
boolean debug_inactive_objects = FALSE;

struct data_array *cached_object_render_states;

extern boolean debug_objects;
extern boolean object_light_interpolate;

static struct
{
	short count;
	long object_indices[MAXIMUM_RENDERED_OBJECTS];
} rendered_objects;

/* ---------- public code */

__inline void object_get_render_bounding_sphere(
	long object_index,
	real_point3d *center,
	real *radius)
{
	struct object_datum *object = object_get(object_index);

	match_assert("..\\objects\\objects.h", 551, center);
	match_assert("..\\objects\\objects.h", 552, radius);

	*center = object->object.bounding_sphere_center;
	*radius = object_definition_get(object->definition_index)->object.render_bounding_radius;

	return;
}

void render_objects_initialize(
	void)
{
	cached_object_render_states = game_state_data_new("cached object render states", MAXIMUM_CACHED_OBJECT_RENDER_STATES, sizeof(struct cached_object_render_state));
	match_assert(THIS_FILE, 122, cached_object_render_states);

	return;
}

void render_objects_initialize_for_new_map(
	void)
{
	data_make_valid(cached_object_render_states);

	return;
}

void render_objects_dispose_from_old_map(
	void)
{
	if (cached_object_render_states && cached_object_render_states->valid)
	{
		data_make_invalid(cached_object_render_states);
	}

	return;
}

void render_objects_dispose(
	void)
{
	cached_object_render_states = NULL;

	return;
}

/* ---------- private code */

static boolean object_is_first_person_camera(
	long object_index)
{
	return ((local_player_get_player_index(render.local_player_index)==NONE ? NONE :
			player_get(local_player_get_player_index(render.local_player_index))->unit_index)==object_index &&
		director_get_perspective(render.local_player_index)==0) ||
		(boolean)scripted_camera_object_is_first_person_camera(object_index);
}

static void find_rendered_objects(
	void)
{
	static boolean warned;

	object_marker_begin();
	rendered_objects.count = structure_visibility_find_objects(rendered_objects.object_indices, MAXIMUM_RENDERED_OBJECTS,
		cluster_get_first_collideable_object, cluster_get_next_collideable_object, object_get_render_bounding_sphere,
		object_unmarked_function, object_mark_function);
	rendered_objects.count += structure_visibility_find_objects(&rendered_objects.object_indices[rendered_objects.count],
		(short)(MAXIMUM_RENDERED_OBJECTS-rendered_objects.count),
		cluster_get_first_noncollideable_object, cluster_get_next_noncollideable_object, object_get_render_bounding_sphere,
		object_unmarked_function, object_mark_function);
	object_marker_end();

	if (rendered_objects.count==MAXIMUM_RENDERED_OBJECTS && !warned)
	{
		error(_error_silent, "MAXIMUM_RENDERED_OBJECTS exceeded.");
		warned = TRUE;
	}

	return;
}

static real object_get_level_of_detail_pixels(
	long object_index)
{
	real_point3d center;
	real radius;

	if (cinematic_in_progress() && TEST_FLAG(object_get(object_index)->object.flags, 22))
	{
		return FLT_MAX;
	}

	object_get_bounding_sphere(object_index, &center, &radius);

	return render_frustum_sphere_diameter_in_pixels(&render.frustum, &center, radius);
}

static void render_object_list(
	struct object_render_data *data,
	struct render_model_effect const *parent_model_effect,
	long object_index)
{
	for (; object_index!=NONE; object_index = object_get(object_index)->object.next_object_index)
	{
		struct object_datum *object = object_get(object_index);

		if (!object_is_first_person_camera(object_index) || render.camera.mirrored)
		{
			struct render_model_effect model_effect;

			if (!data->shadow)
			{
				match_assert(THIS_FILE, 387, parent_model_effect);

				model_effect = *parent_model_effect;
				if (parent_model_effect->type==_render_object_effect_super_camouflage)
				{
					model_effect.type = _render_object_effect_none;
					model_effect.modifier_shader = NULL;
					model_effect.modifier_animation.colors = NULL;
					model_effect.modifier_animation.values = NULL;
				}
				else
				{
					model_effect = *parent_model_effect;
				}
			}

			if (!TEST_FLAG(object->object.flags, 0))
			{
				struct object_definition *definition = object_definition_get(object->definition_index);
				real level_of_detail_pixels = object_get_level_of_detail_pixels(object_index);

				match_assert(THIS_FILE, 412, data->lighting);

				if (!data->shadow)
				{
					struct object_header_datum *header;

					if (definition->object.modifier_shader.index!=NONE)
					{
						struct shader *shader = (struct shader *)tag_get('shdr', definition->object.modifier_shader.index);

						model_effect.modifier_shader = shader;
						if (shader_type_is_valid_for_modifier(*(short *)((byte *)shader+0x24)))
						{
							model_effect.modifier_animation.colors = object->object.outgoing_change_colors;
							model_effect.modifier_animation.values = object->object.outgoing_function_values;
						}
						else
						{
							error(_error_silent, "### ERROR invalid modifier shader", *(short *)((byte *)shader+0x24));
							model_effect.modifier_shader = NULL;
						}
					}

					if (TEST_FLAG(_object_mask_unit, object->object.type))
					{
						struct unit_datum *unit = unit_get(object_index);

						if (unit->unit.active_camouflage>0.0f)
						{
							model_effect.source_object_centroid = object->object.bounding_sphere_center;
							model_effect.type = _render_object_effect_active_camouflage;
							model_effect.source_object_index = object_index;
							model_effect.intensity = unit->unit.active_camouflage;
							model_effect.parameter = unit->unit.active_camouflage_super_amount;
						}
					}

					if (TEST_FLAG(definition->object.flags, 1))
					{
						model_effect.type = _render_object_effect_super_camouflage;
						model_effect.source_object_index = object_index;
						model_effect.source_object_centroid = object->object.bounding_sphere_center;
					}

					header = object_header_get(object_index);
					if (debug_inactive_objects && object->object.parent_object_index==NONE && !TEST_FLAG(header->flags, 0) &&
						definition->object.model.index!=NONE)
					{
						real_point3d point;
						char buffer[512];

						point_from_line3d(&object->object.bounding_sphere_center, global_up3d, 0.2f, &point);
						sprintf(buffer, "inactive %s", tag_name_strip_path(tag_get_name(object->definition_index)));
						render_debug_point(FALSE, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, global_real_argb_blue);
						render_debug_string_at_point(FALSE, &point, buffer, global_real_argb_blue);
					}

					render_model(definition->object.model.index, level_of_detail_pixels, object_get_node_matrices(object_index),
						object->object.region_permutations, object->object.outgoing_change_colors, object->object.outgoing_function_values,
						data->lighting, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, &model_effect,
						object_index, object->object.forced_shader_permutation_index, data->no_planar_fog ? 4 : 0);

					if (debug_objects)
					{
						object_type_render_debug(object_index);
					}
				}
				else
				{
					render_model(definition->object.model.index, level_of_detail_pixels*0.3f, object_get_node_matrices(object_index),
						object->object.region_permutations, object->object.outgoing_change_colors, object->object.outgoing_function_values,
						data->lighting, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, NULL,
						object_index, object->object.forced_shader_permutation_index, 2);
				}

				if (!data->shadow && object->object.first_widget_index!=NONE)
				{
					struct render_animation animation;

					animation.colors = object->object.outgoing_change_colors;
					animation.values = object->object.outgoing_function_values;
					widgets_render(object_index, data->lighting, &animation);
				}
			}

			if (object->object.first_child_object_index!=NONE)
			{
				render_object_list(data, data->shadow ? NULL : &model_effect, object->object.first_child_object_index);
			}
		}
	}

	return;
}

static void interpolate_real_rgb_color(
	real_rgb_color *current,
	real_rgb_color const *desired,
	real maximum_speed)
{
	interpolate_scalar(&current->red, desired->red, maximum_speed);
	interpolate_scalar(&current->green, desired->green, maximum_speed);
	interpolate_scalar(&current->blue, desired->blue, maximum_speed);

	return;
}

static void interpolate_real_argb_color(
	real_argb_color *current,
	real_argb_color const *desired,
	real maximum_speed)
{
	interpolate_scalar(&current->alpha, desired->alpha, maximum_speed);
	interpolate_scalar(&current->red, desired->red, maximum_speed);
	interpolate_scalar(&current->green, desired->green, maximum_speed);
	interpolate_scalar(&current->blue, desired->blue, maximum_speed);

	return;
}

static void interpolate_normal(
	real_vector3d *current,
	real_vector3d const *desired,
	real maximum_speed)
{
	interpolate_scalar(&current->i, desired->i, maximum_speed);
	interpolate_scalar(&current->j, desired->j, maximum_speed);
	interpolate_scalar(&current->k, desired->k, maximum_speed);
	normalize3d(current);

	return;
}

static boolean render_object_shadow_begin(
	struct object_render_data *data,
	real shadow_fade)
{
	real_point3d center;
	real radius;
	real_vector3d up;
	real_rgb_color shadow_color;
	real fade = shadow_fade;

	object_get_bounding_sphere(data->object_index, &center, &radius);
	perpendicular3d(&data->lighting->shadow_vector, &up);
	normalize3d(&up);
	matrix4x3_from_point_and_vectors(&data->shadow_matrix, &center, &data->lighting->shadow_vector, &up);
	shadow_color = data->lighting->shadow_color;

	if (TEST_FLAG(_object_mask_unit, object_get(data->object_index)->object.type))
	{
		struct unit_datum *unit = unit_get(data->object_index);

		if (unit->unit.active_camouflage>0.0f)
		{
			fade = (1.0f-unit->unit.active_camouflage)*shadow_fade;
		}
	}

	shadow_color.red = shadow_color.red*fade+(1.0f-fade);
	shadow_color.green = shadow_color.green*fade+(1.0f-fade);
	shadow_color.blue = shadow_color.blue*fade+(1.0f-fade);

	return rasterizer_environment_shadow_begin(data->object_index, &data->shadow_matrix, &shadow_color, radius, &data->shadow_bounding_radius);
}

static void bounding_planes_from_point_and_normal(
	real_plane3d *plane,
	real_vector3d const *normal,
	real_plane3d *negative_plane,
	real_point3d const *point)
{
	plane->n = *normal;
	plane->d = dot_product3d(normal, (real_vector3d const *)point);
	negative_plane->n.i = -plane->n.i;
	negative_plane->n.j = -plane->n.j;
	negative_plane->n.k = -plane->n.k;
	negative_plane->d = -plane->d;

	return;
}

static void render_object_shadow_end(
	struct object_render_data *data)
{
	real_plane3d planes[6];
	real_rectangle3d bounds;
	real_vector3d const *forward = &data->shadow_matrix.forward;
	real_vector3d const *left = &data->shadow_matrix.left;
	real_vector3d const *up = &data->shadow_matrix.up;
	real_point3d const *position = &data->shadow_matrix.position;
	real radius = data->shadow_bounding_radius;

	bounding_planes_from_point_and_normal(&planes[0], up, &planes[1], position);
	planes[0].d -= radius*0.5f;
	planes[1].d -= radius*4.0f;
	bounding_planes_from_point_and_normal(&planes[2], forward, &planes[3], position);
	planes[2].d -= data->shadow_bounding_radius;
	planes[3].d -= data->shadow_bounding_radius;
	bounding_planes_from_point_and_normal(&planes[4], left, &planes[5], position);
	planes[4].d -= data->shadow_bounding_radius;
	planes[5].d -= data->shadow_bounding_radius;

	bounds.x1 = (real)fabs(forward->i)+(real)fabs(left->i);
	bounds.x0 = -bounds.x1;
	bounds.y1 = (real)fabs(forward->j)+(real)fabs(left->j);
	bounds.y0 = -bounds.y1;
	bounds.z1 = (real)fabs(forward->k)+(real)fabs(left->k);
	bounds.z0 = -bounds.z1;

	bounds.x0 += up->i<=0.0f ? up->i*4.0f : up->i*-0.5f;
	bounds.x1 += up->i>0.0f ? up->i*4.0f : up->i*-0.5f;
	bounds.y0 += up->j<=0.0f ? up->j*4.0f : up->j*-0.5f;
	bounds.y1 += up->j>0.0f ? up->j*4.0f : up->j*-0.5f;
	bounds.z0 += up->k*4.0f;
	bounds.z1 -= up->k*0.5f;

	bounds.x0 = bounds.x0*data->shadow_bounding_radius+position->x;
	bounds.x1 = bounds.x1*data->shadow_bounding_radius+position->x;
	bounds.y0 = bounds.y0*data->shadow_bounding_radius+position->y;
	bounds.y1 = bounds.y1*data->shadow_bounding_radius+position->y;
	bounds.z0 = bounds.z0*data->shadow_bounding_radius+position->z;
	bounds.z1 = bounds.z1*data->shadow_bounding_radius+position->z;

	structure_render_shadow(position, radius*4.0f, &bounds, 6, planes);
	rasterizer_environment_shadow_end();

	return;
}

static void object_render_state_refresh(
	long cache_index,
	long object_index,
	real level_of_detail_pixels,
	boolean dirty)
{
	struct cached_object_render_state *state = DATUM_GET(cached_object_render_states, cache_index, struct cached_object_render_state);
	long scenes_since_render = render.scene_index-state->render_scene_index;
	long frames_since_render = render.frame_index-state->render_frame_index;
	long frames_since_refresh = render.frame_index-state->refresh_frame_index;
	boolean refresh = FALSE;
	short point_light_index;

	if (frames_since_refresh<0 || scenes_since_render<0)
	{
		frames_since_refresh = 1;
		scenes_since_render = 1;
	}

	if (TEST_FLAG(object_get(object_index)->object.flags, 14))
	{
		if (level_of_detail_pixels>400.0f)
		{
			refresh = frames_since_refresh>0;
		}
		else if (level_of_detail_pixels>100.0f)
		{
			refresh = frames_since_refresh>3;
		}
		else
		{
			refresh = frames_since_refresh>10;
		}
	}

	if (refresh && frames_since_render>1 && TEST_FLAG(object_get(object_index)->object.flags, 14))
	{
		dirty = TRUE;
	}

	if (dirty || refresh)
	{
		state->object_index = object_index;
		lights_prepare_for_object_static(object_index, &state->desired_lighting);
		state->level_of_detail_pixels = level_of_detail_pixels;
		state->refresh_frame_index = render.frame_index;
	}

	if (dirty || scenes_since_render>0)
	{
		lights_prepare_for_object_dynamic(object_index, &state->desired_lighting);
	}

	if (dirty)
	{
		state->lighting = state->desired_lighting;
	}
	else if (refresh)
	{
		if (object_light_interpolate)
		{
			struct render_lighting *current = &state->lighting;
			struct render_lighting const *desired = &state->desired_lighting;
			real_vector3d translational_velocity;

			match_assert(THIS_FILE, 612, state->desired_lighting.distant_light_count==2);

			object_get_velocities(object_index, &translational_velocity, NULL);

			if (translational_velocity.i!=0.0f ||
				translational_velocity.j!=0.0f ||
				translational_velocity.k!=0.0f ||
				object_try_and_get_and_verify_type(object_index, _object_mask_machine))
			{
				interpolate_real_rgb_color(&current->ambient_color, &desired->ambient_color, 0.03f);
				interpolate_real_argb_color(&current->reflection_tint_color, &desired->reflection_tint_color, 0.03f);
				interpolate_real_rgb_color(&current->distant_lights[0].color, &desired->distant_lights[0].color, 0.03f);
				interpolate_normal(&current->distant_lights[0].direction, &desired->distant_lights[0].direction, 0.03f);
				interpolate_real_rgb_color(&current->distant_lights[1].color, &desired->distant_lights[1].color, 0.03f);
				interpolate_normal(&current->distant_lights[1].direction, &desired->distant_lights[1].direction, 0.03f);
				interpolate_normal(&current->shadow_vector, &desired->shadow_vector, 0.012f);
				interpolate_real_rgb_color(&current->shadow_color, &desired->shadow_color, 0.03f);
			}

			current->point_light_count = desired->point_light_count;
			current->point_light_indices[0] = desired->point_light_indices[0];
			current->point_light_indices[1] = desired->point_light_indices[1];
		}
		else
		{
			state->lighting = state->desired_lighting;
		}
	}
	else if (scenes_since_render>0)
	{
		state->lighting.point_light_count = state->desired_lighting.point_light_count;
		state->lighting.point_light_indices[0] = state->desired_lighting.point_light_indices[0];
		state->lighting.point_light_indices[1] = state->desired_lighting.point_light_indices[1];
	}

	for (point_light_index = 0; point_light_index<state->lighting.point_light_count; point_light_index++)
	{
		match_assert(THIS_FILE, 667,
			state->lighting.point_light_indices[point_light_index]>=0 && state->lighting.point_light_indices[point_light_index]<debug_rasterizer_light_count);
	}

	state->render_scene_index = render.scene_index;
	state->render_frame_index = render.frame_index;

	return;
}

static long object_get_cached_render_state(
	long object_index,
	real level_of_detail_pixels)
{
	struct object_datum *object = object_get(object_index);
	long cache_index = object_index;

	if (object->object.cached_render_state_index==NONE ||
		DATUM_GET(cached_object_render_states, object->object.cached_render_state_index, struct cached_object_render_state)->object_index!=object_index)
	{
		cache_index = NONE;
	}
	else
	{
		cache_index = object->object.cached_render_state_index;
	}

	if (cache_index==NONE)
	{
		cache_index = datum_new(cached_object_render_states);

		if (cache_index==NONE)
		{
			real best_score = -FLT_MAX;
			long datum_index;

			for (datum_index = data_next_index(cached_object_render_states, NONE);
				datum_index!=NONE;
				datum_index = data_next_index(cached_object_render_states, datum_index))
			{
				struct cached_object_render_state *state = DATUM_GET(cached_object_render_states, datum_index, struct cached_object_render_state);
				real score = (real)(render.scene_index-state->render_scene_index);

				if (score<0.0f)
				{
					score = 1000.0f;
				}

				if (score>best_score)
				{
					best_score = score;
					cache_index = datum_index;
				}
			}
		}

		if (cache_index!=NONE)
		{
			object_render_state_refresh(cache_index, object_index, level_of_detail_pixels, TRUE);
			object->object.cached_render_state_index = cache_index;
		}
	}
	else
	{
		object_render_state_refresh(cache_index, object_index, level_of_detail_pixels, FALSE);
	}

	return cache_index;
}

/* ---------- public code */

struct render_lighting *object_get_cached_render_lighting(
	long object_index,
	real level_of_detail_pixels)
{
	long cache_index = object_get_cached_render_state(object_index, level_of_detail_pixels);

	if (cache_index!=NONE)
	{
		return &DATUM_GET(cached_object_render_states, cache_index, struct cached_object_render_state)->lighting;
	}
	else
	{
		static struct render_lighting lighting;

		lights_prepare_for_object_static(object_index, &lighting);
		lights_prepare_for_object_dynamic(object_index, &lighting);

		return &lighting;
	}
}

/* ---------- private code */

static void render_object(
	struct object_render_data *data)
{
	if (data->shadow)
	{
		struct object_datum *object = object_get(data->object_index);

		if (!object_is_first_person_camera(data->object_index) &&
			!TEST_FLAG(object->object.flags, 18) &&
			(!TEST_FLAG(object->object.flags, 0) || object->object.first_child_object_index!=NONE))
		{
			real level_of_detail_pixels;
			real darkness;

			data->lighting = object_get_cached_render_lighting(data->object_index, object_get_level_of_detail_pixels(data->object_index));
			level_of_detail_pixels = object_get_level_of_detail_pixels(data->object_index);
			darkness = 1.0f-real_rgb_color_brightness(&data->lighting->shadow_color);

			if (level_of_detail_pixels>30.0f && darkness>0.19f)
			{
				real distance_fade = (level_of_detail_pixels-30.0f)*(1.0f/15.0f);
				real darkness_fade = (darkness-0.19f)*(1.0f/0.11f);

				distance_fade = PIN(distance_fade, 0.0f, 1.0f);

				if (render_object_shadow_begin(data, PIN(darkness_fade, 0.0f, 1.0f)*distance_fade))
				{
					render_object_list(data, NULL, data->object_index);
					render_object_shadow_end(data);
				}
			}
		}
	}
	else
	{
		struct object_datum *object = object_get(data->object_index);
		boolean needs_lighting = !TEST_FLAG(object->object.flags, 0) ||
			object->object.first_child_object_index!=NONE ||
			widgets_need_lighting(object->object.first_widget_index);

		if (needs_lighting || object->object.first_widget_index!=NONE)
		{
			struct object_definition *definition = object_definition_get(object->definition_index);

			if (needs_lighting)
			{
				data->lighting = object_get_cached_render_lighting(data->object_index, object_get_level_of_detail_pixels(data->object_index));
			}
			else
			{
				data->lighting = NULL;
			}

			if (editor_preprocess_rendered_object(data->object_index, data->lighting))
			{
				struct render_model_effect model_effect;

				model_effect.type = _render_object_effect_none;
				model_effect.modifier_shader = NULL;
				model_effect.modifier_animation.colors = NULL;
				model_effect.modifier_animation.values = NULL;

				data->no_planar_fog = render.fog.planar_mode!=1 ||
					plane3d_distance_to_point(&render.fog.plane, &object->object.bounding_sphere_center)>definition->object.bounding_radius;

				render_object_list(data, &model_effect, data->object_index);
			}
		}
	}

	return;
}

static void process_rendered_objects(
	struct object_render_data *data)
{
	short index;

	for (index = 0; index<rendered_objects.count; index++)
	{
		data->object_index = rendered_objects.object_indices[index];
		render_object(data);
	}

	return;
}

/* ---------- public code */

void render_objects(
	void)
{
	struct object_render_data data;
	boolean pass = FALSE;

	profile_function_enter(render_objects);

	rasterizer_models_begin(FALSE);
	find_rendered_objects();

	data.shadow = FALSE;
	do
	{
		if (pass!=rasterizer_debug_options.draw_first_person_weapon_first)
		{
			first_person_weapon_draw();
		}
		else
		{
			process_rendered_objects(&data);
		}

		pass = !pass;
	}
	while (pass);

	rasterizer_models_end();

	profile_function_exit(render_objects);

	return;
}

void render_object_shadows(
	void)
{
	struct object_render_data data;

	profile_function_enter(render_object_shadows);

	if (render_shadows)
	{
		rasterizer_environment_shadows_begin();
		data.shadow = TRUE;
		process_rendered_objects(&data);
		rasterizer_environment_shadows_end();
	}

	profile_function_exit(render_object_shadows);

	return;
}
