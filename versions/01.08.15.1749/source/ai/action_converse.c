/*
ACTION_CONVERSE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "ai/actions.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_converse.c"

/* ---------- types */

struct conversation_datum
{
	short identifier;
	short conversation_definition_index;
	byte unknown_4[0xC];
	long triggering_player_unit_index;
};

/* ---------- globals */

extern struct data_array *conversation_data;

/* ---------- code */

boolean action_converse_setup(
	long actor_index,
	long conversation_index,
	union action_state_data *action_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct conversation_datum *conversation = DATUM_GET(conversation_data, conversation_index, struct conversation_datum);
	struct ai_conversation *conversation_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_conversations, conversation->conversation_definition_index, struct ai_conversation);
	struct converse_state_data *state_data = &action_data->converse;

	match_assert(THIS_FILE, 33, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	state_data->conversation_index = conversation_index;
	state_data->run_to_distance = conversation_definition->run_to_player_dist;
	state_data->run_to_unit_index = state_data->run_to_distance == 0.0f ? NONE : conversation->triggering_player_unit_index;
	state_data->run_to_prop_index = NONE;
	state_data->in_range = FALSE;

	return TRUE;
}

void action_converse_begin(
	long actor_index)
{
}

boolean action_converse_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct converse_state_data *state_data = &actor->state.action_data.converse;

	if (actor->meta.timeslice)
	{
		if (state_data->run_to_prop_index == NONE && state_data->run_to_unit_index != NONE)
		{
			state_data->run_to_prop_index = prop_get_base_by_unit_index(actor_index, state_data->run_to_unit_index, TRUE, TRUE);
		}

		if (state_data->run_to_prop_index != NONE)
		{
			if (!state_data->in_range)
			{
				struct prop_datum *prop = prop_get(state_data->run_to_prop_index);

				if ((prop->visibility >= 2 && prop->distance < state_data->run_to_distance) ||
					prop->distance < 0.7f)
				{
					state_data->in_range = TRUE;
				}
			}

			if (state_data->in_range)
			{
				actor_move_halt(actor_index);
			}
			else if (!actor_move_to_prop(actor_index, state_data->run_to_prop_index, state_data->run_to_distance))
			{
				state_data->failed = TRUE;
			}
		}
	}

	return state_data->failed;
}

void action_converse_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
}

void action_converse_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct conversation_datum *conversation = NULL;
	long look_prop_index = NONE;

	if (actor->state.action_data.converse.conversation_index != NONE)
	{
		conversation = DATUM_GET(conversation_data, actor->state.action_data.converse.conversation_index, struct conversation_datum);
	}

	if (actor->state.action_data.converse.run_to_prop_index != NONE)
	{
		look_prop_index = actor->state.action_data.converse.run_to_prop_index;
	}
	else if (conversation && conversation->triggering_player_unit_index != NONE)
	{
		look_prop_index = prop_get_active_by_unit_index(actor_index, conversation->triggering_player_unit_index);
	}

	actor->orders.look.idle_look_type = 1;

	if (look_prop_index != NONE)
	{
		actor->orders.look.primary_priority = 3;
		actor->orders.look.primary_direction.type = 1;
		actor->orders.look.primary_direction.prop_index = look_prop_index;
	}
}

void action_converse_replace_prop(
	long actor_index,
	long prop_index,
	long replacement_prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct converse_state_data *state_data = &actor->state.action_data.converse;

	if (state_data->run_to_prop_index == prop_index)
	{
		state_data->run_to_prop_index = replacement_prop_index;
	}
}

void actor_conversation_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->external_orders.conversation_index != NONE && actor->external_orders.conversation_attention_unit_index != NONE)
	{
		struct direction_specification direction;
		long prop_index = prop_get_active_by_unit_index(actor_index, actor->external_orders.conversation_attention_unit_index);

		if (prop_index != NONE)
		{
			direction.type = 1;
			direction.prop_index = prop_index;
		}
		else
		{
			direction.type = 3;
			unit_get_head_position(actor->external_orders.conversation_attention_unit_index, &direction.point);
		}

		actor_look_secondary(actor_index, 7, 5, &direction);
	}
}

void actor_conversation_end(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->external_orders.conversation_index != NONE)
	{
		ai_conversation_finish(actor->external_orders.conversation_index, FALSE, FALSE);
	}
}

void action_converse_end(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->external_orders.conversation_index != NONE)
	{
		ai_conversation_finish(actor->external_orders.conversation_index, FALSE, FALSE);
	}
}
