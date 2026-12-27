#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_information.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/joint_behavior.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "saved_games/game_state_allocation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\joint_behavior.cpp"

/* ---------- prototypes */

bool joint_state_update(long actor_index, behavior_state *data, long jindex, short min_participants, short max_participants);
bool joint_primitive_behavior_activate(long actor_index, behavior_state *data);
void joint_primitive_behavior_deactivate(long actor_index, behavior_state *data);
bool joint_primitive_behavior_perform(long actor_index, behavior_state *data);
void joint_primitive_behavior_update(long actor_index, behavior_state *data);
void joint_primitive_behavior_control(long actor_index, behavior_state *data);
bool joint_mutex_group_activate(long actor_index, behavior_state *data);
void joint_mutex_group_deactivate(long actor_index, behavior_state *data);
short joint_mutex_group_decide(long actor_index, short layer, behavior_state *new_data);
bool clump_allow_group_behavior(long clump_index, short behavior_index);
short find_invitation_index(long actor_index, long jindex);
short find_empty_invitation_index(long actor_index, short priority);
void joint_submit_invitation_all(long inviting_actor_index, invitation_data *invitation);
static long clump_new_joint_behavior(long actor_index, short behavior_index);
void choose_participants(long jindex, short min, short max);
invitation_data *actor_get_invitation(long actor_index, short invitation_index);

/* ---------- globals */

static short _actor_action_null = NONE;
static profile_section ai_action_selection_joint_activate_primitive = { "ai_action_selection_joint_activate", NONE, true };
static profile_section ai_action_selection_joint_activate_mutex = { "ai_action_selection_joint_activate", NONE, true };

s_data_array *joint_data;

/* ---------- code */

short find_empty_invitation_index(long actor_index, short priority)
{
	short result = NONE;
	short lowest_priority = 8;
	short lowest_priority_index = NONE;
	actor_datum *actor = actor_get(actor_index);
	short invitation_index;

	for (invitation_index = 0; invitation_index < MAX_NUMBER_OF_INVITATIONS; invitation_index++)
	{
		invitation_data *invitation = &actor->state.invitation[invitation_index];
		if (invitation->invited_to_join == NONE)
		{
			result = invitation_index;
			break;
		}
		else if (invitation->expiration_time < game_time_get())
		{
			joint_decline(actor_index, invitation_index);
			result = invitation_index;
			break;
		}
		else
		{
			joint_state_datum *jstate = DATUM_GET(joint_data, invitation->jindex, joint_state_datum);
			if (jstate->participants[invitation->slot].joint_priority < lowest_priority)
			{
				lowest_priority = jstate->participants[invitation->slot].joint_priority;
				lowest_priority_index = invitation_index;
			}
		}
	}

	if (result == NONE && lowest_priority < priority && lowest_priority_index != NONE)
	{
		joint_decline(actor_index, lowest_priority_index);
		result = lowest_priority_index;
	}

	return result;
}

bool invite_actor(long actor_index, long invited_actor_index, long jindex, short priority, real grade)
{
	bool result = false;
	short invitation_index = find_empty_invitation_index(invited_actor_index, priority);
	if (invitation_index != NONE)
	{
		joint_state_datum *jstate = DATUM_GET(joint_data, jindex, joint_state_datum);
		short c = 0;
		while (jstate->participants[c].actor_index != NONE && c < MAX_JOINT_PARTICIPANTS)
		{
			c++;
		}

		match_assert(THIS_FILE, 749, (invitation_index >= 0) && (invitation_index < MAX_NUMBER_OF_INVITATIONS));
		if (c < MAX_JOINT_PARTICIPANTS)
		{
			jstate->participants[c].actor_index = invited_actor_index;
			jstate->participants[c].grade = grade;
			jstate->participants[c].joint_priority = priority;
			match_assert(THIS_FILE, 759, jstate->participants[c].status == _joint_actor_undecided);
			result = true;
		}
	}
	return result;
}

long joint_new(long actor_index, behavior_state *data)
{
	long result = clump_new_joint_behavior(actor_index, data->behavior_index);
	if (result != NONE)
	{
		data->joint.initiator = true;
		data->joint.jindex = result;
	}
	return result;
}

static long clump_new_joint_behavior(long actor_index, short behavior_index)
{
	long result = NONE;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE)
	{
		long jindex = datum_new(joint_data);
		if (jindex != NONE)
		{
			joint_state_datum *jstate = DATUM_GET(joint_data, jindex, joint_state_datum);
			match_assert(THIS_FILE, 623, jstate);
			for (short c = 1; c < MAX_JOINT_PARTICIPANTS; c++)
			{
				jstate->participants[c].actor_index = NONE;
				jstate->participants[c].status = _joint_actor_undecided;
			}
			jstate->participants[0].actor_index = actor_index;
			jstate->participants[0].status = _joint_actor_accepted;
			jstate->num_members = 1;
		}
		result = jindex;
	}
	return result;
}

bool joint_decline(long actor_index, short invitation_index)
{
	actor_datum *actor = actor_get(actor_index);
	invitation_data *invitation = &actor->state.invitation[invitation_index];
	joint_state_datum *jstate = DATUM_GET(joint_data, invitation->jindex, joint_state_datum);

	match_assert(THIS_FILE, 874, (invitation_index >= 0) && (invitation_index < MAX_NUMBER_OF_INVITATIONS));
	match_assert(THIS_FILE, 875, jstate->participants[invitation->slot].actor_index == actor_index);
	match_assert(THIS_FILE, 876, jstate->participants[invitation->slot].status == _joint_actor_undecided);

	jstate->participants[invitation->slot].actor_index = NONE;
	jstate->participants[invitation->slot].status = _joint_actor_refused;
	actor->state.invitation[invitation_index].invited_to_join = NONE;
	return true;
}
