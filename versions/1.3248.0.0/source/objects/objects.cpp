#include "mcc/vista.h"

#define TRANSFORM_COMPARISON_WITH_LOCALS /* see physics/havok_math.h */

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/architect_directories.h"
#include "ai/ai.h"
#include "ai/event_handling.h"
#include "ai/sector.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_definitions.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cache/texture_cache.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "devices/device_definitions.h"
#include "editor/editor_stubs.h"
#include "effects/contrails.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "items/items.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_deleted_procs.h"
#include "objects/object_early_movers.h"
#include "objects/object_lights.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_scripting.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "objects/scenery.h"
#include "objects/widgets/widgets.h"
#include "physics/collision_bsp.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_component.h"
#include "physics/havok_memory.h"
#include "physics/havok_utilities.h"
#include "physics/physics_models.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "sound/game_sound.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/lipsync_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/units.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\objects.cpp"

enum
{
	OBJECT_MEMORY_POOL_SIZE = 1024 * 1024
};

enum
{
	_garbage_collect_everything_unsafe = 0,
	_garbage_collect_everything,
	_garbage_collect_active_objects,
	_garbage_collect_for_space,
	NUMBER_OF_GARBAGE_COLLECTION_MODES
};

enum
{
	k_scripted_object_function_count = 4
};

enum
{
	k_maximum_object_override_count = 16
};

enum
{
	k_maximum_fake_lightprobes_per_structure_bsp = 2048
};

enum
{
	k_maximum_objects_in_editor = 5 * k_maximum_objects_per_map,
	OBJECT_MEMORY_POOL_SIZE_IN_EDITOR = 5 * OBJECT_MEMORY_POOL_SIZE
};

static real const k_maximum_scenario_dimension = 32768.0f;
static real const k_object_bounding_sphere_motion_distance = 0.1f;

enum
{
	OBJECT_ITERATOR_SIGNATURE = 0x86868686
};

static real const k_object_default_maximum_visibility_distance = 40.0f;
static real const k_object_maximum_visibility_distance_multiplier = 1.2f;

enum
{
	MAXIMUM_OBJECT_DUMP_FILE_SIZE = 64 * 1024 * 1024
};

enum
{
	GARBAGE_LIMIT_FREE_MEMORY_CRITICAL = 26214,
	GARBAGE_LIMIT_FREE_MEMORY_TRIGGER = 52428,
	GARBAGE_LIMIT_FREE_MEMORY_TARGET = 104857,
	GARBAGE_LIMIT_FREE_OBJECTS_CRITICAL = 51,
	GARBAGE_LIMIT_FREE_OBJECTS_TRIGGER = 102,
	GARBAGE_LIMIT_FREE_OBJECTS_TARGET = 204,
	GARBAGE_LIMIT_ACTIVE_GARBAGE_TRIGGER = 50,
	GARBAGE_LIMIT_ACTIVE_GARBAGE_TARGET = 30,
	GARBAGE_WARNING_SECONDS = 5
};

/* ---------- macros */

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

#ifdef _XBOX
#define OBJECT_DUMP_DIRECTORY "d:\\"
#else
#define OBJECT_DUMP_DIRECTORY ""
#endif

/* ---------- types */

struct s_object_globals
{
	bool connected_to_structure_bsp;
	bool force_garbage_collection;
	bool garbage_collection_unsafe;
	bool garbage_collection_cannot_run;
	short active_garbage_object_count;
	long first_garbage_object_index;
	long last_garbage_warn_time;
	long last_garbage_fail_time;
	long last_loud_noise_time;
	long object_identifier_salt;
	render_lighting cinematic_lighting;
	real scripted_object_functions[k_scripted_object_function_count];
	bool custom_animations_hold_on_last_frame;
	bool custom_animations_prevent_lipsync_head_movement;
	bool warthog_chaingun_light_disabled;
};

struct object_render_debug_data
{
	word total_nodes_solved;
	byte calls_to_compute_render_only_nodes;
	byte calls_to_compute_simulation_nodes;
	real time_to_compute_render_only_nodes;
	real time_to_compute_simulation_nodes;
};

struct s_object_override
{
	bool valid;
	long object_index;
	long shader_index;
};

struct s_object_override_globals
{
	s_object_override overrides[k_maximum_object_override_count];
};

struct s_object_marker_globals
{
	bool object_marker_initialized;
	long marker_magic_number;
	long object_magic_numbers[k_maximum_objects_per_map];
};

struct object_garbage_storage
{
	long garbage_object_count;
	long garbage_object_indices[k_maximum_objects_per_map];
};

struct s_object_dump_globals
{
	bool initialized;
	char name[256];
	object_header_datum *cached_object_headers;
	byte *cached_object_datum_storage;
	short changed_object_indices[k_maximum_objects_per_map];
	short changed_object_count;
	FILE *file;
	long file_index;
	long file_size;
};

/* What a dump file has for every tick, followed by an s_object_header and the datum of each object that changed. */
struct s_object_dump_header
{
	long time;
	unsigned long random_seed;
	short unused;
	short changed_object_count;
};

struct s_object_header
{
	short absolute_index;
	short datum_size;
};

/* The ways to free object memory, tried in order until enough is free. */
struct object_memory_release_function
{
	unsigned long mode_flags;
	bool critical_only;
	void (*initialize_function)(long mode, byte *working_memory, long working_memory_size);
	long (*function)(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size);
};

struct dump_datum
{
	long definition_index;
	e_object_type object_type;
	short maximum_size;
	long total_size;
	short count;
	short active_count;
	short garbage_count;
	short dead_count;
	short outside_map_count;
	short at_rest_count;
};

/* ---------- prototypes */

void objects_garbage_find(long mode, byte *working_memory, long working_memory_size);
long objects_garbage_release(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size);
long objects_garbage_compact(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size);
#ifdef DEBUG
void objects_garbage_verify(void);
#else
#define objects_garbage_verify() ((void)0)
#endif
void object_render_debug_internal(long object_index);
#ifdef DEBUG
void cluster_verify_object_payload(long object_index, s_object_cluster_payload const *payload);
#else
#define cluster_verify_object_payload(object_index, payload) ((void)0)
#endif
static long object_name_list_lookup(short name_index);
void object_compute_node_matrices_non_recursive(long object_index);
long object_new_from_scenario_internal(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette, bool test_simulation_object_placement, bool force_physically_simulated_objects_at_rest);
bool object_predict(long object_index, bool predict_low);
void recursive_wake_children_awoken_by_movement(long object_index);
void object_set_velocities_internal(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool desired_velocities_only);
bool object_compute_bounding_sphere(long object_index);
void object_set_position_direct(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location, bool is_editor_update);
void object_pre_delete_recursive(long object_index, bool top_level_of_deletion);
void object_delete_recursive(long object_index, bool top_level_of_deletion);
long recursive_object_adder(long object_index, bool (*add_object_function)(long, void *), void *custom_data, long object_count, long maximum_count, long *object_indices);
s_object_override *object_override_get(long override_index);
long object_override_create(long object_index);
long object_override_find(long object_index);
int __cdecl sort_dumps(void const *vd1, void const *vd2);
void object_add_to_dump(long object_index, dump_datum *dump);
void object_dump_write(FILE *stream, dump_datum *dump);
void resursive_add_child_objects_to_list(long object_index, long object_definition_index, long object_list_index);

/* ---------- globals */

static s_damage_owner const k_damage_owner_unknown = { NONE, NONE, NONE };
s_damage_owner const *global_damage_owner_unknown = &k_damage_owner_unknown;

bool debug_objects_bounding_spheres = true;
bool debug_objects_render_models = true;
bool debug_objects_collision_models = true;
bool debug_objects_early_movers = true;
bool debug_objects_physics_models = true;
bool debug_objects_sound_spheres = true;

long debug_last_out_of_memory_dump_game_time;

bool debug_object_dump_log;
bool debug_object_garbage_collection;

static s_object_override_globals object_override_globals;
static s_object_dump_globals object_dump_globals;
static object_render_debug_data g_object_render_debug_data[k_maximum_objects_per_map];
static real_matrix4x3 g_render_time_node_matrices[MAXIMUM_NODES_PER_MODEL];
static real_orientation g_node_orientations_scratch[MAXIMUM_NODES_PER_MODEL];

cluster_partition noncollideable_object_cluster_partition;
cluster_partition collideable_object_cluster_partition;
bool object_memory_non_gamestate;
s_data_array *object_header_data;

bool debug_objects_names;
bool debug_objects_full_names;
bool debug_objects_functions;
bool debug_objects_position_velocity;
bool debug_objects_origin;
bool debug_objects_root_node;
bool debug_objects_dynamic_render_bounding_spheres;
bool debug_objects_model_targets;
bool debug_objects_contact_points;
bool debug_objects_constraints;
bool debug_objects_vehicle_physics;
bool debug_objects_mass;
bool debug_objects_pathfinding;
bool debug_objects_profile_times;
bool debug_objects_node_bounds;
bool debug_objects_indices;
bool debug_objects_garbage;
bool debug_objects_active_nodes;
bool debug_objects_animation_times;
bool allow_all_sounds_on_player;
bool debug_objects_sentinel_physics_ignore_lag;
bool debug_objects_ignore_node_masks;
bool debug_objects_force_awake;
bool debug_objects_force_render_time_node_processing;
bool debug_objects_disable_node_animation;

static long *g_object_name_list;

static s_memory_pool *object_memory_pool;
static s_object_globals *object_globals;
static s_object_marker_globals object_marker_globals;

static profile_section object_move_postprocess_matrices = { "object_move_postprocess_matrices", NONE, true };
static profile_section object_move_object_move = { "object_move_object_move", NONE, true };
static profile_section object_move_connect_lights = { "object_move_connect_lights", NONE, true };
static profile_section object_move_bounding_sphere = { "object_move_bounding_sphere", NONE, true };
static profile_section object_move_type_move = { "object_move_type_move", NONE, true };
static profile_section object_move_compute_node_matrices = { "object_move_compute_node_matrices", NONE, true };
static profile_section object_move_respond_to_physics = { "object_move_respond_to_physics", NONE, true };
static profile_section object_move_collision_damage = { "object_move_collision_damage", NONE, true };

static profile_section profile_section_internal_object_compute_animated_node_orientations = { "internal_object_compute_animated_node_orientations", NONE, true };

static object_memory_release_function const object_memory_release_functions[] =
{
	{ FLAG(_garbage_collect_for_space), false, NULL, objects_garbage_compact },
	{ MASK(NUMBER_OF_GARBAGE_COLLECTION_MODES), false, objects_garbage_find, objects_garbage_release },
	{ FLAG(_garbage_collect_for_space), false, NULL, objects_garbage_compact },
	{ FLAG(_garbage_collect_for_space), true, NULL, ai_release_inactive_swarms },
	{ FLAG(_garbage_collect_for_space), true, ai_find_inactive_squads, ai_release_inactive_squads },
	{ 0, false, NULL, NULL }
};

/* ---------- code */

void object_activate(long object_index);

void object_set_always_active(long object_index, bool always_active)
{
	object_datum *object = object_get(object_index);

	if (object->object.flags.test(_object_always_active_bit) != always_active)
	{
		object->object.flags.set(_object_always_active_bit, always_active);

		if (always_active)
		{
			object_wake(object_index);
			object_activate(object_index);
		}
	}
}

void object_wake(long object_index);

void object_reset(long object_index)
{
	object_set_velocities(object_index, global_zero_vector3d, global_zero_vector3d);
	object_set_at_rest(object_index, false);
	havok_object_delete(object_index);
	object_type_reset(object_index);
	havok_object_new(object_index);
}

void object_set_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location)
{
	object_set_position_direct(object_index, position, forward, up, location, false);
}

void object_set_position_in_editor(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location)
{
	object_set_position_direct(object_index, position, forward, up, location, true);

	if (TEST_BIT(_object_mask_physically_simulated, object_get_type(object_index)))
	{
		object_set_at_rest(object_index, false);
	}
}

void object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	object_set_velocities_direct(object_index, translational_velocity, angular_velocity);

	if ((translational_velocity != NULL && magnitude_squared3d(translational_velocity) > 0.0001f)
		|| (angular_velocity != NULL && magnitude_squared3d(angular_velocity) > 0.0001f))
	{
		object_set_at_rest(object_index, false);
		object_wake(object_index);
		object_set_requires_motion(object_index);
	}
}

void object_set_velocities_direct(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	object_set_velocities_internal(object_index, translational_velocity, angular_velocity, false);
	havok_object_set_velocities(object_index, translational_velocity, angular_velocity, true);
}

void object_set_velocities_internal(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool desired_velocities_only)
{
	object_datum *object = object_get(object_index);
#ifndef TAG_BUILD
	unsigned long simulation_updated_flags = 0;
#endif

	if (translational_velocity != NULL)
	{
		object->object.translational_velocity = *translational_velocity;
#ifndef TAG_BUILD
		SET_BIT(simulation_updated_flags, _simulation_object_update_translational_velocity_bit, true);
#endif
	}

	if (angular_velocity != NULL)
	{
		object->object.angular_velocity = *angular_velocity;
#ifndef TAG_BUILD
		SET_BIT(simulation_updated_flags, _simulation_object_update_angular_velocity_bit, true);
#endif
	}

#ifndef TAG_BUILD
	if (desired_velocities_only)
	{
	}
	else if (simulation_updated_flags != 0)
	{
		simulation_action_object_update(object_index, simulation_updated_flags);
	}
#endif
}

void object_set_desired_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool force_active)
{
	object_set_velocities_internal(object_index, translational_velocity, angular_velocity, true);
	havok_object_set_velocities(object_index, translational_velocity, angular_velocity, force_active);
}

void object_apply_acceleration(long object_index, long node_index, real_point3d const *location, real_vector3d const *acceleration, real_vector3d const *angular_acceleration)
{
	long accelerated_object_index;
	real_vector3d new_translational_velocity;
	real_vector3d new_angular_velocity;

	if (havok_object_apply_acceleration(object_index, node_index, location, acceleration, angular_acceleration, &accelerated_object_index, &new_translational_velocity, &new_angular_velocity))
	{
		object_datum *accelerated_object = object_get(accelerated_object_index);

		accelerated_object->object.physics_flags.set(_object_at_rest_bit, false);
		object_wake(accelerated_object_index);
		object_set_requires_motion(accelerated_object_index);
		accelerated_object->object.translational_velocity = new_translational_velocity;
		accelerated_object->object.angular_velocity = new_angular_velocity;
	}
}

void c_object_identifier::create_dynamic(e_object_type type)
{
	object_globals->object_identifier_salt++;

	m_type = type;
	m_source = _object_source_dynamic;
	m_origin_bsp_index = NONE;
	m_unique_id = object_globals->object_identifier_salt;
}

void c_object_identifier::create_from_scenario(e_object_type type, long unique_id)
{
	m_type = type;
	m_source = _object_source_editor;
	m_origin_bsp_index = NONE;
	m_unique_id = unique_id;
}

void c_object_identifier::create_from_structure(e_object_type type, short origin_bsp_index, long unique_id)
{
	m_type = type;
	m_source = _object_source_structure_object;
	m_origin_bsp_index = origin_bsp_index;
	m_unique_id = unique_id;
}

s_scenario_object *c_object_identifier::find_scenario_object(long *out_scenario_object_index) const
{
	s_scenario_object *result = NULL;
	e_object_source source = get_source();

	if (source == _object_source_editor || source == _object_source_structure_object)
	{
		object_type_definition *type_definition = object_type_definition_get(get_type());

		if (type_definition->placement_tag_block_offset != NONE)
		{
			long datum_size = 0;
			tag_block *scenario_object_block = scenario_get_object_type_scenario_datums(global_scenario_get(), get_type(), &datum_size);

			for (long scenario_object_index = 0; scenario_object_index < scenario_object_block->count; scenario_object_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_object_block, scenario_object_index, datum_size);

				if (scenario_object->object.object_identifier.is_equal(this))
				{
					result = scenario_object;

					if (out_scenario_object_index != NULL)
					{
						*out_scenario_object_index = scenario_object_index;
					}

					break;
				}
			}
		}
	}

	return result;
}

void c_object_identifier::clear_for_deletion()
{
	m_source = _object_source_none;
	m_origin_bsp_index = NONE;
	m_unique_id = NONE;
}

void object_delete_immediately(long object_index)
{
	object_pre_delete_recursive(object_index, true);
	object_delete_recursive(object_index, true);
}

void object_notify_in_local_physics_object(long object_index, long local_physics_space_object_index)
{
	object_datum *object = object_get(object_index);

	object->object.physics_flags.set(_object_in_local_physics_bit, true);
	object->object.local_physics_space_object_index = local_physics_space_object_index;
}

short object_get_first_cluster(object_cluster_iterator *iterator, long object_index)
{
	short cluster_index;
	long parent_object_index = object_get_ultimate_parent(object_index);
	object_datum const *parent_object = object_get(parent_object_index);

	iterator->cluster_partition = parent_object->object.flags.test(_object_uses_collidable_list_bit)
		? &collideable_object_cluster_partition
		: &noncollideable_object_cluster_partition;

	cluster_index = cluster_partition_get_first_cluster(iterator->cluster_partition, &iterator->reference_index, parent_object->object.first_cluster_reference_index);

	return cluster_index;
}

void object_update_collision_culling(long object_index);

real_matrix4x3 *object_get_node_matrix(long object_index, short node_index);

void object_set_at_rest(long object_index, bool at_rest)
{
	e_object_type object_type = object_get_type(object_index);
	object_datum *object = object_get(object_index);

	if (TEST_MASK(FLAG(object_type), _object_mask_physically_simulated) &&
		object->object.physics_flags.test(_object_connected_to_physics_bit) &&
		object->object.havok_component_index != NONE)
	{
		if (at_rest)
		{
		}
		else
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

			havok_component->force_activate();
			object->object.physics_flags.set(_object_at_rest_bit, false);
		}
	}
	else
	{
		object->object.physics_flags.set(_object_at_rest_bit, at_rest);
	}

	if (!at_rest)
	{
		object_wake(object_index);
	}

#ifndef TAG_BUILD
	if (TEST_MASK(FLAG(object_type), _object_mask_item))
	{
		simulation_action_object_update(object_index, FLAG(_simulation_item_update_at_rest_bit));
	}
	else if (TEST_MASK(FLAG(object_type), _object_mask_projectile))
	{
		simulation_action_object_update(object_index, FLAG(_simulation_projectile_update_at_rest_bit));
	}
#endif
}

bool object_is_at_rest(long object_index)
{
	object_datum const *object = object_get(object_index);

	return object->object.physics_flags.test(_object_at_rest_bit);
}

inline bool object_is_hidden_internal(object_header_datum const *object_header, object_datum const *object);

bool object_is_hidden_non_recursive(long object_index)
{
	object_header_datum const *object_header = object_header_get(object_index);
	object_datum const *object = object_get(object_index);

	return object_is_hidden_internal(object_header, object);
}

bool object_is_connected_to_map(long object_index)
{
	long parent_object_index = object_get_ultimate_parent(object_index);
	object_header_datum const *parent_object_header = object_header_get(parent_object_index);

	return TEST_BIT(parent_object_header->flags, _object_header_connected_to_map_bit);
}

real_point3d *object_get_origin(long object_index, real_point3d *origin)
{
	object_datum *object = object_get(object_index);

	if (object->object.parent_object_index == NONE)
	{
		*origin = object->object.relative_position;
	}
	else
	{
		real_matrix4x3 *parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		matrix4x3_transform_point(parent_node_matrix, &object->object.relative_position, origin);
	}

	return origin;
}

real_matrix4x3 *object_get_world_matrix(long object_index, real_matrix4x3 *matrix)
{
	object_datum *object = object_get(object_index);

	matrix4x3_from_point_and_vectors(matrix, &object->object.relative_position, &object->object.forward, &object->object.up);

	if (object->object.parent_object_index != NONE)
	{
		real_matrix4x3 *parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		matrix4x3_multiply(parent_node_matrix, matrix, matrix);
	}

	return matrix;
}

location *object_get_location(long object_index, location *location)
{
	*location = object_get(object_get_ultimate_parent(object_index))->object.location;

	return location;
}

long object_get_variant_index(long object_index)
{
	object_datum *object = object_get(object_index);

	return object->object.model_variant_index;
}

void object_set_model_state_property_per_region(long object_index, long region_index, long property_flag_index, short region_property_flag_value_bit_vector);

void object_set_model_state_property(long object_index, long region_index, long property_flag_index, bool property_flag_value)
{
	object_set_model_state_property_per_region(object_index, region_index, property_flag_index, property_flag_value ? USHRT_MAX : 0);
}

void scripted_object_function_set(long function_index, real value)
{
	if (function_index >= 0 && function_index < NUMBEROF(object_globals->scripted_object_functions))
	{
		object_globals->scripted_object_functions[function_index] = PIN(value, 0.0f, 1.0f);
	}
}

bool object_get_function_value(long object_index, string_id function_name, real *out_function_magnitude);

void object_iterator_begin(s_object_iterator *iterator, unsigned long type_mask, unsigned char header_mask)
{
	data_verify(object_header_data);

	iterator->signature = OBJECT_ITERATOR_SIGNATURE;
	iterator->type_mask = type_mask ? type_mask : _object_mask_all;
	iterator->header_mask = header_mask;
	iterator->absolute_index = 0;
	iterator->index = NONE;
}

long object_count(long object_type_flags, unsigned char object_header_flags)
{
	long count = 0;
	c_object_iterator<object_datum> iterator;

	iterator.begin(object_type_flags, object_header_flags);

	while (iterator.next())
	{
		count++;
	}

	return count;
}

long object_get_root_object(long object_index)
{
	while (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (!object->object.flags.test(_object_created_with_parent_bit))
		{
			break;
		}

		object_index = object->object.parent_object_index;
	}

	return object_index;
}

long object_get_ultimate_parent(long object_index);

void object_get_closest_point_and_normal(long object_index, real_point3d const *input_point, real_point3d *closest_point, real_vector3d *closest_normal)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE
		&& calculate_closest_point_and_normal_on_havok_component(object->object.havok_component_index, input_point, closest_point, closest_normal))
	{
	}
	else
	{
		*closest_point = object->object.bounding_sphere_center;
		*closest_normal = *global_up3d;
	}
}

long object_index_from_name_index(short name_index)
{
	return object_name_list_lookup(name_index);
}

void object_set_garbage(long object_index, bool garbage, long garbage_timer);

void object_set_requires_motion(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);

	if (TEST_BIT(object_header->flags, _object_header_child_bit))
	{
		object_index = object_get_ultimate_parent(object_index);
		object_header = object_header_get(object_index);
	}

	if (TEST_BIT(object_header->flags, _object_header_active_bit))
	{
		object_wake(object_index);
		SET_BIT(object_header->flags, _object_header_requires_motion_bit, true);
	}

	recursive_wake_children_awoken_by_movement(object_index);
}

bool object_definition_predict(long definition_index, bool predict_low);

bool object_predict(long object_index, bool predict_low)
{
	bool all_resources_ready = true;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (geometry_cache_debug_options.block_warning)
		{
			console_printf("object predict");
		}

		all_resources_ready &= object_definition_predict(object->definition_index, predict_low);

		for (long child_index = object->object.first_child_object_index; child_index != NONE; )
		{
			object_datum *child = object_get(child_index);

			all_resources_ready &= object_predict(child_index, predict_low);
			child_index = child->object.next_object_index;
		}
	}

	return all_resources_ready;
}

void object_cinematic_lod(long object_index, bool beautiful)
{
	if (object_index != NONE)
	{
		object_get(object_index)->object.flags.set(_object_cinematic_lod_bit, beautiful);
	}
}

void object_uses_cinematic_lighting(long object_index, bool uses_cinematic_lighting)
{
	if (object_index != NONE)
	{
		object_get(object_index)->object.flags.set(_object_uses_cinematic_lighting_bit, uses_cinematic_lighting);
	}
}

void cinematic_lighting_set_primary_light(real pitch, real yaw, real red, real green, real blue)
{
	real_euler_angles2d direction;

	set_real_euler_angles2d(&direction, k_degrees_to_radians * pitch, k_degrees_to_radians * yaw);
	vector3d_from_euler_angles2d(&object_globals->cinematic_lighting.distant_lights[0].direction, &direction);
	negate_vector3d(&object_globals->cinematic_lighting.distant_lights[0].direction, &object_globals->cinematic_lighting.distant_lights[0].direction);
	set_real_rgb_color(&object_globals->cinematic_lighting.distant_lights[0].color, red, green, blue);

	object_globals->cinematic_lighting.shadow_vector = object_globals->cinematic_lighting.distant_lights[0].direction;
	object_globals->cinematic_lighting.radiosity_accuracy = 0.8f;
	object_globals->cinematic_lighting.shadow_opacity = 0.8f;
	object_globals->cinematic_lighting.cinematic_light_index = NONE;
}

void cinematic_lighting_set_secondary_light(real pitch, real yaw, real red, real green, real blue)
{
	real_euler_angles2d direction;

	set_real_euler_angles2d(&direction, k_degrees_to_radians * pitch, k_degrees_to_radians * yaw);
	vector3d_from_euler_angles2d(&object_globals->cinematic_lighting.distant_lights[1].direction, &direction);
	negate_vector3d(&object_globals->cinematic_lighting.distant_lights[1].direction, &object_globals->cinematic_lighting.distant_lights[1].direction);
	set_real_rgb_color(&object_globals->cinematic_lighting.distant_lights[1].color, red, green, blue);
}

void cinematic_lighting_set_ambient_light(real red, real green, real blue)
{
	set_real_rgb_color(&object_globals->cinematic_lighting.ambient_color, red, green, blue);
}

render_lighting *objects_get_cinematic_lighting(void)
{
	return &object_globals->cinematic_lighting;
}

void object_cinematic_collision(long object_index, bool beautiful)
{
	if (object_index != NONE)
	{
		object_get(object_index)->object.flags.set(_object_cinematic_collision_bit, beautiful);
		object_update_collision_culling(object_index);
	}
}

void object_cinematic_visibility(long object_index, bool visible)
{
	if (object_index != NONE)
	{
		object_get(object_index)->object.flags.set(_object_cinematic_visibility_bit, visible);
	}
}

void object_compute_node_matrices(long object_index)
{
	object_datum *object = object_get(object_index);

	object_compute_node_matrices_non_recursive(object_index);
	object_compute_bounding_sphere(object_index);

	for (object_index = object->object.first_child_object_index; object_index != NONE; object_index = object->object.next_object_index)
	{
		object = object_get(object_index);

		if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_machine))
		{
			/* machines compute their own */
		}
		else
		{
			object_compute_node_matrices(object_index);
		}
	}
}

real object_get_function_value_simple(long object_index, string_id function_name)
{
	real magnitude;
	bool active = object_get_function_value(object_index, function_name, &magnitude);

	if (!active)
	{
		magnitude = 0.0f;
	}

	return magnitude;
}

void object_render_debug(long object_index)
{
	bool render_this_object = true;
	e_object_type object_type = object_get_type(object_index);

	if (TEST_BIT(FLAG(_object_type_sound_scenery), object_type))
	{
		render_this_object = debug_objects_sound_spheres;
	}

	if (render_this_object)
	{
		object_render_debug_internal(object_index);
	}
}

static long object_name_list_lookup(short name_index)
{
	if (name_index >= 0 && name_index < MAXIMUM_OBJECT_NAMES_PER_SCENARIO)
	{
		return g_object_name_list[name_index];
	}
	else
	{
		return NONE;
	}
}

long object_new_from_scenario(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette, bool force_physically_simulated_objects_at_rest)
{
	return object_new_from_scenario_internal(object_type, scenario_datum_index, scenario_object, palette, true, force_physically_simulated_objects_at_rest);
}

void objects_memory_compact(void)
{
	objects_garbage_collection();
	memory_pool_compact(object_memory_pool);
}

long objects_garbage_compact(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size)
{
	memory_pool_compact(object_memory_pool);
	csstrnzcpy(out_description, "<compact>", description_size);

	return 0;
}

bool garbage_collection_can_run(void)
{
	return !object_globals->garbage_collection_cannot_run;
}

void objects_garbage_collection(void);

long recursive_object_adder(long object_index, bool (*add_object_function)(long, void *), void *custom_data, long object_count, long maximum_count, long *object_indices)
{
	object_datum *object = object_get(object_index);

	if (object_count >= maximum_count)
	{
		goto exit;
	}

	if (!add_object_function || add_object_function(object_index, custom_data))
	{
		object_indices[object_count++] = object_index;
	}

	if (object->object.first_child_object_index != NONE)
	{
		object_count = recursive_object_adder(object->object.first_child_object_index, add_object_function, custom_data, object_count, maximum_count, object_indices);
	}

	if (object->object.next_object_index != NONE)
	{
		object_count = recursive_object_adder(object->object.next_object_index, add_object_function, custom_data, object_count, maximum_count, object_indices);
	}

exit:
	return object_count;
}

int __cdecl sort_dumps(void const *vd1, void const *vd2)
{
	dump_datum const *dump1 = (dump_datum const *)vd1;
	dump_datum const *dump2 = (dump_datum const *)vd2;

	if (dump1->total_size < dump2->total_size)
	{
		return 1;
	}
	else if (dump1->total_size > dump2->total_size)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

void object_add_to_dump(long object_index, dump_datum *dump)
{
	object_header_datum *header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	if (header->data_size > dump->maximum_size)
	{
		dump->maximum_size = header->data_size;
	}

	dump->total_size += header->data_size;
	dump->count += 1;

	if (TEST_BIT(header->flags, _object_header_active_bit))
	{
		dump->active_count += 1;
	}

	if (object->object.flags.test(_object_garbage_bit))
	{
		dump->garbage_count += 1;
	}

	if (object->object.damage_flags.test(_object_dead_bit))
	{
		dump->dead_count += 1;
	}

	if (object->object.physics_flags.test(_object_at_rest_bit))
	{
		dump->at_rest_count += 1;
	}

	{
		long parent_object_index = object_get_ultimate_parent(object_index);
		object_datum *parent_object = object_get(parent_object_index);

		if (parent_object->object.flags.test(_object_outside_of_map_bit) || parent_object->object.location.cluster_index == NONE)
		{
			dump->outside_map_count += 1;
		}
	}
}

void object_dump_write(FILE *stream, dump_datum *dump)
{
	char const *name = "unknown";

	if (dump->definition_index != NONE)
	{
		name = tag_get_name(dump->definition_index);
	}
	else if (dump->object_type != NONE)
	{
		name = object_type_get_name(dump->object_type);
	}

	fprintf(stream, "% 6d (% 6d) [% 7d/% 7d/% 7d/% 7d] % 7d % 7d %s\r\n",
		dump->count,
		dump->active_count,
		dump->garbage_count,
		dump->dead_count,
		dump->outside_map_count,
		dump->at_rest_count,
		dump->maximum_size,
		dump->total_size,
		name);
}

#ifdef TAG_BUILD
/* After the tags of an object changed: false if the blocks in its header no longer have the right sizes. */

/* Deletes the object and makes it again, with the player and the weapons it had. */
#endif

bool c_object_identifier::is_equal(c_object_identifier const *other) const
{
	bool equal = true;

	equal &= m_source == other->m_source;
	equal &= m_type == other->m_type;
	equal &= m_unique_id == other->m_unique_id;

	if (equal && m_source == _object_source_structure_object)
	{
		equal &= m_origin_bsp_index == other->m_origin_bsp_index;
	}

	return equal;
}

void object_override_set_shader(long object_index, long shader_index)
{
	long override_index = object_override_create(object_index);

	if (override_index != NONE)
	{
		s_object_override *override = object_override_get(override_index);

		override->shader_index = shader_index;
	}
}

long object_override_get_shader(long object_index)
{
	long override_index = object_override_find(object_index);
	long shader_index = NONE;

	if (override_index != NONE)
	{
		s_object_override *override = object_override_get(override_index);

		shader_index = override->shader_index;
	}

	return shader_index;
}

void object_set_body_vitality(long object_index, real vitality, short stun_ticks)
{
	object_datum *object = object_get(object_index);

	object->object.body_vitality = vitality;
	object->object.body_stun_ticks = stun_ticks;
}

void object_set_shield_stun(long object_index, long stun_ticks)
{
	object_datum *object = object_get(object_index);

	object->object.shield_stun_ticks = (short)PIN(stun_ticks, 0, SHORT_MAX - 1);
}

void object_set_infinite_shield_stun(long object_index)
{
	object_datum *object = object_get(object_index);

	object->object.shield_stun_ticks = SHORT_MAX;
}

void object_resurrect(long object_index)
{
	object_datum *object = object_get(object_index);

	object->object.damage_flags.set(_object_dead_bit, false);
	object_update_collision_culling(object_index);
	object_set_garbage(object_index, false, NONE);
	object_damage_handle_resurrection(object_index);
}

long object_list_children_by_definition(long parent_object_index, long object_definition_index)
{
	long object_list_index = NONE;

	if (parent_object_index != NONE)
	{
		object_list_index = object_list_new();

		if (object_list_index != NONE)
		{
			object_datum *object = object_get(parent_object_index);

			if (object->object.first_child_object_index != NONE)
			{
				resursive_add_child_objects_to_list(object->object.first_child_object_index, object_definition_index, object_list_index);
			}
		}
	}

	return object_list_index;
}

void object_make_noise(long object_index, e_sound_type effect_type, e_ai_sound_volume volume)
{
	/* nothing is left of it in the tools */
#ifndef TAG_BUILD
	if (object_index != NONE)
	{
		object_header_datum *object_header = object_header_get(object_index);

		if (TEST_BIT(_object_mask_unit, object_header->type))
		{
			ai_handle_unit_effect(object_index, effect_type, volume);
		}
	}

	if (volume == _ai_sound_volume_loud)
	{
		object_globals->last_loud_noise_time = game_time_get();
	}
#endif
}

bool object_custom_animations_prevent_lipsync_head_movement(void)
{
	return object_globals->custom_animations_prevent_lipsync_head_movement;
}

bool object_custom_animations_hold_on_last_frame(void)
{
	return object_globals->custom_animations_hold_on_last_frame;
}

void objects_enable_warthog_chaingun_light(bool enable)
{
	object_globals->warthog_chaingun_light_disabled = !enable;
}

bool objects_is_warthog_chaingun_light_enabled(void)
{
	return !object_globals->warthog_chaingun_light_disabled;
}
