/*
AI_COMMUNICATION.C
*/

/* ---------- headers */

#include <stdio.h>
#include <string.h>

#include "cseries/cseries.h"
#include "ai/actor_definitions.h"
#include "ai/actor_looking.h"
#include "ai/actor_perception.h"
#include "ai/actor_types.h"
#include "ai/actions.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_profile.h"
#include "ai/ai_debug.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/encounters.h"
#include "ai/props.h"
#include "cseries/errors.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "objects/damage_effect_definitions.h"
#include "game/players.h"
#include "main/console.h"
#include "main/main.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\ai_communication.c"

enum
{
	_ai_communication_priority_none = 0,
	_ai_communication_priority_filler,
	_ai_communication_priority_chatter,
	_ai_communication_priority_talk,
	_ai_communication_priority_communicate,
	_ai_communication_priority_shout,
	_ai_communication_priority_yell,
	_ai_communication_priority_exclaim,
	NUMBER_OF_AI_COMMUNICATION_PRIORITIES
};

enum
{
	_comm_team_human = 0,
	_comm_team_covenant,
	NUMBER_OF_AI_COMMUNICATION_TEAMS
};

enum
{
	_communication_rating_normal = 0,
	_communication_rating_low,
	NUMBER_OF_COMMUNICATION_RATINGS
};

enum
{
	_communication_timer_chatter = 0,
	_communication_timer_talk,
	_communication_timer_unit,
	_communication_timer_shout,
	_communication_timer_overlap,
	NUMBER_OF_COMMUNICATION_TIMERS
};

enum
{
	_comm_protagonist_subject = 0,
	_comm_protagonist_cause,
	_comm_protagonist_friend,
	_comm_protagonist_target,
	_comm_protagonist_enemy,
	NUMBER_OF_COMMUNICATION_PROTAGONIST_TYPES
};

enum
{
	_reply_usage_override_scripted_bit = 0,
	NUMBER_OF_REPLY_USAGE_FLAGS
};

enum
{
	_find_actor_allow_lookup_bit = 0,
	_find_actor_near_to_players_bit,
	_find_actor_same_vehicle_bit,
	_find_actor_allow_subject_bit,
	_find_actor_allow_cause_bit,
	NUMBER_OF_FIND_ACTOR_FLAGS
};

enum
{
	_find_actor_mode_same_team = 0,
	_find_actor_mode_friend,
	_find_actor_mode_enemy,
	NUMBER_OF_FIND_ACTOR_MODES
};

enum
{
	_participant_rejected_swarm = 0,
	_participant_rejected_wrong_type,
	_participant_rejected_already_conversing,
	_participant_rejected_nowhere_near_player,
	_participant_rejected_selection,
	_participant_rejected_not_near_player,
	_participant_rejected_no_dialogue_match,
	NUMBER_OF_PARTICIPANT_REJECTION_REASONS
};

enum
{
	NUMBER_OF_AI_COMMUNICATION_TYPES = 57,
	MAXIMUM_CONVERSATIONS_PER_MAP = 128,
	MAXIMUM_CONVERSATIONS_IN_GAME = 8,
	MAXIMUM_PARTICIPANTS_PER_CONVERSATION = 8,
	MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT = 6
};

enum
{
	_comm_hostility_none = 0,
	_comm_hostility_self,
	_comm_hostility_friend,
	_comm_hostility_enemy,
	_comm_hostility_traitor,
	NUMBER_OF_AI_COMMUNICATION_HOSTILITIES
};

enum
{
	_comm_enemy_never = 0,
	_comm_enemy_dead,
	_comm_enemy_lost,
	_comm_enemy_not_visible,
	_comm_enemy_not_dangerous,
	_comm_enemy_visible,
	NUMBER_OF_COMMUNICATION_ENEMY_STATUS_TYPES
};

enum
{
	_comm_group_extended = 0,
	_comm_group_tactical,
	NUMBER_OF_COMMUNICATION_GROUP_TYPES
};

enum
{
	_speech_disabled_by_chatter = 0,
	_speech_disabled_by_talk,
	_speech_disabled_by_shout
};

enum
{
	_comm_look_direction_subject = 1,
	_comm_look_direction_protagonist,
	_comm_look_direction_target,
	_comm_look_direction_danger
};

enum
{
	_dialogue_usage_lookup_bit = 0,
	_dialogue_usage_force_bit,
	_dialogue_usage_immediate_notify_bit,
	_dialogue_usage_player_bit,
	_dialogue_usage_same_vehicle_bit,
	_dialogue_usage_allow_subject_bit,
	_dialogue_usage_override_scripted_bit,
	NUMBER_OF_DIALOGUE_USAGE_FLAGS
};

enum
{
	_ai_information_look_none = 0,
	_ai_information_look_unit,
	_ai_information_look_object
};

enum
{
	_secondary_look_priority_none = 0,
	_secondary_look_priority_default
};

enum
{
	_race_none = 0
};

#define MAXIMUM_COMMUNICATION_POSSIBILITIES 16
#define FIND_ACTOR_WITNESS_DISTANCE 18.0f
#define FIND_ACTOR_FRIEND_DISTANCE 10.0f
#define FIND_ACTOR_ENEMY_DISTANCE 12.0f

#define FIND_ACTOR_REPLY_DISTANCE 9.0f

/* ---------- types */

struct dialogue_usage
{
	short communication_type;
	short communication_priority;
	short vocalization_type;
	short animation_type;
	short protagonist_type;
	short protagonist_look_priority;
	short recipient_look_direction;
	short recipient_look_priority;
	real weight;
	real repeat_delay;
	short flags;
	short required_group;
	short required_hostility;
	short required_enemy_status;
	short required_subject_race;
	short required_cause_race;
	short required_damage;
};

struct reply_usage
{
	short original_vocalization_type;
	short original_damage_category;
	short protagonist_type;
	short vocalization_type;
	short animation_type;
	short communication_priority;
	word flags;
	real chance;
	real player_chance;
	real delay_time;
	real repeat_delay;
	boolean (*reply_filter)(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
};

struct dialogue_event_status
{
	long last_time_spoken;
	long disable_until_time;
};

struct communication_possibility
{
	real weight;
	boolean force;
	boolean spoken_by_player;
	short vocalization_type;
	short unit_speech_priority;
	short animation_type;
	short speech_play_type;
	short play_delay;
	short notification_delay;
	long protagonist_unit_index;
	long protagonist_actor_index;
	long target_unit_index;
	long preselected_reply_actor_index;
	short protagonist_look_priority;
	short recipient_look_priority;
	short recipient_look_type;
	union ai_information_look_data recipient_look_data;
	long sound_definition_index;
	short dialogue_index;
};

struct conversation_datum
{
	short identifier;
	short conversation_definition_index;
	boolean scripted;
	boolean any_line_spoken;
	boolean begun;
	boolean finished;
	boolean waiting_to_advance;
	boolean told_to_advance;
	long creation_time;
	long triggering_player_unit_index;
	unsigned long participant_bitmask;
	short dialogue_indices[MAXIMUM_PARTICIPANTS_PER_CONVERSATION];
	long actor_indices[MAXIMUM_PARTICIPANTS_PER_CONVERSATION];
	short line_index;
	short line_participant_index;
	short line_delay_timer;
	word line_flags;
	long line_actor_index;
	long line_unit_index;
	long line_address_unit_index;
	long line_sound_index;
	boolean line_unspatialized;
	boolean line_spoken;
	boolean line_finished;
	boolean line_advance;
};

/* ---------- macros */

#define ai_conversation_definition_get(index) TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_conversations, index, struct ai_conversation)
#define conversation_get(index) (DATUM_GET(conversation_data, index, struct conversation_datum))

/* ---------- prototypes */

extern char const *global_game_team_names[];


static boolean reply_filter_close(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static boolean reply_filter_not_close(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static boolean reply_filter_searching(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static boolean reply_filter_same_platoon(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static boolean reply_filter_fighting(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static boolean reply_filter_fighting_close(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static boolean reply_filter_same_target(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static boolean reply_filter_no_certain_target(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static boolean reply_filter_flee_leader(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index);
static short ai_communication_consider_speech(long unit_index, short communication_priority, short speech_priority, short delay_ticks, boolean allow_vocalization_lookup, boolean allow_recent_disabling, short *vocalization_type, real *weight, long *sound_definition_index_reference, char *debugstring);
static void ai_communication_look_secondary_at_unit(long actor_index, short type, short priority, long look_unit_index, long prop_index);
static void ai_communication_look_secondary_at_object(long actor_index, short type, short priority, long object_index);
static void actor_reset_idle_vocalization_timer(long actor_index);
static void ai_communication_handle_received_looking(long actor_index, long prop_index, struct ai_information_packet *information);
static void ai_communication_update_speech_timers(long unit_index, short priority, short vocalization_type, short dialogue_type_index, short reply_table_index);
static real ai_communication_actor_talk_weight(long actor_index, long subject_unit_index, real_point3d *subject_point, long cause_unit_index, real_point3d *cause_point, real stimulus_range, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags);
static long ai_communication_find_specific_actor_to_talk(long ai_index, long subject_unit_index, long cause_unit_index, real max_distance, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags);
static long ai_communication_find_global_actor_to_talk(short team_index, short find_actor_mode, long subject_unit_index, long cause_unit_index, real max_distance, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags);
static long ai_communication_find_actor_to_reply_to_player(long unit_index, long target_unit_index, short vocalization_type, short damage_category, real *reply_rating_reference);
static long ai_conversation_new(short conversation_definition_index, boolean scripted);
static boolean ai_conversation_begin(long conversation_index, boolean *continue_trying);
static boolean ai_conversation_line_begin(long conversation_index);
static boolean ai_conversation_line_perform(long conversation_index);
static void ai_conversation_line_end(long conversation_index);
static boolean ai_conversation_find_participant(long conversation_index, short participant_index, boolean *found_specific_unit_reference, boolean *try_alternate_reference, boolean *success_with_better_player_rating_reference, real *best_distance_reference);

/* ---------- globals */

static short const communication_speech_priorities[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] = { 0, 3, 3, 3, 4, 5, 5, 8 };
static real const communication_notification_delays[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.3f };
static short const communication_protagonist_default_look_priorities[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] = { 0, 4, 4, 5, 6, 6, 6, 4 };
static short const communication_recipient_default_look_priorities[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] = { 0, 3, 3, 4, 5, 5, 6, 4 };
static short const communication_player_speaking_priorities[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] = { 0, 2, 3, 4, 4, 6, 6, 7 };
static short const communication_unit_prefer_silent_time = 2 * TICKS_PER_SECOND;

static real const communication_timer_tolerances[NUMBER_OF_AI_COMMUNICATION_PRIORITIES][NUMBER_OF_COMMUNICATION_RATINGS][NUMBER_OF_COMMUNICATION_TIMERS] =
{
	{ { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f } },
	{ { 4.0f, 4.5f, 2.5f, 2.0f, 0.0f }, { 5.0f, 5.0f, 3.0f, 2.5f, 0.0f } },
	{ { 3.0f, 3.5f, 2.0f, 1.5f, 0.0f }, { 4.5f, 4.5f, 2.5f, 2.0f, 0.0f } },
	{ { 0.3f, 1.0f, 1.0f, 1.0f, 0.8f }, { 1.0f, 2.0f, 1.5f, 1.5f, 0.3f } },
	{ { 0.0f, 0.5f, 0.5f, 0.5f, 1.3f }, { 0.2f, 1.0f, 1.0f, 1.0f, 0.8f } },
	{ { 0.0f, 0.0f, 1.0f, 1.0f, 1.5f }, { 0.0f, 0.0f, 1.5f, 1.5f, 1.0f } },
	{ { 0.0f, 0.0f, 0.5f, 0.0f, 1.5f }, { 0.0f, 0.0f, 0.5f, 0.0f, 1.5f } },
	{ { 0.0f, 0.0f, 0.5f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.5f, 0.0f, 0.0f } }
};

static real const communication_play_delays[NUMBER_OF_COMMUNICATION_PROTAGONIST_TYPES] = { 0.0f, 0.5f, 0.8f, 0.5f, 0.8f };
static short const communication_player_additional_delay = TICKS_PER_SECOND;
static short const communication_overlap_time_modifier = (3 * TICKS_PER_SECOND) / 2;
static short const communication_timeout_low_priority_modifier = TICKS_PER_SECOND;
static short const communication_repeat_selection_time = 30 * TICKS_PER_SECOND;
static real const communication_player_absolute_range = 30.0f;
static real const communication_player_ideal_range_min = 3.0f;
static real const communication_player_ideal_range_max = 15.0f;
static real const communication_player_ideal_fov = 0.70710676f;
static real const communication_player_rating_low_priority = 2.0f;

static struct dialogue_usage const global_dialogue_table[] =
{
	{ 0, 3, 49, NONE, 1, 6, 2, 1, 10.0f, 0.0f, 0, NONE, 2, NONE, NONE, NONE, NONE },
	{ 0, 6, 51, NONE, 1, 6, 3, 6, 20.0f, 0.0f, 66, NONE, 2, NONE, 1, NONE, NONE },
	{ 0, 2, 53, NONE, 1, 1, 2, 1, 10.0f, 0.0f, 8, NONE, 3, NONE, NONE, NONE, NONE },
	{ 0, 6, 55, NONE, 1, 6, 3, 6, 20.0f, 0.0f, 74, NONE, 3, NONE, 1, NONE, NONE },
	{ 0, 2, 57, NONE, 1, 1, 2, 1, 10.0f, 0.0f, 8, NONE, 3, NONE, 4, NONE, NONE },
	{ 0, 2, 59, NONE, 1, 1, 2, 1, 40.0f, 0.0f, 8, NONE, 3, NONE, 8, NONE, NONE },
	{ 0, 2, 61, NONE, 1, 1, 2, 1, 40.0f, 0.0f, 8, NONE, 3, NONE, 16, NONE, NONE },
	{ 0, 2, 63, NONE, 1, 1, 2, 1, 40.0f, 0.0f, 8, NONE, 3, NONE, 64, NONE, NONE },
	{ 0, 2, 65, NONE, 1, 1, 2, 1, 10.0f, 10.0f, 0, NONE, 3, NONE, NONE, NONE, 2 },
	{ 0, 2, 67, NONE, 1, 1, 2, 1, 10.0f, 10.0f, 0, NONE, 3, NONE, NONE, NONE, 10 },
	{ 0, 2, 66, NONE, 1, 1, 2, 1, 10.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 11 },
	{ 0, 3, 68, NONE, 1, 1, 2, 1, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 5 },
	{ 0, 3, 69, NONE, 1, 1, 2, 1, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 3 },
	{ 0, 3, 70, NONE, 1, 1, 2, 1, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 4 },
	{ 0, 3, 71, NONE, 1, 1, 2, 1, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 6 },
	{ 0, 2, 72, NONE, 1, 1, 2, 1, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 7 },
	{ 0, 2, 73, NONE, 1, 1, 2, 1, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 12 },
	{ 0, 3, 74, NONE, 1, 1, 2, 1, 30.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 9 },
	{ 0, 2, 75, NONE, 1, 1, 2, 1, 30.0f, 10.0f, 0, NONE, 3, NONE, NONE, NONE, 8 },
	{ 0, 2, 96, NONE, 2, 1, 3, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 0, 6, 97, NONE, 2, 6, 3, 6, 15.0f, 0.0f, 66, NONE, NONE, NONE, 1, NONE, NONE },
	{ 0, 3, 98, NONE, 2, 5, 1, 1, 10.0f, 0.0f, 0, NONE, 2, NONE, NONE, NONE, NONE },
	{ 0, 4, 99, NONE, 2, 6, 3, 5, 20.0f, 0.0f, 66, NONE, 2, NONE, NONE, 1, NONE },
	{ 0, 2, 100, NONE, 2, 1, 3, 1, 10.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, NONE },
	{ 0, 2, 101, NONE, 2, 1, 3, 1, 10.0f, 0.0f, 0, NONE, 3, NONE, NONE, 1, NONE },
	{ 0, 2, 102, NONE, 2, 1, 3, 1, 10.0f, 0.0f, 0, NONE, 3, NONE, NONE, 4, NONE },
	{ 0, 2, 103, NONE, 2, 1, 3, 1, 40.0f, 0.0f, 0, NONE, 3, NONE, NONE, 56, NONE },
	{ 0, 2, 104, NONE, 2, 1, 3, 1, 40.0f, 0.0f, 0, NONE, 3, NONE, NONE, 64, NONE },
	{ 0, 5, 105, NONE, 2, 6, 3, 6, 30.0f, 0.0f, 2, NONE, 4, NONE, NONE, NONE, NONE },
	{ 1, 4, 76, NONE, 0, 1, 2, 1, 30.0f, 0.0f, 8, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 3, 3, 21, NONE, 1, 1, 2, 1, 10.0f, 0.0f, 0, NONE, 2, NONE, NONE, NONE, NONE },
	{ 3, 3, 22, NONE, 1, 1, 2, 1, 10.0f, 0.0f, 2, NONE, 2, NONE, 1, NONE, NONE },
	{ 3, 3, 29, NONE, 0, 5, 3, 1, 10.0f, 0.0f, 8, NONE, 2, NONE, NONE, NONE, NONE },
	{ 3, 3, 31, NONE, 0, 6, 3, 1, 10.0f, 5.0f, 0, NONE, 2, NONE, NONE, 1, NONE },
	{ 2, 1, 23, NONE, 1, 1, 0, 0, 10.0f, 10.0f, 0, NONE, 3, NONE, NONE, NONE, NONE },
	{ 2, 2, 32, NONE, 0, 5, 0, 0, 10.0f, 10.0f, 0, NONE, 3, NONE, NONE, NONE, NONE },
	{ 2, 2, 35, NONE, 0, 5, 0, 0, 10.0f, 10.0f, 0, NONE, 3, NONE, NONE, NONE, 2 },
	{ 2, 2, 36, NONE, 0, 5, 0, 0, 10.0f, 10.0f, 0, NONE, 3, NONE, NONE, NONE, 11 },
	{ 2, 2, 37, NONE, 0, 5, 0, 0, 10.0f, 10.0f, 0, NONE, 3, NONE, NONE, NONE, 10 },
	{ 2, 3, 38, NONE, 0, 5, 0, 0, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 5 },
	{ 2, 2, 40, NONE, 0, 5, 0, 0, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 4 },
	{ 2, 3, 41, NONE, 0, 5, 0, 0, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 6 },
	{ 2, 2, 42, NONE, 0, 5, 0, 0, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 7 },
	{ 2, 2, 43, NONE, 0, 5, 0, 0, 20.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 12 },
	{ 2, 3, 44, NONE, 0, 5, 0, 0, 30.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 9 },
	{ 2, 2, 45, NONE, 0, 5, 0, 0, 30.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, 8 },
	{ 4, 5, 108, 3, 0, 6, 3, 6, 10.0f, 10.0f, 0, NONE, NONE, 0, NONE, NONE, NONE },
	{ 4, 5, 109, 3, 0, 6, 3, 6, 10.0f, 25.0f, 0, NONE, NONE, 2, NONE, NONE, NONE },
	{ 5, 5, 110, 3, 0, 6, 3, 6, 10.0f, 25.0f, 0, NONE, NONE, 2, NONE, NONE, NONE },
	{ 6, 3, 111, NONE, 0, 6, 3, 4, 10.0f, 8.0f, 1, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 7, 5, 112, NONE, 0, 6, 3, 6, 10.0f, 20.0f, 0, NONE, NONE, 4, NONE, NONE, NONE },
	{ 8, 6, 113, NONE, 0, 6, 3, 6, 10.0f, 0.0f, 68, NONE, 4, NONE, NONE, NONE, NONE },
	{ 8, 4, 114, NONE, 0, 6, 3, 4, 10.0f, 0.0f, 64, NONE, 2, NONE, NONE, NONE, NONE },
	{ 25, 4, 148, 3, 0, 6, 3, 5, 10.0f, 15.0f, 0, NONE, NONE, 4, NONE, NONE, NONE },
	{ 13, 4, 161, NONE, 0, 0, 2, 1, 10.0f, 20.0f, 0, NONE, NONE, 3, NONE, NONE, NONE },
	{ 13, 4, 127, NONE, 0, 0, 2, 1, 15.0f, 20.0f, 0, 0, NONE, 3, NONE, NONE, NONE },
	{ 15, 4, 125, NONE, 0, 4, 2, 5, 10.0f, 20.0f, 0, NONE, NONE, 2, NONE, NONE, NONE },
	{ 14, 2, 129, 1, 0, 4, 2, 1, 10.0f, 0.0f, 0, 1, NONE, NONE, NONE, NONE, 0 },
	{ 16, 3, 131, NONE, 0, 0, 2, 1, 10.0f, 8.0f, 0, 0, NONE, 3, NONE, NONE, NONE },
	{ 17, 3, 132, NONE, 0, 5, 2, 1, 10.0f, 25.0f, 0, 0, NONE, 3, NONE, NONE, NONE },
	{ 18, 3, 134, NONE, 0, 0, 2, 1, 10.0f, 25.0f, 0, 0, NONE, 3, NONE, NONE, NONE },
	{ 19, 3, 135, NONE, 0, 0, 2, 1, 10.0f, 8.0f, 0, 0, NONE, 3, NONE, NONE, NONE },
	{ 20, 4, 136, NONE, 0, 0, 2, 1, 10.0f, 0.0f, 0, 0, NONE, 3, NONE, NONE, NONE },
	{ 21, 3, 137, 2, 0, 0, 2, 1, 10.0f, 30.0f, 0, 1, NONE, 3, NONE, NONE, NONE },
	{ 24, 2, 143, NONE, 0, 0, 2, 1, 10.0f, 30.0f, 0, 1, NONE, NONE, NONE, NONE, NONE },
	{ 22, 4, 139, 2, 0, 0, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 23, 4, 141, NONE, 0, 0, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 26, 1, 149, NONE, 0, 0, 0, 0, 10.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 27, 1, 150, NONE, 0, 0, 0, 0, 20.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 28, 2, 151, NONE, 0, 0, 0, 0, 20.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 29, 2, 152, NONE, 0, 0, 0, 0, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 30, 1, 153, NONE, 0, 0, 0, 0, 30.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 31, 3, 156, NONE, 0, 0, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 32, 4, 158, NONE, 0, 0, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 33, 3, 2, NONE, 0, 0, 0, 0, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 34, 2, 159, NONE, 0, 4, 2, 5, 10.0f, 10.0f, 0, 1, NONE, NONE, NONE, NONE, NONE },
	{ 35, 3, 162, NONE, 0, 0, 2, 1, 10.0f, 30.0f, 0, 1, NONE, 3, NONE, NONE, NONE },
	{ 36, 3, 163, NONE, 0, 0, 0, 0, 10.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 37, 3, 164, NONE, 0, 0, 0, 0, 10.0f, 10.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 38, 2, 165, 12, 2, 0, 0, 0, 10.0f, 25.0f, 48, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 39, 2, 166, 13, 2, 0, 0, 0, 10.0f, 25.0f, 48, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 40, 7, 10, 13, 2, 0, 0, 0, 10.0f, 0.0f, 48, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 11, 3, 117, NONE, 0, 6, 4, 6, 10.0f, 4.0f, 0, 0, 3, NONE, NONE, NONE, NONE },
	{ 10, 3, 116, NONE, 0, 6, 4, 6, 10.0f, 4.0f, 0, NONE, NONE, 4, NONE, NONE, NONE },
	{ 12, 5, 118, NONE, 0, 5, 4, 5, 10.0f, 4.0f, 0, 0, 3, NONE, NONE, NONE, NONE },
	{ 12, 5, 120, NONE, 0, 5, 4, 5, 10.0f, 0.0f, 0, 0, 2, NONE, NONE, NONE, NONE },
	{ 12, 6, 119, NONE, 0, 6, 4, 5, 10.0f, 0.0f, 0, NONE, 1, NONE, NONE, NONE, NONE },
	{ 41, 7, 177, NONE, 0, 6, 2, 4, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 42, 7, 178, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 43, 7, 179, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 9, 7, 115, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 44, 7, 180, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 47, 7, 182, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 46, 7, 10, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 48, 3, 197, NONE, 0, 5, 0, 0, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 49, 3, 198, NONE, 0, 0, 0, 0, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 50, 3, 199, NONE, 0, 0, 0, 0, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 51, 3, 201, NONE, 0, 0, 0, 0, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 52, 3, 203, NONE, 0, 0, 0, 0, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 53, 3, 189, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, 3, NONE, NONE, NONE, NONE },
	{ 54, 3, 190, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, 2, NONE, NONE, NONE, NONE },
	{ 55, 3, 191, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ 55, 6, 192, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 2, NONE, NONE, NONE, NONE, 1, NONE },
	{ 56, 3, 188, NONE, 0, 4, 2, 1, 10.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE },
	{ NONE, NONE, NONE, NONE, NONE, NONE, NONE, NONE, 0.0f, 0.0f, 0, NONE, NONE, NONE, NONE, NONE, NONE }
};

static struct reply_usage const global_reply_table[] =
{
	{ 76, NONE, 2, 92, NONE, 2, 0, 0.0f, 1.0f, 0.7f, 30.0f, reply_filter_close },
	{ 53, 2, 2, 81, NONE, 2, 0, 0.0f, 0.5f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 11, 2, 82, NONE, 2, 0, 0.0f, 0.6f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 10, 2, 83, NONE, 2, 0, 0.0f, 0.6f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 5, 2, 84, NONE, 2, 0, 0.0f, 0.8f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 3, 2, 85, NONE, 2, 0, 0.5f, 0.9f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 4, 2, 86, NONE, 2, 0, 0.0f, 1.0f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 6, 2, 87, NONE, 2, 0, 0.0f, 1.0f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 7, 2, 88, NONE, 2, 0, 0.0f, 0.9f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 12, 2, 89, NONE, 2, 0, 0.0f, 0.6f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 9, 2, 90, NONE, 2, 0, 0.0f, 0.8f, 0.7f, 60.0f, reply_filter_close },
	{ 53, 8, 2, 91, NONE, 2, 0, 0.0f, 1.0f, 0.7f, 60.0f, reply_filter_close },
	{ 55, NONE, 2, 56, NONE, 4, 1, 1.0f, 1.0f, 0.3f, 0.0f, reply_filter_close },
	{ 57, NONE, 2, 58, NONE, 2, 0, 0.8f, 0.6f, 0.5f, 30.0f, reply_filter_close },
	{ 59, NONE, 2, 60, NONE, 2, 0, 0.8f, 0.6f, 0.5f, 20.0f, reply_filter_close },
	{ 61, NONE, 2, 62, NONE, 2, 0, 0.8f, 0.6f, 0.5f, 20.0f, reply_filter_close },
	{ 63, NONE, 2, 64, NONE, 2, 0, 0.8f, 0.6f, 0.5f, 20.0f, reply_filter_close },
	{ 53, NONE, 2, 54, NONE, 2, 0, 0.6f, 0.4f, 0.5f, 30.0f, reply_filter_close },
	{ 53, NONE, 2, 80, NONE, 2, 0, 0.0f, 0.4f, 0.7f, 40.0f, reply_filter_close },
	{ 23, NONE, 2, 24, NONE, 1, 0, 0.8f, 0.0f, 0.7f, 20.0f, NULL },
	{ 32, NONE, 4, 33, NONE, 1, 0, 0.8f, 0.0f, 0.7f, 20.0f, NULL },
	{ 32, NONE, 2, 34, NONE, 1, 0, 0.8f, 0.0f, 0.7f, 20.0f, NULL },
	{ 51, NONE, 2, 52, NONE, 4, 1, 1.0f, 0.0f, 0.3f, 0.0f, reply_filter_close },
	{ 49, NONE, 2, 50, NONE, 3, 0, 0.7f, 0.0f, 0.3f, 20.0f, reply_filter_close },
	{ 29, NONE, 3, 30, NONE, 2, 0, 0.7f, 0.4f, 0.5f, 20.0f, NULL },
	{ 108, NONE, 2, 123, NONE, 3, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_close },
	{ 108, NONE, 2, 124, NONE, 3, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_not_close },
	{ 109, NONE, 2, 123, NONE, 3, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_close },
	{ 109, NONE, 2, 124, NONE, 3, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_not_close },
	{ 110, NONE, 2, 123, NONE, 3, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_close },
	{ 110, NONE, 2, 124, NONE, 3, 0, 0.8f, 0.0f, 0.7f, 20.0f, reply_filter_not_close },
	{ 125, NONE, 3, 126, NONE, 3, 0, 0.7f, 0.0f, 0.5f, 15.0f, NULL },
	{ 127, NONE, 2, 128, NONE, 3, 0, 0.7f, 0.0f, 0.5f, 30.0f, reply_filter_no_certain_target },
	{ 129, NONE, 3, 130, NONE, 3, 0, 0.5f, 0.0f, 0.5f, 20.0f, NULL },
	{ 132, NONE, 2, 133, NONE, 3, 0, 1.0f, 0.0f, 0.3f, 20.0f, reply_filter_searching },
	{ 137, NONE, 2, 138, NONE, 3, 0, 1.0f, 0.0f, 0.3f, 20.0f, reply_filter_same_target },
	{ 139, NONE, 2, 140, NONE, 4, 0, 0.7f, 0.0f, 0.7f, 20.0f, reply_filter_same_platoon },
	{ 141, NONE, 2, 142, NONE, 4, 0, 0.7f, 0.0f, 0.7f, 20.0f, reply_filter_same_platoon },
	{ 156, NONE, 2, 157, NONE, 3, 0, 0.5f, 0.0f, 0.7f, 30.0f, reply_filter_fighting_close },
	{ 156, NONE, 4, 154, NONE, 3, 0, 0.5f, 0.0f, 0.7f, 30.0f, reply_filter_fighting },
	{ 158, NONE, 4, 154, NONE, 3, 0, 0.5f, 0.0f, 0.7f, 30.0f, reply_filter_fighting },
	{ 159, NONE, 2, 160, NONE, 3, 0, 0.5f, 0.0f, 0.7f, 20.0f, reply_filter_flee_leader },
	{ 199, NONE, 2, 200, NONE, 3, 0, 0.8f, 0.0f, 0.5f, 0.0f, NULL },
	{ 201, NONE, 2, 202, NONE, 3, 0, 0.8f, 0.0f, 0.5f, 0.0f, NULL },
	{ 203, NONE, 2, 204, NONE, 3, 0, 0.8f, 0.0f, 0.5f, 0.0f, NULL },
	{ NONE, NONE, NONE, NONE, NONE, NONE, 0, 0.0f, 0.0f, 0.0f, 0.0f, NULL }
};

char const *global_communication_priority_names[NUMBER_OF_AI_COMMUNICATION_PRIORITIES] =
{
	"none",
	"filler",
	"chatter",
	"talk",
	"communicate",
	"shout",
	"yell",
	"exclaim"
};

char const *global_communication_team_names[NUMBER_OF_AI_COMMUNICATION_TEAMS][2] =
{
	{ "human", "HUM" },
	{ "covenant", "COV" }
};

char const *global_communication_type_names[NUMBER_OF_AI_COMMUNICATION_TYPES] =
{
	"death",
	"killing_spree",
	"hurt",
	"damage",
	"sighted_enemy",
	"found_enemy",
	"unexpected_enemy",
	"found_dead_friend",
	"allegiance_changed",
	"grenade_throwing",
	"grenade_startle",
	"grenade_sighted",
	"grenade_danger",
	"lost_contact",
	"blocked",
	"alert_noncombat",
	"search_start",
	"search_query",
	"search_report",
	"search_abandon",
	"search_group_abandon",
	"uncover_start",
	"advance",
	"retreat",
	"cover",
	"sighted_friend_player",
	"shooting",
	"shooting_vehicle",
	"shooting_berserk",
	"shooting_group",
	"shooting_traitor",
	"flee",
	"flee_leader_died",
	"flee_idle",
	"attempted_flee",
	"hiding_finished",
	"vehicle_entry",
	"vehicle_exit",
	"vehicle_woohoo",
	"vehicle_scared",
	"vehicle_falling",
	"surprise",
	"berserk",
	"melee",
	"dive",
	"uncover_exclamation",
	"falling",
	"leap",
	"postcombat_alone",
	"postcombat_unscathed",
	"postcombat_wounded",
	"postcombat_massacre",
	"postcombat_triumph",
	"postcombat_check_enemy",
	"postcombat_check_friend",
	"postcombat_shoot_corpse",
	"postcombat_celebrate"
};

short global_dialogue_event_count = 0;
struct dialogue_event_status *global_dialogue_events = NULL;
short global_reply_event_count = 0;
struct dialogue_event_status *global_reply_events = NULL;

short global_communication_table_indices[NUMBER_OF_AI_COMMUNICATION_TYPES];
struct data_array *conversation_data;

/* ---------- code */

void ai_communication_initialize(void)
{
	struct dialogue_usage const *dialogue;
	struct reply_usage const *reply;
	short communication_type;

	global_dialogue_event_count = 0;

	for (dialogue = global_dialogue_table; dialogue->communication_type != NONE; dialogue++)
	{
		global_dialogue_event_count++;
	}

	if (!global_dialogue_events)
	{
		global_dialogue_events = (struct dialogue_event_status *)game_state_malloc(
			"ai communication dialogue",
			NULL,
			NUMBER_OF_AI_COMMUNICATION_TEAMS * global_dialogue_event_count * sizeof(*global_dialogue_events));
		match_vassert(THIS_FILE, 646, global_dialogue_events, "ai_communication_initialize: unable to allocate comm dialogue status table");
	}

	global_reply_event_count = 0;

	for (reply = global_reply_table; reply->original_vocalization_type != NONE; reply++)
	{
		global_reply_event_count++;
	}

	if (!global_reply_events)
	{
		global_reply_events = (struct dialogue_event_status *)game_state_malloc(
			"ai communication replies",
			NULL,
			NUMBER_OF_AI_COMMUNICATION_TEAMS * global_reply_event_count * sizeof(*global_reply_events));
		match_vassert(THIS_FILE, 659, global_reply_events, "ai_communication_initialize: unable to allocate comm reply status table");
	}

	for (communication_type = 0; communication_type < NUMBER_OF_AI_COMMUNICATION_TYPES; communication_type++)
	{
		short dialogue_index;

		global_communication_table_indices[communication_type] = NONE;

		for (dialogue_index = 0, dialogue = global_dialogue_table; dialogue->communication_type != NONE; dialogue++, dialogue_index++)
		{
			if (dialogue->communication_type == communication_type)
			{
				global_communication_table_indices[communication_type] = dialogue_index;
				break;
			}
		}
	}

	conversation_data = game_state_data_new("ai conversation", MAXIMUM_CONVERSATIONS_IN_GAME, sizeof(struct conversation_datum));
	match_assert(THIS_FILE, 680, conversation_data);
}

void ai_communication_dispose(void)
{
}

void ai_communication_initialize_for_new_map(void)
{
	short event_index;

	ai_globals->dialogue_triggers_enabled = TRUE;
	csmemset(ai_globals->last_chatter_time, 0, sizeof(ai_globals->last_chatter_time));
	csmemset(ai_globals->last_talk_time, 0, sizeof(ai_globals->last_talk_time));
	csmemset(ai_globals->last_shout_time, 0, sizeof(ai_globals->last_shout_time));

	for (event_index = 0; event_index < NUMBER_OF_AI_COMMUNICATION_TEAMS * global_dialogue_event_count; event_index++)
	{
		global_dialogue_events[event_index].disable_until_time = NONE;
		global_dialogue_events[event_index].last_time_spoken = NONE;
	}

	for (event_index = 0; event_index < NUMBER_OF_AI_COMMUNICATION_TEAMS * global_reply_event_count; event_index++)
	{
		global_reply_events[event_index].disable_until_time = NONE;
		global_reply_events[event_index].last_time_spoken = NONE;
	}

	ai_globals->recent_conversation_count = 0;
	ai_globals->recent_conversation_next_index = 0;
	csmemset(ai_globals->recent_conversations, 0, sizeof(ai_globals->recent_conversations));
	data_make_valid(conversation_data);
}

void ai_communication_dispose_from_old_map(void)
{
	data_make_invalid(conversation_data);
}

char const *ai_communication_get_type_name(short communication_type)
{
	char const *name = "<error>";

	if (communication_type >= 0 && communication_type < NUMBER_OF_AI_COMMUNICATION_TYPES)
	{
		name = global_communication_type_names[communication_type];
	}

	return name;
}

short ai_communication_get_type_by_name(char const *name)
{
	short communication_type;
	short result = NONE;

	for (communication_type = 0; communication_type < NUMBER_OF_AI_COMMUNICATION_TYPES; communication_type++)
	{
		if (!csstrcmp(global_communication_type_names[communication_type], name))
		{
			result = communication_type;
		}
	}

	return result;
}

void ai_communication_packet_new(struct ai_information_packet *information)
{
	match_assert(THIS_FILE, 768, information);
	csmemset(information, 0, sizeof(*information));
	information->target_unit_index = NONE;
	information->communication_type = NONE;
	information->dialogue_type_index = NONE;
	information->damage_category = NONE;
}

static boolean reply_filter_close(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	boolean result = FALSE;

	if (reply_actor_index != NONE)
	{
		long prop_index = prop_get_base_by_unit_index(reply_actor_index, original_unit_index, TRUE, TRUE);

		if (prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(prop_index);

			if (prop->distance < 5.0f && (prop->line_of_sight == _ai_line_of_sight_clear || prop->line_of_sight == _ai_line_of_sight_occluded))
			{
				result = TRUE;
			}
		}
	}

	return result;
}

static boolean reply_filter_not_close(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	boolean result = FALSE;

	if (reply_actor_index != NONE)
	{
		long prop_index = prop_get_base_by_unit_index(reply_actor_index, original_unit_index, TRUE, TRUE);

		if (prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(prop_index);

			if (prop->distance > 5.0f || (prop->line_of_sight != _ai_line_of_sight_clear && prop->line_of_sight != _ai_line_of_sight_occluded))
			{
				result = TRUE;
			}
		}
	}

	return result;
}

static boolean reply_filter_searching(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	boolean result = FALSE;

	if (reply_actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(reply_actor_index);

		switch (actor->state.action)
		{
		case _actor_action_search:
			result = TRUE;
			break;

		case _actor_action_uncover:
			result = actor->state.action_data.uncover.pursuit_location.type == 1;
			break;
		}
	}

	return result;
}

static boolean reply_filter_same_platoon(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	boolean result = FALSE;

	if (reply_filter_close(original_unit_index, communication, reply_actor_index))
	{
		struct unit_datum *original_unit = unit_get(original_unit_index);

		if (original_unit->unit.actor_index != NONE && reply_actor_index != NONE)
		{
			struct actor_datum *original_actor = actor_get(original_unit->unit.actor_index);
			struct actor_datum *reply_actor = actor_get(reply_actor_index);

			result = original_actor->meta.encounter_index != NONE &&
				original_actor->meta.encounter_index == reply_actor->meta.encounter_index &&
				original_actor->meta.platoon_index == reply_actor->meta.platoon_index;
		}
	}

	return result;
}

static boolean reply_filter_fighting(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	return actor_is_fighting(reply_actor_index);
}

static boolean reply_filter_fighting_close(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	boolean result = FALSE;

	if (reply_filter_close(original_unit_index, communication, reply_actor_index) && actor_is_fighting(reply_actor_index))
	{
		result = TRUE;
	}

	return result;
}

static boolean reply_filter_same_target(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	boolean result = FALSE;

	if (reply_filter_close(original_unit_index, communication, reply_actor_index))
	{
		struct unit_datum *original_unit = unit_get(original_unit_index);

		if (original_unit->unit.actor_index != NONE && reply_actor_index != NONE)
		{
			struct actor_datum *original_actor = actor_get(original_unit->unit.actor_index);
			struct actor_datum *reply_actor = actor_get(reply_actor_index);

			if (original_actor->target.target_prop_index != NONE && reply_actor->target.target_prop_index != NONE)
			{
				struct prop_datum *original_prop = prop_get(original_actor->target.target_prop_index);
				struct prop_datum *reply_prop = prop_get(reply_actor->target.target_prop_index);

				result = original_prop->unit_index == reply_prop->unit_index;
			}
		}
	}

	return result;
}

static boolean reply_filter_no_certain_target(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	boolean result = FALSE;

	if (reply_actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(reply_actor_index);

		if (actor->state.mode == _actor_mode_combat && actor->state.combat_status < _actor_combat_status_certain)
		{
			result = TRUE;
		}
	}

	return result;
}

static boolean reply_filter_flee_leader(long original_unit_index, struct ai_information_packet *communication, long reply_actor_index)
{
	boolean result = FALSE;

	if (actor_is_fighting(reply_actor_index))
	{
		struct actor_datum *actor = actor_get(reply_actor_index);

		if (actor->meta.type == _actor_type_elite)
		{
			result = TRUE;
		}
	}

	return result;
}

static short ai_communication_consider_speech(long unit_index, short communication_priority, short speech_priority, short delay_ticks, boolean allow_vocalization_lookup, boolean allow_recent_disabling, short *vocalization_type, real *weight, long *sound_definition_index_reference, char *debugstring)
{
	long last_speech_time;
	short play_type;

	match_assert(THIS_FILE, 3098, vocalization_type && sound_definition_index_reference && weight);

	play_type = unit_test_speech(
		unit_index,
		speech_priority,
		allow_vocalization_lookup,
		TRUE,
		&last_speech_time,
		vocalization_type,
		sound_definition_index_reference);

	if (play_type == _unit_play_speech_none)
	{
#ifdef DEBUG
		if (debugstring)
		{
			sprintf(debugstring, "nospch-%s", unit_get_speech_priority_name(speech_priority));
		}
#endif
	}
	else if (play_type == _unit_play_speech_queue)
	{
		*weight *= 0.3f;
	}

	if (
#ifdef DEBUG
		(game_connection() != 0 || !ai_debug.communication_unit_repeat_disabled) &&
#endif
		allow_recent_disabling &&
		communication_priority < _ai_communication_priority_shout &&
		last_speech_time != NONE)
	{
		long current_time = game_time_get();
		short ticks_silent = (short)MAX(0, current_time - last_speech_time);
		short tolerance_ticks = (short)(delay_ticks + communication_timer_tolerances[communication_priority][_communication_rating_normal][_communication_timer_unit] * TICKS_PER_SECOND);

		if (ticks_silent <= tolerance_ticks)
		{
			play_type = _unit_play_speech_none;
			*weight = 0.0f;

#ifdef DEBUG
			if (debugstring)
			{
				sprintf(debugstring, "spk%d<tol%d+%d", ticks_silent, delay_ticks, tolerance_ticks - delay_ticks);
			}
#endif
		}
		else if (ticks_silent < tolerance_ticks + communication_unit_prefer_silent_time)
		{
			*weight = (real)(ticks_silent - tolerance_ticks) / communication_unit_prefer_silent_time * *weight;
		}
	}

	match_assert(THIS_FILE, 3145, (play_type == _unit_play_speech_none) || (*weight > 0.0f));

	return play_type;
}

short actor_communication_team(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	short race = actor_type_get_race(actor->meta.type);
	short communication_team_index = NONE;

	if (race & _race_human)
	{
		communication_team_index = _comm_team_human;
	}
	else if (race & _race_covenant)
	{
		communication_team_index = _comm_team_covenant;
	}

	return communication_team_index;
}

static void ai_communication_look_secondary_at_unit(long actor_index, short type, short priority, long look_unit_index, long prop_index)
{
	if (actor_index != NONE && priority > 0 && look_unit_index != NONE && unit_try_and_get(look_unit_index))
	{
		struct direction_specification direction;

		if (prop_index == NONE)
		{
			prop_index = prop_get_active_by_unit_index(actor_index, look_unit_index);
		}

		if (prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(prop_index);

			if (prop->state < _prop_state_acknowledged || prop->state > _prop_state_acknowledged_becoming_orphan)
			{
				prop_index = NONE;
			}
		}

		if (prop_index != NONE)
		{
			direction.type = _direction_specification_prop;
			direction.prop_index = prop_index;
		}
		else
		{
			direction.type = _direction_specification_point;
			unit_get_head_position(look_unit_index, &direction.point);
		}

		actor_look_secondary(actor_index, type, priority, &direction);
	}
}

static void ai_communication_look_secondary_at_object(long actor_index, short type, short priority, long object_index)
{
	if (actor_index != NONE && priority > 0 && object_index != NONE && object_try_and_get(object_index))
	{
		struct direction_specification direction;

		direction.type = _direction_specification_object;
		direction.object_index = object_index;
		actor_look_secondary(actor_index, type, priority, &direction);
	}
}

void ai_communication_started(long unit_index, short priority, short vocalization_type, struct ai_information_packet *ai_information)
{
	switch (priority)
	{
	case _unit_speech_none:
	case _unit_speech_idle:
	case _unit_speech_pain:
	case _unit_speech_involuntary:
	case _unit_speech_death:
		break;
	default:
#ifdef DEBUG
		if (ai_debug.print_vocalizations)
		{
			struct unit_datum *unit = unit_get(unit_index);
			char buffer[1024];

			if (unit->unit.actor_index != NONE)
			{
				char encounterbuf[256];
				struct actor_datum *actor = actor_get(unit->unit.actor_index);

				if (actor->meta.encounter_index == NONE)
				{
					csstrcpy(encounterbuf, "<no encounter>");
				}
				else
				{
					struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
					struct squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&encounter->squads, actor->meta.squad_index, struct squad_definition);

					sprintf(encounterbuf, "%s/%s", encounter->name, squad->name);
				}

				sprintf(buffer, "%s/%s: ", encounterbuf, actor_type_get_name(actor->meta.type));
			}
			else if (unit->object.name_index != NONE)
			{
				struct scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, unit->object.name_index, struct scenario_object_name);

				sprintf(buffer, "%s: ", object_name->name);
			}
			else if (unit->unit.player_index != NONE)
			{
				sprintf(buffer, "player %d: ", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index));
			}
			else
			{
				sprintf(buffer, "unit %04X: ", DATUM_INDEX_TO_ABSOLUTE_INDEX(unit_index));
			}

			sprintf(
				temporary,
				"%s %s",
				unit_get_speech_priority_name(priority),
				(vocalization_type == NONE) ? "non-voc" : dialogue_get_vocalization_name(vocalization_type, FALSE));
			csstrcat(buffer, temporary);

			if (ai_information && ai_information->dialogue_type_index != NONE)
			{
				sprintf(
					temporary,
					" [%d/%s]",
					ai_information->dialogue_type_index,
					ai_communication_get_type_name(global_dialogue_table[ai_information->dialogue_type_index].communication_type));
				csstrcat(buffer, temporary);
			}

			console_printf(FALSE, buffer);
		}
#endif

#ifdef DEBUG
		if (ai_debug.print_speech)
		{
			struct unit_datum *unit = unit_get(unit_index);

			if (unit->unit.speech.current.priority > _unit_speech_none)
			{
				char speechbuf[512];
				char unitbuf[512];

				error(
					_error_silent,
					"%s: %s",
					ai_debug_describe_actor(unit->unit.actor_index, unit_index, FALSE, unitbuf, sizeof(unitbuf)),
					unit_describe_speech(unit_index, TRUE, sizeof(speechbuf), speechbuf));
			}
		}
#endif

		if (!ai_information->updated_dialogue_timers)
		{
			ai_communication_update_speech_timers(
				unit_index,
				priority,
				vocalization_type,
				ai_information->dialogue_type_index,
				NONE);
		}
		break;
	}
}

void ai_communication_notify(long unit_index, short priority, short vocalization_type, struct ai_information_packet *ai_information)
{
	switch (ai_information->information_type)
	{
	case _ai_information_allegiance:
		ai_handle_allegiance_broken_notification(
			(word)ai_information->information_data[0],
			((word *)ai_information->information_data)[1],
			((byte *)ai_information->information_data)[4]);
		break;
	}

	if (ai_information->information_type != _ai_information_none || ai_information->look_priority > 0)
	{
		struct unit_datum *speaking_unit = unit_get(unit_index);
		real_point3d position;
		struct actor_iterator iterator;
		struct location *location = &speaking_unit->object.location;
		short team_index = speaking_unit->object.owner_team_index;
		long volume = _ai_sound_volume_medium;
		struct actor_datum *actor;

		unit_get_head_position(unit_index, &position);

		if (ai_information->dialogue_type_index != NONE)
		{
			match_assert(THIS_FILE, 2196, (ai_information->dialogue_type_index >= 0) && (ai_information->dialogue_type_index < global_dialogue_event_count));

			if (global_dialogue_table[ai_information->dialogue_type_index].communication_priority >= _ai_communication_priority_communicate)
			{
				volume = _ai_sound_volume_shout;
			}
		}

		if (speaking_unit->object.parent_object_index != NONE)
		{
			long parent_index = object_get_ultimate_parent(unit_index);
			location = &object_get(parent_index)->object.location;
		}

		actor_iterator_new(&iterator, TRUE);

		while (actor = actor_iterator_next(&iterator))
		{
			if (actor->meta.unit_index != unit_index && !game_team_is_enemy(actor->meta.team_index, team_index) &&
				!(distance_squared3d(&actor->input.position.head_position, &position) > 900.0f))
			{
				long prop_index = prop_get_base_by_unit_index(iterator.index, unit_index, TRUE, TRUE);

				if (prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(prop_index);
					struct actor_position_data sense;

					actor_perception_find_sense_position(iterator.index, &position, prop_index, &sense);

					if (actor_audibility_at_point(iterator.index, &sense, &position, location, volume, 1.0f, prop->line_of_sight) >= 2)
					{
						actor_handle_communication(iterator.index, prop_index, ai_information);
						ai_communication_handle_received_looking(iterator.index, prop_index, ai_information);
					}
				}
			}
		}
	}
}

static void actor_reset_idle_vocalization_timer(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	boolean in_combat = actor_in_combat(actor_index);
	real delay_seconds;
	short delay_ticks = 0;

	if (actor->meta.unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(actor->meta.unit_index);

		if (unit->unit.speech.current.priority > _unit_speech_none)
		{
			delay_ticks = unit->unit.speech.sound_timer;
		}
	}

	if (in_combat)
	{
		delay_seconds = real_random_range(actor_definition->communication.idle_combat_time_lower_bound, actor_definition->communication.idle_combat_time_upper_bound);
	}
	else
	{
		delay_seconds = real_random_range(actor_definition->communication.idle_noncombat_time_lower_bound, actor_definition->communication.idle_noncombat_time_upper_bound);
	}

	actor->control.idle_vocalization_combat = in_combat;
	actor->control.idle_vocalization_timer = (short)((delay_seconds * TICKS_PER_SECOND) + delay_ticks);
}

void actor_communication_update(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->state.mode >= _actor_mode_alert && ai_globals->dialogue_triggers_enabled)
	{
		boolean in_combat = actor_in_combat(actor_index);

		if (!actor->control.idle_vocalization_timer || actor->control.idle_vocalization_combat != in_combat)
		{
			actor_reset_idle_vocalization_timer(actor_index);
		}

		if (actor->control.idle_vocalization_timer > 0)
		{
			actor->control.idle_vocalization_timer -= 1;

			if (actor->control.idle_vocalization_timer == 0)
			{
				short vocalization_type = in_combat ? _vocalization_idle_combat : _vocalization_idle_noncombat;
				long sound_definition_index = NONE;
				short play_type = unit_test_speech(
					actor->meta.unit_index,
					_unit_speech_idle,
					TRUE,
					FALSE,
					NULL,
					&vocalization_type,
					&sound_definition_index);

				if (play_type > _unit_play_speech_none)
				{
					struct unit_speech_item speech;

					csmemset(&speech, 0, sizeof(speech));
					speech.vocalization_type = vocalization_type;
					speech.sound_definition_index = sound_definition_index;
					speech.priority = _unit_speech_idle;
					ai_communication_packet_new(&speech.ai);
					unit_speak(actor->meta.unit_index, play_type, &speech);
				}
			}
		}
	}
}

static void ai_communication_handle_received_looking(long actor_index, long prop_index, struct ai_information_packet *information)
{
	if (information->look_type > 0)
	{
		struct prop_datum *prop = prop_get(prop_index);
		short look_type = _secondary_look_communicated_direction;

		if (information->look_type == 1 && information->look_data.unit.unit_index == prop->unit_index)
		{
			look_type = _secondary_look_communicating_prop;
		}

		switch (information->look_type)
		{
		case 1:
			ai_communication_look_secondary_at_unit(actor_index, look_type, information->look_priority, information->look_data.unit.unit_index, NONE);
			break;

		case 2:
			ai_communication_look_secondary_at_object(actor_index, look_type, information->look_priority, information->look_data.object.object_index);
			break;
		}
	}
}

static void ai_communication_update_speech_timers(long unit_index, short priority, short vocalization_type, short dialogue_type_index, short reply_table_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	struct actor_datum *actor = (unit->unit.actor_index == NONE) ? NULL : actor_get(unit->unit.actor_index);
	long current_time = game_time_get();
	long speech_end_time = current_time + MAX(0, unit->unit.speech.sound_timer - communication_overlap_time_modifier);

	unit->unit.speech.last_speech_finished_time = speech_end_time;

	if (actor)
	{
		actor_reset_idle_vocalization_timer(unit->unit.actor_index);
	}

	{
		short communication_team_index = NONE;

		if (actor)
		{
			communication_team_index = actor_communication_team(unit->unit.actor_index);
		}

		if (communication_team_index != NONE)
		{
			match_assert(THIS_FILE, 3201, (communication_team_index >= 0) && (communication_team_index < NUMBER_OF_AI_COMMUNICATION_TEAMS));

			if (priority <= _unit_speech_shout)
			{
				ai_globals->last_chatter_time[communication_team_index] = MAX(ai_globals->last_chatter_time[communication_team_index], speech_end_time);

				if (priority >= _unit_speech_talk)
				{
					ai_globals->last_talk_time[communication_team_index] = MAX(ai_globals->last_talk_time[communication_team_index], speech_end_time);
				}

				if (priority >= _unit_speech_shout)
				{
					ai_globals->last_shout_time[communication_team_index] = MAX(ai_globals->last_shout_time[communication_team_index], speech_end_time);
				}

#ifdef DEBUG
				if (ai_debug.print_speech_timers)
				{
					error(
						_error_silent,
						"%s %s %d/%s: %s %d",
						global_communication_team_names[communication_team_index][0],
						unit_get_speech_priority_name(priority),
						dialogue_type_index,
						dialogue_get_vocalization_name(vocalization_type, TRUE),
						(priority >= _unit_speech_talk) ? "talk" : "chatter",
						speech_end_time - current_time);
				}
#endif
			}

			if (dialogue_type_index != NONE)
			{
				struct dialogue_usage const *dialogue;
				struct dialogue_event_status *status;

				match_assert(THIS_FILE, 3228, (dialogue_type_index >= 0) && (dialogue_type_index < global_dialogue_event_count));
				dialogue = &global_dialogue_table[dialogue_type_index];
				status = &global_dialogue_events[dialogue_type_index * NUMBER_OF_AI_COMMUNICATION_TEAMS + communication_team_index];
				status->last_time_spoken = current_time;

#ifdef DEBUG
				if (game_connection() != 0 || !ai_debug.communication_timeout_disabled)
#endif
				{
					if (dialogue->repeat_delay > 0.0f)
					{
						status->disable_until_time = (long)(speech_end_time + dialogue->repeat_delay * TICKS_PER_SECOND);
					}
				}
			}

			if (reply_table_index != NONE)
			{
				struct reply_usage const *reply;
				struct dialogue_event_status *status;

				match_assert(THIS_FILE, 3247, (reply_table_index >= 0) && (reply_table_index < global_reply_event_count));
				reply = &global_reply_table[reply_table_index];
				status = &global_reply_events[reply_table_index * NUMBER_OF_AI_COMMUNICATION_TEAMS + communication_team_index];
				status->last_time_spoken = current_time;

#ifdef DEBUG
				if (game_connection() != 0 || !ai_debug.communication_timeout_disabled)
#endif
				{
					if (reply->repeat_delay > 0.0f)
					{
						status->disable_until_time = (long)(speech_end_time + reply->repeat_delay * TICKS_PER_SECOND);
					}
				}
			}
		}
	}
}

static real ai_communication_actor_talk_weight(long actor_index, long subject_unit_index, real_point3d *subject_point, long cause_unit_index, real_point3d *cause_point, real stimulus_range, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean restrict_by_units = subject_unit_index != NONE || cause_unit_index != NONE;
	boolean valid = TRUE;
	real weight = 10.0f;

	if (actor->meta.unit_index == NONE)
	{
		valid = FALSE;
	}

	if (actor->state.mode <= _actor_mode_asleep)
	{
		valid = FALSE;
	}

	if (valid && restrict_by_units)
	{
		valid = (subject_unit_index != NONE && distance_squared3d(&actor->input.position.head_position, subject_point) < stimulus_range * stimulus_range) ||
			(cause_unit_index != NONE && distance_squared3d(&actor->input.position.head_position, cause_point) < stimulus_range * stimulus_range);
	}

	if (valid && TEST_FLAG(flags, _find_actor_near_to_players_bit))
	{
		real player_rating = ai_communication_get_player_rating(actor->meta.unit_index, FALSE, NULL, NULL);

		if (player_rating == 0.0f)
		{
			valid = FALSE;
		}
		else
		{
			weight += 5.0f * player_rating;
		}
	}

	if (valid && TEST_FLAG(flags, _find_actor_same_vehicle_bit) && subject_unit_index != NONE)
	{
		struct unit_datum *subject_unit = unit_get(subject_unit_index);

		if (subject_unit->object.parent_object_index != actor->input.vehicle_index)
		{
			valid = FALSE;
		}
	}

	if (valid && animation_type != NONE && unit_test_animation_impulse(actor->meta.unit_index, animation_type))
	{
		weight += 5.0f;
	}

	if (valid && vocalization_type != NONE)
	{
		short vocalization_lookup_type = vocalization_type;
		long sound_definition_index = NONE;

		short play_type = ai_communication_consider_speech(
			actor->meta.unit_index,
			ai_communication_priority,
			unit_speech_priority,
			0,
			TEST_FLAG(flags, _find_actor_allow_lookup_bit),
			TRUE,
			&vocalization_lookup_type,
			&weight,
			&sound_definition_index,
			NULL);

		if (play_type == _unit_play_speech_none)
		{
			valid = FALSE;
		}
	}

	if (valid && restrict_by_units)
	{
		boolean perceived_subject = FALSE;
		boolean perceived_cause = FALSE;

		if (subject_unit_index != NONE)
		{
			if (actor->meta.unit_index == subject_unit_index)
			{
				if (TEST_FLAG(flags, _find_actor_allow_subject_bit))
				{
					perceived_subject = TRUE;
				}
				else
				{
					valid = FALSE;
				}
			}
			else
			{
				long prop_index = prop_get_base_by_unit_index(actor_index, subject_unit_index, TRUE, FALSE);

				if (prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(prop_index);

					if (prop->distance > stimulus_range)
					{
						perceived_subject = FALSE;
					}
					else if (prop->state >= _prop_state_acknowledged && prop->state <= _prop_state_acknowledged_becoming_orphan)
					{
						perceived_subject = TRUE;
					}
					else if (!prop->enemy)
					{
						if (ai_communication_type != _ai_communication_death)
						{
							perceived_subject = TRUE;
						}
						else if (prop->audibility >= _actor_perception_full ||
							prop->ineffability >= _actor_perception_full ||
							actor_visibility_at_point(
								actor_index,
								&actor->input.position,
								&prop->head_position,
								prop->flashlight ? _prop_lighting_bright : prop->lighting,
								prop->line_of_sight,
								TRUE,
								FALSE,
								actor_get_perception_knowledge(actor_index, prop_index)) >= _actor_perception_full)
						{
							perceived_subject = TRUE;
						}
					}

					if (perceived_subject)
					{
						weight += (1.0f - prop->distance / stimulus_range) * 10.0f;
					}
				}
			}
		}

		if (cause_unit_index != NONE)
		{
			if (actor->meta.unit_index == cause_unit_index)
			{
				if (TEST_FLAG(flags, _find_actor_allow_cause_bit))
				{
					perceived_cause = TRUE;
				}
				else
				{
					valid = FALSE;
				}
			}
			else
			{
				long prop_index = prop_get_active_by_unit_index(actor_index, cause_unit_index);

				if (prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(prop_index);

					if (prop->distance > stimulus_range)
					{
						perceived_cause = FALSE;
					}
					else if (prop->state >= _prop_state_acknowledged && prop->state <= _prop_state_acknowledged_becoming_orphan)
					{
						perceived_cause = TRUE;
					}
					else if (!prop->enemy)
					{
						perceived_cause = TRUE;
					}

					if (perceived_cause)
					{
						weight += (1.0f - prop->distance / stimulus_range) * 10.0f;
					}
				}
			}
		}

		if (valid)
		{
			valid = perceived_subject | perceived_cause;
		}
	}

	return valid ? weight : 0.0f;
}

static long ai_communication_find_specific_actor_to_talk(long ai_index, long subject_unit_index, long cause_unit_index, real max_distance, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags)
{
	long best_actor_index = NONE;
	real best_actor_weight = 0.0f;

	if (ai_index != NONE)
	{
		struct ai_index_actor_iterator iterator;
		real_point3d subject_point;
		real_point3d cause_point;

		if (subject_unit_index != NONE)
		{
			unit_get_head_position(subject_unit_index, &subject_point);
		}

		if (cause_unit_index != NONE)
		{
			unit_get_head_position(cause_unit_index, &cause_point);
		}

		ai_index_actor_iterator_new(ai_index, &iterator);

		while (ai_index_actor_iterator_next(&iterator))
		{
			real weight = ai_communication_actor_talk_weight(
				iterator.iterator.index,
				subject_unit_index,
				&subject_point,
				cause_unit_index,
				&cause_point,
				max_distance,
				ai_communication_type,
				ai_communication_priority,
				unit_speech_priority,
				vocalization_type,
				animation_type,
				flags);

			if (weight > best_actor_weight)
			{
				best_actor_index = iterator.iterator.index;
				best_actor_weight = weight;
			}
		}
	}

	return best_actor_index;
}

static long ai_communication_find_global_actor_to_talk(short team_index, short find_actor_mode, long subject_unit_index, long cause_unit_index, real max_distance, short ai_communication_type, short ai_communication_priority, short unit_speech_priority, short vocalization_type, short animation_type, short flags)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;
	real_point3d subject_point;
	real_point3d cause_point;
	long best_actor_index = NONE;
	real best_actor_weight = 0.0f;

	if (subject_unit_index != NONE)
	{
		unit_get_head_position(subject_unit_index, &subject_point);
	}

	if (cause_unit_index != NONE)
	{
		unit_get_head_position(subject_unit_index, &subject_point);
	}

	actor_iterator_new(&iterator, TRUE);

	while (actor = actor_iterator_next(&iterator))
	{
		boolean valid = FALSE;

		if (team_index == NONE)
		{
			valid = TRUE;
		}
		else
		{
			boolean enemy = game_team_is_enemy(team_index, actor->meta.team_index);

			switch (find_actor_mode)
			{
			case _find_actor_mode_same_team:
				valid = actor->meta.team_index == team_index;
				break;

			case _find_actor_mode_friend:
				valid = !enemy;
				break;

			case _find_actor_mode_enemy:
				valid = enemy;
				break;

			default:
				match_unreachable(THIS_FILE, 3581);
				break;
			}
		}

		if (valid)
		{
			real weight = ai_communication_actor_talk_weight(
				iterator.index,
				subject_unit_index,
				&subject_point,
				cause_unit_index,
				&cause_point,
				max_distance,
				ai_communication_type,
				ai_communication_priority,
				unit_speech_priority,
				vocalization_type,
				animation_type,
				flags);

			if (weight > best_actor_weight)
			{
				best_actor_index = iterator.index;
				best_actor_weight = weight;
			}
		}
	}

	return best_actor_index;
}

real ai_communication_get_player_rating(long unit_index, boolean test_line_of_sight, long *unit_index_reference, real *distance_reference)
{
	struct data_iterator player_iterator;
	struct player_datum *player;
	real_point3d unit_head_position;
	long best_unit_index = NONE;
	real best_rating = 0.0f;
	real best_distance = REAL_MAX;
	boolean found_players = FALSE;

	unit_get_head_position(unit_index, &unit_head_position);
	data_iterator_new(&player_iterator, player_data);

	while (player = (struct player_datum *)data_iterator_next(&player_iterator))
	{
		if (player->unit_index != NONE)
		{
			real_point3d player_head_position;
			real_vector3d vector_from_player;
			real dist_sq;

			found_players = TRUE;
			unit_get_head_position(player->unit_index, &player_head_position);
			vector_from_points3d(&player_head_position, &unit_head_position, &vector_from_player);
			dist_sq = magnitude_squared3d(&vector_from_player);

			if (dist_sq < communication_player_absolute_range * communication_player_absolute_range)
			{
				boolean not_potentially_visible = FALSE;
				boolean clear = FALSE;

				if (test_line_of_sight)
				{
					short unit_cluster_index = object_get(object_get_ultimate_parent(unit_index))->object.location.cluster_index;
					short player_cluster_index = object_get(object_get_ultimate_parent(player->unit_index))->object.location.cluster_index;

					if (unit_cluster_index != NONE && player_cluster_index != NONE && !scenario_test_pvs(unit_cluster_index, player_cluster_index))
					{
						not_potentially_visible = TRUE;
					}
					else
					{
						struct collision_result collision;
						boolean blocked;

#ifdef DEBUG
						ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
#endif
						collision_log_begin_user(THIS_FILE, 3729, _collision_user_ai_comms);
						blocked = collision_test_line(
							0x27,
							&player_head_position,
							&unit_head_position,
							NONE,
							&collision);
						collision_log_end_user(THIS_FILE, 3735);
						clear = dist_sq < communication_player_ideal_range_min * communication_player_ideal_range_min || !blocked;
					}
				}

				if (!not_potentially_visible)
				{
					real rating = 1.0f;
					real dist = square_root(dist_sq);

					if (dist < communication_player_ideal_range_max)
					{
						if (dist < communication_player_ideal_range_min)
						{
							rating += 1.0f;
						}
						else
						{
							rating += (communication_player_ideal_range_max - dist) / (communication_player_ideal_range_max - communication_player_ideal_range_min);
						}

						if (clear)
						{
							rating += 0.5f;
						}

						if (dist > _real_epsilon)
						{
							real_vector3d player_aiming_vector;
							real cosine;

							unit_get_aiming_vector(player->unit_index, &player_aiming_vector);
							cosine = dot_product3d(&vector_from_player, &player_aiming_vector) / dist;

							if (cosine > communication_player_ideal_fov)
							{
								rating += 0.7f - (1.0f - cosine) / (1.0f - communication_player_ideal_fov) * 0.35f;
							}
						}
					}

					if (rating > best_rating)
					{
						best_rating = rating;
						best_unit_index = player->unit_index;
						best_distance = dist;
					}
				}
			}
		}
	}

	if (!found_players)
	{
		best_rating = 1.0f;
	}

	if (distance_reference)
	{
		*distance_reference = best_distance;
	}

	if (unit_index_reference)
	{
		*unit_index_reference = best_unit_index;
	}

	return best_rating;
}

boolean ai_conversation(short conversation_definition_index, boolean scripted)
{
	struct scenario *scenario = global_scenario_get();
	boolean success = FALSE;

	if (conversation_definition_index >= 0 && conversation_definition_index < scenario->ai_conversations.count)
	{
		long conversation_index = ai_conversation_new(conversation_definition_index, scripted);

#ifdef DEBUG
		if (ai_debug.print_conversations)
		{
			console_printf(FALSE, "%s: script tried to start conversation", ai_conversation_definition_get(conversation_definition_index)->name);
		}
#endif

		if (conversation_index == NONE)
		{
#ifdef DEBUG
			error(_error_silent, "WARNING: too many executing conversations (ran out of MAXIMUM_CONVERSATIONS_PER_MAP %d)", MAXIMUM_CONVERSATIONS_PER_MAP);
#endif
		}
		else
		{
			boolean keep_trying = FALSE;

			if (ai_conversation_begin(conversation_index, &keep_trying))
			{
#ifdef DEBUG
				if (ai_debug.print_conversations)
				{
					console_printf(FALSE, "%s: begun successfully", ai_conversation_definition_get(conversation_definition_index)->name);
				}
#endif

				success = TRUE;
			}
			else if (keep_trying)
			{
#ifdef DEBUG
				if (ai_debug.print_conversations)
				{
					console_printf(FALSE, "%s: can't begin yet but will remember and keep trying it", ai_conversation_definition_get(conversation_definition_index)->name);
				}
#endif

				success = TRUE;
			}
			else
			{
#ifdef DEBUG
				if (ai_debug.print_conversations)
				{
					console_printf(FALSE, "%s: could not start, and not set to keep trying... aborting (status 5)", ai_conversation_definition_get(conversation_definition_index)->name);
				}
#endif

				ai_conversation_finish(conversation_index, TRUE, FALSE);
			}
		}
	}

	return success;
}

short ai_conversation_status(short conversation_definition_index)
{
	struct data_iterator iterator;
	struct conversation_datum *conversation;
	short status = _ai_conversation_status_none;

	data_iterator_new(&iterator, conversation_data);

	while (conversation = (struct conversation_datum *)data_iterator_next(&iterator))
	{
		if (conversation->conversation_definition_index == conversation_definition_index)
		{
			short new_status;

			if (!conversation->begun)
			{
				new_status = _ai_conversation_status_trying_to_begin;
			}
			else if (!conversation->any_line_spoken)
			{
				new_status = _ai_conversation_status_waiting_for_participants;
			}
			else
			{
				new_status = conversation->waiting_to_advance ? _ai_conversation_status_waiting_to_advance : _ai_conversation_status_playing;
			}

			status = MAX(status, new_status);
		}
	}

	if (status == _ai_conversation_status_none)
	{
		long best_finish_time = NONE;
		short best_index = NONE;
		short index;

		for (index = 0; index < ai_globals->recent_conversation_count; index++)
		{
			if (ai_globals->recent_conversations[index].definition_index == conversation_definition_index &&
				ai_globals->recent_conversations[index].finish_time > best_finish_time)
			{
				best_index = index;
				best_finish_time = ai_globals->recent_conversations[index].finish_time;
			}
		}

		if (best_index != NONE)
		{
			struct recent_conversation *recent_conversation = &ai_globals->recent_conversations[best_index];

			if (recent_conversation->unable_to_begin)
			{
				status = _ai_conversation_status_unable_to_begin;
			}
			else
			{
				status = recent_conversation->finished_successfully ? _ai_conversation_status_finished_successfully : _ai_conversation_status_finished_prematurely;
			}
		}
	}

	return status;
}

short ai_conversation_line(short conversation_definition_index)
{
	struct data_iterator iterator;
	struct conversation_datum *conversation;
	short line_index = 999;

	data_iterator_new(&iterator, conversation_data);

	while (conversation = (struct conversation_datum *)data_iterator_next(&iterator))
	{
		if (conversation->conversation_definition_index == conversation_definition_index)
		{
			line_index = conversation->line_index;
			break;
		}
	}

	return line_index;
}

void ai_conversation_stop(short conversation_definition_index)
{
	struct data_iterator iterator;
	struct conversation_datum *conversation;

	data_iterator_new(&iterator, conversation_data);

	while (conversation = (struct conversation_datum *)data_iterator_next(&iterator))
	{
		if (conversation->conversation_definition_index == conversation_definition_index)
		{
#ifdef DEBUG
			if (ai_debug.print_conversations)
			{
				console_printf(FALSE, "%s: told to stop by scripting", ai_conversation_definition_get(conversation_definition_index)->name);
			}
#endif

			ai_conversation_finish(iterator.index, FALSE, FALSE);
		}
	}
}

void ai_conversation_advance(short conversation_definition_index)
{
	struct conversation_datum *conversation;
	struct data_iterator iterator;

	data_iterator_new(&iterator, conversation_data);

	while (conversation = (struct conversation_datum *)data_iterator_next(&iterator))
	{
		if (conversation->conversation_definition_index == conversation_definition_index)
		{
#ifdef DEBUG
			if (ai_debug.print_conversations)
			{
				struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation_definition_index);

				console_printf(FALSE, "%s: told to advance by scripting", conversation_definition->name);
			}
#endif

			conversation->told_to_advance = TRUE;
		}
	}
}

void ai_conversation_update(void)
{
	long current_time = game_time_get();
	struct data_iterator iterator;
	struct conversation_datum *conversation;

	data_iterator_new(&iterator, conversation_data);

	while (conversation = (struct conversation_datum *)data_iterator_next(&iterator))
	{
		struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);

		if (!conversation->begun)
		{
			boolean continue_trying = TRUE;

			if ((current_time - conversation->creation_time) % TICKS_PER_SECOND == 0)
			{
#ifdef DEBUG
				if (ai_debug.print_conversations)
				{
					console_printf(FALSE, "%s: trying to begin", conversation_definition->name);
				}
#endif

				ai_conversation_begin(iterator.index, &continue_trying);
			}

			if (!conversation->begun && !continue_trying)
			{
#ifdef DEBUG
				if (ai_debug.print_conversations)
				{
					console_printf(FALSE, "%s: unable to begin, and no point in continuing", conversation_definition->name);
				}
#endif

				ai_conversation_finish(iterator.index, TRUE, FALSE);
			}
		}

		if (conversation->begun && !conversation->finished)
		{
			boolean line_active = conversation->line_index >= 0 && conversation->line_index < conversation_definition->lines.count;

			while (TRUE)
			{
				if (line_active)
				{
					if (!ai_conversation_line_perform(iterator.index))
					{
						break;
					}

					ai_conversation_line_end(iterator.index);
				}

				conversation->line_index++;

				if (conversation->line_index < conversation_definition->lines.count)
				{
					line_active = ai_conversation_line_begin(iterator.index);
				}
				else
				{
#ifdef DEBUG
					if (ai_debug.print_conversations)
					{
						console_printf(FALSE, "%s: no more lines to play", conversation_definition->name);
					}
#endif

					conversation->finished = TRUE;
					break;
				}
			}
		}

		if (conversation->finished)
		{
			ai_conversation_finish(iterator.index, FALSE, TRUE);
		}
		else if (conversation->begun)
		{
			short participant_index;

			for (participant_index = 0; participant_index < conversation_definition->participants.count; participant_index++)
			{
				if (TEST_FLAG(conversation->participant_bitmask, participant_index) && conversation->actor_indices[participant_index] != NONE)
				{
					struct actor_datum *actor = actor_get(conversation->actor_indices[participant_index]);

					actor->external_orders.conversation_index = iterator.index;
					actor->external_orders.conversation_attention_unit_index = NONE;

					if (actor->meta.unit_index == conversation->line_unit_index)
					{
						actor->external_orders.conversation_attention_unit_index = conversation->line_address_unit_index;
					}
					else if (actor->meta.unit_index == conversation->line_address_unit_index && TEST_FLAG(conversation->line_flags, 0))
					{
						actor->external_orders.conversation_attention_unit_index = conversation->line_unit_index;
					}
					else if (TEST_FLAG(conversation->line_flags, 1))
					{
						actor->external_orders.conversation_attention_unit_index = conversation->line_unit_index;
					}
					else if (TEST_FLAG(conversation->line_flags, 2))
					{
						actor->external_orders.conversation_attention_unit_index = conversation->line_address_unit_index;
					}
				}
			}
		}
	}
}

void ai_conversation_actor_deleted(long actor_index)
{
	struct data_iterator iterator;
	struct conversation_datum *conversation;

	data_iterator_new(&iterator, conversation_data);

	while (conversation = (struct conversation_datum *)data_iterator_next(&iterator))
	{
		struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
		short index;

		for (index = 0; index < conversation_definition->participants.count; index++)
		{
			if (conversation->actor_indices[index] == actor_index)
			{
				if (TEST_FLAG(conversation_definition->flags, _ai_conversation_stop_if_anyone_dies_bit))
				{
					ai_conversation_finish(iterator.index, FALSE, FALSE);
					break;
				}

				SET_FLAG(conversation->participant_bitmask, index, FALSE);
				conversation->actor_indices[index] = NONE;

				if (conversation->line_participant_index == index)
				{
					conversation->line_advance = TRUE;
				}
			}
		}
	}
}

void ai_conversation_unit_died(long unit_index, boolean deleted)
{
	struct data_iterator iterator;
	struct conversation_datum *conversation;

	data_iterator_new(&iterator, conversation_data);

	while (conversation = (struct conversation_datum *)data_iterator_next(&iterator))
	{
		struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
		boolean abort = FALSE;
		short index;

		if (conversation->line_unit_index == unit_index)
		{
			abort = TRUE;
			conversation->line_advance = TRUE;
			conversation->line_unit_index = NONE;
		}

		if (conversation->line_address_unit_index == unit_index)
		{
			abort = TRUE;
			conversation->line_address_unit_index = NONE;
		}

		if (conversation->triggering_player_unit_index == unit_index)
		{
			abort = TRUE;
			conversation->triggering_player_unit_index = NONE;
		}

		if (deleted || TEST_FLAG(conversation_definition->flags, _ai_conversation_stop_if_anyone_dies_bit))
		{
			for (index = 0; index < conversation_definition->participants.count; index++)
			{
				if (TEST_FLAG(conversation->participant_bitmask, index) && conversation->actor_indices[index] != NONE)
				{
					struct actor_datum *actor = actor_get(conversation->actor_indices[index]);

					if (actor->meta.unit_index == unit_index)
					{
						abort = TRUE;
					}

					if (deleted)
					{
						if (actor->state.action == _actor_action_converse && actor->state.action_data.converse.run_to_unit_index == unit_index)
						{
							actor->state.action_data.converse.run_to_unit_index = NONE;
						}

						if (actor->external_orders.conversation_attention_unit_index == unit_index)
						{
							actor->external_orders.conversation_attention_unit_index = NONE;
						}
					}
				}
			}

			if (abort)
			{
#ifdef DEBUG
				if (ai_debug.print_conversations)
				{
					console_printf(FALSE, "%s: unit died, aborting", conversation_definition->name);
				}
#endif

				ai_conversation_finish(iterator.index, FALSE, FALSE);
				break;
			}
		}
	}
}

void ai_conversation_finish(long conversation_index, boolean unable_to_begin, boolean success)
{
	if (conversation_index != NONE)
	{
		struct conversation_datum *conversation = conversation_get(conversation_index);
		struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
		short index;

#ifdef DEBUG
		if (ai_debug.print_conversations)
		{
			console_printf(FALSE, "%s: finished %s%s",
				conversation_definition->name,
				success ? "successfully" : "prematurely",
				unable_to_begin ? " (unable to begin)" : "");
		}
#endif

		{
			struct conversation_datum *finished_conversation = conversation_get(conversation_index);
			short recent_index = ai_globals->recent_conversation_next_index;

			ai_globals->recent_conversation_next_index++;
			ai_globals->recent_conversation_next_index %= (short)NUMBEROF(ai_globals->recent_conversations);
			ai_globals->recent_conversation_count = MAX(ai_globals->recent_conversation_count, recent_index + 1);
			ai_globals->recent_conversations[recent_index].definition_index = finished_conversation->conversation_definition_index;
			ai_globals->recent_conversations[recent_index].unable_to_begin = unable_to_begin;
			ai_globals->recent_conversations[recent_index].finished_successfully = success;
			ai_globals->recent_conversations[recent_index].finish_time = game_time_get();
		}

		for (index = 0; index < conversation_definition->participants.count; index++)
		{
			if (TEST_FLAG(conversation->participant_bitmask, index) && conversation->actor_indices[index] != NONE)
			{
				struct actor_datum *actor = actor_get(conversation->actor_indices[index]);

				actor->external_orders.conversation_index = NONE;
				actor->external_orders.conversation_attention_unit_index = NONE;

				if (actor->state.action == _actor_action_converse)
				{
					actor->state.action_data.converse.conversation_index = NONE;
				}
			}
		}

		datum_delete(conversation_data, conversation_index);
	}
}

static long ai_conversation_new(short conversation_definition_index, boolean scripted)
{
	long conversation_index = datum_new(conversation_data);

	if (conversation_index == NONE && scripted)
	{
		struct data_iterator iterator;
		struct conversation_datum *conversation;
		boolean best_scripted = TRUE;
		long best_creation_time = LONG_MAX;
		long best_index = NONE;

		data_iterator_new(&iterator, conversation_data);

		while (conversation = (struct conversation_datum *)data_iterator_next(&iterator))
		{
			if (conversation->scripted < best_scripted || conversation->creation_time < best_creation_time)
			{
				best_creation_time = conversation->creation_time;
				best_scripted = conversation->scripted;
				best_index = iterator.index;
			}
		}

		if (best_index != NONE)
		{
#ifdef DEBUG
			if (ai_debug.print_conversations)
			{
				console_printf(FALSE, "%s: this conversation is already running or trying to run, overwrite it", ai_conversation_definition_get(conversation_definition_index)->name);
			}
#endif

			ai_conversation_finish(best_index, FALSE, FALSE);
			conversation_index = datum_new_at_index(conversation_data, best_index);
		}
	}

	if (conversation_index != NONE)
	{
		struct conversation_datum *conversation = conversation_get(conversation_index);

		conversation->conversation_definition_index = conversation_definition_index;
		conversation->line_index = NONE;
		conversation->scripted = scripted;
		conversation->creation_time = game_time_get();
	}

	return conversation_index;
}

static boolean ai_conversation_line_begin(long conversation_index)
{
	struct conversation_datum *conversation = conversation_get(conversation_index);
	struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
	struct ai_conversation_line *line = TAG_BLOCK_GET_ELEMENT(&conversation_definition->lines, conversation->line_index, struct ai_conversation_line);
	boolean result = FALSE;

	if (line->participant_index >= 0 &&
		line->participant_index < conversation_definition->participants.count &&
		TEST_FLAG(conversation->participant_bitmask, line->participant_index))
	{
		struct ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, line->participant_index, struct ai_conversation_participant);
		long actor_index = conversation->actor_indices[line->participant_index];

		conversation->line_participant_index = line->participant_index;

		if (actor_index == NONE)
		{
			conversation->line_actor_index = NONE;
			conversation->line_unit_index = NONE;
			conversation->line_address_unit_index = NONE;
			conversation->line_unspatialized = TRUE;
		}
		else
		{
			struct actor_datum *actor = actor_get(actor_index);

			conversation->line_actor_index = actor_index;
			conversation->line_unit_index = actor->meta.unit_index;
			conversation->line_address_unit_index = NONE;

			switch (line->address_type)
			{
			case _ai_conversation_address_player:
				conversation->line_address_unit_index = conversation->triggering_player_unit_index;
				break;

			case _ai_conversation_address_participant:
				if (line->address_participant_index >= 0 &&
					line->address_participant_index < conversation_definition->participants.count &&
					conversation->actor_indices[line->address_participant_index] != NONE)
				{
					conversation->line_address_unit_index = actor_get(conversation->actor_indices[line->address_participant_index])->meta.unit_index;
				}
				break;
			}

			conversation->line_unspatialized = participant->selection_type == _ai_conversation_selection_radio ||
				participant->selection_type == _ai_conversation_selection_radio_sargeant;
		}

		match_assert(THIS_FILE, 5227, (conversation->dialogue_indices[line->participant_index] >= 0) && (conversation->dialogue_indices[line->participant_index] < MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT));
		conversation->line_sound_index = line->dialogue[conversation->dialogue_indices[line->participant_index]].index;
		conversation->line_delay_timer = (short)(line->delay_time * TICKS_PER_SECOND);
		conversation->line_flags = line->flags;
		conversation->line_advance = FALSE;
		conversation->line_finished = FALSE;
		conversation->line_spoken = FALSE;
		result = TRUE;
	}

	return result;
}

static boolean ai_conversation_line_perform(long conversation_index)
{
	struct conversation_datum *conversation = conversation_get(conversation_index);
	struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);

	if (!conversation->line_advance)
	{
		if (!conversation->line_spoken)
		{
			boolean held_up = FALSE;

			if (conversation->line_sound_index != NONE)
			{
				if (TEST_FLAG(conversation->line_flags, 4) || TEST_FLAG(conversation->line_flags, 5))
				{
					short index;

					for (index = 0; index < conversation_definition->participants.count; index++)
					{
						long actor_index = conversation->actor_indices[index];

						if (actor_index != NONE)
						{
							struct actor_datum *actor = actor_get(actor_index);

							if (TEST_FLAG(conversation->line_flags, 5) ||
								(TEST_FLAG(conversation->line_flags, 4) && actor_index == conversation->line_actor_index))
							{
								if (actor->state.action == _actor_action_converse &&
									actor->state.action_data.converse.run_to_unit_index != NONE &&
									!actor->state.action_data.converse.in_range &&
									!actor->state.action_data.converse.failed)
								{
									held_up = TRUE;
								}
							}
						}
					}
				}

				if (sound_scripted_dialog_is_playing())
				{
					held_up = TRUE;
				}

				if (!held_up)
				{
					if (conversation->line_unit_index != NONE && !conversation->line_unspatialized)
					{
						long sound_definition_index = conversation->line_sound_index;
						short vocalization_type = NONE;
						short play_type = unit_test_speech(
							conversation->line_unit_index,
							_unit_speech_scripted,
							FALSE,
							TRUE,
							NULL,
							&vocalization_type,
							&sound_definition_index);

						if (play_type != _unit_play_speech_queue)
						{
							if (play_type > _unit_play_speech_none)
							{
								struct unit_speech_item speech;

								csmemset(&speech, 0, sizeof(speech));
								speech.priority = _unit_speech_scripted;
								speech.vocalization_type = NONE;
								speech.sound_definition_index = conversation->line_sound_index;
								speech.ai.communication_type = NONE;
								speech.ai.damage_category = NONE;
								speech.ai.dialogue_type_index = NONE;
								speech.ai.target_unit_index = conversation->line_address_unit_index;
								speech.ai.look_priority = 1;
								speech.ai.look_type = 1;
								speech.ai.look_data.unit.unit_index = conversation->line_unit_index;
								speech.ai.information_type = _ai_information_none;

#ifdef DEBUG
								if (ai_debug.print_conversations)
								{
									console_printf(FALSE, "%s: speak %s", conversation_definition->name, tag_get_name(conversation->line_sound_index));
								}
#endif

								unit_speak(conversation->line_unit_index, play_type, &speech);
							}

							conversation->line_spoken = TRUE;
							conversation->any_line_spoken = TRUE;
						}
					}
					else
					{
						scripted_sound_new(conversation->line_sound_index, NONE, 1.0f);
						conversation->line_spoken = TRUE;
						conversation->any_line_spoken = TRUE;
					}
				}
			}
			else
			{
				conversation->line_spoken = TRUE;
				conversation->any_line_spoken = TRUE;
			}
		}

		if (conversation->line_spoken)
		{
			if (!conversation->line_finished)
			{
				if (conversation->line_unit_index == NONE)
				{
					conversation->line_finished = conversation->line_sound_index == NONE || scripted_sound_time(conversation->line_sound_index) == 0;
				}
				else
				{
					struct unit_datum *unit = unit_get(conversation->line_unit_index);

					conversation->line_finished = unit->unit.speech.current.priority != _unit_speech_scripted;
				}
			}

			if (conversation->line_finished)
			{
				if (conversation->line_delay_timer > 0)
				{
					conversation->line_delay_timer--;
				}
				else
				{
					conversation->line_advance = TRUE;

					if (TEST_FLAG(conversation->line_flags, 3))
					{
						if (!conversation->waiting_to_advance)
						{
							conversation->waiting_to_advance = TRUE;
							conversation->told_to_advance = FALSE;
						}

						if (conversation->told_to_advance)
						{
							conversation->waiting_to_advance = FALSE;
						}
						else
						{
							conversation->line_advance = FALSE;
						}
					}
				}
			}
		}
	}

	return conversation->line_advance;
}

static void ai_conversation_line_end(long conversation_index)
{
	struct conversation_datum *conversation = conversation_get(conversation_index);
	struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
}

static boolean ai_conversation_find_participant(long conversation_index, short participant_index, boolean *found_specific_unit_reference, boolean *try_alternate_reference, boolean *success_with_better_player_rating_reference, real *best_distance_reference)
{
	struct conversation_datum *conversation = conversation_get(conversation_index);
	struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
	struct ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, participant_index, struct ai_conversation_participant);
	short selected_variant_index = NONE;
	long selected_actor_index = NONE;
	real selected_actor_distance = REAL_MAX;
	boolean success_with_better_player_rating = FALSE;
	boolean success = FALSE;

	match_assert(THIS_FILE, 4730, conversation_definition && conversation);

	if (participant->selection_type == _ai_conversation_selection_disembodied)
	{
		selected_variant_index = 0;
		success = TRUE;
	}
	else
	{
		struct actor_datum *actor;
		long actor_index;
		struct ai_index_actor_iterator ai_index_actor_iterator;
		struct actor_iterator actor_iterator;
		boolean first_unit;
		short nearby_unit_count;
		real_point3d nearby_unit_positions[MAXIMUM_PARTICIPANTS_PER_CONVERSATION];
#ifdef DEBUG
		short rejected_counts[NUMBER_OF_PARTICIPANT_REJECTION_REASONS];
#endif
		boolean ignore_position = FALSE;
		boolean select_by_unit = FALSE;
		boolean select_by_ai_index = FALSE;
		long select_unit_index = NONE;
		real selected_actor_weight = 0.0f;
#ifdef DEBUG
		short possible_actor_count = 0;
#endif
		short nearby_participant_index;

#ifdef DEBUG
		csmemset(rejected_counts, 0, sizeof(rejected_counts));
#endif

		if (participant->selection_type == _ai_conversation_selection_radio || participant->selection_type == _ai_conversation_selection_radio_sargeant)
		{
			ignore_position = TRUE;
		}

		nearby_unit_count = 0;

		for (nearby_participant_index = 0; nearby_participant_index < conversation_definition->participants.count; nearby_participant_index++)
		{
			if (conversation->actor_indices[nearby_participant_index] != NONE)
			{
				struct actor_datum *nearby_actor = actor_get(conversation->actor_indices[nearby_participant_index]);

				match_assert(THIS_FILE, 4781, nearby_unit_count < MAXIMUM_PARTICIPANTS_PER_CONVERSATION);
				nearby_unit_positions[nearby_unit_count++] = nearby_actor->input.position.body_position;
			}
		}

		first_unit = nearby_unit_count == 0;

		if (participant->preexisting_object_name_index != NONE)
		{
			select_unit_index = object_index_from_name_index(participant->preexisting_object_name_index);
			select_by_unit = TRUE;
		}
		else if (participant->runtime_ai_index != NONE)
		{
			ai_index_actor_iterator_new(participant->runtime_ai_index, &ai_index_actor_iterator);
			select_by_ai_index = TRUE;
		}
		else
		{
			actor_iterator_new(&actor_iterator, TRUE);
		}

		while (TRUE)
		{
			real actor_weight = 0.0f;
			real actor_distance = REAL_MAX;
			short actor_variant_index = NONE;
			real player_rating;
			struct unit_datum *player_unit = NULL;

			if (select_by_unit)
			{
				struct unit_datum *unit = unit_try_and_get(select_unit_index);

				actor = NULL;
				actor_index = NONE;

				if (unit && unit->unit.actor_index != NONE)
				{
					actor_index = unit->unit.actor_index;
					actor = actor_get(actor_index);
				}

				select_unit_index = NONE;
			}
			else if (select_by_ai_index)
			{
				actor = ai_index_actor_iterator_next(&ai_index_actor_iterator);
				actor_index = ai_index_actor_iterator.iterator.index;
			}
			else
			{
				actor = actor_iterator_next(&actor_iterator);
				actor_index = actor_iterator.index;
			}

			if (!actor)
			{
				break;
			}

#ifdef DEBUG
			possible_actor_count++;
#endif

			if (actor->meta.unit_index == NONE)
			{
#ifdef DEBUG
				rejected_counts[_participant_rejected_swarm]++;
#endif
				continue;
			}

			if (actor->meta.type != participant->actor_type)
			{
#ifdef DEBUG
				rejected_counts[_participant_rejected_wrong_type]++;
#endif
				continue;
			}

			{
				short conversation_participant_index;

				for (conversation_participant_index = 0; conversation_participant_index < conversation_definition->participants.count; conversation_participant_index++)
				{
					if (actor_index == conversation->actor_indices[conversation_participant_index])
					{
						break;
					}
				}

				if (conversation_participant_index < conversation_definition->participants.count)
				{
#ifdef DEBUG
					rejected_counts[_participant_rejected_already_conversing]++;
#endif
					continue;
				}
			}

			{
				long player_unit_index;

				player_rating = ai_communication_get_player_rating(actor->meta.unit_index, first_unit, &player_unit_index, &actor_distance);

				if (player_unit_index == NONE)
				{
					if (!ignore_position)
					{
#ifdef DEBUG
						rejected_counts[_participant_rejected_nowhere_near_player]++;
#endif
						success_with_better_player_rating = TRUE;
						continue;
					}
				}
				else
				{
					actor_weight += player_rating;
					player_unit = unit_get(player_unit_index);
				}
			}

			{
				boolean valid = TRUE;

				switch (participant->selection_type)
				{
				case _ai_conversation_selection_friendly_actor:
				case _ai_conversation_selection_radio:
					if (player_unit && game_team_is_enemy(actor->meta.team_index, player_unit->object.owner_team_index))
					{
						valid = FALSE;
					}
					break;

				case _ai_conversation_selection_in_player_vehicle:
					if (!player_unit || player_unit->object.parent_object_index == NONE || actor->input.vehicle_index != player_unit->object.parent_object_index)
					{
						valid = FALSE;
					}
					else if (actor->input.vehicle_gunner)
					{
						actor_weight += 1.0f;
					}
					break;

				case _ai_conversation_selection_not_in_vehicle:
					if (actor->input.vehicle_index != NONE)
					{
						valid = FALSE;
					}
					break;

				case _ai_conversation_selection_sargeant:
				case _ai_conversation_selection_radio_sargeant:
					if (actor->meta.unique_leader)
					{
						actor_weight += 1.5f;
					}
					break;

				case _ai_conversation_selection_disembodied:
				case _ai_conversation_selection_any_actor:
					break;
				}

				if (!valid)
				{
#ifdef DEBUG
					rejected_counts[_participant_rejected_selection]++;
#endif
					continue;
				}
			}

			if (first_unit && !ignore_position && player_rating < 2.0f && conversation_definition->run_to_player_dist == 0.0f)
			{
#ifdef DEBUG
				rejected_counts[_participant_rejected_not_near_player]++;
#endif
				success_with_better_player_rating = TRUE;
				continue;
			}

			if (nearby_unit_count > 0)
			{
				real closest_dist_sq = REAL_MAX;
				short nearby_unit_index;

				for (nearby_unit_index = 0; nearby_unit_index < nearby_unit_count; nearby_unit_index++)
				{
					real distance_squared = distance_squared3d(&actor->input.position.body_position, &nearby_unit_positions[nearby_unit_index]);

					closest_dist_sq = MIN(closest_dist_sq, distance_squared);
				}

				if (closest_dist_sq < 4.5f * 4.5f)
				{
					actor_weight += 1.0f - (square_root(closest_dist_sq) - 1.5f) / 3.0f;
				}
			}

			{
				short dialogue_variant = unit_get(actor->meta.unit_index)->object.variant_number;
				short change_variant_indices[MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT];
				short change_variant_indices_count = 0;
				short variant_index;
				short found_variant_index = NONE;
				boolean found_match = FALSE;

				for (variant_index = 0; variant_index < MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT; variant_index++)
				{
					short variant = participant->dialogue_variants[variant_index];

					if (variant != NONE)
					{
						if (variant == dialogue_variant)
						{
							found_variant_index = variant_index;
							found_match = TRUE;
							break;
						}
						else if (variant == 0)
						{
							found_variant_index = variant_index;
							found_match = TRUE;
						}
						else if (dialogue_variant < 100 && variant < 100)
						{
							match_assert(THIS_FILE, 5039, change_variant_indices_count < MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT);
							change_variant_indices[change_variant_indices_count++] = variant_index;
						}
					}
				}

				if (found_match)
				{
					match_assert(THIS_FILE, 5048, found_variant_index != NONE);
					actor_weight += 0.7f;
					actor_variant_index = found_variant_index;
				}
				else if (change_variant_indices_count > 0)
				{
					if (change_variant_indices_count == 1)
					{
						actor_variant_index = change_variant_indices[0];
					}
					else
					{
						actor_variant_index = change_variant_indices[random_range(0, change_variant_indices_count)];
					}

					match_assert(THIS_FILE, 5063, (actor_variant_index >= 0) && (actor_variant_index < MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT));
				}
				else
				{
#ifdef DEBUG
					rejected_counts[_participant_rejected_no_dialogue_match]++;
#endif
					continue;
				}
			}

			if (actor_weight > selected_actor_weight)
			{
				selected_actor_index = actor_index;
				selected_actor_weight = actor_weight;
				selected_actor_distance = actor_distance;
				selected_variant_index = actor_variant_index;
				success = TRUE;
			}
		}

#ifdef DEBUG
		if (!success && ai_debug.print_conversations)
		{
			char potential_desc[256];
			char const *name = "none";
			short name_index = (participant->preexisting_object_name_index != NONE) ? participant->preexisting_object_name_index : participant->new_attach_object_name_index;

			if (name_index >= 0 && name_index < global_scenario_get()->object_names.count)
			{
				name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, name_index, struct scenario_object_name)->name;
			}

			if (select_by_unit)
			{
				csstrcpy(potential_desc, "<specific unit>");
			}
			else if (select_by_ai_index)
			{
				ai_index_to_string(participant->runtime_ai_index, global_scenario_get(), potential_desc, sizeof(potential_desc));
			}
			else
			{
				csstrcpy(potential_desc, "<everyone>");
			}

			console_printf(FALSE, "%s: didn't find %d/%s in %s (%d possible actors)",
				conversation_definition->name,
				participant_index,
				name,
				potential_desc,
				possible_actor_count);

			if (possible_actor_count > 0)
			{
				char str[512];
				short reason_index;
				char const *rejection_reasons[] =
				{
					"swarm",
					"wrong-type",
					"already-conversing",
					"nowhere-near-player",
					"selection",
					"not-near-player",
					"no-dialogue-match"
				};

				csstrcpy(str, "  reasons: ");

				for (reason_index = 0; reason_index < NUMBER_OF_PARTICIPANT_REJECTION_REASONS; reason_index++)
				{
					if (rejected_counts[reason_index] > 0)
					{
						sprintf(&str[csstrlen(str)], "%s(%d) ", rejection_reasons[reason_index], rejected_counts[reason_index]);
					}
				}

				console_printf(FALSE, str);
			}
		}
#endif
	}

	if (success)
	{
		SET_FLAG(conversation->participant_bitmask, participant_index, TRUE);
		conversation->actor_indices[participant_index] = selected_actor_index;
		conversation->dialogue_indices[participant_index] = selected_variant_index;

		if (found_specific_unit_reference && selected_actor_index != NONE)
		{
			*found_specific_unit_reference = TRUE;
		}
	}
	else if (TEST_FLAG(participant->flags, _ai_conversation_participant_has_alternate_bit) && try_alternate_reference)
	{
		*try_alternate_reference = TRUE;
	}

	if (success_with_better_player_rating && success_with_better_player_rating_reference)
	{
		*success_with_better_player_rating_reference = TRUE;
	}

	if (best_distance_reference && *best_distance_reference > selected_actor_distance)
	{
		*best_distance_reference = selected_actor_distance;
	}

	return success;
}

static boolean ai_conversation_begin(long conversation_index, boolean *continue_trying)
{
	struct conversation_datum *conversation = conversation_get(conversation_index);
	struct ai_conversation *conversation_definition = ai_conversation_definition_get(conversation->conversation_definition_index);
	unsigned long participants_possible_in_future = 0;
	boolean try_alternates = FALSE;
	boolean found_alternates = FALSE;
	boolean found_specific_unit = FALSE;
	boolean success = TRUE;
	boolean success_possible_in_future = FALSE;
	real best_participant_distance = REAL_MAX;
	short index;

	conversation->participant_bitmask = 0;
	csmemset(conversation->actor_indices, NONE, sizeof(conversation->actor_indices));
	csmemset(conversation->dialogue_indices, NONE, sizeof(conversation->dialogue_indices));

	for (index = 0; index < conversation_definition->participants.count; index++)
	{
		struct ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, index, struct ai_conversation_participant);

		if (!TEST_FLAG(participant->flags, _ai_conversation_participant_is_alternate_bit))
		{
			boolean possible_in_future = FALSE;

			ai_conversation_find_participant(
				conversation_index,
				index,
				&found_specific_unit,
				&try_alternates,
				&possible_in_future,
				&best_participant_distance);
			SET_FLAG(participants_possible_in_future, index, possible_in_future);
		}
	}

	if (success && try_alternates)
	{
		for (index = 0; index < conversation_definition->participants.count; index++)
		{
			struct ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, index, struct ai_conversation_participant);

			if (!TEST_FLAG(conversation->participant_bitmask, index) && TEST_FLAG(participant->flags, _ai_conversation_participant_is_alternate_bit))
			{
				boolean possible_in_future = FALSE;

				if (ai_conversation_find_participant(conversation_index, index, &found_specific_unit, NULL, &possible_in_future, &best_participant_distance))
				{
					found_alternates = TRUE;
				}
				else
				{
					SET_FLAG(participants_possible_in_future, index, possible_in_future);
				}
			}
		}
	}

	{
		boolean participant_not_ready = FALSE;
		boolean participant_missing = FALSE;

		for (index = 0; index < conversation_definition->participants.count; index++)
		{
			struct ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, index, struct ai_conversation_participant);

			if (!TEST_FLAG(participant->flags, _ai_conversation_participant_optional_bit) &&
				!TEST_FLAG(conversation->participant_bitmask, index) &&
				!(TEST_FLAG(participant->flags, _ai_conversation_participant_has_alternate_bit) && found_alternates) &&
				!(TEST_FLAG(participant->flags, _ai_conversation_participant_is_alternate_bit) && !try_alternates))
			{
				if (TEST_FLAG(participants_possible_in_future, index))
				{
					participant_not_ready = TRUE;
				}
				else
				{
					participant_missing = TRUE;
				}

#ifdef DEBUG
				if (ai_debug.print_conversations)
				{
					char const *name = "none";
					short name_index = (participant->preexisting_object_name_index != NONE) ? participant->preexisting_object_name_index : participant->new_attach_object_name_index;

					if (name_index >= 0 && name_index < global_scenario_get()->object_names.count)
					{
						name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, name_index, struct scenario_object_name)->name;
					}

					if (TEST_FLAG(participants_possible_in_future, index))
					{
						console_printf(FALSE, "%s: found participant %d/%s but not ready to talk yet",
							conversation_definition->name,
							index,
							name);
					}
					else
					{
						console_printf(FALSE, "%s: could not find participant %d/%s",
							conversation_definition->name,
							index,
							name);
					}
				}
#endif
				break;
			}
		}

		if (participant_missing)
		{
			success = FALSE;
		}
		else if (participant_not_ready)
		{
			success_possible_in_future = TRUE;
			success = FALSE;
		}

		if (success &&
			TEST_FLAG(conversation_definition->flags, _ai_conversation_keep_trying_to_play_bit) &&
			conversation_definition->trigger_dist > 0.0f &&
			found_specific_unit &&
			best_participant_distance > conversation_definition->trigger_dist)
		{
#ifdef DEBUG
			if (ai_debug.print_conversations)
			{
				console_printf(FALSE, "%s: participants currently outside trigger-dist %.1f > %.1f, must wait",
					conversation_definition->name,
					best_participant_distance,
					conversation_definition->trigger_dist);
			}
#endif

			success_possible_in_future = TRUE;
			success = FALSE;
		}
	}

	conversation->triggering_player_unit_index = NONE;

	if (success && TEST_FLAG(conversation_definition->flags, _ai_conversation_player_must_be_visible_bit))
	{
		if (!found_specific_unit)
		{
			success = FALSE;
		}
		else
		{
			struct data_iterator player_iterator;
			struct player_datum *player;
			real best_player_dist = REAL_MAX;

			data_iterator_new(&player_iterator, player_data);

			while (player = (struct player_datum *)data_iterator_next(&player_iterator))
			{
				if (player->unit_index != NONE)
				{
					real closest_distance = REAL_MAX;

					for (index = 0; index < conversation_definition->participants.count; index++)
					{
						if (conversation->actor_indices[index] != NONE)
						{
							long prop_index = prop_get_active_by_unit_index(conversation->actor_indices[index], player->unit_index);

							if (prop_index != NONE)
							{
								struct prop_datum *prop = prop_get(prop_index);

								if (prop->state >= _prop_state_acknowledged && prop->state <= _prop_state_acknowledged_becoming_orphan)
								{
									closest_distance = MIN(closest_distance, prop->distance);
								}
							}
						}
					}

					if (closest_distance < best_player_dist)
					{
						conversation->triggering_player_unit_index = player->unit_index;
						best_player_dist = closest_distance;
					}
				}
			}

			if (conversation->triggering_player_unit_index == NONE)
			{
#ifdef DEBUG
				if (ai_debug.print_conversations)
				{
					console_printf(FALSE, "%s: cannot start, nobody can see player", conversation_definition->name);
				}
#endif

				success = FALSE;

				if (TEST_FLAG(conversation_definition->flags, _ai_conversation_keep_trying_to_play_bit))
				{
					success_possible_in_future = TRUE;
				}
			}
		}
	}

	if (success && TEST_FLAG(conversation_definition->flags, _ai_conversation_player_must_be_looking_at_bit) && found_specific_unit)
	{
		struct data_iterator player_iterator;
		struct player_datum *player;
		boolean in_sight = FALSE;

		data_iterator_new(&player_iterator, player_data);

		while ((player = (struct player_datum *)data_iterator_next(&player_iterator)) != NULL && !in_sight)
		{
			if (player->unit_index != NONE)
			{
				for (index = 0; index < conversation_definition->participants.count; index++)
				{
					if (conversation->actor_indices[index] != NONE)
					{
						struct actor_datum *actor = actor_get(conversation->actor_indices[index]);

						if (unit_can_see_point(player->unit_index, &actor->input.position.head_position, _pi / 6.0f))
						{
							in_sight = TRUE;
							break;
						}
					}
				}
			}
		}

		if (!in_sight)
		{
#ifdef DEBUG
			if (ai_debug.print_conversations)
			{
				console_printf(FALSE, "%s: cannot start, players are not looking at us", conversation_definition->name);
			}
#endif

			success = FALSE;

			if (TEST_FLAG(conversation_definition->flags, _ai_conversation_keep_trying_to_play_bit))
			{
				success_possible_in_future = TRUE;
			}
		}
	}

	if (success)
	{
		for (index = 0; index < conversation_definition->participants.count; index++)
		{
			if (TEST_FLAG(conversation->participant_bitmask, index) && conversation->actor_indices[index] != NONE)
			{
				struct ai_conversation_participant *participant = TAG_BLOCK_GET_ELEMENT(&conversation_definition->participants, index, struct ai_conversation_participant);
				struct actor_datum *actor = actor_get(conversation->actor_indices[index]);
				struct unit_datum *unit = unit_get(actor->meta.unit_index);
				short variant_number;

				if (participant->new_attach_object_name_index != NONE)
				{
					object_set_object_index_for_name_index(participant->new_attach_object_name_index, actor->meta.unit_index);
				}

				if (TEST_FLAG(conversation_definition->flags, _ai_conversation_stop_to_converse_bit))
				{
					union action_state_data action_data;

					if (action_converse_setup(conversation->actor_indices[index], conversation_index, &action_data))
					{
						actor_action_change(conversation->actor_indices[index], _actor_action_converse, &action_data);
					}
				}

				match_assert(THIS_FILE, 4630, (conversation->dialogue_indices[index] >= 0) && (conversation->dialogue_indices[index] < MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT));
				variant_number = participant->dialogue_variants[conversation->dialogue_indices[index]];

				if (unit->object.variant_number != variant_number)
				{
					unit->object.variant_number = variant_number;
					SET_FLAG(unit->unit.flags, _unit_must_set_up_dialogue_bit, FALSE);
				}
			}
		}

		conversation->begun = TRUE;
	}
	else
	{
		*continue_trying = success_possible_in_future && TEST_FLAG(conversation_definition->flags, _ai_conversation_keep_trying_to_play_bit);
	}

	return success;
}

static long ai_communication_find_actor_to_reply_to_player(long unit_index, long target_unit_index, short vocalization_type, short damage_category, real *reply_rating_reference)
{
	long reply_actor_index = NONE;
	real reply_rating = 1.0f;

	if (ai_globals->dialogue_triggers_enabled && vocalization_type != NONE)
	{
		char printbuffer[1024];
		struct reply_usage const *reply;
		short reply_index;
		boolean skip_print = ai_debug.communication_focus_enable;

#ifdef DEBUG
		if (ai_debug.print_communication)
		{
			sprintf(printbuffer, "PLAYER-REPLY %s ", dialogue_get_vocalization_name(vocalization_type, TRUE));
		}
#endif

		if (ai_debug.communication_focus_enable && BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, vocalization_type))
		{
			skip_print = FALSE;
		}

		for (reply = global_reply_table, reply_index = 0; reply->original_vocalization_type != NONE; reply++, reply_index++)
		{
			if (reply->original_vocalization_type == vocalization_type &&
				(reply->original_damage_category == NONE || reply->original_damage_category == damage_category))
			{
				short unit_speech_priority = communication_speech_priorities[reply->communication_priority];

				if (ai_debug.communication_focus_enable && BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, reply->vocalization_type))
				{
					skip_print = FALSE;
				}

				if (!sound_scripted_dialog_is_playing() || TEST_FLAG(reply->flags, _reply_usage_override_scripted_bit))
				{
					if (reply->player_chance > 0.0f)
					{
						real random = real_random();

						if (
#ifdef DEBUG
							(game_connection() == 0 && ai_debug.communication_random_disabled) ||
#endif
							random < reply->player_chance)
						{
							switch (reply->protagonist_type)
							{
							case _comm_protagonist_enemy:
							{
								struct unit_datum *unit = unit_get(unit_index);

								reply_actor_index = ai_communication_find_global_actor_to_talk(
									unit->object.owner_team_index,
									_find_actor_mode_enemy,
									unit_index,
									NONE,
									FIND_ACTOR_REPLY_DISTANCE,
									NONE,
									reply->communication_priority,
									unit_speech_priority,
									reply->vocalization_type,
									reply->animation_type,
									0);
								break;
							}

							case _comm_protagonist_target:
							{
								struct unit_datum *target_unit = unit_try_and_get(target_unit_index);

								if (target_unit)
								{
									reply_actor_index = target_unit->unit.actor_index;
								}
								break;
							}

							case _comm_protagonist_friend:
							{
								struct unit_datum *unit = unit_get(unit_index);

								reply_actor_index = ai_communication_find_global_actor_to_talk(
									unit->object.owner_team_index,
									_find_actor_mode_friend,
									unit_index,
									NONE,
									FIND_ACTOR_REPLY_DISTANCE,
									NONE,
									reply->communication_priority,
									unit_speech_priority,
									reply->vocalization_type,
									reply->animation_type,
									0);
								break;
							}
							}

							if (reply_actor_index == NONE)
							{
#ifdef DEBUG
								if (ai_debug.print_communication)
								{
									csstrcat(printbuffer, csprintf(
										temporary,
										"[%s nobody] ",
										dialogue_get_vocalization_name(reply->vocalization_type, TRUE)));
								}
#endif
							}
							else
							{
								short communication_team = actor_communication_team(reply_actor_index);

								if (communication_team != NONE)
								{
									struct dialogue_event_status *status = &global_reply_events[reply_index * NUMBER_OF_AI_COMMUNICATION_TEAMS + communication_team];
									long current_time = game_time_get();

									if (status->last_time_spoken != NONE)
									{
										long ticks_since_spoken = current_time - status->last_time_spoken;

										reply_rating = (real)ticks_since_spoken / communication_repeat_selection_time;
										reply_rating = PIN(reply_rating, 0.0f, 1.0f);
									}

									if (
#ifdef DEBUG
										(game_connection() != 0 || !ai_debug.communication_timeout_disabled) &&
#endif
										status->disable_until_time != NONE)
									{
										long disable_ticks = status->disable_until_time - current_time;

										if (disable_ticks > 0)
										{
#ifdef DEBUG
											if (ai_debug.print_communication)
											{
												csstrcat(printbuffer, csprintf(
													temporary,
													"[%s %s-d-dis/%d] ",
													dialogue_get_vocalization_name(reply->vocalization_type, TRUE),
													global_communication_team_names[communication_team][1],
													disable_ticks));
											}
#endif

											reply_actor_index = NONE;
											continue;
										}
									}
								}

#ifdef DEBUG
								if (ai_debug.print_communication)
								{
									csstrcat(printbuffer, csprintf(
										temporary,
										"[%s found-actor] ",
										dialogue_get_vocalization_name(reply->vocalization_type, TRUE)));
								}
#endif
							}
						}
#ifdef DEBUG
						else if (ai_debug.print_communication)
						{
							csstrcat(printbuffer, csprintf(
								temporary,
								"[%s rand%.2f>%.2f] ",
								dialogue_get_vocalization_name(reply->vocalization_type, TRUE),
								random,
								reply->player_chance));
						}
#endif
					}
#ifdef DEBUG
					else if (ai_debug.print_communication)
					{
						csstrcat(printbuffer, csprintf(
							temporary,
							"[%s 0-player-chance] ",
							dialogue_get_vocalization_name(reply->vocalization_type, TRUE)));
					}
#endif
				}
#ifdef DEBUG
				else if (ai_debug.print_communication)
				{
					csstrcat(printbuffer, "[scripted-override] ");
				}
#endif

				if (reply_actor_index != NONE)
				{
					break;
				}
			}
		}

#ifdef DEBUG
		if (ai_debug.print_communication && !skip_print)
		{
			error(_error_silent, printbuffer);
		}
#endif
	}

	if (reply_rating_reference)
	{
		*reply_rating_reference = reply_rating;
	}

	return reply_actor_index;
}

void ai_communication_finished(long unit_index, short priority, short vocalization_type, boolean reply_to_player, long preselected_reply_actor_index, struct ai_information_packet *ai_information)
{
	if (ai_globals->dialogue_triggers_enabled && vocalization_type != NONE)
	{
		char printbuffer[1024];
		struct reply_usage const *reply;
		short reply_index;
		boolean skip_print = FALSE;
		boolean any_match = FALSE;

#ifdef DEBUG
		if (ai_debug.print_communication)
		{
			sprintf(printbuffer, "REPLY %s: ", dialogue_get_vocalization_name(vocalization_type, FALSE));
		}
#endif

		if (ai_debug.communication_focus_enable)
		{
			skip_print = !BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, vocalization_type);
		}

		for (reply = global_reply_table, reply_index = 0; reply->original_vocalization_type != NONE; reply++, reply_index++)
		{
			if (reply->original_vocalization_type == vocalization_type)
			{
				struct unit_datum *unit = unit_get(unit_index);
				struct actor_datum *actor = (unit->unit.actor_index == NONE) ? NULL : actor_get(unit->unit.actor_index);
				long protagonist_unit_index = NONE;
				short unit_speech_priority = communication_speech_priorities[reply->communication_priority];

				any_match = TRUE;

#ifdef DEBUG
				if (ai_debug.print_communication)
				{
					csstrcat(printbuffer, csprintf(
						temporary,
						"%s:",
						dialogue_get_vocalization_name(reply->vocalization_type, FALSE)));
				}
#endif

				if (ai_debug.communication_focus_enable && BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, reply->vocalization_type))
				{
					skip_print = FALSE;
				}

				if (reply->original_damage_category == NONE || reply->original_damage_category == ai_information->damage_category)
				{
					if (!sound_scripted_dialog_is_playing() || TEST_FLAG(reply->flags, _reply_usage_override_scripted_bit))
					{
						if (preselected_reply_actor_index != NONE)
						{
							protagonist_unit_index = actor_get(preselected_reply_actor_index)->meta.unit_index;
						}
						else
						{
							match_assert(THIS_FILE, 2533, !reply_to_player);

							switch (reply->protagonist_type)
							{
							case _comm_protagonist_target:
								if (unit_try_and_get(ai_information->target_unit_index))
								{
									protagonist_unit_index = ai_information->target_unit_index;
								}
								break;

							case _comm_protagonist_friend:
							{
								long reply_actor_index;

								if (actor && actor->meta.encounter_index != NONE)
								{
									reply_actor_index = ai_communication_find_specific_actor_to_talk(
										DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index),
										unit_index,
										NONE,
										FIND_ACTOR_REPLY_DISTANCE,
										NONE,
										reply->communication_priority,
										unit_speech_priority,
										reply->vocalization_type,
										reply->animation_type,
										0);
								}
								else
								{
									reply_actor_index = ai_communication_find_global_actor_to_talk(
										unit->object.owner_team_index,
										_find_actor_mode_friend,
										unit_index,
										NONE,
										FIND_ACTOR_REPLY_DISTANCE,
										NONE,
										reply->communication_priority,
										unit_speech_priority,
										reply->vocalization_type,
										reply->animation_type,
										0);
								}

								if (reply_actor_index != NONE)
								{
									protagonist_unit_index = actor_get(reply_actor_index)->meta.unit_index;
								}
								break;
							}

							case _comm_protagonist_enemy:
							{
								long reply_actor_index = ai_communication_find_global_actor_to_talk(
									unit->object.owner_team_index,
									_find_actor_mode_enemy,
									unit_index,
									NONE,
									FIND_ACTOR_REPLY_DISTANCE,
									NONE,
									reply->communication_priority,
									unit_speech_priority,
									reply->vocalization_type,
									reply->animation_type,
									0);

								if (reply_actor_index != NONE)
								{
									protagonist_unit_index = actor_get(reply_actor_index)->meta.unit_index;
								}
								break;
							}
							}
						}

						if (protagonist_unit_index != NONE)
						{
							struct unit_datum *protagonist_unit = unit_get(protagonist_unit_index);

							if (protagonist_unit->unit.player_index == NONE)
							{
								boolean chance_succeeded = reply_to_player;

								if (!chance_succeeded)
								{
									if (reply->chance > 0.0f)
									{
										real random = real_random();

										if (
#ifdef DEBUG
											(game_connection() == 0 && ai_debug.communication_random_disabled) ||
#endif
											random < reply->chance)
										{
											chance_succeeded = TRUE;
										}
#ifdef DEBUG
										else if (ai_debug.print_communication)
										{
											csstrcat(printbuffer, csprintf(
												temporary,
												"rand %.2f>%.2f ",
												random,
												reply->chance));
										}
#endif
									}
#ifdef DEBUG
									else if (ai_debug.print_communication)
									{
										csstrcat(printbuffer, "0-chance ");
									}
#endif
								}

								if (chance_succeeded)
								{
									if (!reply->reply_filter || reply->reply_filter(unit_index, ai_information, protagonist_unit->unit.actor_index))
									{
										short protagonist_vocalization_type = reply->vocalization_type;
										long sound_definition_index = NONE;
										real weight = 1.0f;
										short delay_ticks = (short)(reply->delay_time * TICKS_PER_SECOND);
										char debugstring[512];
										short play_type = ai_communication_consider_speech(
											protagonist_unit_index,
											reply->communication_priority,
											unit_speech_priority,
											delay_ticks,
											FALSE,
											FALSE,
											&protagonist_vocalization_type,
											&weight,
											&sound_definition_index,
											debugstring);

										if (play_type > _unit_play_speech_none)
										{
											struct unit_speech_item speech;

											speech.priority = unit_speech_priority;
											speech.vocalization_type = protagonist_vocalization_type;
											speech.sound_definition_index = sound_definition_index;
											speech.delay_time = delay_ticks;
											speech.ai_notification_delay = (short)(communication_notification_delays[reply->communication_priority] * TICKS_PER_SECOND);
											speech.pause_time = 24;
											speech.ai.target_unit_index = unit_index;
											speech.ai.communication_type = NONE;
											speech.ai.dialogue_type_index = NONE;
											speech.ai.damage_category = NONE;
											speech.ai.updated_dialogue_timers = TRUE;
											speech.ai.look_priority = 0;
											speech.ai.look_type = 0;
											speech.ai.information_type = _ai_information_none;
											csmemset(speech.ai.information_data, 0, sizeof(speech.ai.information_data));
											unit_speak(protagonist_unit_index, play_type, &speech);
											ai_communication_update_speech_timers(
												protagonist_unit_index,
												unit_speech_priority,
												protagonist_vocalization_type,
												NONE,
												reply_index);
											ai_communication_look_secondary_at_unit(
												protagonist_unit->unit.actor_index,
												_secondary_look_communicating_prop,
												communication_protagonist_default_look_priorities[reply->communication_priority],
												unit_index,
												NONE);

#ifdef DEBUG
											if (ai_debug.print_communication)
											{
												csstrcat(printbuffer, strupr(csprintf(
													temporary,
													">>%s<<",
													dialogue_get_vocalization_name(speech.vocalization_type, TRUE))));
											}
#endif
											break;
										}

#ifdef DEBUG
										if (ai_debug.print_communication)
										{
											csstrcat(printbuffer, csprintf(
												temporary,
												"u-%s-%s ",
												(weight > 0.0f) ? "dis" : "n/a",
												debugstring));
										}
#endif
									}
#ifdef DEBUG
									else if (ai_debug.print_communication)
									{
										csstrcat(printbuffer, "filter ");
									}
#endif
								}
#ifdef DEBUG
								else if (ai_debug.print_communication)
								{
									csstrcat(printbuffer, "rand-failed ");
								}
#endif
							}
#ifdef DEBUG
							else if (ai_debug.print_communication)
							{
								csstrcat(printbuffer, "playercant ");
							}
#endif
						}
#ifdef DEBUG
						else if (ai_debug.print_communication)
						{
							csstrcat(printbuffer, "nobody ");
						}
#endif
					}
#ifdef DEBUG
					else if (ai_debug.print_communication)
					{
						csstrcat(printbuffer, "override-scripted ");
					}
#endif
				}
#ifdef DEBUG
				else if (ai_debug.print_communication)
				{
					csstrcat(printbuffer, "wrong-dmg ");
				}
#endif
			}
		}

#ifdef DEBUG
		if (any_match && ai_debug.print_communication && !skip_print)
		{
			error(_error_silent, printbuffer);
		}
#endif
	}
}


void ai_communication_event(short communication_type, long subject_unit_index, long cause_unit_index, short hostility, short damage_type, short information_type, union ai_information_data *information_data)
{
	struct communication_possibility possibilities[MAXIMUM_COMMUNICATION_POSSIBILITIES];
	struct dialogue_usage const *dialogue;
	short dialogue_index;
	char printbuffer[1024];
	char silent_printbuffer[1024];
	long current_time = game_time_get();
	short num_possibilities = 0;
	real total_possibility_weight = 0.0f;
	boolean forced_possibilities = FALSE;
	short time_since_shout[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	short time_since_talk[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	short time_since_chatter[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	real seconds_since_shout[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	real seconds_since_talk[NUMBER_OF_AI_COMMUNICATION_TEAMS];
	real seconds_since_chatter[NUMBER_OF_AI_COMMUNICATION_TEAMS];
#ifdef DEBUG
	short speech_disabled_reason[NUMBER_OF_AI_COMMUNICATION_TEAMS][NUMBER_OF_AI_COMMUNICATION_PRIORITIES][NUMBER_OF_COMMUNICATION_RATINGS];
#endif
	boolean enemy_status_enabled[NUMBER_OF_COMMUNICATION_ENEMY_STATUS_TYPES];
	boolean hostility_enabled[NUMBER_OF_AI_COMMUNICATION_HOSTILITIES];
	boolean subject_comm_groups_enabled[NUMBER_OF_COMMUNICATION_GROUP_TYPES];
	boolean cause_comm_groups_enabled[NUMBER_OF_COMMUNICATION_GROUP_TYPES];
	boolean speech_disabled[NUMBER_OF_AI_COMMUNICATION_TEAMS][NUMBER_OF_AI_COMMUNICATION_PRIORITIES][NUMBER_OF_COMMUNICATION_RATINGS];
	short speech_enable_after_ticks[NUMBER_OF_AI_COMMUNICATION_TEAMS][NUMBER_OF_AI_COMMUNICATION_PRIORITIES][NUMBER_OF_COMMUNICATION_RATINGS];
	long subject_encounter_index = NONE;
	struct encounter_datum *subject_encounter = NULL;
	long subject_actor_index = NONE;
	struct unit_datum *subject_unit = NULL;
	struct actor_datum *subject_actor = NULL;
	long cause_actor_index = NONE;
	struct unit_datum *cause_unit = NULL;
	struct actor_datum *cause_actor = NULL;
	long friend_actor_index = NONE;
	long enemy_actor_index = NONE;
	short subject_team_index = NONE;
	short cause_team_index = NONE;
	short subject_race = _race_none;
	short cause_race = _race_none;
	boolean must_find_friend = TRUE;
	boolean must_find_enemy = TRUE;
	boolean skip_print;
	boolean by_player = FALSE;
	boolean any_filtered_dialogue = FALSE;
	boolean any_relevant_dialogue = FALSE;
	short group_index;
	short team_index;

	match_assert(THIS_FILE, 846, (communication_type >= 0) && (communication_type < NUMBER_OF_AI_COMMUNICATION_TYPES));

	if (hostility == NONE)
	{
		hostility = _comm_hostility_none;
	}

	if (damage_type == NONE)
	{
		damage_type = _damage_category_none;
	}

	for (group_index = 0; group_index < NUMBER_OF_COMMUNICATION_GROUP_TYPES; group_index++)
	{
		subject_comm_groups_enabled[group_index] = FALSE;
		cause_comm_groups_enabled[group_index] = FALSE;
	}

	if (subject_unit_index != NONE)
	{
		subject_unit = unit_get(subject_unit_index);
		subject_actor_index = subject_unit->unit.actor_index;
		subject_team_index = subject_unit->object.owner_team_index;
		subject_race = ai_get_race_from_team_index(subject_team_index);

		if (subject_actor_index != NONE)
		{
			subject_actor = actor_get(subject_actor_index);
			subject_encounter_index = subject_actor->meta.encounter_index;
			subject_race = actor_type_get_race(subject_actor->meta.type);

			if (subject_actor->situation.close_friends > 0)
			{
				subject_comm_groups_enabled[_comm_group_tactical] = TRUE;
				subject_comm_groups_enabled[_comm_group_extended] = TRUE;
			}
			else if (subject_actor->situation.area_friends > 0)
			{
				subject_comm_groups_enabled[_comm_group_tactical] = FALSE;
				subject_comm_groups_enabled[_comm_group_extended] = TRUE;
			}

			if (subject_encounter_index != NONE)
			{
				subject_encounter = encounter_get(subject_encounter_index);
			}
		}
		else if (subject_unit->unit.player_index != NONE)
		{
			subject_race = _race_player;
		}
	}

	if (cause_unit_index != NONE)
	{
		cause_unit = unit_get(cause_unit_index);
		cause_actor_index = cause_unit->unit.actor_index;
		cause_team_index = cause_unit->object.owner_team_index;
		cause_race = ai_get_race_from_team_index(cause_team_index);

		if (cause_actor_index != NONE)
		{
			cause_actor = actor_get(cause_actor_index);
			cause_race = actor_type_get_race(cause_actor->meta.type);

			if (cause_actor->situation.close_friends > 0)
			{
				cause_comm_groups_enabled[_comm_group_extended] = TRUE;
				cause_comm_groups_enabled[_comm_group_tactical] = TRUE;
			}
			else if (cause_actor->situation.area_friends > 0)
			{
				cause_comm_groups_enabled[_comm_group_extended] = TRUE;
				cause_comm_groups_enabled[_comm_group_tactical] = FALSE;
			}
		}
		else if (cause_unit->unit.player_index != NONE)
		{
			cause_race = _race_player;
		}
	}

	if (subject_unit && cause_unit && subject_team_index != cause_team_index && game_team_is_ally(subject_team_index, cause_team_index))
	{
		boolean betrayal_incident = FALSE;
		boolean observed = FALSE;

		if (communication_type == _ai_communication_death)
		{
			if (hostility == _comm_hostility_enemy)
			{
				betrayal_incident = TRUE;
				observed = TRUE;
			}
			else
			{
				if (subject_encounter)
				{
					betrayal_incident = subject_encounter->enemy_traitor || subject_encounter->enemy_visible_timer == NONE || subject_encounter->enemy_visible_timer >= 9 * TICKS_PER_SECOND;
				}

				friend_actor_index = ai_communication_find_global_actor_to_talk(
					subject_team_index,
					_find_actor_mode_same_team,
					subject_unit_index,
					cause_unit_index,
					FIND_ACTOR_WITNESS_DISTANCE,
					communication_type,
					_ai_communication_priority_yell,
					NONE,
					NONE,
					NONE,
					0);

				if (friend_actor_index != NONE)
				{
					must_find_friend = FALSE;
					observed = TRUE;
				}

				switch (damage_type)
				{
				case _damage_category_grenade:
				case _damage_category_highexplosive:
				case _damage_category_vehicle:
					if (!betrayal_incident)
					{
						observed = FALSE;
					}
					break;
				}

				if (damage_type == _damage_category_grenade)
				{
					betrayal_incident = FALSE;
				}
			}

			if (betrayal_incident)
			{
				hostility = _comm_hostility_traitor;
			}

#ifdef DEBUG
			if (ai_debug.print_allegiance)
			{
				console_printf(FALSE, "incident between teams %s and %s: %s, %s",
					global_game_team_names[subject_team_index],
					global_game_team_names[cause_team_index],
					betrayal_incident ? "betrayal" : "accident",
					observed ? "observed" : "unobserved");
			}
#endif

			if (observed)
			{
				boolean notify_immediately = FALSE;
				boolean broken = game_allegiance_incident(
					cause_team_index,
					subject_team_index,
					betrayal_incident ? _allegiance_incident_betrayal : _allegiance_incident_accident,
					&notify_immediately);

				if (notify_immediately)
				{
					ai_handle_allegiance_broken_notification(cause_team_index, subject_team_index, broken);
				}

#ifdef DEBUG
				if (ai_debug.print_allegiance && !broken)
				{
					short threshold;
					short incidents = game_allegiance_get_incidents(cause_team_index, subject_team_index, &threshold);

					console_printf(FALSE, "allegiance %s, %d incidents (threshold %d)",
						broken ? "broken" : "still holds",
						incidents,
						(threshold == NONE) ? 999 : threshold);
				}
#endif
			}
		}

		if (game_team_is_enemy(subject_team_index, cause_team_index))
		{
			hostility = _comm_hostility_traitor;
		}
	}

#ifdef DEBUG
	if (ai_debug.print_communication)
	{
		char hostility_chars[NUMBER_OF_AI_COMMUNICATION_HOSTILITIES] = { 'n', 's', 'f', 'e', 't' };

		sprintf(printbuffer, "%s-%c ", global_communication_type_names[communication_type], hostility_chars[hostility]);
		strupr(printbuffer);
		csstrcpy(silent_printbuffer, "");
	}
#endif

	if (!subject_actor)
	{
		short status_index;

		for (status_index = 0; status_index < NUMBER_OF_COMMUNICATION_ENEMY_STATUS_TYPES; status_index++)
		{
			enemy_status_enabled[status_index] = TRUE;
		}
	}
	else if (!subject_encounter)
	{
		enemy_status_enabled[_comm_enemy_never] = !subject_actor->target.any_target_ever;
		enemy_status_enabled[_comm_enemy_dead] = !subject_actor->target.target_really_alive && subject_actor->target.since_any_target_visible_timer != NONE;
		enemy_status_enabled[_comm_enemy_lost] = subject_actor->target.target_prop_index == NONE || subject_actor->target.since_any_target_visible_timer == NONE || subject_actor->target.since_any_target_visible_timer >= 6 * TICKS_PER_SECOND;
		enemy_status_enabled[_comm_enemy_not_visible] = subject_actor->state.combat_status < _actor_combat_status_definite &&
			(subject_actor->target.since_any_target_visible_timer == NONE || subject_actor->target.since_any_target_visible_timer >= (5 * TICKS_PER_SECOND) / 2) &&
			(subject_actor->target.target_really_alive || subject_actor->state.combat_status > 0);
		enemy_status_enabled[_comm_enemy_not_dangerous] = subject_actor->state.combat_status < 6;
		enemy_status_enabled[_comm_enemy_visible] = subject_actor->target.target_type >= 10 && subject_actor->target.target_really_alive;
	}
	else
	{
		enemy_status_enabled[_comm_enemy_never] = !subject_actor->target.any_target_ever;
		enemy_status_enabled[_comm_enemy_dead] = subject_encounter->enemy_visible_timer != NONE && !subject_encounter->enemy_alive;
		enemy_status_enabled[_comm_enemy_lost] = (subject_encounter->enemy_visible_timer == NONE || subject_encounter->enemy_visible_timer >= 6 * TICKS_PER_SECOND) && subject_encounter->enemy_alive;
		enemy_status_enabled[_comm_enemy_not_visible] = subject_actor->state.combat_status < _actor_combat_status_definite &&
			(subject_encounter->enemy_visible_timer == NONE || subject_encounter->enemy_visible_timer >= (5 * TICKS_PER_SECOND) / 2) &&
			(subject_encounter->enemy_alive || subject_actor->state.combat_status > 0);
		enemy_status_enabled[_comm_enemy_not_dangerous] = subject_actor->state.combat_status < 6 &&
			(subject_encounter->enemy_visible_timer == NONE || subject_encounter->enemy_visible_timer >= (5 * TICKS_PER_SECOND) / 2);
		enemy_status_enabled[_comm_enemy_visible] = subject_encounter->enemy_visible && subject_encounter->enemy_alive;
	}

	csmemset(hostility_enabled, 0, sizeof(hostility_enabled));

	if (hostility != NONE)
	{
		hostility_enabled[hostility] = TRUE;

		if (hostility == _comm_hostility_traitor)
		{
			hostility_enabled[_comm_hostility_enemy] = TRUE;
		}
	}

#ifdef DEBUG
	csmemset(speech_disabled_reason, NONE, sizeof(speech_disabled_reason));
#endif
	csmemset(speech_disabled, 0, sizeof(speech_disabled));
	csmemset(speech_enable_after_ticks, 0, sizeof(speech_enable_after_ticks));

	for (team_index = 0; team_index < NUMBER_OF_AI_COMMUNICATION_TEAMS; team_index++)
	{
		short priority;

		time_since_shout[team_index] = (short)MAX(0, current_time - ai_globals->last_shout_time[team_index]);
		time_since_talk[team_index] = (short)MAX(0, current_time - ai_globals->last_talk_time[team_index]);
		time_since_chatter[team_index] = (short)MAX(0, current_time - ai_globals->last_chatter_time[team_index]);
		seconds_since_shout[team_index] = time_since_shout[team_index] * SECONDS_PER_TICK;
		seconds_since_talk[team_index] = time_since_talk[team_index] * SECONDS_PER_TICK;
		seconds_since_chatter[team_index] = time_since_chatter[team_index] * SECONDS_PER_TICK;
		speech_disabled[team_index][_ai_communication_priority_none][_communication_rating_normal] = TRUE;
		speech_disabled[team_index][_ai_communication_priority_none][_communication_rating_low] = TRUE;

		for (priority = _ai_communication_priority_filler; priority <= _ai_communication_priority_shout; priority++)
		{
			short rating;

			for (rating = 0; rating < NUMBER_OF_COMMUNICATION_RATINGS; rating++)
			{
				boolean disabled = FALSE;
				short enable_after = 0;
#ifdef DEBUG
				short disabled_reason = NONE;
#endif

				if (communication_timer_tolerances[priority][rating][_communication_timer_chatter] > 0.0f)
				{
					short chatter_ticks = (short)(communication_timer_tolerances[priority][rating][_communication_timer_chatter] * TICKS_PER_SECOND - time_since_chatter[team_index]);

					if (chatter_ticks > 0)
					{
						disabled = TRUE;
#ifdef DEBUG
						disabled_reason = _speech_disabled_by_chatter;
#endif
						enable_after = MAX(enable_after, chatter_ticks);
					}
				}

				if (communication_timer_tolerances[priority][rating][_communication_timer_talk] > 0.0f)
				{
					short talk_ticks = (short)(communication_timer_tolerances[priority][rating][_communication_timer_talk] * TICKS_PER_SECOND - time_since_talk[team_index]);

					if (talk_ticks > 0)
					{
						disabled = TRUE;
#ifdef DEBUG
						disabled_reason = _speech_disabled_by_talk;
#endif
						enable_after = MAX(enable_after, talk_ticks);
					}
				}

				if (communication_timer_tolerances[priority][rating][_communication_timer_shout] > 0.0f)
				{
					short shout_ticks = (short)(communication_timer_tolerances[priority][rating][_communication_timer_shout] * TICKS_PER_SECOND - time_since_shout[team_index]);

					if (shout_ticks > 0)
					{
						disabled = TRUE;
#ifdef DEBUG
						disabled_reason = _speech_disabled_by_shout;
#endif
						enable_after = MAX(enable_after, shout_ticks);
					}
				}

				if (disabled &&
					communication_timer_tolerances[priority][rating][_communication_timer_overlap] > 0.0f &&
					speech_enable_after_ticks[team_index][priority][rating] < communication_timer_tolerances[priority][rating][_communication_timer_overlap] * TICKS_PER_SECOND)
				{
					disabled = FALSE;
				}

#ifdef DEBUG
				speech_disabled_reason[team_index][priority][rating] = disabled_reason;
#endif
				speech_enable_after_ticks[team_index][priority][rating] = enable_after;
				speech_disabled[team_index][priority][rating] = disabled;
			}
		}
	}

	if (!ai_globals->dialogue_triggers_enabled)
	{
#ifdef DEBUG
		if (ai_debug.print_communication)
		{
			csstrcat(printbuffer, "DISABLED");
			error(_error_silent, printbuffer);
		}
#endif

		return;
	}

	dialogue_index = global_communication_table_indices[communication_type];

#ifdef DEBUG
	if (!game_connection() && BIT_VECTOR_TEST_FLAG(ai_debug.communication_suppress_flags, communication_type))
	{
		dialogue_index = NONE;
		skip_print = TRUE;
	}
	else
	{
		skip_print = BIT_VECTOR_TEST_FLAG(ai_debug.communication_ignore_flags, communication_type) != 0;
	}

	if (ai_debug.communication_focus_enable)
	{
		skip_print = TRUE;
	}
#endif

	if (dialogue_index != NONE)
	{
		match_assert(THIS_FILE, 1219, (dialogue_index >= 0) && (dialogue_index < global_dialogue_event_count));

		for (dialogue = &global_dialogue_table[dialogue_index]; dialogue->communication_type == communication_type; dialogue++, dialogue_index++)
		{
			short communication_priority = dialogue->communication_priority;

#ifdef DEBUG
			if (ai_debug.communication_focus_enable && BIT_VECTOR_TEST_FLAG(ai_debug.vocalization_focus_flags, dialogue->vocalization_type))
			{
				skip_print = FALSE;
			}
#endif

			if (dialogue->required_hostility != NONE && !hostility_enabled[dialogue->required_hostility])
			{
#ifdef DEBUG
				if (ai_debug.print_communication)
				{
					char const *hostility_names[] = { "none", "self", "friend", "enemy", "traitor" };

					csstrcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d host-%s] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
						dialogue_index,
						hostility_names[dialogue->required_hostility]));
				}
#endif

				any_filtered_dialogue = TRUE;
				continue;
			}

			if (sound_scripted_dialog_is_playing() && dialogue->communication_priority < _ai_communication_priority_yell && !TEST_FLAG(dialogue->flags, _dialogue_usage_override_scripted_bit))
			{
#ifdef DEBUG
				if (ai_debug.print_communication)
				{
					csstrcat(silent_printbuffer, "[scripted-override] ");
				}
#endif

				any_filtered_dialogue = TRUE;
				continue;
			}

			if (dialogue->required_enemy_status != NONE && !enemy_status_enabled[dialogue->required_enemy_status])
			{
#ifdef DEBUG
				if (ai_debug.print_communication)
				{
					char const *status_names[] = { "never", "dead", "lost", "notvis", "nodanger", "vis" };

					csstrcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d status-%s] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
						dialogue_index,
						status_names[dialogue->required_enemy_status]));
				}
#endif

				any_filtered_dialogue = TRUE;
				continue;
			}

			if (dialogue->required_subject_race != NONE && (subject_unit_index == NONE || !(dialogue->required_subject_race & subject_race)))
			{
#ifdef DEBUG
				if (ai_debug.print_communication)
				{
					csstrcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d nosubrace] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
						dialogue_index));
				}
#endif

				any_filtered_dialogue = TRUE;
				continue;
			}

			if (dialogue->required_cause_race != NONE && (cause_unit_index == NONE || !(dialogue->required_cause_race & cause_race)))
			{
#ifdef DEBUG
				if (ai_debug.print_communication)
				{
					csstrcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d nocausrace] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
						dialogue_index));
				}
#endif

				any_filtered_dialogue = TRUE;
				continue;
			}

			if (dialogue->required_damage != NONE && dialogue->required_damage != damage_type)
			{
#ifdef DEBUG
				if (ai_debug.print_communication)
				{
					csstrcat(silent_printbuffer, csprintf(
						temporary,
						"[%s/%d nodmg] ",
						dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
						dialogue_index));
				}
#endif

				any_filtered_dialogue = TRUE;
				continue;
			}

			{
				short unit_speech_priority = communication_speech_priorities[communication_priority];
				long protagonist_actor_index = NONE;
				long protagonist_unit_index = NONE;
				struct actor_datum *protagonist_actor = NULL;
				long target_unit_index = NONE;
				short recipient_look_type = _ai_information_look_none;
				union ai_information_look_data recipient_look_data;
				short protagonist_look_priority;
				short recipient_look_priority = _secondary_look_priority_none;
				boolean *group_restrictions = NULL;
				boolean low_rating;
				boolean spoken_by_player = FALSE;
				long preselected_reply_actor_index = NONE;
				short play_delay;
				short notification_delay;
				short enable_after_delay = 0;
				real player_rating;
				real recently_selected_rating = 1.0f;
				real reply_rating = 1.0f;
#ifdef DEBUG
				char classificationbuf[256];
#endif

#ifdef DEBUG
				csstrcpy(classificationbuf, "<err>");
#endif

				switch (dialogue->protagonist_type)
				{
				case _comm_protagonist_subject:
					group_restrictions = subject_comm_groups_enabled;
					protagonist_unit_index = subject_unit_index;
					protagonist_actor_index = subject_actor_index;
					protagonist_actor = subject_actor;
					target_unit_index = cause_unit_index;
					break;

				case _comm_protagonist_cause:
					group_restrictions = cause_comm_groups_enabled;
					protagonist_unit_index = cause_unit_index;
					protagonist_actor_index = cause_actor_index;
					protagonist_actor = cause_actor;
					target_unit_index = subject_unit_index;
					break;

				case _comm_protagonist_friend:
					target_unit_index = cause_unit_index;

					if (must_find_friend)
					{
						short flags = 0;

						SET_FLAG(flags, _find_actor_allow_lookup_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_lookup_bit));
						SET_FLAG(flags, _find_actor_near_to_players_bit, TRUE);
						SET_FLAG(flags, _find_actor_same_vehicle_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_same_vehicle_bit));
						SET_FLAG(flags, _find_actor_allow_subject_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_allow_subject_bit));
						SET_FLAG(flags, _find_actor_allow_cause_bit, TRUE);

						if (subject_encounter_index != NONE)
						{
							friend_actor_index = ai_communication_find_specific_actor_to_talk(
								DATUM_INDEX_TO_ABSOLUTE_INDEX(subject_encounter_index),
								subject_unit_index,
								cause_unit_index,
								FIND_ACTOR_FRIEND_DISTANCE,
								communication_type,
								communication_priority,
								unit_speech_priority,
								dialogue->vocalization_type,
								dialogue->animation_type,
								flags);
						}
						else
						{
							friend_actor_index = ai_communication_find_global_actor_to_talk(
								subject_team_index,
								_find_actor_mode_friend,
								subject_unit_index,
								cause_unit_index,
								FIND_ACTOR_FRIEND_DISTANCE,
								communication_type,
								communication_priority,
								unit_speech_priority,
								dialogue->vocalization_type,
								dialogue->animation_type,
								flags);
						}

						must_find_friend = FALSE;
					}

					protagonist_actor_index = friend_actor_index;

					if (protagonist_actor_index != NONE)
					{
						protagonist_actor = actor_get(protagonist_actor_index);
						protagonist_unit_index = protagonist_actor->meta.unit_index;
					}
					break;

				case _comm_protagonist_enemy:
					target_unit_index = cause_unit_index;

					if (must_find_enemy)
					{
						short flags = 0;

						SET_FLAG(flags, _find_actor_allow_lookup_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_lookup_bit));
						SET_FLAG(flags, _find_actor_near_to_players_bit, TRUE);
						SET_FLAG(flags, _find_actor_same_vehicle_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_same_vehicle_bit));
						SET_FLAG(flags, _find_actor_allow_subject_bit, TEST_FLAG(dialogue->flags, _dialogue_usage_allow_subject_bit));
						enemy_actor_index = ai_communication_find_global_actor_to_talk(
							subject_team_index,
							_find_actor_mode_enemy,
							subject_unit_index,
							cause_unit_index,
							FIND_ACTOR_ENEMY_DISTANCE,
							communication_type,
							communication_priority,
							unit_speech_priority,
							dialogue->vocalization_type,
							dialogue->animation_type,
							flags);
						must_find_enemy = FALSE;
					}

					protagonist_actor_index = enemy_actor_index;

					if (protagonist_actor_index != NONE)
					{
						protagonist_actor = actor_get(protagonist_actor_index);
						protagonist_unit_index = protagonist_actor->meta.unit_index;
					}
					break;

				default:
					match_halt(THIS_FILE, 1428);
				}

				{
					boolean no_unit = FALSE;

					if (protagonist_unit_index == NONE)
					{
						no_unit = TRUE;
					}
					else
					{
						struct unit_datum *protagonist_unit = unit_get(protagonist_unit_index);

						if (TEST_FLAG(protagonist_unit->object.damage_flags, _object_dead_bit))
						{
							no_unit = TRUE;
						}
						else if (protagonist_unit->object.type == _object_type_vehicle)
						{
							no_unit = TRUE;
						}
						else if (protagonist_unit->unit.player_index != NONE && protagonist_unit->unit.actor_index == NONE)
						{
							if (TEST_FLAG(dialogue->flags, _dialogue_usage_player_bit))
							{
								spoken_by_player = TRUE;
								by_player = TRUE;
							}
							else
							{
								no_unit = TRUE;
							}
						}
					}

					if (protagonist_actor && (protagonist_actor->state.mode == _actor_mode_braindead ||
						(protagonist_actor->state.action == _actor_action_obey && !protagonist_actor->state.action_data.obey.allow_communication)))
					{
						no_unit = TRUE;
					}

					if (no_unit)
					{
#ifdef DEBUG
						if (ai_debug.print_communication)
						{
							char protagonist_code = (dialogue->protagonist_type == _comm_protagonist_subject) ? 's' :
								(dialogue->protagonist_type == _comm_protagonist_cause) ? 'c' :
								(dialogue->protagonist_type == _comm_protagonist_friend) ? 'f' :
								(dialogue->protagonist_type == _comm_protagonist_enemy) ? 'e' : '?';

							csstrcat(printbuffer, csprintf(
								temporary,
								"[%s/%d nounit-%c] ",
								dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
								dialogue_index,
								protagonist_code));
						}
#endif

						any_relevant_dialogue = TRUE;
						continue;
					}
				}

				if (spoken_by_player)
				{
					preselected_reply_actor_index = ai_communication_find_actor_to_reply_to_player(
						protagonist_unit_index,
						target_unit_index,
						dialogue->vocalization_type,
						damage_type,
						&reply_rating);

					if (protagonist_unit_index == subject_unit_index)
					{
						must_find_friend = FALSE;
						friend_actor_index = preselected_reply_actor_index;
					}

					if (preselected_reply_actor_index == NONE)
					{
#ifdef DEBUG
						if (ai_debug.print_communication)
						{
							csstrcat(printbuffer, csprintf(
								temporary,
								"[%s/%d noplyreply] ",
								dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
								dialogue_index));
						}
#endif

						any_relevant_dialogue = TRUE;
						continue;
					}
				}

				if (dialogue->required_group != NONE && group_restrictions && !group_restrictions[dialogue->required_group])
				{
#ifdef DEBUG
					if (ai_debug.print_communication)
					{
						char group_code = (dialogue->required_group == _comm_group_extended) ? 'e' :
							(dialogue->required_group == _comm_group_tactical) ? 't' : '?';

						csstrcat(printbuffer, csprintf(
							temporary,
							"[%s/%d nogrp-%c] ",
							dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
							dialogue_index,
							group_code));
					}
#endif

					any_relevant_dialogue = TRUE;
					continue;
				}

				if (spoken_by_player)
				{
					communication_priority = communication_player_speaking_priorities[communication_priority];
					low_rating = FALSE;
					player_rating = 2.0f;
#ifdef DEBUG
					csstrcpy(classificationbuf, "player");
#endif
				}
				else
				{
					short communication_team;

					player_rating = ai_communication_get_player_rating(protagonist_unit_index, TRUE, NULL, NULL);

					if (player_rating == 0.0f)
					{
#ifdef DEBUG
						if (ai_debug.print_communication)
						{
							csstrcat(printbuffer, csprintf(
								temporary,
								"[%s/%d 0-playrat] ",
								dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
								dialogue_index));
						}
#endif

						any_relevant_dialogue = TRUE;
						continue;
					}

					low_rating = player_rating < communication_player_rating_low_priority;
					communication_team = (protagonist_actor_index == NONE) ? NONE : actor_communication_team(protagonist_actor_index);

					if (communication_team == NONE)
					{
#ifdef DEBUG
						csstrcpy(classificationbuf, "unteamed");
#endif
					}
					else
					{
						match_assert(THIS_FILE, 1579, (communication_team >= 0) && (communication_team < NUMBER_OF_AI_COMMUNICATION_TEAMS));
						match_assert(THIS_FILE, 1582, (communication_priority > _ai_communication_priority_none) && (communication_priority < NUMBER_OF_AI_COMMUNICATION_PRIORITIES));

#ifdef DEBUG
						sprintf(
							classificationbuf,
							"%s-%c%c%c%s",
							global_communication_team_names[communication_team][1],
							global_communication_priority_names[communication_priority][0],
							global_communication_priority_names[communication_priority][1],
							global_communication_priority_names[communication_priority][2],
							low_rating ? "-lo" : "-hi");
#endif

						if (speech_disabled[communication_team][communication_priority][low_rating])
						{
							match_assert(THIS_FILE, 1593, communication_priority < _ai_communication_priority_yell);

#ifdef DEBUG
							if (ai_debug.print_communication)
							{
								char disabled_reasonbuf[512];

								if (speech_disabled_reason[communication_team][communication_priority][low_rating] == _speech_disabled_by_chatter)
								{
									sprintf(
										disabled_reasonbuf,
										"chat:%.1f<%.1f",
										seconds_since_chatter[communication_team],
										communication_timer_tolerances[communication_priority][low_rating][_communication_timer_chatter]);
								}
								else if (speech_disabled_reason[communication_team][communication_priority][low_rating] == _speech_disabled_by_talk)
								{
									sprintf(
										disabled_reasonbuf,
										"talk:%.1f<%.1f",
										seconds_since_talk[communication_team],
										communication_timer_tolerances[communication_priority][low_rating][_communication_timer_talk]);
								}
								else if (speech_disabled_reason[communication_team][communication_priority][low_rating] == _speech_disabled_by_shout)
								{
									sprintf(
										disabled_reasonbuf,
										"shout:%.1f<%.1f",
										seconds_since_shout[communication_team],
										communication_timer_tolerances[communication_priority][low_rating][_communication_timer_shout]);
								}
								else
								{
									sprintf(disabled_reasonbuf, "<err>");
								}

								csstrcat(printbuffer, csprintf(
									temporary,
									"[%s/%d %s %s] ",
									dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
									dialogue_index,
									classificationbuf,
									disabled_reasonbuf));
							}
#endif

							any_relevant_dialogue = TRUE;
							continue;
						}

						enable_after_delay = speech_enable_after_ticks[communication_team][communication_priority][low_rating];

						if (communication_priority < _ai_communication_priority_exclaim)
						{
							struct dialogue_event_status *status = &global_dialogue_events[dialogue_index * NUMBER_OF_AI_COMMUNICATION_TEAMS + communication_team];

							if (status->last_time_spoken != NONE)
							{
								long ticks_since_spoken = current_time - status->last_time_spoken;

								recently_selected_rating = (real)ticks_since_spoken / communication_repeat_selection_time;
								recently_selected_rating = PIN(recently_selected_rating, 0.0f, 1.0f);
							}

							if (
#ifdef DEBUG
								(game_connection() || !ai_debug.communication_timeout_disabled) &&
#endif
								status->disable_until_time != NONE)
							{
								long disable_ticks = status->disable_until_time - current_time;

								if (low_rating)
								{
									disable_ticks += communication_timeout_low_priority_modifier;
								}

								if (disable_ticks > 0)
								{
#ifdef DEBUG
									if (ai_debug.print_communication)
									{
										csstrcat(printbuffer, csprintf(
											temporary,
											"[%s/%d %s-d-dis/%d] ",
											dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
											dialogue_index,
											global_communication_team_names[communication_team][1],
											disable_ticks));
									}
#endif

									any_relevant_dialogue = TRUE;
									continue;
								}
							}
						}
					}
				}

				play_delay = (short)(communication_play_delays[dialogue->protagonist_type] * TICKS_PER_SECOND);

				if (subject_race == _race_player && !spoken_by_player)
				{
					play_delay += communication_player_additional_delay;
				}

				notification_delay = (short)(TEST_FLAG(dialogue->flags, _dialogue_usage_immediate_notify_bit) ? 0.0f : communication_notification_delays[communication_priority] * TICKS_PER_SECOND);
				play_delay += enable_after_delay;
				notification_delay += enable_after_delay;

				switch (dialogue->recipient_look_direction)
				{
				case _comm_look_direction_subject:
					if (subject_unit_index != NONE)
					{
						recipient_look_type = _ai_information_look_unit;
						recipient_look_data.unit.unit_index = subject_unit_index;
					}
					break;

				case _comm_look_direction_protagonist:
					if (protagonist_unit_index != NONE)
					{
						recipient_look_type = _ai_information_look_unit;
						recipient_look_data.unit.unit_index = protagonist_unit_index;
					}
					break;

				case _comm_look_direction_target:
					if (target_unit_index != NONE)
					{
						recipient_look_type = _ai_information_look_unit;
						recipient_look_data.unit.unit_index = target_unit_index;
					}
					break;

				case _comm_look_direction_danger:
					if (subject_actor_index != NONE)
					{
						struct actor_datum *subject_actor = actor_get(subject_actor_index);

						if (subject_actor->danger_zone.danger_type > 0)
						{
							match_assert(THIS_FILE, 1712, subject_actor->danger_zone.object_index != NONE);
							recipient_look_type = _ai_information_look_object;
							recipient_look_data.object.object_index = subject_actor->danger_zone.object_index;
						}
					}
					break;
				}

				if (recipient_look_type > _ai_information_look_none)
				{
					recipient_look_priority = dialogue->recipient_look_priority;

					if (recipient_look_priority == NONE || recipient_look_priority == _secondary_look_priority_default)
					{
						recipient_look_priority = communication_recipient_default_look_priorities[communication_priority];
					}
				}

				protagonist_look_priority = dialogue->protagonist_look_priority;

				if (protagonist_look_priority == NONE || protagonist_look_priority == _secondary_look_priority_default)
				{
					protagonist_look_priority = communication_protagonist_default_look_priorities[communication_priority];
				}

				{
					short play_type;
					short vocalization_type = dialogue->vocalization_type;
					short animation_type = dialogue->animation_type;
					long sound_definition_index = NONE;
					real speech_rating = 1.0f;
					real animation_rating = 1.0f;
					real total_weight;

					if (!spoken_by_player)
					{
						char debugbuf[512];

						play_type = ai_communication_consider_speech(
							protagonist_unit_index,
							communication_priority,
							unit_speech_priority,
							play_delay,
							TEST_FLAG(dialogue->flags, _dialogue_usage_lookup_bit),
							FALSE,
							&vocalization_type,
							&speech_rating,
							&sound_definition_index,
							debugbuf);

						if (play_type == _unit_play_speech_none)
						{
#ifdef DEBUG
							if (ai_debug.print_communication)
							{
								csstrcat(printbuffer, csprintf(
									temporary,
									"[%s/%d u-%s-%s] ",
									dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
									dialogue_index,
									(speech_rating > 0.0f) ? "dis" : "n/a",
									debugbuf));
							}
#endif

							any_relevant_dialogue = TRUE;
							continue;
						}

						if (animation_type != NONE && unit_test_animation_impulse(protagonist_unit_index, animation_type))
						{
							boolean animate = TRUE;

							if (protagonist_actor_index != NONE)
							{
								match_assert(THIS_FILE, 1778, protagonist_actor);

								if (actor_action_class(protagonist_actor_index) == 2 || protagonist_actor->state.mode == _actor_mode_asleep)
								{
									animate = FALSE;
								}
							}

							if (animate)
							{
								animation_rating = 2.0f;
							}
						}
					}

					total_weight = animation_rating * speech_rating * player_rating * dialogue->weight * reply_rating * recently_selected_rating;

					if (total_weight > 0.0f)
					{
						if (num_possibilities < MAXIMUM_COMMUNICATION_POSSIBILITIES)
						{
							possibilities[num_possibilities].dialogue_index = dialogue_index;
							possibilities[num_possibilities].spoken_by_player = spoken_by_player;
							possibilities[num_possibilities].weight = total_weight;
							possibilities[num_possibilities].protagonist_unit_index = protagonist_unit_index;
							possibilities[num_possibilities].protagonist_actor_index = protagonist_actor_index;
							possibilities[num_possibilities].animation_type = dialogue->animation_type;
							possibilities[num_possibilities].target_unit_index = target_unit_index;
							possibilities[num_possibilities].preselected_reply_actor_index = preselected_reply_actor_index;
							possibilities[num_possibilities].unit_speech_priority = unit_speech_priority;
							possibilities[num_possibilities].play_delay = play_delay;
							possibilities[num_possibilities].notification_delay = notification_delay;
							possibilities[num_possibilities].vocalization_type = vocalization_type;
							possibilities[num_possibilities].sound_definition_index = sound_definition_index;
							possibilities[num_possibilities].recipient_look_priority = recipient_look_priority;
							possibilities[num_possibilities].recipient_look_type = recipient_look_type;
							possibilities[num_possibilities].recipient_look_data = recipient_look_data;
							possibilities[num_possibilities].speech_play_type = play_type;
							possibilities[num_possibilities].protagonist_look_priority = protagonist_look_priority;
							possibilities[num_possibilities].force = TEST_FLAG(dialogue->flags, _dialogue_usage_force_bit);

							if (possibilities[num_possibilities].force)
							{
								forced_possibilities = TRUE;
							}

							num_possibilities++;

#ifdef DEBUG
							if (ai_debug.print_communication)
							{
								csstrcat(printbuffer, csprintf(
									temporary,
									"[%s/%d %s del%d w:%.1f%s s%.1f p%.1f%s a%.1f rc%.1f rp%.1f t%.1f] ",
									dialogue_get_vocalization_name(dialogue->vocalization_type, TRUE),
									dialogue_index,
									classificationbuf,
									enable_after_delay,
									dialogue->weight,
									possibilities[num_possibilities - 1].force ? "F" : "",
									speech_rating,
									player_rating,
									spoken_by_player ? "PLAYER" : "",
									animation_rating,
									recently_selected_rating,
									reply_rating,
									possibilities[num_possibilities - 1].weight));
							}
#endif

							total_possibility_weight += total_weight;
							any_relevant_dialogue = TRUE;
						}
						else
						{
							error(
								_error_silent,
								"ai_communication_event: type %d (%s) overflowed MAXIMUM_COMMUNICATION_POSSIBILITIES (%d)",
								communication_type,
								global_communication_type_names[communication_type],
								MAXIMUM_COMMUNICATION_POSSIBILITIES);
							break;
						}
					}
				}
			}
		}
	}

#ifdef DEBUG
	if (ai_debug.print_communication_player && !by_player)
	{
		skip_print = TRUE;
	}
#endif

	if (num_possibilities > 0)
	{
		struct communication_possibility *selected_possibility = possibilities;

		if (forced_possibilities)
		{
			short possibility_index;
			real unforced_weight = total_possibility_weight;
			short num_forced = 0;

			total_possibility_weight = 0.0f;

			for (possibility_index = 0; possibility_index < num_possibilities; possibility_index++)
			{
				if (possibilities[possibility_index].force)
				{
					num_forced += 1;
				}
				else
				{
					possibilities[possibility_index].weight = 0.0f;
				}

				total_possibility_weight += possibilities[possibility_index].weight;
			}

			match_assert(THIS_FILE, 1902, total_possibility_weight > 0.0f);

#ifdef DEBUG
			if (ai_debug.print_communication)
			{
				csstrcat(printbuffer, csprintf(
					temporary,
					"[%d/%.1f force %d/%.1f] ",
					num_possibilities,
					unforced_weight,
					num_forced,
					total_possibility_weight));
			}
#endif
		}

		if (num_possibilities > 1)
		{
			real cum_weight = 0.0f;
			real random_weight = real_seed_random(get_global_random_seed_address()) * total_possibility_weight;
			short possibility_index;

			for (possibility_index = 0; possibility_index < num_possibilities - 1; possibility_index++)
			{
				cum_weight += possibilities[possibility_index].weight;

				if (cum_weight >= random_weight)
				{
					break;
				}
			}

			selected_possibility = &possibilities[possibility_index];

#ifdef DEBUG
			if (ai_debug.print_communication)
			{
				csstrcat(printbuffer, csprintf(
					temporary,
					"[rnd%.1f tot%.1f cum%.1f@%d] ",
					random_weight,
					total_possibility_weight,
					cum_weight,
					possibility_index));
			}
#endif
		}

		{
			struct ai_information_packet ai_packet;

			ai_packet.communication_type = communication_type;
			ai_packet.damage_category = damage_type;
			ai_packet.target_unit_index = selected_possibility->target_unit_index;
			ai_packet.dialogue_type_index = selected_possibility->dialogue_index;
			ai_packet.updated_dialogue_timers = TRUE;
			ai_packet.look_priority = selected_possibility->recipient_look_priority;
			ai_packet.look_type = selected_possibility->recipient_look_type;
			ai_packet.look_data = selected_possibility->recipient_look_data;
			ai_packet.information_type = information_type == NONE ? _ai_information_none : information_type;

			if (!information_data)
			{
				csmemset(ai_packet.information_data, 0, sizeof(ai_packet.information_data));
			}
			else
			{
				*(union ai_information_data *)ai_packet.information_data = *information_data;
			}

			if (selected_possibility->spoken_by_player)
			{
				match_assert(THIS_FILE, 1959, selected_possibility->preselected_reply_actor_index != NONE);
				ai_communication_started(
					selected_possibility->protagonist_unit_index,
					selected_possibility->unit_speech_priority,
					selected_possibility->vocalization_type,
					&ai_packet);
				ai_communication_notify(
					selected_possibility->protagonist_unit_index,
					selected_possibility->unit_speech_priority,
					selected_possibility->vocalization_type,
					&ai_packet);
				ai_communication_finished(
					selected_possibility->protagonist_unit_index,
					selected_possibility->unit_speech_priority,
					selected_possibility->vocalization_type,
					TRUE,
					selected_possibility->preselected_reply_actor_index,
					&ai_packet);
			}
			else
			{
				struct unit_speech_item speech;

				speech.priority = selected_possibility->unit_speech_priority;
				speech.sound_definition_index = selected_possibility->sound_definition_index;
				speech.delay_time = selected_possibility->play_delay;
				speech.vocalization_type = selected_possibility->vocalization_type;
				speech.ai_notification_delay = selected_possibility->notification_delay;
				speech.pause_time = 24;
				speech.ai = ai_packet;
				unit_speak(selected_possibility->protagonist_unit_index, selected_possibility->speech_play_type, &speech);

				if (selected_possibility->animation_type != NONE)
				{
					struct unit_datum *protagonist_unit = unit_get(selected_possibility->protagonist_unit_index);
					real_vector2d alignment_vector = *(real_vector2d *)&protagonist_unit->object.forward;

					if (selected_possibility->target_unit_index != NONE)
					{
						real_point3d protagonist_head_position;
						real_point3d target_head_position;

						unit_get_head_position(selected_possibility->protagonist_unit_index, &protagonist_head_position);
						unit_get_head_position(selected_possibility->target_unit_index, &target_head_position);
						vector_from_points2d((real_point2d *)&protagonist_head_position, (real_point2d *)&target_head_position, &alignment_vector);

						if (normalize2d(&alignment_vector) == 0.0f)
						{
							alignment_vector = *(real_vector2d *)&protagonist_unit->object.forward;
						}
					}

					unit_start_animation_impulse(selected_possibility->protagonist_unit_index, selected_possibility->animation_type, &alignment_vector);
				}

				if (selected_possibility->protagonist_actor_index != NONE)
				{
					ai_communication_look_secondary_at_unit(
						selected_possibility->protagonist_actor_index,
						_secondary_look_communicated_direction,
						selected_possibility->protagonist_look_priority,
						selected_possibility->target_unit_index,
						NONE);
				}

				ai_communication_update_speech_timers(
					selected_possibility->protagonist_unit_index,
					selected_possibility->unit_speech_priority,
					selected_possibility->vocalization_type,
					selected_possibility->dialogue_index,
					NONE);
			}

#ifdef DEBUG
			if (ai_debug.print_communication)
			{
				csstrcat(printbuffer, strupr(csprintf(
					temporary,
					">>%s<<",
					dialogue_get_vocalization_name(selected_possibility->vocalization_type, TRUE))));

				if (!skip_print)
				{
					error(_error_silent, printbuffer);
				}
			}
#endif
		}
	}
	else
	{
#ifdef DEBUG
		if (ai_debug.print_communication)
		{
			if (any_filtered_dialogue && !any_relevant_dialogue)
			{
				csstrcat(printbuffer, silent_printbuffer);
			}

			if (ai_debug.communication_focus_enable || !any_filtered_dialogue || any_relevant_dialogue)
			{
				csstrcat(printbuffer, "NONE");

				if (!skip_print)
				{
					error(_error_silent, printbuffer);
				}
			}
		}
#endif
	}
}
