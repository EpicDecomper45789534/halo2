#ifndef __AI_SCENARIO_DEFINITIONS_H__
#define __AI_SCENARIO_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_ai_conversation_stop_if_anyone_dies_bit = 0,
	_ai_conversation_player_must_be_visible_bit = 4,
	_ai_conversation_stop_to_converse_bit,
	_ai_conversation_keep_trying_to_play_bit,
	_ai_conversation_player_must_be_looking_at_bit
};

enum
{
	_ai_conversation_participant_optional_bit = 0,
	_ai_conversation_participant_has_alternate_bit,
	_ai_conversation_participant_is_alternate_bit
};

enum
{
	_ai_conversation_selection_friendly_actor = 0,
	_ai_conversation_selection_disembodied,
	_ai_conversation_selection_in_player_vehicle,
	_ai_conversation_selection_not_in_vehicle,
	_ai_conversation_selection_sargeant,
	_ai_conversation_selection_any_actor,
	_ai_conversation_selection_radio,
	_ai_conversation_selection_radio_sargeant
};

enum
{
	_ai_conversation_address_none = 0,
	_ai_conversation_address_player,
	_ai_conversation_address_participant
};

/* ---------- types */

struct move_position_definition
{
	real_point3d position;
	real facing;
	real weight;
	real time_lower_bound;
	real time_upper_bound;
	short animation_reference_index;
	char sequence_id;
	boolean pad2;
	long unused[2];
	short cluster_index;
	word pad;
	long unused2[8];
	long surface_index;
};

struct actor_starting_location_definition
{
	real_point3d position;
	real facing;
	short cluster_index;
	char sequence_id;
	boolean flags;
	short default_state;
	short initial_state;
	short actor_palette_index;
	short command_list_index;
};

struct platoon_rule
{
	short rule_type;
	short platoon_index;
	long pad;
};

struct platoon_definition
{
	char name[32];
	dword flags;
	dword unused1[3];
	struct platoon_rule attacking_defending_rule;
	dword unused2;
	struct platoon_rule maneuvering_rule;
	dword unused3;
	dword unused4[16];
	struct tag_block unused_blocks[3];
};

struct squad_definition
{
	char name[32];
	short actor_palette_index;
	short platoon_index;
	short initial_state;
	short default_state;
	dword flags;
	short unique_leader_type;
	word pad;
	dword unused1[7];
	word pad5;
	short maneuver_squad_index;
	real squad_delay_timer;
	dword firing_position_groups[8];
	dword pad2[2];
	short min_count;
	short max_count;
	short major_upgrade;
	word pad3;
	short respawn_min_actors;
	short respawn_max_actors;
	short respawn_total_count;
	word pad4;
	real respawn_time_lower_bound;
	real respawn_time_upper_bound;
	dword unused3[12];
	struct tag_block move_positions;
	struct tag_block starting_locations;
	struct tag_block unused_block;
};

struct encounter_definition
{
	char name[32];
	dword flags;
	short team_index;
	short version;
	short searching;
	short manual_structure_bsp_reference_index;
	real respawn_time_lower_bound;
	real respawn_time_upper_bound;
	dword unused[18];
	word pad2;
	short runtime_structure_bsp_reference_index;
	struct tag_block squads;
	struct tag_block platoons;
	struct tag_block firing_positions;
	struct tag_block player_starting_locations;
};

struct firing_position_definition
{
	real_point3d position;
	short group_index;
	short cluster_index;
	long pad;
	long surface_index;
};

struct ai_command_definition
{
	short atom_type;
	short atom_modifier;
	real parameter1;
	real parameter2;
	short point1_index;
	short point2_index;
	short animation_reference_index;
	short script_reference_index;
	short recording_reference_index;
	short command_index;
	short object_name_index;
	word pad;
	dword unused;
};

struct ai_command_point_definition
{
	real_point3d position;
	long surface_index;
	dword unused;
};

struct ai_animation_reference_definition
{
	char animation_name[32];
	struct tag_reference animation_graph;
	dword unused[3];
};

struct ai_script_reference_definition
{
	char script_name[32];
	dword unused[2];
};

struct ai_recording_reference_definition
{
	char recording_name[32];
	dword unused[2];
};

struct ai_command_list
{
	char name[32];
	dword flags;
	dword unused[2];
	short manual_structure_bsp_reference_index;
	short runtime_structure_bsp_reference_index;
	struct tag_block commands;
	struct tag_block points;
	struct tag_block unused_blocks[2];
};

struct ai_conversation_participant
{
	word pad;
	word flags;
	short selection_type;
	short actor_type;
	short preexisting_object_name_index;
	short new_attach_object_name_index;
	dword unused[3];
	short dialogue_variants[6];
	char ai_index_name[32];
	long runtime_ai_index;
	dword unused2[3];
};

struct ai_conversation_line
{
	word flags;
	short participant_index;
	short address_type;
	short address_participant_index;
	dword unused;
	real delay_time;
	dword unused2[3];
	struct tag_reference dialogue[6];
};

struct ai_conversation
{
	char name[32];
	word flags;
	word pad;
	real trigger_dist;
	real run_to_player_dist;
	dword unused[9];
	struct tag_block participants;
	struct tag_block lines;
	struct tag_block unused_block;
};

struct actor_palette_entry
{
	struct tag_reference reference;
};

/* ---------- forward declarations */


struct scenario;

/* ---------- prototypes */

long scenario_get_encounter_by_name(struct scenario *scenario, char const *name);
long encounter_definition_get_squad_by_name(struct encounter_definition *encounter, char const *name);
long encounter_definition_get_platoon_by_name(struct encounter_definition *encounter, char const *name);
short choose_random_array_element(void *array, short element_size, short element_count, short weight_offset, dword *used_bit_vector);

#endif // __AI_SCENARIO_DEFINITIONS_H__
