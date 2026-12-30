#ifndef __OBJECTS_H__
#define __OBJECTS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define OBJECTS_H "c:\\halo\\SOURCE\\objects\\objects.h"

enum
{
	MAXIMUM_OBJECTS_PER_MAP = 2048,
	MAXIMUM_MARKERS_PER_OBJECT = 64
};

/* object_header_datum.flags */
enum
{
	_object_header_active_bit = 0,
	_object_header_collideable_bit,
	_object_header_being_created_bit,
	_object_header_being_deleted_bit,
	_object_header_do_not_update_bit,
	_object_header_connected_to_map_bit,
	_object_header_automatically_deactivate_bit,
	_object_header_child_bit,
	NUMBER_OF_OBJECT_HEADER_FLAGS
};

enum
{
	_object_mask_biped = FLAG(_object_type_biped),
	_object_mask_vehicle = FLAG(_object_type_vehicle),
	_object_mask_weapon = FLAG(_object_type_weapon),
	_object_mask_equipment = FLAG(_object_type_equipment),
	_object_mask_garbage = FLAG(_object_type_garbage),
	_object_mask_projectile = FLAG(_object_type_projectile),
	_object_mask_scenery = FLAG(_object_type_scenery),
	_object_mask_machine = FLAG(_object_type_machine),
	_object_mask_control = FLAG(_object_type_control),
	_object_mask_light_fixture = FLAG(_object_type_light_fixture),
	_object_mask_placeholder = FLAG(_object_type_placeholder),
	_object_mask_sound_scenery = FLAG(_object_type_sound_scenery),

	_object_mask_unit = _object_mask_biped | _object_mask_vehicle,
	_object_mask_item = _object_mask_weapon | _object_mask_equipment | _object_mask_garbage,
	_object_mask_device = _object_mask_machine | _object_mask_control | _object_mask_light_fixture,
	_object_mask_cannot_interpolate = _object_mask_projectile | _object_mask_scenery | _object_mask_device | _object_mask_placeholder | _object_mask_sound_scenery,
	_object_mask_all = NONE
};

/* _object_datum.flags */
enum
{
	_object_hidden_bit = 0,
	_object_on_ground_bit,
	_object_on_media_bit,
	_object_partially_under_media_bit,
	_object_wholly_under_media_bit,
	_object_at_rest_bit,
	_object_child_locations_invalid_bit,
	_object_animates_automatically_bit,
	_object_has_attached_lights_bit,
	_object_has_attached_shader_bit,
	_object_has_attached_looping_sounds_bit,
	_object_connected_to_map_bit,
	_object_mirrored_bit,
	_object_dynamic_lighting_recompute_bit,
	_object_static_lighting_recompute_bit,
	_object_static_lighting_raycast_sideways_bit,
	_object_garbage_bit,
	_object_cannot_be_garbage_bit,
	_object_shadowless_bit,
	_object_deleted_when_deactivated_bit,
	_object_cannot_be_activated_bit,
	_object_outside_of_map_bit,
	_object_cinematic_lod_bit,
	_object_cinematic_collision_bit,
	_object_no_collisions_bit,
	_object_has_collision_model_bit,
	NUMBER_OF_OBJECT_DATA_FLAGS
};

/* _object_datum.damage_flags */
enum
{
	_object_passed_body_damage_threshold_bit = 0,
	_object_passed_shield_damage_threshold_bit,
	_object_dead_bit,
	_object_shield_depleted_bit,
	_object_shield_over_charging_bit,
	_object_die_act_of_god_bit,
	_object_die_act_of_god_silent_bit,
	_object_melee_attack_inhibited_bit,
	_object_ranged_attack_inhibited_bit,
	_object_walking_inhibited_bit,
	_object_cannot_hold_weapon_bit,
	_object_cannot_take_damage_bit,
	_object_shield_charging_bit,
	_object_die_act_of_god_no_statistics_bit,
	_object_shield_damage_scripted_bit,
	NUMBER_OF_OBJECT_DAMAGE_FLAGS
};

/* object_placement_data.flags */
enum
{
	_new_object_mirrored_bit = 0,
	_new_object_never_automatically_delete_bit,
	NUMBER_OF_NEW_OBJECT_DATA_FLAGS
};

/* _object_datum.attachment_types */
enum
{
	_object_attachment_type_light = 0,
	_object_attachment_type_looping_sound,
	_object_attachment_type_effect,
	_object_attachment_type_contrail,
	_object_attachment_type_particle_system,
	NUMBER_OF_OBJECT_ATTACHMENT_TYPES
};

/* For objects_in_sphere. */
enum
{
	_object_class_collideable = 0,
	_object_class_noncollideable = 1
};

/* ---------- forward declarations */

struct cluster_partition;
struct scenario_object_datum;
struct scenario_object_permutation;
struct tag_block;

/* ---------- types */

struct objects_information
{
	short object_count;
	short active_object_count;
	real used_memory;
};

struct object_header_block_reference
{
	short size;
	short offset;
};

struct object_animation_state
{
	long animation_graph_index;
	short animation_index;
	short frame_index;
	short interpolation_frame_index;
	short interpolation_frame_count;
};

/* What follows the definition index in every object. */
struct _object_datum
{
	unsigned long flags;
	long magic_number;
	real_point3d position;
	real_vector3d translational_velocity;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d angular_velocity;
	struct location location;
	real_point3d bounding_sphere_center;
	real bounding_sphere_radius;
	real scale;
	short type;
	word render_flags;
	short owner_team_index;
	short name_index;
	short idle_ticks;
	short variant_number;
	long owner_player_index;
	long owner_object_index;
	long owner_object_definition_index;
	struct object_animation_state animation;
	real maximum_body_vitality;
	real maximum_shield_vitality;
	real body_vitality;
	real shield_vitality;
	real current_shield_damage;
	real current_body_damage;
	long umbrella_shield_object_index;
	real recent_shield_damage;
	real recent_body_damage;
	long shield_damage_decay_timer;
	long body_damage_decay_timer;
	short shield_stun_ticks;
	word damage_flags;
	long unknown_b4;
	long first_cluster_reference_index;
	long next_garbage_object_index;
	long next_object_index;
	long first_child_object_index;
	long parent_object_index;
	char parent_node_index;
	byte pad;
	boolean force_shield_update;
	byte functions_active_flags;
	real incoming_function_values[NUMBER_OF_INCOMING_OBJECT_FUNCTIONS];
	real outgoing_function_values[NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS];
	char attachment_types[MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT];
	long attachment_indices[MAXIMUM_NUMBER_OF_ATTACHMENTS_PER_OBJECT];
	long first_widget_index;
	long cached_render_state_index;
	word regions_destroyed_flags;
	short forced_shader_permutation_index;
	byte region_damage[MAXIMUM_REGIONS_PER_OBJECT];
	byte region_permutations[MAXIMUM_REGIONS_PER_OBJECT];
	real_rgb_color base_change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];
	real_rgb_color outgoing_change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];
	struct object_header_block_reference original_node_orientations;
	struct object_header_block_reference node_orientations;
	struct object_header_block_reference node_matrices;
};

/* Every kind of object starts like this: 0x1A4 bytes. */
struct object_datum
{
	long definition_index;
	struct _object_datum object;
};

struct object_header_datum
{
	short identifier;
	byte flags;
	byte type;
	short cluster_index;
	short data_size;
	struct object_datum *datum;
};

struct object_placement_data
{
	long definition_index;
	unsigned long flags;
	long owner_player_index;
	long owner_object_index;
	long owner_object_definition_index;
	short owner_team_index;
	short variant_number;
	real_point3d position;
	real height;
	real_vector3d translational_velocity;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d angular_velocity;
	real_rgb_color change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];
};

struct object_cluster_iterator
{
	struct cluster_partition *cluster_partition;
	long reference_index;
};

struct object_iterator
{
	unsigned long type_flags;
	byte flags;
	short absolute_index;
	long index;
	unsigned long signature;
};

struct object_marker
{
	short node_index;
	real_matrix4x3 node_matrix;
	real_matrix4x3 matrix;
};

/* ---------- macros */

#ifndef DEBUG
#define object_get_and_verify_type(object_index, valid_type_flags) ((void *)DATUM_GET(object_header_data, object_index, struct object_header_datum)->datum)
#endif

/* a block stored after an object's datum; the function that checks it is only in builds with asserts */
#ifdef DEBUG
#define object_block_get(object_index, datum, block) object_header_block_get(object_index, &(datum)->object.block)
#else
#define object_block_get(object_index, datum, block) ((void *)((byte *)(datum) + (datum)->object.block.offset))
#endif

#define object_get(index) ((struct object_datum *)object_get_and_verify_type(index, _object_mask_all))
#define object_try_and_get(index) ((struct object_datum *)object_try_and_get_and_verify_type(index, _object_mask_all))
#define object_header_get(index) (DATUM_GET(object_header_data, index, struct object_header_datum))

/* ---------- prototypes */

void objects_initialize(void);
void objects_dispose(void);
void objects_initialize_for_new_map(void);
void objects_dispose_from_old_map(void);
void objects_update(void);
void object_activate(long object_index);
void object_deactivate(long object_index);
void object_reset(long object_index);
void object_set_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up);
void object_translate(long object_index, real_point3d const *new_position, struct location const *new_location);
void object_placement_data_new(struct object_placement_data *data, long definition_index, long owner_object_index);
long object_new(struct object_placement_data *data);
void object_delete(long object_index);
void object_set_garbage(long object_index, boolean garbage);
short object_get_marker_by_name(long object_index, char const *name, struct object_marker *markers, short maximum_marker_count);
void object_align_marker_to_matrix(struct object_datum *object, struct object_marker const *marker, real_matrix4x3 const *matrix);
void object_delete_immediately(long object_index);
void object_reconnect_to_map(long object_index, struct location const *location);
void object_disconnect_from_map(long object_index);
long cluster_get_first_noncollideable_object(long *reference_index, short cluster_index);
long cluster_get_next_noncollideable_object(long *reference_index);
long cluster_get_first_collideable_object(long *reference_index, short cluster_index);
long cluster_get_next_collideable_object(long *reference_index);
short object_get_next_cluster(struct object_cluster_iterator *iterator, long object_index);
short object_get_first_cluster(struct object_cluster_iterator *iterator, long object_index);
void object_get_velocities(long object_index, real_vector3d *translational_velocity, real_vector3d *angular_velocity);
real_matrix4x3 *object_get_node_matrix(long object_index, short node_index);
real_matrix4x3 *object_get_node_matrices(long object_index);
void *object_try_and_get_and_verify_type(long object_index, unsigned long valid_type_flags);
void object_iterator_new(struct object_iterator *iterator, unsigned long type_flags, byte flags);
void *object_iterator_next(struct object_iterator *iterator);
long object_get_ultimate_parent(long object_index);
void object_beautify(long object_index, boolean beautiful);
void object_set_garbage(long object_index, boolean garbage);
void objects_fix_for_deleted_object(long deleted_object_index);
void garbage_collect_now(void);
void objects_information_get(struct objects_information *information);
void object_pvs_set_object(long object_index);
void object_pvs_set_camera_point(short camera_point_index);
void object_pvs_clear(void);
short objects_get_activating_cluster_index(void);
void object_definition_predict(long definition_index);
void object_predict(long object_index);
boolean object_header_block_allocate(long object_index, short block_reference_offset, short size);
void object_scripting_set_collideable(long object_index, boolean collideable);
void object_marker_begin(void);
void object_marker_end(void);
boolean object_unmarked_function(long object_index);
boolean object_mark_function(long object_index);
void objects_place(void);
long find_objects_from_point_vector(real_point3d const *position, real_vector3d const *direction, boolean (*add_object_function)(long, void *), void *custom_data, long maximum_object_count, long *object_indices);
void objects_dump_memory(void);
char const *object_get_attachment_marker_name(long object_index, short attachment_index);
boolean object_has_node(long object_index, short node_index);
void object_set_automatic_deactivation(long object_index, boolean automatic_deactivation);
void object_set_visibility(long object_index, boolean visible);
void object_get_velocities(long object_index, real_vector3d *translational_velocity, real_vector3d *angular_velocity);
struct location *object_get_location(long object_index, struct location *location);
void object_start_interpolation(long object_index, short frame_count);
void object_offset_interpolation(long object_index, real_vector3d const *offset);
void object_permute_region(long object_index, char const *permutation_name, short region_index, boolean permute);
boolean object_get_function_value(long object_index, short function_index, real *value_reference);
short objects_in_clusters_by_indices(unsigned long class_flags, short cluster_count, short const *cluster_indices, short maximum_object_count, long *object_indices);
void objects_disconnect_from_structure_bsp(void);
boolean object_visible_to_any_player(long object_index);
void object_pvs_activate(long object_index);
void objects_scripting_set_scale(long object_index, real scale, short interpolation_frame_count);
short object_get_marker_by_name(long object_index, char const *name, struct object_marker *markers, short maximum_marker_count);
void object_align_marker_to_matrix(struct object_datum *object, struct object_marker const *child_marker, real_matrix4x3 const *destination_matrix);
void object_detach(long child_object_index);
real_point3d *object_get_origin(long object_index, real_point3d *origin);
void object_get_orientation(long object_index, real_vector3d *forward, real_vector3d *up);
real_matrix4x3 *object_get_world_matrix(long object_index, real_matrix4x3 *matrix);
void object_inverse_kinematics(long hand_object_index, char const *hand_marker_name, long grip_object_index, char const *grip_marker_name, real_matrix4x3 *node_matrices);
short objects_in_sphere(unsigned long class_flags, unsigned long type_flags, struct location const *location, real_point3d const *center, real radius, long *object_indices, short maximum_count);
void objects_reconnect_to_structure_bsp(void);
void objects_paparazzi(void);
void object_export_function_values(long object_index);
void object_compute_node_matrices(long object_index);
void objects_scripting_detach(long parent_object_index, long child_object_index);
void object_render_debug(long object_index);
void object_attach_to_node(long parent_object_index, long child_object_index, short parent_node_index);
boolean object_force_inside_bsp(long object_index, real_point3d const *known_good_point);
void object_compute_node_matrices_recursive(long object_index);
void object_attach_to_marker(long parent_object_index, char const *parent_marker_name, long child_object_index, char const *child_marker_name);
long object_new_by_name(short name_index);
void objects_scripting_attach(long parent_object_index, char const *parent_marker_name, long child_object_index, char const *child_marker_name);
long object_index_from_name_index(short name_index);
void object_set_object_index_for_name_index(short name_index, long object_index);
void object_add_scenario_permutation(long object_index, struct scenario_object_permutation *permutation);
long object_new_from_scenario(struct scenario_object_datum *scenario_object, struct tag_block *palette);
void objects_garbage_collection(void);
void objects_memory_compact(void);

#ifdef DEBUG
void *object_get_and_verify_type(long object_index, unsigned long valid_type_flags);
void *object_header_block_get(long object_index, struct object_header_block_reference *reference);
#endif

/* ---------- globals */

extern struct data_array *object_header_data;
extern long global_object_marker;

/* ---------- inline code */

__inline void object_get_bounding_sphere(long object_index, real_point3d *center, real *radius)
{
	struct object_datum *object= object_get(object_index);

	match_assert("..\\objects\\objects.h", 535, center);
	match_assert("..\\objects\\objects.h", 536, radius);

	*center= object->object.bounding_sphere_center;
	*radius= object->object.bounding_sphere_radius;

	return;
}

__inline short object_get_type(long object_index)
{
	return object_header_get(object_index)->type;
}

#ifdef DEBUG
#define object_mark(object_index) object_mark_function(object_index)
#else
__inline boolean object_mark(long object_index)
{
	struct object_datum *object = object_get(object_index);

	if (object->object.magic_number != global_object_marker)
	{
		object->object.magic_number = global_object_marker;
		return TRUE;
	}

	return FALSE;
}
#endif

void object_set_automatic_deactivation(long object_index, boolean automatic_deactivation);

#endif
