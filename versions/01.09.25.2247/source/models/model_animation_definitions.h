#ifndef __MODEL_ANIMATION_DEFINITIONS_H__
#define __MODEL_ANIMATION_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define ANIMATION_GRAPH_DEFINITION_TAG 'antr'

enum
{
	_animation_compressed_bit = 0,
	_animation_world_relative_bit
};

enum
{
	_animation_base = 0,
	_animation_overlay,
	_animation_replacement
};

enum
{
	_animation_frame_info_none = 0,
	_animation_frame_info_xy_translation,
	_animation_frame_info_xy_translation_yaw_rotation,
	_animation_frame_info_xyz_translation_yaw_rotation
};

enum
{
	NUMBER_OF_ANIMATION_DAMAGE_TYPES = 4,
	NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS = 4,
	NUMBER_OF_DAMAGE_PARTS = 11
};

/* ---------- types */

struct animation_list_entry
{
	char const *name;
	short type;
};

struct animation_list
{
	short count;
	struct animation_list_entry const *animations;
};

struct animation_state
{
	short index;
	short frame_index;
};

struct animation_frame_info_xy_translation
{
	real_vector2d offset;
};

struct animation_frame_info_xy_translation_yaw_rotation
{
	real_vector2d offset;
	real yaw;
};

struct animation_frame_info_xyz_translation_yaw_rotation
{
	real_vector3d offset;
	real yaw;
};

struct compressed_quaternion_6byte
{
	word iiij;
	word jjkk;
	word kwww;
};

struct compressed_quaternion_8byte
{
	short i;
	short j;
	short k;
	short w;
};

struct animation_compression_table_of_contents
{
	long rotation_keyframe_indices_offset;
	long rotation_first_frame_data_offset;
	long rotation_keyframe_data_offset;
	long translation_keyframe_node_info_offset;
	long translation_keyframe_indices_offset;
	long translation_first_frame_data_offset;
	long translation_keyframe_data_offset;
	long scale_keyframe_node_info_offset;
	long scale_keyframe_indices_offset;
	long scale_first_frame_data_offset;
	long scale_keyframe_data_offset;
};

struct animation_aiming_screen_bounds
{
	real negative_yaw_delta;
	real positive_yaw_delta;
	short negative_yaw_frame_count;
	short positive_yaw_frame_count;
	real negative_pitch_delta;
	real positive_pitch_delta;
	short negative_pitch_frame_count;
	short positive_pitch_frame_count;
};

struct animation_graph
{
	struct tag_block object_overlays;
	struct tag_block unit_seats;
	struct tag_block weapon_animations;
	struct tag_block vehicle_animations;
	struct tag_block device_animations;
	struct tag_block unit_damage_animations;
	struct tag_block first_person_weapon_animations;
	struct tag_block sound_references;
	real limp_body_node_collision_radius;
	unsigned short flags;
	unsigned short pad;
	struct tag_block nodes;
	struct tag_block animations;
};

struct animation
{
	char name[32];
	short type;
	short frame_count;
	short frame_size;
	short frame_info_type;
	unsigned long node_list_checksum;
	short node_count;
	short private_loop_frame_index;
	real weight;
	short private_key_frame_index;
	short private_second_key_frame_index;
	short next_animation_index;
	unsigned short flags;
	short sound_index;
	short private_sound_frame_index;
	unsigned char private_left_foot_frame_index;
	unsigned char private_right_foot_frame_index;
	short runtime_parent_animation_index;
	real runtime_normalized_weight;
	struct tag_data frame_info;
	unsigned long nodes_with_translation_flags[2];
	long unused_translation[2];
	unsigned long nodes_with_rotation_flags[2];
	long unused_rotation[2];
	unsigned long nodes_with_scale_flags[2];
	long unused_scale[1];
	long compressed_data_offset;
	struct tag_data default_data;
	struct tag_data data;
};

struct animation_graph_sound_reference
{
	struct tag_reference sound;
	long unused;
};

struct animation_graph_node
{
	char name[32];
	short next_sibling_node_index;
	short first_child_node_index;
	short parent_node_index;
	unsigned short pad;
	unsigned long flags;
	real_vector3d base_vector;
	real range;
	long pad1;
};

struct animation_graph_object_overlay
{
	short animation_index;
	short function_index;
	short mode;
	unsigned short pad;
	long unused[3];
};

struct animation_graph_first_person_weapon_animations
{
	long unused1[4];
	struct tag_block animations;
};

struct animation_graph_device_animations
{
	long unused[21];
	struct tag_block animations;
};

struct animation_graph_vehicle_animations
{
	struct animation_aiming_screen_bounds steering_screen_bounds;
	long unused[17];
	struct tag_block animations;
	struct tag_block suspension_animations;
};

struct animation_graph_vehicle_suspension_animation
{
	short mass_point_index;
	short animation_index;
	real full_extension_ground_depth;
	real full_compression_ground_depth;
	long unused[2];
};

struct animation_graph_unit_seat
{
	char label[32];
	struct animation_aiming_screen_bounds looking_screen_bounds;
	long unused[2];
	struct tag_block animations;
	struct tag_block ik_points;
	struct tag_block weapon_classes;
};

struct animation_graph_weapon_class
{
	char label[32];
	char grip_marker_name[32];
	char hand_marker_name[32];
	struct animation_aiming_screen_bounds aiming_screen_bounds;
	long unused[8];
	struct tag_block animations;
	struct tag_block ik_points;
	struct tag_block weapon_types;
};

struct animation_graph_weapon_type
{
	char label[32];
	long unused[4];
	struct tag_block animations;
};

struct animation_graph_weapon_animations
{
	long unused1[4];
	struct tag_block animations;
};

struct animation_graph_ik_point
{
	char marker_name[32];
	char attached_to_marker_name[32];
};

/* ---------- prototypes */

char const *animation_list_get_string(struct animation_list const *list, short index);

#define animation_get_default_data(animation) ((animation)->default_data.address)

void *animation_get_frame_data(struct animation const *animation, short frame_index);
#ifdef DEBUG
void *animation_get_frame_info(struct animation const *animation, short frame_index, short size);
#else
#define animation_get_frame_info(animation, frame_index, size) \
	TAG_DATA_GET_POINTER(&(animation)->frame_info, (frame_index) * (size), size, void)
#endif

/* ---------- globals */

extern boolean hs_model_animation_compression_enabled;
extern struct animation_list const weapon_type_animation_list;
extern struct animation_list const weapon_class_animation_list;
extern struct animation_list const unit_seat_animation_list;

#endif
