/*
PROPS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "units/units.h"
#include "units/unit_definitions.h"
#include "ai/actor_looking.h"
#include "ai/actor_perception.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\props.c"

enum
{
	MAXIMUM_NUMBER_OF_PROPS = 0x300
};

/* ---------- prototypes */

static void prop_add(long actor_index, long unit_index, long prop_index);
static void prop_remove(long actor_index, long prop_index);

/* ---------- globals */

struct data_array *prop_data;

/* ---------- code */

void props_initialize(
	void)
{
	prop_data = game_state_data_new("prop", MAXIMUM_NUMBER_OF_PROPS, sizeof(struct prop_datum));
	match_assert(THIS_FILE, 36, prop_data);

	return;
}

void props_dispose(
	void)
{
	return;
}

void props_initialize_for_new_map(
	void)
{
	data_make_valid(prop_data);

	return;
}

void props_dispose_from_old_map(
	void)
{
	data_make_invalid(prop_data);

	return;
}

static void prop_add(
	long actor_index,
	long unit_index,
	long prop_index)
{
	static long last_error_time = NONE;

	if (prop_index == NONE)
	{
#ifdef DEBUG
		long time = game_time_get();

		if (last_error_time == NONE || time >= last_error_time + 30 * TICKS_PER_SECOND)
		{
			error(2, "AI knowledge database (%d entries) is full (warns once every 30 sec)", MAXIMUM_NUMBER_OF_PROPS);
			last_error_time = time;
		}
#endif
	}
	else
	{
		struct actor_datum *actor = actor_get(actor_index);
		struct prop_datum *prop = prop_get(prop_index);

		prop->owner_actor_index = actor_index;
		prop->unit_effect = NONE;
		prop->ticks_since_damage = NONE;
		prop->unit_index = unit_index;
		prop->currently_damaging_me = FALSE;
		prop->damage_inflicted_on_me = 0.0f;
		prop->ticks_since_definitely_located = NONE;
		prop->definitely_located = FALSE;
		prop->definite_knowledge_source_actor = NONE;
		prop->last_perceived_time = NONE;
		prop->last_visible_time = NONE;
		prop->orphan_corpse_cheated = FALSE;
		prop->actor_index = NONE;
		prop->orphan_prop_index = NONE;
		prop->required_ticks = 0;
		prop->last_unreachable_time = NONE;

		if (unit_index != NONE)
		{
			struct unit_datum *prop_unit = unit_get(unit_index);
			struct unit_definition *prop_unit_definition = unit_definition_get(prop_unit->definition_index);

			match_assert(THIS_FILE, 232, unit_index != actor->meta.unit_index);
			match_assert(THIS_FILE, 233, prop_unit->object.type == _object_type_biped);

			prop->team_index = prop_unit->object.owner_team_index;
			prop->enemy = game_team_is_enemy(actor->meta.team_index, prop->team_index);
			prop->ally = game_team_is_ally(actor->meta.team_index, prop->team_index);
			prop->ally_status_changed = game_team_ally_status_changed(actor->meta.team_index, prop->team_index);
			prop->dead = TEST_FLAG(prop_unit->object.damage_flags, _object_dead_bit);
			prop->suicide_radius = prop_unit_definition->unit.ai_danger_radius;
			prop->really_dead = prop->dead && prop_unit->unit.feign_death_timer == 0;
			prop->dead_ticks = prop->dead ? 1000 : 0;
			prop->player = prop_unit->object.owner_player_index != NONE;

			if (prop_unit->unit.swarm_actor_index != NONE)
			{
				prop->swarm = TRUE;
				prop->actor_index = prop_unit->unit.swarm_actor_index;
				prop->swarm_unit_selected_time = game_time_get();
			}
			else
			{
				prop->actor_index = prop_unit->unit.actor_index;
			}

			if (prop->player)
			{
				prop->type = _actor_type_player;
			}
			else if (prop->actor_index != NONE)
			{
				struct actor_datum *prop_actor = actor_get(prop->actor_index);

				prop->type = prop_actor->meta.type;
			}
			else
			{
				prop->type = NONE;
			}
		}

		prop->next_prop_index = actor->meta.first_prop_index;
		actor->meta.first_prop_index = prop_index;
	}

	return;
}

static long prop_new_blank(
	long actor_index)
{
	long prop_index = datum_new(prop_data);

	prop_add(actor_index, NONE, prop_index);

	return prop_index;
}

static void prop_remove(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop;
	long *next_prop_index_reference;

	match_assert(THIS_FILE, 411, actor->target.target_prop_index != prop_index);
	match_assert(THIS_FILE, 414, !((actor->control.secondary_look_type != _secondary_look_none) && (actor->control.secondary_look_direction.type == _direction_specification_prop) && (actor->control.secondary_look_direction.prop_index == prop_index)));
	match_assert(THIS_FILE, 417, !((actor->control.idle_major_active) && (actor->control.idle_major_direction.type == _direction_specification_prop) && (actor->control.idle_major_direction.prop_index == prop_index)));
	match_assert(THIS_FILE, 420, !((actor->control.idle_minor_active) && (actor->control.idle_minor_direction.type == _direction_specification_prop) && (actor->control.idle_minor_direction.prop_index == prop_index)));

	next_prop_index_reference = &actor->meta.first_prop_index;

	while (TRUE)
	{
		prop = prop_get(*next_prop_index_reference);

		if (*next_prop_index_reference == prop_index)
		{
			break;
		}

		next_prop_index_reference = &prop->next_prop_index;
	}

	*next_prop_index_reference = prop->next_prop_index;

	return;
}

void prop_iterator_new(
	struct prop_iterator *iterator,
	long actor_index)
{
	iterator->next_index = actor_get(actor_index)->meta.first_prop_index;

	return;
}

struct prop_datum *prop_iterator_next(
	struct prop_iterator *iterator)
{
	struct prop_datum *prop = NULL;

	iterator->index = iterator->next_index;

	if (iterator->index != NONE)
	{
		prop = prop_get(iterator->index);
		iterator->next_index = prop->next_prop_index;
	}

	return prop;
}

long prop_new_unacknowledged(
	long actor_index,
	long unit_index,
	boolean enemy)
{
	long best_prop_index = NONE;
	long best_tracked_prop_index = NONE;
	real best_distance = REAL_MAX;
	real best_tracked_distance = REAL_MAX;
	short count = 0;
	struct prop_iterator iterator;
	struct prop_datum *prop;
	long prop_index;

	prop_iterator_new(&iterator, actor_index);

	while (prop = prop_iterator_next(&iterator))
	{
		if ((prop->state < 4 || prop->state > 5) && prop->orphan_prop_index == NONE)
		{
			boolean tracked = FALSE;

			if (!actor_perception_desire_prop(actor_index, NONE, prop->unit_index, prop->actor_index, prop->in_use, prop->player,
				prop->enemy, prop->dead, prop->dead_ticks, prop->suicide_radius, prop->distance * prop->distance, prop->required_ticks, &tracked))
			{
				if (prop->distance < best_distance)
				{
					best_prop_index = iterator.index;
					best_distance = prop->distance;
				}
			}
			else if (prop->enemy == enemy)
			{
				count++;

				if (tracked && prop->distance < best_tracked_distance)
				{
					best_tracked_prop_index = iterator.index;
					best_tracked_distance = prop->distance;
				}
			}
		}
	}

	prop_index = best_prop_index != NONE ? best_prop_index : (best_tracked_prop_index != NONE && count >= (short)(enemy ? 6 : 4)) ? best_tracked_prop_index : NONE;

	if (prop_index == NONE)
	{
		prop_index = datum_new(prop_data);
	}
	else
	{
		short identifier;

		prop = prop_get(prop_index);

		match_assert(THIS_FILE, 158, prop->orphan_prop_index == NONE);
		match_assert(THIS_FILE, 159, prop->parent_prop_index == NONE);

		actor_switch_props(actor_index, prop_index, NONE);
		prop_remove(actor_index, prop_index);

		identifier = prop->identifier;
		csmemset(prop, 0, sizeof(struct prop_datum));
		prop->identifier = identifier;
	}

	prop_add(actor_index, unit_index, prop_index);

	return prop_index;
}

static void prop_setup_orphan(
	long actor_index,
	long orphan_prop_index,
	long prop_index)
{
	struct prop_datum *prop = prop_get(prop_index);
	struct prop_datum *orphan_prop = prop_get(orphan_prop_index);
	short saved_identifier = orphan_prop->identifier;
	long saved_owner_actor_index = orphan_prop->owner_actor_index;
	long saved_next_prop_index = orphan_prop->next_prop_index;
	long saved_parent_prop_index = orphan_prop->parent_prop_index;

	csmemcpy(orphan_prop, prop, sizeof(struct prop_datum));

	orphan_prop->identifier = saved_identifier;
	orphan_prop->owner_actor_index = saved_owner_actor_index;
	orphan_prop->next_prop_index = saved_next_prop_index;
	orphan_prop->parent_prop_index = saved_parent_prop_index;

	orphan_prop->state = 4;
	orphan_prop->orphan_lifespan_ticks = 30 * TICKS_PER_SECOND;
	orphan_prop->orphan_inspection_ticks = 0;
	orphan_prop->tried_to_uncover = FALSE;
	orphan_prop->tried_to_search = FALSE;
	orphan_prop->abandoned_search = FALSE;

	vector_from_points3d(&orphan_prop->last_perceived_body_position, &orphan_prop->body_position, &orphan_prop->orphan_hint_vector);
	orphan_prop->velocity = *global_zero_vector3d;
	orphan_prop->quantized_speed = 0;

	return;
}

long prop_orphan_transition(
	long actor_index,
	long parent_prop_index)
{
	long orphan_prop_index = prop_new_blank(actor_index);

	if (orphan_prop_index != NONE)
	{
		struct prop_datum *parent_prop = prop_get(parent_prop_index);
		struct prop_datum *orphan_prop = prop_get(orphan_prop_index);

		match_assert(THIS_FILE, 341, parent_prop->owner_actor_index == actor_index);
		match_assert(THIS_FILE, 342, parent_prop->orphan_prop_index == NONE);

		prop_setup_orphan(actor_index, orphan_prop_index, parent_prop_index);

		parent_prop->orphan_prop_index = orphan_prop_index;
		orphan_prop->parent_prop_index = parent_prop_index;
	}

	return orphan_prop_index;
}

long prop_orphan_from_friend(
	long actor_index,
	long unacknowledged_prop_index,
	long friend_acknowledged_prop_index)
{
	long orphan_prop_index = prop_new_blank(actor_index);

	if (orphan_prop_index != NONE)
	{
		struct prop_datum *parent_prop = prop_get(unacknowledged_prop_index);
		struct prop_datum *orphan_prop = prop_get(orphan_prop_index);
		struct prop_datum *friend_prop = prop_get(friend_acknowledged_prop_index);

		match_assert(THIS_FILE, 365, parent_prop->owner_actor_index == actor_index);
		match_assert(THIS_FILE, 366, parent_prop->orphan_prop_index == NONE);

		prop_setup_orphan(actor_index, orphan_prop_index, friend_acknowledged_prop_index);

		parent_prop->orphan_prop_index = orphan_prop_index;
		orphan_prop->parent_prop_index = unacknowledged_prop_index;

		if (friend_prop->state >= 4 && friend_prop->state <= 5)
		{
			orphan_prop->state = friend_prop->state;
		}
	}

	return orphan_prop_index;
}

void prop_orphan_update_information(
	long actor_index,
	long orphan_prop_index,
	long prop_index)
{
	prop_setup_orphan(actor_index, orphan_prop_index, prop_index);

	return;
}

void prop_delete(
	long actor_index,
	long prop_index)
{
	prop_remove(actor_index, prop_index);
	datum_delete(prop_data, prop_index);

	return;
}

long prop_get_active_by_unit_index(
	long actor_index,
	long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);
	long unit_actor_index = unit->unit.swarm_actor_index != NONE ? unit->unit.swarm_actor_index : unit->unit.actor_index;
	struct prop_iterator iterator;
	struct prop_datum *prop;
	long result = NONE;

	prop_iterator_new(&iterator, actor_index);

	while (prop = prop_iterator_next(&iterator))
	{
		if ((prop->state < 0 || prop->state > 1) &&
			(prop->unit_index == unit_index ||
			(prop->swarm && prop->actor_index != NONE && prop->actor_index == unit_actor_index)))
		{
			result = iterator.index;
			break;
		}
	}

	return result;
}

long prop_get_base_by_unit_index(
	long actor_index,
	long unit_index,
	boolean allow_new,
	boolean full_status_update)
{
	long result = NONE;

	if (unit_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);
		struct unit_datum *unit = unit_get(unit_index);
		long unit_actor_index;

		if (unit->unit.swarm_actor_index != NONE)
		{
			unit_actor_index = unit->unit.swarm_actor_index;
		}
		else
		{
			unit_actor_index = unit->unit.actor_index;
		}

		if (unit->object.type == _object_type_biped && unit_actor_index != actor_index)
		{
			struct prop_iterator iterator;
			struct prop_datum *prop;

			prop_iterator_new(&iterator, actor_index);

			while ((prop = prop_iterator_next(&iterator)) != NULL)
			{
				if (prop->unit_index == unit_index ||
					(prop->swarm && prop->actor_index != NONE && prop->actor_index == unit_actor_index))
				{
					result = prop->parent_prop_index == NONE ? iterator.index : prop->parent_prop_index;

					break;
				}
			}

			if (result == NONE && allow_new && actor->meta.active)
			{
				boolean enemy = game_team_is_enemy(actor->meta.team_index, unit->object.owner_team_index);

				result = prop_new_unacknowledged(actor_index, unit_index, enemy);

				if (result != NONE)
				{
					struct actor_position_data sense_position;

					prop = prop_get(result);
					prop_position_refresh(actor_index, result, &sense_position, FALSE, full_status_update);

					prop->required_ticks = 30;
					prop->delay_requirement_decision = TRUE;

					if (full_status_update)
					{
						prop_status_refresh(actor_index, result, &sense_position);

						if (prop->perception >= 2)
						{
							boolean expected = actor_expected_acknowledgement(actor_index, result);

							prop->state = 3;
							actor_perception_acknowledge(actor_index, result, FALSE, expected);
						}
					}
				}
			}
		}
	}

	return result;
}
