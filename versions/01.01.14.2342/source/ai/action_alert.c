/*
ACTION_ALERT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_alert.c"

/* ---------- prototypes */

static short action_alert_next_position(long actor_index, short move_position_order, short move_position_index, boolean *increasing);

/* ---------- code */

boolean action_alert_setup(
	long actor_index,
	short move_position_order,
	short move_position_index,
	struct alert_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 35, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	if (actor->meta.swarm)
	{
		move_position_order = 0;
	}

	state_data->move_position_order = move_position_order;
	state_data->target_move_position_index = NONE;
	state_data->pending_move_position_index = move_position_index;
	state_data->move_position_increasing = TRUE;
	state_data->wait_ticks = 0;
	state_data->must_play_animation = FALSE;

	return TRUE;
}

void action_alert_begin(
	long actor_index)
{
}

void action_alert_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);

	actor->orders.look.idle_look_type = 1;

	if (actor_definition->flags & FLAG(6))
	{
		actor->orders.move.stationary_crouch = TRUE;
		actor->orders.move.moving_crouch = TRUE;
	}
}

void action_alert_flush_position_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct alert_state_data *state_data = &actor->state.action_data.alert;

	state_data->target_move_position_index = NONE;
	state_data->pending_move_position_index = NONE;
}

void action_alert_flush_structure_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct alert_state_data *state_data = &actor->state.action_data.alert;

	state_data->target_position_definition.cluster_index = NONE;
	state_data->target_position_definition.surface_index = NONE;
}

void action_alert_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct alert_state_data *state_data = &actor->state.action_data.alert;

	if (!actor->meta.dormant && state_data->target_move_position_index != NONE)
	{
		real distance_squared = distance_squared3d(&actor->input.position.body_position, &state_data->target_position_definition.position);

		match_assert(THIS_FILE, 174, !actor->meta.swarm);

		if (actor_path_at_destination(actor_index) || distance_squared < 0.25f)
		{
			if (state_data->wait_ticks > 0)
			{
				state_data->wait_ticks--;
			}

			if (state_data->must_play_animation)
			{
				if (state_data->target_position_definition.animation_reference_index != NONE)
				{
					struct ai_animation_reference_definition *animation = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_animation_references, state_data->target_position_definition.animation_reference_index, struct ai_animation_reference_definition);
					long animation_graph_index = animation->animation_graph.index;

					if (animation_graph_index == NONE)
					{
						struct unit_definition *unit_definition = (struct unit_definition *)tag_get('unit', unit_get(actor->meta.unit_index)->definition_index);

						animation_graph_index = unit_definition->object.animation_graph.index;
					}

					unit_start_user_animation(actor->meta.unit_index, animation_graph_index, animation->animation_name, TRUE);
				}

				state_data->must_play_animation = FALSE;
			}
		}
	}
}

static short action_alert_next_position(
	long actor_index,
	short move_position_order,
	short current_position_index,
	boolean *direction_increasing)
{
	struct actor_datum *actor = actor_get(actor_index);
	short new_position_index = NONE;

	if (!actor->input.vehicle_passenger && move_position_order != 0)
	{
		if (actor->meta.encounter_index != NONE)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, actor->meta.squad_index, struct squad_definition);

			match_assert(THIS_FILE, 275, !actor->meta.swarm);

			if (move_position_order == 1 && current_position_index != NONE)
			{
				new_position_index = current_position_index;
			}
			else
			{
				unsigned long invalid_move_positions[1];
				boolean at_least_one_valid_move_position = FALSE;
				short move_position_index;

				csmemset(invalid_move_positions, 0, sizeof(invalid_move_positions));

				for (move_position_index = 0; move_position_index < squad_definition->move_positions.count; move_position_index++)
				{
					struct move_position_definition *position = TAG_BLOCK_GET_ELEMENT(&squad_definition->move_positions, move_position_index, struct move_position_definition);
					boolean valid = TRUE;
					struct prop_iterator iterator;
					struct prop_datum *prop;

					if (move_position_index == current_position_index)
					{
						valid = FALSE;
					}

					if (current_position_index != NONE && distance_squared3d(&actor->input.position.body_position, &position->position) < 0.25f)
					{
						valid = FALSE;
					}

					if (position->sequence_id && position->sequence_id != actor->state.noncombat_sequence_id)
					{
						valid = FALSE;
					}

					prop_iterator_new(&iterator, actor_index);
					while (prop = prop_iterator_next(&iterator))
					{
						if (prop->state >= 2 && prop->state <= 3 && distance_squared3d(&prop->body_position, &position->position) < 0.25f)
						{
							valid = FALSE;
							break;
						}
					}

					if (valid)
					{
						at_least_one_valid_move_position = TRUE;
					}
					else
					{
						BIT_VECTOR_SET_FLAG(invalid_move_positions, move_position_index, TRUE);
					}
				}

				if (!at_least_one_valid_move_position)
				{
					new_position_index = NONE;
				}
				else if (move_position_order == 5)
				{
					new_position_index = choose_random_array_element(squad_definition->move_positions.address, sizeof(struct move_position_definition), (short)squad_definition->move_positions.count, offsetof(struct move_position_definition, weight), invalid_move_positions);
				}
				else
				{
					short next_position_index = current_position_index;

					if (next_position_index < 0 || next_position_index >= squad_definition->move_positions.count)
					{
						next_position_index = 0;
					}

					do
					{
						boolean forward = TRUE;

						switch (move_position_order)
						{
						case 2:
							forward = TRUE;
							break;

						case 3:
							if (next_position_index == 0)
							{
								forward = TRUE;
							}
							else if (next_position_index == squad_definition->move_positions.count - 1)
							{
								forward = FALSE;
							}
							else
							{
								forward = direction_increasing ? *direction_increasing : TRUE;
							}
							break;

						case 4:
							forward = (boolean)(game_time_get() & 1);
							break;
						}

						if (direction_increasing)
						{
							*direction_increasing = forward;
						}

						if (forward)
						{
							next_position_index++;
							if (next_position_index >= squad_definition->move_positions.count)
							{
								next_position_index = 0;
							}
						}
						else
						{
							next_position_index--;
							if (next_position_index < 0)
							{
								next_position_index = (short)squad_definition->move_positions.count - 1;
							}
						}
					}
					while (BIT_VECTOR_TEST_FLAG(invalid_move_positions, next_position_index));

					new_position_index = next_position_index;
				}
			}
		}
	}
	else
	{
		new_position_index = NONE;
	}

	return new_position_index;
}

boolean action_alert_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct alert_state_data *state_data = &actor->state.action_data.alert;

	if (state_data->move_position_order != 0 && state_data->pending_move_position_index == NONE)
	{
		boolean at_position = TRUE;

		match_assert(THIS_FILE, 71, !actor->meta.swarm);

		if (state_data->target_move_position_index != NONE && actor_path_has_path(actor_index))
		{
			real distance_squared = distance_squared3d(&actor->input.position.body_position, &state_data->target_position_definition.position);
			real tolerance = actor_destination_tolerance(actor_index);

			tolerance = MAX(tolerance, 0.5f);

			if (distance_squared > tolerance * tolerance)
			{
				at_position = FALSE;
			}
		}

		if (at_position &&
			state_data->wait_ticks <= 0 &&
			!state_data->must_play_animation &&
			unit_get(actor->meta.unit_index)->unit.animation.state != 28)
		{
			state_data->pending_move_position_index = action_alert_next_position(actor_index, state_data->move_position_order, state_data->target_move_position_index, &state_data->move_position_increasing);
		}
	}

	if (actor->meta.timeslice && !actor->meta.dormant && state_data->pending_move_position_index != NONE)
	{
		boolean moved = FALSE;

		match_assert(THIS_FILE, 120, !actor->meta.swarm);

		if (actor->meta.encounter_index != NONE)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, actor->meta.squad_index, struct squad_definition);

			if (state_data->pending_move_position_index >= 0 && state_data->pending_move_position_index < squad_definition->move_positions.count)
			{
				struct move_position_definition *position = TAG_BLOCK_GET_ELEMENT(&squad_definition->move_positions, state_data->pending_move_position_index, struct move_position_definition);
				real wait_ticks = real_random_range(position->time_lower_bound, position->time_upper_bound) * TICKS_PER_SECOND;

				state_data->target_move_position_index = state_data->pending_move_position_index;
				state_data->pending_move_position_index = NONE;
				state_data->target_position_definition = *position;
				state_data->wait_ticks = (short)wait_ticks;
				state_data->must_play_animation = TRUE;

				if (actor_move_to_move_position(actor_index, state_data->target_move_position_index))
				{
					moved = TRUE;
				}
			}
		}

		if (!moved)
		{
			state_data->target_move_position_index = state_data->pending_move_position_index;
			state_data->pending_move_position_index = NONE;
			state_data->wait_ticks = 0;
			state_data->must_play_animation = FALSE;
		}
	}

	return FALSE;
}
