#ifndef __AI_COMMUNICATION_H__
#define __AI_COMMUNICATION_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_information.h"

/* ---------- constants */

enum
{
	_ai_communication_death = 0,
	_ai_communication_grenade_throwing = 9,
	_ai_communication_blocked = 14,
	_ai_communication_shooting = 26,
	_ai_communication_shooting_vehicle,
	_ai_communication_shooting_berserk,
	_ai_communication_shooting_group,
	_ai_communication_shooting_traitor
};

enum
{
	_ai_conversation_status_none = 0,
	_ai_conversation_status_trying_to_begin,
	_ai_conversation_status_waiting_for_participants,
	_ai_conversation_status_playing,
	_ai_conversation_status_waiting_to_advance,
	_ai_conversation_status_unable_to_begin,
	_ai_conversation_status_finished_successfully,
	_ai_conversation_status_finished_prematurely
};

enum
{
	MAXIMUM_PARTICIPANTS_PER_CONVERSATION = 8
};

/* ---------- types */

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

#define conversation_get(index) (DATUM_GET(conversation_data, index, struct conversation_datum))

/* ---------- globals */

extern struct data_array *conversation_data;

/* ---------- prototypes */

void ai_communication_packet_new(struct ai_information_packet *information);
void ai_communication_started(long unit_index, short priority, short vocalization_type, struct ai_information_packet *ai_information);
void ai_communication_notify(long unit_index, short priority, short vocalization_type, struct ai_information_packet *ai_information);
void ai_communication_finished(long unit_index, short priority, short vocalization_type, boolean reply_to_player, long preselected_reply_actor_index, struct ai_information_packet *ai_information);
void ai_communication_initialize(void);
void ai_communication_dispose(void);
void ai_communication_initialize_for_new_map(void);
void ai_communication_dispose_from_old_map(void);
char const *ai_communication_get_type_name(short communication_type);
short ai_communication_get_type_by_name(char const *name);
short actor_communication_team(long actor_index);
short ai_conversation_status(short conversation_definition_index);
short ai_conversation_line(short conversation_definition_index);
void ai_conversation_advance(short conversation_definition_index);
void ai_conversation_finish(long conversation_index, boolean unable_to_begin, boolean success);
void actor_communication_update(long actor_index);
real ai_communication_get_player_rating(long unit_index, boolean test_line_of_sight, long *unit_index_reference, real *distance_reference);
void ai_conversation_stop(short conversation_definition_index);
void ai_conversation_actor_deleted(long actor_index);
void ai_conversation_unit_died(long unit_index, boolean deleted);
boolean ai_conversation(short conversation_definition_index, boolean scripted);
void ai_conversation_update(void);
void ai_communication_event(short communication_type, long subject_unit_index, long cause_unit_index, short hostility, short damage_type, short information_type, union ai_information_data *information_data);

#endif // __AI_COMMUNICATION_H__
