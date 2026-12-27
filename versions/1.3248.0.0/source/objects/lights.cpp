#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "interface/first_person_weapons.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_lights.h"
#include "render/render_objects.h"
#include "render/render_submit.h"
#include "render/render_visibility.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "scenario/scenario_lights.h"
#include "structures/cluster_partitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "visibility/visibility.h"
#include "visibility/visibility_portal_traversal.h"
#include "visibility/visibility_projections_and_volumes.h"
/* The original sees a type aligned to 16 here, so that cl passes no parameter in ebx; which of its headers brings it is not known. */
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\lights.cpp"

/* Whether debug_light_passes shows the text of the rasterizer. */
#define DEBUG_LIGHT_RASTERIZER_STRING true

enum
{
	MAXIMUM_LENS_FLARES_PER_LIGHT = 1
};

/* ---------- macros */

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- types */

struct lights_game_globals_definition
{
	bool can_use_flashlight;
	long game_time_at_last_flashlight_change;
	bool render_lights;
};

/* ---------- prototypes */

long light_place(long scenario_light_index, bool create_lightmap_lights);
void light_update_state(long light_index);
void light_delete_internal(long light_index, bool maintain_unattached_list);
void light_submit_lens_flares(long light_index, short flags);

/* ---------- globals */

extern unsigned long g_invalid_scenario_lights[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIGHTS_PER_MAP)];

static real const k_light_illumination_fade_distances[k_number_of_light_distance_fadings] = { 20.0f, 15.0f, 10.0f, 5.0f, 0.0f };
static real const k_light_shadow_fade_distances[k_number_of_light_distance_fadings] = { 15.0f, 10.0f, 7.0f, 3.0f, 0.0f };
static real const k_light_shadow_quality_fade_distances[k_number_of_light_distance_fadings] = { 2.5f, 2.0f, 1.5f, 1.0f, 0.5f };
static real const k_light_specular_fade_distances[k_number_of_light_distance_fadings] = { 2.5f, 2.0f, 1.5f, 1.0f, 0.5f };
static real const k_light_shadow_tap_fade_distances[k_number_of_light_distance_fadings] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

unsigned long g_invalid_scenario_lights[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIGHTS_PER_MAP)];
bool light_debug_local_light_basis = false;
struct
{
	bool marker_initialized;
	long marker;
} lights_globals;
s_data_array *light_data;
cluster_partition light_cluster_partition;
lights_game_globals_definition *lights_game_globals;

/* ---------- code */

void lights_initialize_for_new_map(void)
{
	data_make_valid(light_data);
	lights_game_globals->render_lights = true;
	cluster_partition_make_valid(&light_cluster_partition);
	lights_game_globals->can_use_flashlight = false;
	lights_game_globals->game_time_at_last_flashlight_change = 0;
}

void lights_dispose_from_old_map(void)
{
	data_make_invalid(light_data);
	cluster_partition_make_invalid(&light_cluster_partition);
}

s_data_array *lights_get_data_array(void)
{
	match_assert(THIS_FILE, 160, light_data);
	match_assert(THIS_FILE, 161, light_data->valid);

	return light_data;
}

void lights_dispose_from_old_structure_bsp(void)
{
	c_data_iterator<light_datum> light_iterator;

	light_iterator.begin(light_data);
	while (light_iterator.next())
	{
		long light_index = light_iterator.get_index();
		light_datum const *light = light_iterator.get_datum();

		if (light->attached_object_index != NONE || light->unattached_object_index != NONE)
		{
			/* its object disconnects it */
		}
		else
		{
			if (TEST_BIT(light->flags, _light_connected_to_map_bit))
			{
				light_disconnect_from_map(light_index);
			}
			match_assert(THIS_FILE, 221, !TEST_BIT(light->flags, _light_connected_to_map_bit));
		}
	}
}

void lights_delete_all(void)
{
	c_data_iterator<light_datum> light_iterator;

	light_iterator.begin(light_data);
	while (light_iterator.next())
	{
		long light_index = light_iterator.get_index();
		light_datum const *light = light_iterator.get_datum();

		if (light->attached_object_index != NONE)
		{
			/* its object deletes it */
		}
		else
		{
			light_delete(light_index);
		}
	}
}

long light_new_unattached(long definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale)
{
	long light_index = datum_new(light_data);

	if (light_index != NONE)
	{
		light_datum *light = light_get(light_index);
		light_definition const *definition = light_definition_get(definition_index);

		light->flags = 0;
		light->definition_index = definition_index;
		light->creation_time = game_time_get();
		light->scenario_light_index = NONE;
		light->attached_object_index = NONE;
		light->object_attachment_index = NONE;
		light->object_function_reference = _string_id_empty_string;
		light->object_change_color_reference = 0;
		light->state.current_scale = scale;
		light->state.maximum_scale = scale;
		SET_FLAG(light->flags, _light_dynamic_bit, true);
		SET_FLAG(light->flags, _light_has_duration_bit, definition->effect.duration > 0.0f);
		light->first_cluster_reference_index = NONE;

		if (object_index == NONE)
		{
			match_assert(THIS_FILE, 367, node_index == NONE);

			light->state.position = *position;
			point_from_line3d(position, forward, 1.0f, &light->state.target_position);
			light->state.forward = *forward;
			light->state.up = *up;
			light->unattached_object_index = NONE;
			light->object_node_index = NONE;
		}
		else
		{
			object_datum *object = object_get(object_index);

			match_assert(THIS_FILE, 380, node_index != NONE);

			light->node_relative_position = *position;
			light->node_relative_forward = *forward;
			light->node_relative_up = *up;
			light->unattached_object_index = object_index;
			light->object_node_index = node_index;
			object->object.flags.set(_object_has_unattached_lights_bit, true);
		}

		light_update_state(light_index);
		light->marker = lights_globals.marker - 1;
		light->precomputed_structure_visibility_block_index = NONE;
	}

	return light_index;
}

void light_delete(long light_index)
{
	light_delete_internal(light_index, true);
}

bool light_update_from_scenario(long scenario_light_index)
{
	long light_index = NONE;
	c_data_iterator<light_datum> point_light_iterator;

	point_light_iterator.begin(light_data);
	while (point_light_iterator.next())
	{
		light_datum const *light = point_light_iterator.get_datum();

		if (light->scenario_light_index == scenario_light_index)
		{
			light_delete(point_light_iterator.get_index());
		}
	}

	light_index = light_place(scenario_light_index, false);

	return light_index != NONE;
}

void light_deleted_from_scenario(long scenario_light_index)
{
	c_data_iterator<light_datum> iterator;
	long deleted_light_index;

	iterator.begin(light_data);
	deleted_light_index = NONE;
	while (iterator.next())
	{
		light_datum *light = iterator.get_datum();

		if (light->scenario_light_index == scenario_light_index)
		{
			deleted_light_index = iterator.get_index();
		}
		else if (light->scenario_light_index > scenario_light_index)
		{
			light->scenario_light_index--;
		}
	}

	if (deleted_light_index != NONE)
	{
		light_delete(deleted_light_index);
	}
}

bool light_is_static_light(long light_index)
{
	light_datum const *light = light_get(light_index);
	bool static_light = false;

	if (light->scenario_light_index != NONE)
	{
		static_light = true;
	}
	else if (light->object_attachment_index != NONE)
	{
		object_datum const *object = object_get(light->attached_object_index);

		switch (object->object.object_identifier.get_type())
		{
		case _object_type_scenery:
		case _object_type_machine:
		case _object_type_control:
		case _object_type_light_fixture:
			static_light = true;
			break;
		}
	}

	return static_light;
}

long lights_get_static_light_count(void)
{
	c_data_iterator<light_datum> point_light_iterator;
	long static_light_count = 0;

	point_light_iterator.begin(light_data);
	while (point_light_iterator.next())
	{
		if (light_is_static_light(point_light_iterator.get_index()))
		{
			static_light_count++;
		}
	}

	return static_light_count;
}

long lights_unattached_connect_to_object(long object_index, bool disconnect, bool reconnect)
{
	c_data_iterator<light_datum> point_light_iterator;
	long light_count = 0;

	point_light_iterator.begin(light_data);
	while (point_light_iterator.next())
	{
		light_datum const *light = point_light_iterator.get_datum();

		if (light->unattached_object_index == object_index)
		{
			if (disconnect)
			{
				light_disconnect_from_map(point_light_iterator.get_index());
			}
			if (reconnect)
			{
				light_reconnect_to_map(point_light_iterator.get_index());
			}
			light_count++;
		}
	}

	return light_count;
}

bool light_build_render_geometry(long light_index, light_geometry *geometry, bool respect_game_engine, bool *geometry_initialized)
{
	light_datum const *light = light_get(light_index);
	struct light_definition const *light_definition = light_definition_get(light->definition_index);
	match_assert(THIS_FILE, 1332, light_definition);
	bool render_light = false;
	bool allowed = true;

	if (geometry_initialized)
	{
		*geometry_initialized = false;
	}

	if (!TEST_BIT(light_definition->flags, _light_render_in_multiplayer_override_bit) && respect_game_engine)
	{
		allowed = game_engine_allow_dynamic_lighting();
	}

	match_assert(THIS_FILE, 1347, geometry);

	if (lights_game_globals->render_lights && allowed && TEST_BIT(light->flags, _light_active_bit))
	{
		light_get_geometry(light_index, geometry);
		light_build_intermediate_geometry(&light->state, light_definition, geometry);

		if (geometry_initialized)
		{
			*geometry_initialized = true;
		}

		if (light_type_is_spherical(geometry->geometry_type))
		{
			render_light = geometry->intermediate.spherical.maximum_radius > _real_epsilon;
		}
		else
		{
			render_light = geometry->intermediate.frustum.cutoff_distance > _real_epsilon
				&& magnitude_squared2d(&geometry->intermediate.frustum.cutoff_size) > _real_epsilon * _real_epsilon;
		}
	}

	return render_light;
}

real game_flashlight_magnitude(void)
{
	real const FLASHLIGHT_MAGNITUDE_INTERPOLATION_TIME = 1.0f;
	real dt = game_ticks_to_seconds((real)(game_time_get() - lights_game_globals->game_time_at_last_flashlight_change));
	real magnitude = dt / FLASHLIGHT_MAGNITUDE_INTERPOLATION_TIME;

	magnitude = transition_function_evaluate(_transition_function_cosine, MIN(1.0f, magnitude));

	return lights_game_globals->can_use_flashlight ? magnitude : 1.0f - magnitude;
}

void game_can_use_flashlights_set(bool state)
{
	if (lights_game_globals->can_use_flashlight != state)
	{
		lights_game_globals->can_use_flashlight = state;
		lights_game_globals->game_time_at_last_flashlight_change = game_in_progress() ? game_time_get() : 0;
	}
}

void light_get_geometry(long light_index, light_geometry *geometry);

void light_build_intermediate_geometry(light_state const *state, light_definition const *definition, light_geometry *geometry);

void light_reconnect_to_map(long light_index);

bool light_is_connected_to_map(long light_index)
{
	light_datum const *light = light_get(light_index);
	bool connected = TEST_BIT(light->flags, _light_connected_to_map_bit);

	if (connected)
	{
		match_assert(THIS_FILE, 2385, TEST_BIT(light->flags, _light_active_bit));
		match_assert(THIS_FILE, 2386, objects_can_connect_to_map());
	}

	return connected;
}

short light_get_first_cluster(light_cluster_iterator *iterator, long light_index)
{
	iterator->cluster_partition = &light_cluster_partition;
	short cluster_index = (short)cluster_partition_get_first_cluster(
		iterator->cluster_partition,
		&iterator->reference_index,
		light_get(light_index)->first_cluster_reference_index);

	return cluster_index;
}

short light_get_next_cluster(light_cluster_iterator *iterator, long light_index)
{
	match_assert(THIS_FILE, 2412, iterator->cluster_partition==&light_cluster_partition);
	short cluster_index = (short)cluster_partition_get_next_cluster(iterator->cluster_partition, &iterator->reference_index);

	return cluster_index;
}

long lights_iterate_first_index(void)
{
	return data_next_index(light_data, NONE);
}

void light_get_bounding_sphere(long light_index, real_point3d *position, real *radius)
{
	light_datum const *light = light_get(light_index);

	*position = light->bounding_center;
	*radius = light->bounding_radius;
}

void light_get_lod_sphere(long light_index, real_point3d *position, real *radius)
{
	light_datum const *light = light_get(light_index);

	*position = light->lod_sphere_center;
	*radius = light->lod_sphere_radius;
}

void light_marker_begin(void)
{
	match_assert(THIS_FILE, 2475, !lights_globals.marker_initialized);
	lights_globals.marker++;
	lights_globals.marker_initialized = true;
}

bool light_unmarked(long light_index)
{
	light_datum const *light = light_get(light_index);

	match_assert(THIS_FILE, 2486, lights_globals.marker_initialized);

	if (light->marker != lights_globals.marker)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool light_mark(long light_index)
{
	light_datum *light = light_get(light_index);

	match_assert(THIS_FILE, 2502, lights_globals.marker_initialized);

	if (light->marker != lights_globals.marker)
	{
		light->marker = lights_globals.marker;
		return true;
	}
	else
	{
		return false;
	}
}

void light_marker_end(void)
{
	match_assert(THIS_FILE, 2517, lights_globals.marker_initialized);
	lights_globals.marker_initialized = false;
}

bool light_potentially_visible(long light_index)
{
	light_datum const *light = light_get(light_index);
	bool visible = false;

	if (TEST_BIT(light->flags, _light_active_bit))
	{
		real const minimum_color_magnitude = 0.05f;

		visible = light->bounding_radius > 0.0001f && light->state.illumination_fade > 0.0001f;
		visible &= magnitude_squared3d((real_vector3d const *)&light->state.diffuse_color) > minimum_color_magnitude ||
			magnitude_squared3d((real_vector3d const *)&light->state.specular_color) > minimum_color_magnitude;
	}

	return visible;
}

void light_disconnect_from_map(long light_index)
{
	light_datum *light = light_get(light_index);

	if (TEST_BIT(light->flags, _light_active_bit))
	{
		match_assert(THIS_FILE, 2552, TEST_BIT(light->flags, _light_connected_to_map_bit));
		cluster_partition_disconnect(&light_cluster_partition, light_index, &light->first_cluster_reference_index);
		SET_BIT(light->flags, _light_connected_to_map_bit, false);
	}
	else
	{
		match_assert(THIS_FILE, 2559, !TEST_BIT(light->flags, _light_connected_to_map_bit));
	}
}

void lights_submit_lens_flares(void)
{
	render_visible_lights_iterate(light_submit_lens_flares, NONE);
}

long lights_get_first_person_light_indices_for_window(long window_index, long *first_person_light_indices, long maximum_light_count)
{
	long light_count = 0;

	match_assert(THIS_FILE, 3148, first_person_light_indices);

	if (window_index != NONE)
	{
		c_data_iterator<light_datum> light_iterator;

		light_iterator.begin(light_data);
		while (light_iterator.next())
		{
			long light_index = light_iterator.get_index();
			light_datum const *light = light_get(light_index);

			if (light->definition_index != NONE)
			{
				light_definition const *definition = light_definition_get(light->definition_index);

				if (render_light_is_active_according_to_first_third_person_flags(light_index) &&
					TEST_BIT(definition->flags, _light_render_first_person_only_bit) &&
					TEST_BIT(definition->flags, _light_first_person_move_to_camera_bit) &&
					light_count < maximum_light_count)
				{
					first_person_light_indices[light_count++] = light_index;
				}
			}
		}
	}

	return light_count;
}
