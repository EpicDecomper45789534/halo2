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
short find_invitation_index(long actor_index, long jindex);
short find_empty_invitation_index(long actor_index, short priority);
void joint_submit_invitation_all(long inviting_actor_index, invitation_data *invitation);
static long clump_new_joint_behavior(long actor_index, short behavior_index);

/* ---------- globals */

static short _actor_action_null = NONE;
static profile_section ai_action_selection_joint_activate_primitive = { "ai_action_selection_joint_activate", NONE, true };
static profile_section ai_action_selection_joint_activate_mutex = { "ai_action_selection_joint_activate", NONE, true };

s_data_array *joint_data;

/* ---------- code */

Joint_primitive_behavior::Joint_primitive_behavior(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	long (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *, joint_state_datum *),
	short parent,
	bool (*perform)(long, behavior_state *, joint_state_datum *),
	void (*update)(long, behavior_state *, joint_state_datum *),
	void (*control)(long, behavior_state *, joint_state_datum *),
	short (*select_actors)(long, long, behavior_state *, ai_information_data *),
	short min,
	short max,
	real wait_seconds) :
	Primitive_behavior(
		index,
		condition_flags,
		get_desire,
		next,
		joint_primitive_behavior_activate,
		joint_primitive_behavior_deactivate,
		parent,
		joint_primitive_behavior_perform,
		joint_primitive_behavior_update,
		joint_primitive_behavior_control)
{
	this->joint_activate = activate;
	this->joint_deactivate = deactivate;
	this->joint_perform = perform;
	this->joint_update = update;
	this->joint_control = control;
	this->select_actors = select_actors;
	this->min_participants = min;
	this->max_participants = max;
	this->wait_seconds = wait_seconds;
	this->joint = true;
}

Joint_primitive_behavior::Joint_primitive_behavior(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	long (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *, joint_state_datum *),
	short parent,
	bool (*perform)(long, behavior_state *, joint_state_datum *),
	void (*update)(long, behavior_state *, joint_state_datum *),
	void (*control)(long, behavior_state *, joint_state_datum *),
	short (*select_actors)(long, long, behavior_state *, ai_information_data *),
	short min,
	short max,
	real wait_seconds,
	void (*flush_actor)(long, behavior_state *, long),
	void (*flush_prop)(long, behavior_state *, long),
	void (*flush_object)(long, behavior_state *, long),
	void (*flush_structure_indices)(long, behavior_state *),
	void (*flush_firing_position_indices)(long, behavior_state *, bool),
	void (*behavior_debug)(long, behavior_state *)) :
	Primitive_behavior(
		index,
		condition_flags,
		get_desire,
		next,
		joint_primitive_behavior_activate,
		joint_primitive_behavior_deactivate,
		parent,
		joint_primitive_behavior_perform,
		joint_primitive_behavior_update,
		joint_primitive_behavior_control,
		flush_actor,
		flush_prop,
		flush_object,
		flush_structure_indices,
		flush_firing_position_indices,
		behavior_debug)
{
	this->joint_activate = activate;
	this->joint_deactivate = deactivate;
	this->joint_perform = perform;
	this->joint_update = update;
	this->joint_control = control;
	this->select_actors = select_actors;
	this->min_participants = min;
	this->max_participants = max;
	this->wait_seconds = wait_seconds;
	this->joint = true;
}

void joint_behavior_initialize(void)
{
	joint_data = data_new("joint state", 20, sizeof(joint_state_datum), 0, THIS_FILE, 240, g_gamestate_allocation);
	match_assert(THIS_FILE, 241, joint_data);
}

bool joint_primitive_behavior_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	long jindex = NONE;

	profile_enter(ai_action_selection_joint_activate_primitive);

	Joint_primitive_behavior *behavior = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
	if (behavior->joint_activate != NULL)
	{
		jindex = behavior->joint_activate(actor_index, data);
	}

	if (jindex == NONE)
	{
		result = false;
	}
	else if (data->joint.initiator)
	{
		ai_information_data info = { _ai_information_joint_invitation, NONE };
		long wait_ticks = _tmpl_MAX(game_seconds_to_ticks_round(behavior->wait_seconds), 2L);
		info.invitation.jindex = jindex;
		info.invitation.invited_to_join = data->behavior_index;
		info.invitation.expiration_time = game_time_get() + wait_ticks;

		short invited = behavior->select_actors(actor_index, jindex, data, &info);
		result = invited + 1 >= behavior->min_participants;
		if (result)
		{
			data->joint.timer = (short)wait_ticks;
			joint_submit_invitation_all(actor_index, &info.invitation);
		}
		else
		{
			joint_primitive_behavior_deactivate(actor_index, data);
		}
	}

	if (result)
	{
		joint_state_datum *jstate = DATUM_GET(joint_data, jindex, joint_state_datum);
		data->joint.status = jstate->status;
	}

	profile_exit(ai_action_selection_joint_activate_primitive);
	return result;
}

void joint_primitive_behavior_deactivate(long actor_index, behavior_state *data)
{
	joint_state_datum *jstate = DATUM_GET(joint_data, data->joint.jindex, joint_state_datum);
	if (jstate != NULL)
	{
		Joint_primitive_behavior *jpb = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
		if (jpb->joint_deactivate != NULL)
		{
			jpb->joint_deactivate(actor_index, data, jstate);
		}
		joint_withdraw(actor_index, data);
	}
}

bool joint_primitive_behavior_perform(long actor_index, behavior_state *data)
{
	joint_state_datum *jstate = DATUM_GET(joint_data, data->joint.jindex, joint_state_datum);
	bool result = false;
	Joint_primitive_behavior *joint_behavior = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
	if (joint_state_update(actor_index, data, data->joint.jindex, joint_behavior->min_participants, joint_behavior->max_participants))
	{
		if (joint_behavior->joint_perform != NULL)
		{
			result = joint_behavior->joint_perform(actor_index, data, jstate);
		}
		else
		{
			result = true;
		}
	}
	return result;
}

void joint_primitive_behavior_update(long actor_index, behavior_state *data)
{
	Joint_primitive_behavior *joint_behavior = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
	if (joint_behavior->joint_update != NULL)
	{
		joint_state_datum *jstate = DATUM_GET(joint_data, data->joint.jindex, joint_state_datum);
		joint_behavior->joint_update(actor_index, data, jstate);
	}
}

void joint_primitive_behavior_control(long actor_index, behavior_state *data)
{
	Joint_primitive_behavior *joint_behavior = (Joint_primitive_behavior *)global_behavior_list[data->behavior_index];
	if (joint_behavior->joint_control != NULL)
	{
		joint_state_datum *jstate = DATUM_GET(joint_data, data->joint.jindex, joint_state_datum);
		joint_behavior->joint_control(actor_index, data, jstate);
	}
}

short find_invitation_index(long actor_index, long jindex)
{
	short result = NONE;
	actor_datum *actor = actor_get(actor_index);
	short invitation_index;
	for (invitation_index = 0; invitation_index < MAX_NUMBER_OF_INVITATIONS; invitation_index++)
	{
		if (actor->state.invitation[invitation_index].invited_to_join != NONE &&
			actor->state.invitation[invitation_index].jindex == jindex)
		{
			result = invitation_index;
			break;
		}
	}
	return result;
}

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

void joint_submit_invitation_all(long inviting_actor_index, invitation_data *invitation)
{
	joint_state_datum *jstate = DATUM_GET(joint_data, invitation->jindex, joint_state_datum);
	for (short c = 0; c < MAX_JOINT_PARTICIPANTS; c++)
	{
		long actor_index = jstate->participants[c].actor_index;
		if (actor_index != NONE && actor_index != inviting_actor_index)
		{
			actor_datum *invited = actor_get(actor_index);
			short invitation_index = find_empty_invitation_index(actor_index, jstate->participants[c].joint_priority);
			if (invitation_index != NONE)
			{
				match_assert(THIS_FILE, 810, (invitation_index >= 0) && (invitation_index < MAX_NUMBER_OF_INVITATIONS));
				invited->state.invitation[invitation_index].jindex = invitation->jindex;
				invited->state.invitation[invitation_index].invited_to_join = invitation->invited_to_join;
				invited->state.invitation[invitation_index].expiration_time = invitation->expiration_time;
				invited->state.invitation[invitation_index].slot = c;
			}
		}
	}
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

void joint_withdraw(long actor_index, behavior_state *data)
{
	joint_state_datum *jstate = DATUM_GET(joint_data, data->joint.jindex, joint_state_datum);
	match_assert(THIS_FILE, 929, jstate->participants[data->joint.slot].actor_index==actor_index);

	jstate->participants[data->joint.slot].actor_index = NONE;
	jstate->participants[data->joint.slot].status = _joint_actor_refused;
	jstate->num_members--;

	if (jstate->num_members == 0)
	{
		for (short c = 0; c < MAX_JOINT_PARTICIPANTS; c++)
		{
			if (jstate->participants[c].actor_index != NONE &&
				jstate->participants[c].status == _joint_actor_undecided)
			{
				actor_datum *other = (actor_datum *)datum_try_and_get(actor_data, jstate->participants[c].actor_index);
				if (other != NULL)
				{
					short invitation_index = find_invitation_index(jstate->participants[c].actor_index, data->joint.jindex);
					if (invitation_index != NONE)
					{
						match_assert(THIS_FILE, 950, (invitation_index >= 0) && (invitation_index < MAX_NUMBER_OF_INVITATIONS));
						other->state.invitation[invitation_index].invited_to_join = NONE;
						other->state.invitation[invitation_index].jindex = NONE;
						other->state.invitation[invitation_index].slot = NONE;
					}
				}
			}
		}
		datum_delete(joint_data, data->joint.jindex);
	}
}

short joint_num_undecided(joint_state_datum *jstate)
{
	short result = 0;
	for (short c = 0; c < MAX_JOINT_PARTICIPANTS; c++)
	{
		if (jstate->participants[c].actor_index != NONE &&
			jstate->participants[c].status == _joint_actor_undecided)
		{
			result++;
		}
	}
	return result;
}

void joint_invitation_iterator_new(long actor_index, short behavior_index, joint_invitation_iterator *iterator)
{
	iterator->actor_index = actor_index;
	iterator->behavior_index = behavior_index;
	iterator->invitation_index = NONE;
}
