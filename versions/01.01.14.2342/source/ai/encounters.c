/*
ENCOUNTERS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "tag_files/tag_groups.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "saved_games/game_state.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/game_allegiance.h"
#include "game/players.h"
#include "editor/editor_stubs.h"
#include "main/console.h"
#include "objects/objects.h"
#include "units/units.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/props.h"
#include "ai/encounters.h"

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\encounters.c"

/* ---------- constants */

enum
{
	MAXIMUM_ENCOUNTERS = 128,
	MAXIMUM_EXAMINED_PURSUIT_POSITIONS_PER_MAP = 256,
	MAXIMUM_FIRING_POSITIONS_PER_ENCOUNTER = 512,
	MAXIMUM_CLUSTER_BITS = 512,
	MAXIMUM_FOLLOW_TARGETS = 8,
	MAXIMUM_FIRING_POSITION_GROUPS = 26
};

enum
{
	_follow_target_players = 1,
	_follow_target_unit,
	_follow_target_ai
};

/* ---------- types */

struct post_combat_possibility
{
	long actor_index;
	real weight;
	long prop_index;
	long unit_index;
};

/* ---------- prototypes */

static void encounter_clear_pursuit(long encounter_index);
static long encounter_find_pursuit(long encounter_index, short firing_position_index, long history_start_time, boolean force_create);
static void squad_reset_starting_locations(long encounter_index, short squad_index);
static void encounter_new(struct encounter_definition *encounter_definition, short *squad_base, short *platoon_base);
static short squad_get_actor_type(struct squad_definition *squad_definition);
static void encounterless_deactivate(long actor_index);
static boolean encounter_activate(long encounter_index);
static void encounter_deactivate(long encounter_index);
static void encounters_test_activation(void);
static boolean encounter_post_combat_add_possibility(struct post_combat_possibility *possibility_array, long actor_index, real weight, long prop_index, long unit_index);
static void encounter_update_timers(long encounter_index);
static void encounter_update_squads(long encounter_index);
static boolean encounter_test_rule(long encounter_index, struct platoon_rule *rule);
static short encounter_post_combat_select_random_behavior(struct post_combat_possibility (*possibilities)[2], struct post_combat_possibility *selected_possibility);
static void encounter_post_combat(long encounter_index);
static boolean encounter_place_actor(long encounter_index, short squad_index, short variant_number, boolean spawn);
static void encounter_update_respawn(long encounter_index);
static void encounter_update_platoons(long encounter_index);
static void encounter_update_follow(long encounter_index);
static void encounter_control_actors(long encounter_index);

/* ---------- globals */

struct data_array *encounter_data;
struct data_array *pursuit_data;
struct squad_datum *squad_array;
struct platoon_datum *platoon_array;

static struct post_combat_possibility const global_empty_possibility = { NONE, 0.0f, NONE, NONE };
static short const global_post_combat_translation_table[NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES] = { 9, 7, 8, 10 };

/* ---------- public code */

void encounters_initialize(
	void)
{
	encounter_data = game_state_data_new("encounter", MAXIMUM_ENCOUNTERS, sizeof(struct encounter_datum));
	match_assert(THIS_FILE, 110, encounter_data);
	squad_array = (struct squad_datum *)game_state_malloc("squad", "squad", MAXIMUM_SQUADS_PER_MAP * sizeof(struct squad_datum));
	match_assert(THIS_FILE, 113, squad_array);
	platoon_array = (struct platoon_datum *)game_state_malloc("platoon", "platoon", MAXIMUM_PLATOONS_PER_MAP * sizeof(struct platoon_datum));
	match_assert(THIS_FILE, 116, platoon_array);
	pursuit_data = game_state_data_new("ai pursuit", MAXIMUM_EXAMINED_PURSUIT_POSITIONS_PER_MAP, sizeof(struct pursuit_datum));
	match_assert(THIS_FILE, 119, pursuit_data);

	return;
}

void encounters_dispose(
	void)
{
	return;
}

void encounters_dispose_from_old_map(
	void)
{
	data_make_invalid(encounter_data);
	data_make_invalid(pursuit_data);

	return;
}

void encounter_compute_activation_cluster_bit_vector(
	long encounter_index,
	boolean update_actor_dormancy,
	long bit_vector_size,
	dword const *active_area,
	dword *bit_vector)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	long squads_with_moving_actors = 0;
	long firing_position_groups = 0;
	long actor_index;

	match_assert(THIS_FILE, 355, structure_bsp->clusters.count <= bit_vector_size);
	csmemset(bit_vector, 0, BIT_VECTOR_SIZE_IN_BYTES(structure_bsp->clusters.count));

	actor_index = encounter->first_actor_index;
	while (actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);
		boolean actor_desires_dormancy = TRUE;

		if (actor->meta.swarm)
		{
			long unit_index = actor->meta.swarm_unit_index;

			while (unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);
				long object_index = object_get_ultimate_parent(unit_index);
				short cluster_index = object_get(object_index)->object.location.cluster_index;

				if (cluster_index != NONE)
				{
					match_assert(THIS_FILE, 382, (cluster_index >= 0) && (cluster_index < bit_vector_size));
					BIT_VECTOR_SET_FLAG(bit_vector, cluster_index, TRUE);
					if (active_area && BIT_VECTOR_TEST_FLAG(active_area, cluster_index))
					{
						actor_desires_dormancy = FALSE;
					}
				}
				unit_index = unit->unit.swarm_next_unit_index;
			}
		}
		else
		{
			struct unit_datum *unit = unit_get(actor->meta.unit_index);
			long object_index = object_get_ultimate_parent(actor->meta.unit_index);
			short cluster_index = object_get(object_index)->object.location.cluster_index;

			if (cluster_index != NONE)
			{
				match_assert(THIS_FILE, 408, (cluster_index >= 0) && (cluster_index < bit_vector_size));
				BIT_VECTOR_SET_FLAG(bit_vector, cluster_index, TRUE);
				if (active_area && BIT_VECTOR_TEST_FLAG(active_area, cluster_index))
				{
					actor_desires_dormancy = FALSE;
				}
			}

			if (encounter->active)
			{
				if (actor->state.mode == 3)
				{
					if (actor->state.combat_status >= 2)
					{
						firing_position_groups |= actor_get_firing_position_group(actor_index, 5, TRUE);
					}
					if (actor->state.action == _actor_action_guard || actor->state.action == _actor_action_flee)
					{
						firing_position_groups |= actor_get_firing_position_group(actor_index, 4, FALSE);
					}
					else if (actor->state.action == _actor_action_fight || actor->state.action == _actor_action_uncover)
					{
						firing_position_groups |= actor_get_firing_position_group(actor_index, 0, FALSE);
					}
				}
				else if (actor->state.mode == 2)
				{
					if (actor->state.action_data.alert.move_position_order)
					{
						squads_with_moving_actors |= FLAG(actor->meta.squad_index);
					}
				}

				if (actor->target.target_prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(actor->target.target_prop_index);
					short cluster_index = prop->body_location.cluster_index;

					if (cluster_index != NONE)
					{
						match_assert(THIS_FILE, 448, (cluster_index >= 0) && (cluster_index < bit_vector_size));
						BIT_VECTOR_SET_FLAG(bit_vector, cluster_index, TRUE);
					}
				}
			}
		}

		if (update_actor_dormancy)
		{
			if (encounter_get_squad(encounter, actor->meta.squad_index)->disable_dormant)
			{
				actor_desires_dormancy = FALSE;
			}
			actor->meta.dormant_desire = actor_desires_dormancy;
		}

		actor_index = actor->meta.next_actor_index;
	}

	if (firing_position_groups)
	{
		short firing_position_index;

		for (firing_position_index = 0; firing_position_index < encounter_definition->firing_positions.count; firing_position_index++)
		{
			struct firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, firing_position_index, struct firing_position_definition);

			if (firing_position->cluster_index != NONE && (firing_position_groups & FLAG(firing_position->group_index)))
			{
				match_assert(THIS_FILE, 487, (firing_position->cluster_index >= 0) && (firing_position->cluster_index < bit_vector_size));
				BIT_VECTOR_SET_FLAG(bit_vector, firing_position->cluster_index, TRUE);
			}
		}
	}

	if (squads_with_moving_actors)
	{
		short squad_index;

		for (squad_index = 0; squad_index < encounter_definition->squads.count; squad_index++)
		{
			if (squads_with_moving_actors & FLAG(squad_index))
			{
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);
				short move_position_index;

				for (move_position_index = 0; move_position_index < squad_definition->move_positions.count; move_position_index++)
				{
					struct move_position_definition *move_position = TAG_BLOCK_GET_ELEMENT(&squad_definition->move_positions, move_position_index, struct move_position_definition);

					if (move_position->cluster_index != NONE)
					{
						match_assert(THIS_FILE, 511, (move_position->cluster_index >= 0) && (move_position->cluster_index < bit_vector_size));
						BIT_VECTOR_SET_FLAG(bit_vector, move_position->cluster_index, TRUE);
					}
				}
			}
		}
	}

	return;
}

void encounter_detach_actor(
	long actor_index,
	boolean died)
{
	if (ai_globals->ai_initialized_for_map)
	{
		struct actor_datum *actor = actor_get(actor_index);

		if (actor->meta.encounter_index != NONE)
		{
			struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);
			long *actor_index_reference = &encounter->first_actor_index;

			for (; *actor_index_reference != actor_index; actor_index_reference = &actor_get(*actor_index_reference)->meta.next_actor_index)
			{
				match_assert(THIS_FILE, 544, *actor_index_reference!=NONE);
			}
			*actor_index_reference = actor->meta.next_actor_index;

			if (!died)
			{
				struct squad_datum *squad = encounter_get_squad(encounter, actor->meta.squad_index);

				match_assert(THIS_FILE, 556, encounter->original_count > 0);
				encounter->original_count--;
				if (actor->meta.unique_leader)
				{
					match_assert(THIS_FILE, 561, encounter->unique_leader_count > 0);
					encounter->unique_leader_count--;
				}
				match_assert(THIS_FILE, 565, squad->original_count > 0);
				squad->original_count--;
				if (actor->meta.platoon_index != NONE)
				{
					struct platoon_datum *platoon = encounter_get_platoon(encounter, actor->meta.platoon_index);

					match_assert(THIS_FILE, 573, platoon->original_count > 0);
					platoon->original_count--;
				}
			}

			actor->meta.next_actor_index = NONE;
			actor->meta.encounter_index = NONE;
			actor->meta.platoon_index = NONE;
			actor->meta.squad_index = NONE;
			encounter->status_dirty = TRUE;
		}
	}

	return;
}

void encounter_attach_unit(
	long encounter_index,
	long unit_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.swarm_actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(unit->unit.swarm_actor_index);

		match_assert(THIS_FILE, 603, actor->meta.encounter_index == encounter_index);
	}
	else
	{
		struct actor_datum *actor = actor_get(unit->unit.actor_index);

		match_assert(THIS_FILE, 609, actor->meta.encounter_index == encounter_index);
		match_assert(THIS_FILE, 610, actor->meta.unit_index == unit_index);
	}

	if (!game_engine_running() && encounter->team_index == 0)
	{
		encounter->team_index = unit->object.owner_team_index;
		if (encounter->first_actor_index != NONE)
		{
			ai_update_team_status();
		}
	}

	return;
}

void encounterless_attach_actor(
	long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		struct actor_datum *actor = actor_get(actor_index);

		match_assert(THIS_FILE, 758, actor->meta.encounter_index==NONE);
		match_assert(THIS_FILE, 759, !actor->meta.encounterless);

		actor->meta.next_actor_index = ai_globals->first_encounterless_actor_index;
		ai_globals->first_encounterless_actor_index = actor_index;
		actor->meta.encounterless = TRUE;
		actor->meta.encounterless_active_timer = actor->meta.active ? 90 : 0;
		actor_flush_position_indices(actor_index);
	}

	return;
}

void encounterless_detach_actor(
	long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		struct actor_datum *actor = actor_get(actor_index);
		long *actor_index_reference;

		match_assert(THIS_FILE, 782, actor->meta.encounterless);
		match_assert(THIS_FILE, 783, actor->meta.encounter_index == NONE);
		match_assert(THIS_FILE, 784, actor->meta.squad_index == NONE);
		match_assert(THIS_FILE, 785, actor->meta.platoon_index == NONE);

		actor_index_reference = &ai_globals->first_encounterless_actor_index;
		for (; *actor_index_reference != actor_index; actor_index_reference = &actor_get(*actor_index_reference)->meta.next_actor_index)
		{
			match_assert(THIS_FILE, 796, *actor_index_reference!=NONE);
		}
		*actor_index_reference = actor->meta.next_actor_index;

		actor->meta.encounterless = FALSE;
		actor->meta.next_actor_index = NONE;
		actor->meta.force_active = FALSE;
	}

	return;
}

long encounter_get_by_name(
	char const *name)
{
	long result = NONE;
	struct scenario *scenario = global_scenario_get();

	if (scenario)
	{
		long encounter_index;

		for (encounter_index = 0; encounter_index < scenario->ai_encounters.count; encounter_index++)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, encounter_index, struct encounter_definition);

			if (!csstrncmp(encounter_definition->name, name, sizeof(encounter_definition->name)))
			{
				result = encounter_index;
				break;
			}
		}
	}

	return result;
}

void encounter_iterator_new(
	struct encounter_iterator *iterator,
	boolean active_only)
{
	if (ai_globals->ai_initialized_for_map)
	{
		data_iterator_new(&iterator->encounter_iterator, encounter_data);
		iterator->active_only = active_only;
	}

	return;
}

struct encounter_datum *encounter_iterator_next(
	struct encounter_iterator *iterator)
{
	struct encounter_datum *encounter = NULL;

	if (ai_globals->ai_initialized_for_map)
	{
		while ((encounter = (struct encounter_datum *)data_iterator_next(&iterator->encounter_iterator)) != NULL && iterator->active_only && !encounter->active)
		{
		}
		iterator->index = iterator->encounter_iterator.index;
	}

	return encounter;
}

void encounter_actor_iterator_new(
	struct encounter_actor_iterator *iterator,
	long encounter_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->encounter_index = encounter_index;
		iterator->index = NONE;
		if (encounter_index == NONE)
		{
			iterator->next_index = ai_globals->first_encounterless_actor_index;
		}
		else
		{
			iterator->next_index = encounter_get(encounter_index)->first_actor_index;
		}
	}

	return;
}

struct actor_datum *encounter_actor_iterator_next(
	struct encounter_actor_iterator *iterator)
{
	struct actor_datum *actor = NULL;

	if (ai_globals->ai_initialized_for_map)
	{
		iterator->index = iterator->next_index;
		if (iterator->index != NONE)
		{
			actor = actor_get(iterator->index);
			iterator->next_index = actor->meta.next_actor_index;
		}
	}

	return actor;
}

struct actor_datum *encounter_actor_iterator_prev(
	struct encounter_actor_iterator *iterator)
{
	struct actor_datum *actor = NULL;

	if (ai_globals->ai_initialized_for_map)
	{
		long actor_index = encounter_get(iterator->encounter_index)->first_actor_index;
		long previous_actor_index = NONE;

		while (actor_index != iterator->index && actor_index != NONE)
		{
			previous_actor_index = actor_index;
			actor = actor_get(actor_index);
			actor_index = actor->meta.next_actor_index;
		}
		if (actor_index != iterator->index)
		{
			return NULL;
		}
		iterator->next_index = actor_index;
		iterator->index = previous_actor_index;
	}

	return actor;
}

void actor_iterator_new(
	struct actor_iterator *iterator,
	boolean active_only)
{
	if (ai_globals->ai_initialized_for_map)
	{
		data_iterator_new(&iterator->encounter_iterator, encounter_data);
		iterator->iterated_encounterless_list = FALSE;
		iterator->next_index = NONE;
		iterator->index = NONE;
		iterator->active_only = active_only;
	}

	return;
}

struct actor_datum *actor_iterator_next(
	struct actor_iterator *iterator)
{
	struct actor_datum *actor = NULL;

	if (ai_globals->ai_initialized_for_map)
	{
		while (iterator->next_index == NONE)
		{
			struct encounter_datum *encounter = (struct encounter_datum *)data_iterator_next(&iterator->encounter_iterator);

			if (!encounter)
			{
				if (!iterator->iterated_encounterless_list)
				{
					iterator->next_index = ai_globals->first_encounterless_actor_index;
					iterator->iterated_encounterless_list = TRUE;
				}
				break;
			}
			if (!iterator->active_only || encounter->active)
			{
				iterator->next_index = encounter->first_actor_index;
			}
		}

		while (!actor && (iterator->index = iterator->next_index) != NONE)
		{
			actor = actor_get(iterator->index);
			iterator->next_index = actor->meta.next_actor_index;
			if (iterator->active_only && !actor->meta.active)
			{
				actor = NULL;
			}
		}
	}

	return actor;
}

static void encounter_clear_pursuit(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	long pursuit_index = encounter->first_pursuit_index;

	while (pursuit_index != NONE)
	{
		encounter->first_pursuit_index = pursuit_get(pursuit_index)->next_pursuit_index;
		datum_delete(pursuit_data, pursuit_index);
		pursuit_index = encounter->first_pursuit_index;
	}

	return;
}

static long encounter_find_pursuit(
	long encounter_index,
	short firing_position_index,
	long history_start_time,
	boolean force_create)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	long pursuit_index = encounter->first_pursuit_index;
	boolean stale = FALSE;

	while (pursuit_index != NONE)
	{
		struct pursuit_datum *pursuit = pursuit_get(pursuit_index);

		if (pursuit->firing_position_index == firing_position_index)
		{
			if (pursuit->last_examined_time < history_start_time)
			{
				stale = TRUE;
			}
			break;
		}
		pursuit_index = pursuit->next_pursuit_index;
	}

	if (pursuit_index == NONE && force_create)
	{
		pursuit_index = datum_new(pursuit_data);
		if (pursuit_index != NONE)
		{
			struct pursuit_datum *pursuit = pursuit_get(pursuit_index);

			pursuit->firing_position_index = firing_position_index;
			pursuit->next_pursuit_index = encounter->first_pursuit_index;
			encounter->first_pursuit_index = pursuit_index;
			stale = TRUE;
		}
#ifdef DEBUG
		else
		{
			error(_error_silent, "WARNING: too many actors searching, exceeded MAXIMUM_EXAMINED_PURSUIT_POSITIONS_PER_MAP (%d)", MAXIMUM_EXAMINED_PURSUIT_POSITIONS_PER_MAP);
		}
#endif
	}

	if (stale)
	{
		struct pursuit_datum *pursuit = pursuit_get(pursuit_index);

		pursuit->last_examined_time = NONE;
		pursuit->actor_count = 0;
		pursuit->next_actor_index_index = 0;
		csmemset(pursuit->actor_indices, NONE, sizeof(pursuit->actor_indices));
		if (!force_create)
		{
			pursuit_index = NONE;
		}
	}

	return pursuit_index;
}

void encounter_modify_pursuit_desires(
	long encounter_index,
	short squad_index,
	boolean *pursue_tenacious,
	short *group_pursuit_restriction,
	boolean *group_pursuit_controller,
	short *desired_target_search,
	short *desired_pursuit,
	short *desired_pursuit_search)
{
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);
	short searching = encounter_definition->searching;

	if (squad_definition->flags & FLAG(1))
	{
		searching = 1;
	}

	switch (searching)
	{
	case 2:
		*pursue_tenacious = TRUE;
		*desired_target_search = 0;
		*desired_pursuit = 0;
		*desired_pursuit_search = 0;
		*group_pursuit_controller = FALSE;
		break;
	case 1:
		*group_pursuit_restriction = 1;
		*desired_pursuit = 2;
		*desired_pursuit_search = 2;
		break;
	}

	return;
}

void encounter_determine_pursuit_availability(
	long encounter_index,
	long actor_index,
	short group_pursuit_restriction,
	boolean is_pursuit_controller,
	boolean *allow_target_uncover,
	boolean *allow_indefinite_target_uncover,
	boolean *allow_target_search,
	boolean *allow_pursuit,
	boolean *allow_pursuit_search,
	boolean *controlling_group_pursuit,
	boolean *controlled_by_group_pursuit,
	boolean *wait_after_pursuit)
{
	struct encounter_actor_iterator iterator;
	struct actor_datum *actor;
	short total_alerted;
	short total_searching_target;
	short total_pursuit;
	short total_uncovering_indefinite_target;
	short maximum_uncovering_indefinite_target;
	short maximum_searching_target;
	short maximum_pursuit_count;

	encounter_actor_iterator_new(&iterator, encounter_index);
	total_uncovering_indefinite_target = total_pursuit = total_searching_target = total_alerted = 0;
	while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
	{
		if (iterator.index != actor_index && actor->external_orders.pursuit_is_coordinator == is_pursuit_controller)
		{
			if (actor->state.action == _actor_action_uncover)
			{
				if (!actor->state.action_data.uncover.pursuit_location.type)
				{
					if (actor->state.combat_status < 3)
					{
						total_uncovering_indefinite_target++;
					}
				}
				else
				{
					total_pursuit++;
				}
			}
			else if (actor->state.action == _actor_action_search)
			{
				if (!actor->state.action_data.search.pursuit_location.type)
				{
					total_searching_target++;
				}
				else
				{
					total_pursuit++;
				}
			}
		}
		if (actor->state.mode == 3)
		{
			total_alerted++;
		}
	}

	maximum_uncovering_indefinite_target = 6;
	maximum_searching_target = 4;
	switch (group_pursuit_restriction)
	{
	case 1:
		maximum_pursuit_count = 0;
		break;
	case 2:
		maximum_pursuit_count = 999;
		break;
	default:
		maximum_pursuit_count = FLOOR(total_alerted / 3, 3);
		break;
	}

	actor = actor_get(actor_index);
	if (is_pursuit_controller)
	{
		actor->external_orders.pursuit_is_coordinator = *controlling_group_pursuit = actor_pursuit_find_nearby_actors(actor_index, TRUE) >= 2;
	}
	else
	{
		actor_pursuit_find_nearby_actors(actor_index, FALSE);
		*controlled_by_group_pursuit = actor->external_orders.pursuit_group_prop_index != NONE;
		actor->external_orders.pursuit_is_coordinator = FALSE;
	}

	*wait_after_pursuit = controlling_group_pursuit || controlled_by_group_pursuit;
	*allow_indefinite_target_uncover = total_uncovering_indefinite_target < maximum_uncovering_indefinite_target;
	*allow_target_search = total_searching_target < maximum_searching_target;
	*allow_pursuit = *allow_pursuit_search = total_pursuit < maximum_pursuit_count;

#ifdef DEBUG
	if (ai_debug.print_pursuit_checks &&
		encounter_index == ai_debug.selected_encounter_index &&
		(actor_index == ai_debug.selected_actor_index || ai_debug.selected_actor_index == NONE))
	{
		struct actor_datum *debug_actor = actor_get(actor_index);

		csprintf(temporary, "%s %04X: coord %d current %d/%d/%d max %d/%d/%d allow %c%c%c",
			actor_type_get_name(debug_actor->meta.type), DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index), is_pursuit_controller,
			total_uncovering_indefinite_target, total_searching_target, total_pursuit,
			maximum_uncovering_indefinite_target, maximum_searching_target, maximum_pursuit_count,
			*allow_indefinite_target_uncover ? 'Y' : 'N', *allow_target_search ? 'Y' : 'N', *allow_pursuit ? 'Y' : 'N');
		error(_error_silent, temporary);
		console_printf(FALSE, temporary);
	}
#endif

	return;
}

static void squad_reset_starting_locations(
	long encounter_index,
	short squad_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	struct squad_datum *squad = encounter_get_squad(encounter, squad_index);
	struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);
	short location_index;

	csmemset(squad->unused_locations, NONE, BIT_VECTOR_SIZE_IN_BYTES(squad_definition->starting_locations.count));
	for (location_index = 0; location_index < squad_definition->starting_locations.count; location_index++)
	{
		struct actor_starting_location_definition *location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, location_index, struct actor_starting_location_definition);

		if (location->flags & FLAG(0))
		{
			BIT_VECTOR_SET_FLAG(squad->required_locations, location_index, TRUE);
		}
	}

	return;
}

static void encounter_new(
	struct encounter_definition *encounter_definition,
	short *squad_base,
	short *platoon_base)
{
	long encounter_index = datum_new(encounter_data);

	if (encounter_index != NONE)
	{
		struct encounter_datum *encounter = encounter_get(encounter_index);
		short index;

		encounter->team_index = encounter_definition->team_index;
		encounter->first_actor_index = NONE;
		encounter->first_pursuit_index = NONE;
		encounter->blind = TEST_FLAG(encounter_definition->flags, 2);
		encounter->deaf = TEST_FLAG(encounter_definition->flags, 3);
		encounter->respawn_enabled = TEST_FLAG(encounter_definition->flags, 1);
		encounter->respawn_delay_ticks = 0;
		encounter->enemy_traitor = FALSE;
		encounter->enemy_visible = FALSE;
		encounter->enemy_visible_timer = NONE;
		encounter->enemy_alive = FALSE;
		encounter->enemy_alive_timer = NONE;
		encounter->corpse_ignore_time = NONE;
		encounter->stand_down = TRUE;
		encounter->last_grenade_throw_time = NONE;
		encounter->link_encounter_count = 0;
		encounter->last_active_time = NONE;

		match_assert(THIS_FILE, 1444, encounter_definition->squads.count <= MAXIMUM_SQUADS_PER_ENCOUNTER);
		encounter->squad_count = (short)encounter_definition->squads.count;
		encounter->squad_base = *squad_base;
		*squad_base += encounter->squad_count;
		match_vassert(THIS_FILE, 1448, *squad_base <= MAXIMUM_SQUADS_PER_MAP, csprintf(temporary, "overflowed MAXIMUM_SQUADS_PER_MAP (%d)", MAXIMUM_SQUADS_PER_MAP));

		for (index = 0; index < encounter->squad_count; index++)
		{
			struct squad_datum *squad = encounter_get_squad(encounter, index);
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, index, struct squad_definition);

			squad->delay_timer_started = FALSE;
			if (squad_definition->flags & FLAG(3))
			{
				squad->delay_timer = 999;
			}
			else
			{
				squad->delay_timer = (short)(squad_definition->squad_delay_timer * 30.0f);
			}
			squad->automatic_migration_target = TEST_FLAG(squad_definition->flags, 5);
			squad_reset_starting_locations(encounter_index, index);
			if (squad_definition->respawn_max_actors > 0 || squad_definition->respawn_min_actors > 0)
			{
				squad->respawn_actors_left = squad_definition->respawn_total_count == 0 ? 999 : squad_definition->respawn_total_count;
			}
		}

		match_assert(THIS_FILE, 1483, encounter_definition->platoons.count <= MAXIMUM_PLATOONS_PER_ENCOUNTER);
		encounter->platoon_count = (short)encounter_definition->platoons.count;
		encounter->platoon_base = *platoon_base;
		*platoon_base += encounter->platoon_count;
		match_vassert(THIS_FILE, 1487, *platoon_base <= MAXIMUM_PLATOONS_PER_MAP, csprintf(temporary, "overflowed MAXIMUM_PLATOONS_PER_MAP (%d)", MAXIMUM_PLATOONS_PER_MAP));

		for (index = 0; index < encounter->platoon_count; index++)
		{
			struct platoon_datum *platoon = encounter_get_platoon(encounter, index);
			struct platoon_definition *platoon_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->platoons, index, struct platoon_definition);

			platoon->defending = TEST_FLAG(platoon_definition->flags, 2);
		}
	}

	return;
}

static short squad_get_actor_type(
	struct squad_definition *squad_definition)
{
	struct scenario *scenario = global_scenario_get();
	short actor_type = _actor_type_none;
	short palette_index = squad_definition->actor_palette_index;

	if (palette_index >= 0 && palette_index < scenario->ai_actor_palette.count)
	{
		struct actor_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_actor_palette, palette_index, struct actor_palette_entry);

		if (entry->reference.index != NONE)
		{
			struct actor_variant_definition *variant = actor_variant_definition_get(entry->reference.index);

			if (variant->actor_reference.index != NONE)
			{
				actor_type = actor_definition_get(variant->actor_reference.index)->type;
			}
		}
	}

	return actor_type;
}

void encounterless_activate(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 1824, actor->meta.encounterless);
	actor->meta.encounterless_active_timer = 90;
	actor_set_active(actor_index, TRUE);

	return;
}

static void encounterless_deactivate(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 1838, actor->meta.encounterless);
	actor->meta.encounterless_active_timer = 0;
	actor_set_active(actor_index, FALSE);

	return;
}

static boolean encounter_activate(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);

	if (encounter_definition->runtime_structure_bsp_reference_index == NONE || encounter_definition->runtime_structure_bsp_reference_index == global_structure_bsp_index)
	{
		if (!encounter->active)
		{
			struct encounter_actor_iterator iterator;

			encounter_actor_iterator_new(&iterator, encounter_index);
			while (encounter_actor_iterator_next(&iterator))
			{
				actor_set_active(iterator.index, TRUE);
			}
		}
		encounter->last_active_time = game_time_get();
		encounter->active = TRUE;
	}

	return encounter->active;
}

boolean encounter_link_activation(
	long encounter_index,
	short link_encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	boolean result = FALSE;
	short index;

	match_assert(THIS_FILE, 1916, (link_encounter_index >= 0) && (link_encounter_index < global_scenario_get()->ai_encounters.count));

	for (index = 0; index < encounter->link_encounter_count; index++)
	{
		if (encounter->link_encounter_indices[index] == link_encounter_index)
		{
			result = TRUE;
			break;
		}
	}
	if (!result && encounter->link_encounter_count < MAXIMUM_ACTIVATION_LINK_INDICES_PER_ENCOUNTER)
	{
		encounter->link_encounter_indices[encounter->link_encounter_count++] = link_encounter_index;
		result = TRUE;
	}

	return result;
}

static void encounter_deactivate(
	long encounter_index)
{
	struct encounter_actor_iterator iterator;
	struct actor_datum *actor;

	encounter_get(encounter_index)->active = FALSE;
	encounter_clear_pursuit(encounter_index);

	encounter_actor_iterator_new(&iterator, encounter_index);
	while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.active)
		{
			actor_set_active(iterator.index, FALSE);
		}
		actor_verify_activation(iterator.index);
	}

	return;
}

static void encounters_test_activation(
	void)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	dword const *combined_player_pvs = players_get_combined_pvs();
	long actor_index = ai_globals->first_encounterless_actor_index;
	struct data_iterator iterator;
	struct encounter_datum *encounter;

	while (actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);
		boolean encounter_should_be_active = FALSE;

		match_assert(THIS_FILE, 2234, actor->meta.encounterless);

		if (actor->meta.swarm)
		{
			actor->meta.dormant_desire = TRUE;
			if (actor->meta.swarm_cache_index == NONE)
			{
				long unit_index = actor->meta.swarm_unit_index;

				while (unit_index != NONE)
				{
					struct unit_datum *unit = unit_get(unit_index);
					long object_index = object_get_ultimate_parent(unit_index);
					struct object_datum *object = object_get(object_index);
					short cluster_index = object->object.location.cluster_index;

					if (cluster_index != NONE && BIT_VECTOR_TEST_FLAG(combined_player_pvs, cluster_index))
					{
						actor->meta.dormant_desire = FALSE;
						break;
					}
					unit_index = unit->unit.swarm_next_unit_index;
				}
			}
			else
			{
				struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
				short index;

				for (index = 0; index < swarm->unit_count; index++)
				{
					long object_index = object_get_ultimate_parent(swarm->unit_indices[index]);
					struct object_datum *object = object_get(object_index);
					short cluster_index = object->object.location.cluster_index;

					if (cluster_index != NONE && BIT_VECTOR_TEST_FLAG(combined_player_pvs, cluster_index))
					{
						actor->meta.dormant_desire = FALSE;
						break;
					}
				}
			}
		}
		else
		{
			long object_index = object_get_ultimate_parent(actor->meta.unit_index);
			struct object_datum *object = object_get(object_index);
			short cluster_index = object->object.location.cluster_index;

			if (cluster_index == NONE)
			{
				actor->meta.dormant_desire = TRUE;
			}
			else
			{
				actor->meta.dormant_desire = !BIT_VECTOR_TEST_FLAG(combined_player_pvs, cluster_index);
			}
		}

		encounter_should_be_active |= actor->meta.force_active;
		encounter_should_be_active |= game_in_editor();
		encounter_should_be_active |= !actor->meta.dormant_desire;
#ifdef DEBUG
		encounter_should_be_active |= ai_debug.force_all_active;
#endif

		if (encounter_should_be_active)
		{
			encounterless_activate(actor_index);
		}
		else
		{
			boolean deactivate = FALSE;

			if (actor->meta.encounterless_active_timer > 30)
			{
				actor->meta.encounterless_active_timer -= 30;
			}
			else
			{
				actor->meta.encounterless_active_timer = 0;
				deactivate = TRUE;
			}
			if (deactivate)
			{
				encounterless_deactivate(actor_index);
			}
		}
		actor_verify_activation(actor_index);
		actor_index = actor->meta.next_actor_index;
	}

	data_iterator_new(&iterator, encounter_data);
	while ((encounter = (struct encounter_datum *)data_iterator_next(&iterator)) != NULL)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index), struct encounter_definition);
		dword activation_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTER_BITS)];
		boolean encounter_should_be_active = FALSE;

		encounter_should_be_active |= encounter->force_active;
		encounter_should_be_active |= game_in_editor();
		encounter_should_be_active |= encounter->respawn_delay_ticks > 0;
#ifdef DEBUG
		encounter_should_be_active |= ai_debug.force_all_active;
#endif

		if (encounter_definition->runtime_structure_bsp_reference_index == NONE || encounter_definition->runtime_structure_bsp_reference_index == global_structure_bsp_index)
		{
			encounter_compute_activation_cluster_bit_vector(iterator.index, TRUE, MAXIMUM_CLUSTER_BITS, combined_player_pvs, activation_bitvector);
			encounter_should_be_active |= bit_vector_and((short)structure_bsp->clusters.count, combined_player_pvs, activation_bitvector, NULL);
		}
		else
		{
			encounter_should_be_active = FALSE;
		}

		if (encounter_should_be_active)
		{
			encounter->remain_active_timer = 150;
			encounter_activate(iterator.index);
		}
		else if (encounter->active && encounter->remain_active_timer > 30)
		{
			encounter->remain_active_timer -= 30;
		}
		else
		{
			short index;

			encounter_should_be_active = FALSE;
			for (index = 0; index < encounter->link_encounter_count; index++)
			{
				if (encounter_get(encounter->link_encounter_indices[index])->remain_active_timer > 0)
				{
					encounter_should_be_active = TRUE;
				}
			}
			encounter->remain_active_timer = 0;
			if (encounter_should_be_active)
			{
				encounter_activate(iterator.index);
			}
			else
			{
				encounter_deactivate(iterator.index);
			}
		}
	}

	return;
}

void encounter_stand_down(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_actor_iterator iterator;
	struct actor_datum *actor;

	match_assert(THIS_FILE, 2431, !encounter->enemy_visible);
	encounter->stand_down = TRUE;
	encounter->enemies_defeated = 0;
	encounter_clear_pursuit(encounter_index);

	encounter_actor_iterator_new(&iterator, encounter_index);
	while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
	{
		struct prop_iterator prop_iterator;
		struct prop_datum *prop;

		prop_iterator_new(&prop_iterator, iterator.index);
		while ((prop = prop_iterator_next(&prop_iterator)) != NULL)
		{
			if (prop->state >= 4 && prop->state <= 5 && prop->enemy && prop_iterator.index != actor->target.target_prop_index)
			{
				struct prop_datum *parent_prop;

				match_assert(THIS_FILE, 2458, prop->parent_prop_index != NONE);
				parent_prop = prop_get(prop->parent_prop_index);
				match_assert(THIS_FILE, 2463, parent_prop->orphan_prop_index == prop_iterator.index);
				parent_prop->orphan_prop_index = NONE;
				actor_switch_props(iterator.index, prop_iterator.index, NONE);
				prop_delete(iterator.index, prop_iterator.index);
			}
		}
	}

	return;
}

static boolean encounter_post_combat_add_possibility(
	struct post_combat_possibility *possibility_array,
	long actor_index,
	real weight,
	long prop_index,
	long unit_index)
{
	boolean result = FALSE;
	short index;

	for (index = 0; index < 2; index++)
	{
		if (weight > possibility_array[index].weight)
		{
			short other_index;

			for (other_index = 1; other_index > index; other_index--)
			{
				possibility_array[other_index] = possibility_array[other_index - 1];
			}
			possibility_array[index].actor_index = actor_index;
			possibility_array[index].weight = weight;
			possibility_array[index].prop_index = prop_index;
			possibility_array[index].unit_index = unit_index;
			result = TRUE;
		}
	}

	return result;
}

static void encounter_update_timers(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);

	if (encounter->enemy_visible)
	{
		encounter->enemy_visible_timer = 0;
	}
	else if (encounter->enemy_visible_timer != NONE)
	{
		encounter->enemy_visible_timer += 15;
	}

	if (encounter->enemy_alive)
	{
		encounter->enemy_alive_timer = 0;
	}
	else if (encounter->enemy_alive_timer != NONE)
	{
		encounter->enemy_alive_timer += 15;
	}

	if (encounter->post_combat && encounter->post_combat_delay)
	{
		if (encounter->post_combat_delay_timer > 15)
		{
			encounter->post_combat_delay_timer -= 15;
		}
		else
		{
			encounter->post_combat_delay_timer = 0;
		}
	}

	return;
}

void encounter_set_blind(
	long encounter_index,
	boolean blind)
{
	if (ai_globals->ai_initialized_for_map)
	{
		encounter_get(encounter_index)->blind = blind;
	}

	return;
}

void encounter_set_deaf(
	long encounter_index,
	boolean deaf)
{
	if (ai_globals->ai_initialized_for_map)
	{
		encounter_get(encounter_index)->deaf = deaf;
	}

	return;
}

void encounter_squad_timer_expire(
	long encounter_index,
	short squad_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	struct squad_datum *squad = encounter_get_squad(encounter, squad_index);
	struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);

	squad->delay_timer = 0;
	if (squad_definition->flags & FLAG(4))
	{
		ai_scripting_magically_see_players((((squad_index & 0xff) | 0xffff8000) << 16) | DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index));
	}
#ifdef DEBUG
	if (ai_debug.print_rules)
	{
		console_printf(FALSE, "%s/%s: delay timer finished", encounter_definition->name, squad_definition->name);
	}
#endif

	return;
}

static void encounter_update_squads(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	short squad_index;

	for (squad_index = 0; squad_index < encounter->squad_count; squad_index++)
	{
		struct squad_datum *squad = encounter_get_squad(encounter, squad_index);
		struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);

		if (squad->delay_timer > 0 && !(squad_definition->flags & FLAG(3)))
		{
			if (squad->delay_timer_started)
			{
				if (squad->delay_timer > 15)
				{
					squad->delay_timer -= 15;
				}
				else
				{
					encounter_squad_timer_expire(encounter_index, squad_index);
				}
			}
			else
			{
				squad->delay_timer_started = (squad_definition->flags & FLAG(2)) || encounter->current_in_combat_count > 0;
#ifdef DEBUG
				if (squad->delay_timer_started && ai_debug.print_rules)
				{
					console_printf(FALSE, "%s/%s: delay timer started (%.1f sec)", encounter_definition->name, squad_definition->name, squad_definition->squad_delay_timer);
				}
#endif
			}
		}
	}

	return;
}

static boolean encounter_test_rule(
	long encounter_index,
	struct platoon_rule *rule)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	boolean result = FALSE;
	short original_count;
	short current_count;
	real current_strength_fraction;

	if (rule->platoon_index >= 0 && rule->platoon_index < encounter->platoon_count)
	{
		struct platoon_datum *platoon = encounter_get_platoon(encounter, rule->platoon_index);

		original_count = platoon->original_count;
		current_count = platoon->current_count;
		current_strength_fraction = platoon->current_strength_fraction;
	}
	else
	{
		original_count = encounter->original_count;
		current_count = encounter->current_count;
		current_strength_fraction = encounter->current_strength_fraction;
	}

	if (original_count > 0)
	{
		switch (rule->rule_type)
		{
		case 1:
			result = current_strength_fraction < 0.75f;
			break;
		case 2:
			result = current_strength_fraction < 0.5f;
			break;
		case 3:
			result = current_strength_fraction < 0.25f;
			break;
		case 4:
			result = current_count < original_count;
			break;
		case 5:
			result = (current_count * 4) / 3 <= original_count;
			break;
		case 6:
			result = current_count * 2 <= original_count;
			break;
		case 7:
			result = current_count * 4 <= original_count;
			break;
		case 8:
			result = current_count <= 1;
			break;
		case 9:
			result = current_count == 0;
			break;
		case 0:
			result = FALSE;
			break;
		default:
			result = FALSE;
			break;
		}
	}

#ifdef DEBUG
	if (ai_debug.print_rule_values && result)
	{
		switch (rule->rule_type)
		{
		case 1:
			console_printf(FALSE, "strength %.2f < 75%%", current_strength_fraction);
			break;
		case 2:
			console_printf(FALSE, "strength %.2f < 50%%", current_strength_fraction);
			break;
		case 3:
			console_printf(FALSE, "strength %.2f < 25%%", current_strength_fraction);
			break;
		case 4:
			console_printf(FALSE, "survivors %d < total %d", current_count, original_count);
			break;
		case 5:
			console_printf(FALSE, "survivors %d <= 25%% of total %d", current_count, original_count);
			break;
		case 6:
			console_printf(FALSE, "survivors %d <= 50%% of total %d", current_count, original_count);
			break;
		case 7:
			console_printf(FALSE, "survivors %d <= 75%% of total %d", current_count, original_count);
			break;
		case 8:
			console_printf(FALSE, "survivors %d <= 1", current_count);
			break;
		case 9:
			console_printf(FALSE, "survivors %d = 0", current_count);
			break;
		}
	}
#endif

	return result;
}

void encounters_initialize_for_new_map(
	void)
{
	struct scenario *scenario = global_scenario_get();
	short squad_base = 0;
	short platoon_base = 0;
	short encounter_index;

	data_make_valid(encounter_data);
	data_make_valid(pursuit_data);
	csmemset(squad_array, 0, MAXIMUM_SQUADS_PER_MAP * sizeof(struct squad_datum));
	csmemset(platoon_array, 0, MAXIMUM_PLATOONS_PER_MAP * sizeof(struct platoon_datum));

	for (encounter_index = 0; encounter_index < scenario->ai_encounters.count; encounter_index++)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, encounter_index, struct encounter_definition);

		encounter_new(encounter_definition, &squad_base, &platoon_base);
	}

	return;
}

void encounters_unit_died(
	long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->object.owner_team_index != NONE)
	{
		struct encounter_iterator iterator;
		struct encounter_datum *encounter;

		encounter_iterator_new(&iterator, TRUE);
		while ((encounter = encounter_iterator_next(&iterator)) != NULL)
		{
			if (game_team_is_enemy(encounter->team_index, unit->object.owner_team_index) &&
				encounter->enemy_target &&
				!encounter->stand_down &&
				!encounter->post_combat)
			{
				encounter->enemies_defeated++;
			}
		}
	}

	return;
}

#ifdef DEBUG
void encounter_verify_firing_position_owner_actor_indices(
	long encounter_index)
{
	long owner_actor_indices[MAXIMUM_FIRING_POSITIONS_PER_ENCOUNTER];
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	struct encounter_actor_iterator iterator;
	struct actor_datum *actor;

	csmemset(owner_actor_indices, NONE, encounter_definition->firing_positions.count * sizeof(long));

	encounter_actor_iterator_new(&iterator, encounter_index);
	while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->firing_positions.current_position_index != NONE)
		{
			match_assert(THIS_FILE, 302, actor->firing_positions.current_position_index>=0 && actor->firing_positions.current_position_index < encounter_definition->firing_positions.count);
			match_assert(THIS_FILE, 303, owner_actor_indices[actor->firing_positions.current_position_index]==NONE);
			owner_actor_indices[actor->firing_positions.current_position_index] = iterator.index;
		}
	}

	return;
}
#endif

void encounter_build_firing_position_owner_actor_indices(
	long encounter_index,
	long *firing_position_owner_actor_indices)
{
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	struct encounter_actor_iterator iterator;
	struct actor_datum *actor;

	csmemset(firing_position_owner_actor_indices, NONE, encounter_definition->firing_positions.count * sizeof(long));

	encounter_actor_iterator_new(&iterator, encounter_index);
	while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->firing_positions.current_position_index != NONE)
		{
			match_assert(THIS_FILE, 332, actor->firing_positions.current_position_index>=0 && actor->firing_positions.current_position_index < encounter_definition->firing_positions.count);
			match_assert(THIS_FILE, 333, firing_position_owner_actor_indices[actor->firing_positions.current_position_index]==NONE);
			firing_position_owner_actor_indices[actor->firing_positions.current_position_index] = iterator.index;
		}
	}

	return;
}

boolean encounter_mark_examined_pursuit_position(
	long encounter_index,
	long actor_index,
	short firing_position_index,
	long history_start_time)
{
	boolean result = FALSE;
	long pursuit_index = encounter_find_pursuit(encounter_index, firing_position_index, history_start_time, TRUE);

	if (pursuit_index != NONE)
	{
		struct pursuit_datum *pursuit = pursuit_get(pursuit_index);
		short index;

		match_assert(THIS_FILE, 1031, pursuit->firing_position_index == firing_position_index);
		for (index = 0; index < NUMBER_OF_ACTOR_INDICES_PER_EXAMINED_PURSUIT_POSITION; index++)
		{
			if (pursuit->actor_indices[index] == actor_index)
			{
				break;
			}
		}
		if (index >= NUMBER_OF_ACTOR_INDICES_PER_EXAMINED_PURSUIT_POSITION)
		{
			match_assert(THIS_FILE, 1044, (pursuit->next_actor_index_index >= 0) && (pursuit->next_actor_index_index < NUMBER_OF_ACTOR_INDICES_PER_EXAMINED_PURSUIT_POSITION));
			pursuit->actor_indices[pursuit->next_actor_index_index] = actor_index;
			pursuit->next_actor_index_index = (pursuit->next_actor_index_index + 1) % NUMBER_OF_ACTOR_INDICES_PER_EXAMINED_PURSUIT_POSITION;
			pursuit->actor_count++;
			result = TRUE;
		}
		pursuit->last_examined_time = game_time_get();
	}

	return result;
}

boolean encounter_pursuit_position_already_examined(
	long encounter_index,
	long actor_index,
	short firing_position_index,
	long history_start_time,
	short *actor_count_reference,
	long *last_examined_time_reference)
{
	long pursuit_index = encounter_find_pursuit(encounter_index, firing_position_index, history_start_time, FALSE);
	long last_examined_time = NONE;
	boolean result = FALSE;
	short actor_count = 0;

	if (pursuit_index != NONE)
	{
		struct pursuit_datum *pursuit = pursuit_get(pursuit_index);

		match_assert(THIS_FILE, 1076, pursuit->firing_position_index == firing_position_index);
		actor_count = pursuit->actor_count;
		last_examined_time = pursuit->last_examined_time;
		if (actor_count >= NUMBER_OF_ACTOR_INDICES_PER_EXAMINED_PURSUIT_POSITION + 1)
		{
			result = TRUE;
		}
		else
		{
			short index;

			for (index = 0; index < NUMBER_OF_ACTOR_INDICES_PER_EXAMINED_PURSUIT_POSITION; index++)
			{
				if (pursuit->actor_indices[index] == actor_index)
				{
					result = TRUE;
					break;
				}
			}
		}
	}

	if (actor_count_reference)
	{
		*actor_count_reference = actor_count;
	}
	if (last_examined_time_reference)
	{
		*last_examined_time_reference = last_examined_time;
	}

	return result;
}

short encounter_get_actor_starting_location(
	long encounter_index,
	long squad_index,
	boolean spawn)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	struct squad_datum *squad = encounter_get_squad(encounter, squad_index);
	struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);
	dword disallowed_starting_locations[2];
	short found_index = NONE;
	short required_location_count_remaining;
	short index;

	csmemset(disallowed_starting_locations, 0, sizeof(disallowed_starting_locations));

	required_location_count_remaining = 0;
	for (index = 0; index < squad_definition->starting_locations.count; index++)
	{
		if (BIT_VECTOR_TEST_FLAG(squad->required_locations, index) && !BIT_VECTOR_TEST_FLAG(disallowed_starting_locations, index))
		{
			required_location_count_remaining++;
		}
	}

	if (required_location_count_remaining > 0)
	{
		short random = random_range(0, required_location_count_remaining);

		for (index = 0; index < squad_definition->starting_locations.count; index++)
		{
			if (BIT_VECTOR_TEST_FLAG(squad->required_locations, index) && !BIT_VECTOR_TEST_FLAG(disallowed_starting_locations, index))
			{
				if (random == 0)
				{
					BIT_VECTOR_SET_FLAG(squad->required_locations, index, FALSE);
					match_assert(THIS_FILE, 1557, BIT_VECTOR_TEST_FLAG(squad->unused_locations, index));
					BIT_VECTOR_SET_FLAG(squad->unused_locations, index, FALSE);
					found_index = index;
					break;
				}
				random--;
			}
		}
		match_assert(THIS_FILE, 1571, found_index != NONE);
	}

	if (found_index == NONE)
	{
		short unused_location_count_remaining;
		boolean valid_used_locations;
		boolean retry;

		do
		{
			valid_used_locations = FALSE;
			retry = FALSE;
			unused_location_count_remaining = 0;
			for (index = 0; index < squad_definition->starting_locations.count; index++)
			{
				if (!BIT_VECTOR_TEST_FLAG(disallowed_starting_locations, index))
				{
					if (BIT_VECTOR_TEST_FLAG(squad->unused_locations, index))
					{
						unused_location_count_remaining++;
					}
					else
					{
						valid_used_locations = TRUE;
					}
				}
			}
			if (valid_used_locations && unused_location_count_remaining == 0)
			{
				csmemset(squad->unused_locations, NONE, BIT_VECTOR_SIZE_IN_BYTES(squad_definition->starting_locations.count));
				retry = TRUE;
			}
		} while (retry);

		if (unused_location_count_remaining > 0)
		{
			short random = random_range(0, unused_location_count_remaining);

			for (index = 0; index < squad_definition->starting_locations.count; index++)
			{
				if (BIT_VECTOR_TEST_FLAG(squad->unused_locations, index) && !BIT_VECTOR_TEST_FLAG(disallowed_starting_locations, index))
				{
					if (random == 0)
					{
						BIT_VECTOR_SET_FLAG(squad->unused_locations, index, FALSE);
						found_index = index;
						break;
					}
					random--;
				}
			}
			match_assert(THIS_FILE, 1637, found_index != NONE);
		}
	}

	return found_index;
}

void encounter_force_activate(
	long encounter_index)
{
	encounter_get(encounter_index)->remain_active_timer = 150;
	encounter_activate(encounter_index);

	return;
}

void encounter_force_deactivate(
	long encounter_index)
{
	encounter_get(encounter_index)->remain_active_timer = 0;
	encounter_deactivate(encounter_index);

	return;
}

static short encounter_post_combat_select_random_behavior(
	struct post_combat_possibility (*possibilities)[2],
	struct post_combat_possibility *selected_possibility)
{
	real total_weight = 0.0f;
	short selected_behavior_index = NONE;
	short behavior_count = 0;
	short behavior_index;

	for (behavior_index = 0; behavior_index < NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES; behavior_index++)
	{
		if (possibilities[behavior_index][0].weight > 0.0f && possibilities[behavior_index][0].actor_index != NONE)
		{
			total_weight += possibilities[behavior_index][0].weight;
			selected_behavior_index = behavior_index;
			behavior_count++;
		}
	}

	if (behavior_count > 1)
	{
		real cumulative_weight = 0.0f;
		real random_weight = real_random() * total_weight;

		for (behavior_index = 0; behavior_index < NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES; behavior_index++)
		{
			if (possibilities[behavior_index][0].weight > 0.0f && possibilities[behavior_index][0].actor_index != NONE)
			{
				cumulative_weight += possibilities[behavior_index][0].weight;
				if (cumulative_weight > random_weight)
				{
					selected_behavior_index = behavior_index;
					break;
				}
			}
		}
	}

	if (selected_behavior_index != NONE)
	{
		match_assert(THIS_FILE, 2562, (selected_behavior_index >= 0) && (selected_behavior_index < NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES));

		*selected_possibility = possibilities[selected_behavior_index][0];
	}

	return selected_behavior_index;
}

static void encounter_post_combat(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct post_combat_possibility possibilities[NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES][2];
	struct post_combat_possibility primary_possibilities[2];
	short primary_postcombat_behaviors[2];
	short secondary_postcombat_type;
	long secondary_actor_index;
	long secondary_reply_actor_index;
	long secondary_reply_target_prop_index;
	struct encounter_actor_iterator iterator;
	struct actor_datum *actor;
	boolean found_possible_behavior;
	short index;
	short possibility_index;
	short primary_behavior_index;

	csmemset(primary_postcombat_behaviors, NONE, sizeof(primary_postcombat_behaviors));
	secondary_postcombat_type = NONE;
	secondary_actor_index = NONE;
	secondary_reply_actor_index = NONE;
	for (index = 0; index < NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES; index++)
	{
		for (possibility_index = 0; possibility_index < 2; possibility_index++)
		{
			possibilities[index][possibility_index] = global_empty_possibility;
		}
	}
	found_possible_behavior = FALSE;

	encounter_actor_iterator_new(&iterator, encounter_index);
	while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
	{
		struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);

		boolean celebrate_enable = FALSE;

		if (actor->meta.unit_index != NONE)
		{
			real player_rating = ai_communication_get_player_rating(actor->meta.unit_index, TRUE, NULL, NULL);
			struct prop_iterator prop_iterator;
			struct prop_datum *prop;

			prop_iterator_new(&prop_iterator, iterator.index);
			while ((prop = prop_iterator_next(&prop_iterator)) != NULL)
			{
				if (prop->dead)
				{
					real maximum_distance;
					real bonus;
					short type;

					if (prop->enemy)
					{
						if (!(actor_definition->flags2 & FLAG(6)) && prop->dead_ticks < 210)
						{
							maximum_distance = 10.0f;
							type = 0;
							bonus = 0.7f;
						}
						else
						{
							maximum_distance = 5.0f;
							type = 1;
							bonus = 0.0f;
						}
					}
					else
					{
						maximum_distance = 9.0f;
						type = 2;
						bonus = 0.4f;
					}

					if (maximum_distance > prop->distance)
					{
						real distance_factor = MIN(2.0f, maximum_distance / prop->distance);
						real rating_factor = MAX(player_rating, 1.5f);
						real age_factor = MIN(1.0f, prop->dead_ticks * (1.0f / 240.0f));
						real weight = bonus + (2.0f - age_factor) * rating_factor * distance_factor;

						if (prop->player)
						{
							weight += 2.0f;
						}
						if (prop->enemy)
						{
							celebrate_enable = TRUE;
						}
						if (encounter_post_combat_add_possibility(possibilities[type], iterator.index, weight, prop_iterator.index, prop->unit_index))
						{
							found_possible_behavior = TRUE;
						}
					}
				}
			}

			if (celebrate_enable)
			{
				struct unit_datum *unit = unit_get(actor->meta.unit_index);

				if (encounter_post_combat_add_possibility(possibilities[3], iterator.index, unit->unit.killing_spree_count * 0.7f + player_rating, NONE, NONE))
				{
					found_possible_behavior = TRUE;
				}
			}
		}
	}

	if (found_possible_behavior)
	{
		primary_postcombat_behaviors[0] = encounter_post_combat_select_random_behavior(possibilities, &primary_possibilities[0]);
		if (encounter->team_index != 2 || encounter->enemies_defeated >= 8)
		{
			found_possible_behavior = FALSE;
			for (index = 0; index < NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES; index++)
			{
				if (index == primary_postcombat_behaviors[0])
				{
					for (possibility_index = 0; possibility_index < 2; possibility_index++)
					{
						possibilities[index][possibility_index] = global_empty_possibility;
					}
				}
				else if (possibilities[index][0].actor_index == primary_possibilities[0].actor_index ||
					possibilities[index][0].unit_index == primary_possibilities[0].unit_index)
				{
					for (possibility_index = 0; possibility_index < 1; possibility_index++)
					{
						possibilities[index][possibility_index] = possibilities[index][possibility_index + 1];
					}
					possibilities[index][1] = global_empty_possibility;
				}
				if (possibilities[index][0].actor_index != NONE)
				{
					found_possible_behavior = TRUE;
				}
			}
			if (found_possible_behavior)
			{
				primary_postcombat_behaviors[1] = encounter_post_combat_select_random_behavior(possibilities, &primary_possibilities[1]);
			}
		}
	}

	if (encounter->team_index != 2 || encounter->enemies_defeated >= 4)
	{
		long best_actor_index = NONE;
		real best_rating = 0.0f;
		struct encounter_actor_iterator iterator;

		encounter_actor_iterator_new(&iterator, encounter_index);
		while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor->meta.unit_index != NONE)
			{
				real rating = ai_communication_get_player_rating(actor->meta.unit_index, TRUE, NULL, NULL);

				if (actor_communication_team(iterator.index) == 0 && rating > 2.0f && rating > best_rating)
				{
					best_actor_index = iterator.index;
					best_rating = rating;
				}
			}
		}
		secondary_actor_index = best_actor_index;

		if (secondary_actor_index != NONE)
		{
			struct actor_datum *secondary_actor = actor_get(secondary_actor_index);
			boolean reply_wanted = FALSE;

			if (secondary_actor->input.body_vitality < 0.5f &&
				secondary_actor->emotions.original_body_vitality - secondary_actor->input.body_vitality > 0.3f)
			{
				secondary_postcombat_type = 3;
				reply_wanted = TRUE;
			}
			else if (encounter->current_count == 1 && encounter->prebattle_living_count > 1)
			{
				secondary_postcombat_type = 1;
			}
			else if (encounter->current_count >= 2 && encounter->prebattle_living_count >= encounter->current_count + MIN(encounter->current_count, 2))
			{
				secondary_postcombat_type = 4;
			}
			else if (encounter->current_count >= 2 && encounter->current_count >= encounter->prebattle_living_count - 1)
			{
				secondary_postcombat_type = 5;
			}
			else if (secondary_actor->input.body_vitality > 0.8f)
			{
				secondary_postcombat_type = 2;
			}

			if (reply_wanted)
			{
				long reply_actor_index = NONE;
				struct encounter_actor_iterator iterator;
				long reply_target_prop_index;
				real best_distance_squared;

				reply_target_prop_index = NONE;
				best_distance_squared = REAL_MAX;
				encounter_actor_iterator_new(&iterator, encounter_index);
				while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
				{
					if (actor->meta.unit_index != NONE && iterator.index != secondary_actor_index)
					{
						real distance_squared = distance_squared3d(&secondary_actor->input.position.head_position, &actor->input.position.head_position);

						if (best_distance_squared == REAL_MAX || best_distance_squared * best_distance_squared > distance_squared)
						{
							long prop_index = prop_get_active_by_unit_index(iterator.index, secondary_actor->meta.unit_index);

							if (prop_index != NONE)
							{
								best_distance_squared = distance_squared;
								reply_actor_index = iterator.index;
								reply_target_prop_index = prop_index;
							}
						}
					}
				}
				if (reply_actor_index != NONE)
				{
					secondary_reply_actor_index = reply_actor_index;
					secondary_reply_target_prop_index = reply_target_prop_index;
				}
			}
		}
	}

	for (primary_behavior_index = 0; primary_behavior_index < 2; primary_behavior_index++)
	{
		if (primary_postcombat_behaviors[primary_behavior_index] != NONE)
		{
			actor = actor_get(primary_possibilities[primary_behavior_index].actor_index);

			match_assert(THIS_FILE, 2927, (primary_postcombat_behaviors[primary_behavior_index] >= 0) && (primary_postcombat_behaviors[primary_behavior_index] < NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES));
			actor->external_orders.postcombat_type = global_post_combat_translation_table[primary_postcombat_behaviors[primary_behavior_index]];
			actor->external_orders.postcombat_prop_index = primary_possibilities[primary_behavior_index].prop_index;
		}
	}

	if (secondary_postcombat_type != NONE)
	{
		actor = actor_get(secondary_actor_index);
		actor->external_orders.postcombat_type = secondary_postcombat_type;
		actor->external_orders.postcombat_prop_index = NONE;
		if (secondary_reply_actor_index != NONE)
		{
			actor = actor_get(secondary_reply_actor_index);
			actor->external_orders.postcombat_type = 6;
			actor->external_orders.postcombat_prop_index = secondary_reply_target_prop_index;
		}
	}

	encounter->post_combat = TRUE;
	encounter->post_combat_delay = FALSE;
	encounter->post_combat_delay_timer = 120;
	encounter->enemies_defeated = 0;

	return;
}

static boolean encounter_place_actor(
	long encounter_index,
	short squad_index,
	short variant_number,
	boolean spawn)
{
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);
	short location_index = encounter_get_actor_starting_location(encounter_index, squad_index, spawn);

	if (location_index != NONE)
	{
		struct actor_starting_location_definition *location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, location_index, struct actor_starting_location_definition);
		short squad_palette_index = squad_definition->actor_palette_index;
		struct scenario *scenario = global_scenario_get();
		short palette_index = location->actor_palette_index != NONE ? location->actor_palette_index : squad_palette_index;

		if (palette_index >= 0 && palette_index < scenario->ai_actor_palette.count)
		{
			struct actor_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_actor_palette, palette_index, struct actor_palette_entry);

			if (entry->reference.index != NONE)
			{
				struct actor_variant_definition *variant = actor_variant_definition_get(entry->reference.index);
				boolean is_major = FALSE;

				if (variant->major_upgrade_reference.index != NONE)
				{
					boolean random_major = FALSE;
					real random_upgrade_chance = 0.0f;

					ai_get_major_upgrade_chance(squad_definition->major_upgrade, &is_major, &random_major, &random_upgrade_chance);
					if (random_major)
					{
						is_major = ai_consider_major_upgrade(encounter_index, squad_index, random_upgrade_chance);
					}
				}

				return (boolean)(actor_place(entry->reference.index, encounter_index, squad_index, location, is_major, variant_number) != NONE);
			}
		}
#ifdef DEBUG
		else
		{
			error(_error_silent, "WARNING: cannot spawn actors in %s/%s because the actor variant specified for this squad is NONE or invalid", encounter_definition->name, squad_definition->name);
		}
#endif
	}

	return FALSE;
}

boolean encounter_spawn_actor(
	long encounter_index,
	short squad_index)
{
	boolean success = FALSE;

	if (ai_globals->ai_initialized_for_map)
	{
		if (encounter_place_actor(encounter_index, squad_index, 0, TRUE))
		{
			struct encounter_datum *encounter = encounter_get(encounter_index);
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
			struct squad_datum *squad = encounter_get_squad(encounter, squad_index);
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);

			encounter->current_count++;
			squad->current_count++;
			if (squad_definition->respawn_total_count > 0)
			{
				squad->respawn_actors_left--;
			}
			encounter->respawn_delay_ticks = (short)(real_random_range(encounter_definition->respawn_time_lower_bound, encounter_definition->respawn_time_upper_bound) * 30.0f);
			squad->respawn_delay_ticks = (short)(real_random_range(squad_definition->respawn_time_lower_bound, squad_definition->respawn_time_upper_bound) * 30.0f);
		}
	}

	return success;
}

void encounter_set_respawn(
	long encounter_index,
	boolean respawn_enabled)
{
	if (ai_globals->ai_initialized_for_map)
	{
		encounter_get(encounter_index)->respawn_enabled = respawn_enabled;
		encounter_force_activate(encounter_index);
	}

	return;
}

static void encounter_update_respawn(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);

	if (encounter->respawn_enabled)
	{
		if (encounter->respawn_delay_ticks > 15)
		{
			encounter->respawn_delay_ticks -= 15;
		}
		else
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
			short squad_desires_respawn_count = 0;
			dword squad_desires_respawn[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SQUADS_PER_ENCOUNTER)];
			short squad_index;

			encounter->respawn_delay_ticks = 0;
			csmemset(squad_desires_respawn, 0, sizeof(squad_desires_respawn));

			for (squad_index = 0; squad_index < encounter_definition->squads.count; squad_index++)
			{
				struct squad_datum *squad = encounter_get_squad(encounter, squad_index);
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);

				while (squad->respawn_actors_left > 0)
				{
					if (squad->current_count >= squad_definition->respawn_min_actors)
					{
						break;
					}
#ifdef DEBUG
					if (ai_debug.print_respawn)
					{
						console_printf(FALSE, "%s/%s: current %d < min %d -> spawn (%d left)", encounter_definition->name, squad_definition->name,
							squad->current_count, squad_definition->respawn_min_actors, squad->respawn_actors_left);
					}
#endif
					if (!encounter_spawn_actor(encounter_index, squad_index))
					{
#ifdef DEBUG
						if (ai_debug.print_respawn)
						{
							console_printf(FALSE, "%s/%s: unable to spawn, out of starting points", encounter_definition->name, squad_definition->name);
						}
#endif
						break;
					}
				}

				if (squad->respawn_actors_left > 0 && squad->current_count < squad_definition->respawn_max_actors)
				{
					if (squad->respawn_delay_ticks > 15)
					{
						squad->respawn_delay_ticks -= 15;
					}
					else
					{
						squad->respawn_delay_ticks = 0;
						squad_desires_respawn_count++;
						BIT_VECTOR_SET_FLAG(squad_desires_respawn, squad_index, TRUE);
					}
#ifdef DEBUG
					if (ai_debug.print_respawn)
					{
						console_printf(FALSE, "%s/%s: current %d < max %d -> desire spawn", encounter_definition->name, squad_definition->name,
							squad->current_count, squad_definition->respawn_max_actors);
					}
#endif
				}
			}

			if (squad_desires_respawn_count > 0 && encounter->respawn_delay_ticks == 0)
			{
				short random = random_range(0, squad_desires_respawn_count);

				for (squad_index = 0; squad_index < encounter->squad_count; squad_index++)
				{
					if (BIT_VECTOR_TEST_FLAG(squad_desires_respawn, squad_index))
					{
						if (random > 0)
						{
							random--;
						}
						else if (encounter_spawn_actor(encounter_index, squad_index))
						{
#ifdef DEBUG
							if (ai_debug.print_respawn)
							{
								console_printf(FALSE, "%s/%s: randomly selected to spawn", encounter_definition->name,
									TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition)->name);
							}
#endif
							break;
						}
#ifdef DEBUG
						else if (ai_debug.print_respawn)
						{
							console_printf(FALSE, "%s/%s: unable to spawn, out of starting points", encounter_definition->name,
								TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition)->name);
						}
#endif
					}
				}
			}
		}
	}

	return;
}

static void encounter_update_platoons(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	short platoon_index;

	for (platoon_index = 0; platoon_index < encounter->platoon_count; platoon_index++)
	{
		struct platoon_datum *platoon = encounter_get_platoon(encounter, platoon_index);

		if (platoon->current_count > 0)
		{
			struct platoon_definition *platoon_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->platoons, platoon_index, struct platoon_definition);

			if (!platoon->maneuvering)
			{
				platoon->maneuvering = encounter_test_rule(encounter_index, &platoon_definition->maneuvering_rule);
#ifdef DEBUG
				if (platoon->maneuvering && ai_debug.print_rules)
				{
					console_printf(FALSE, "%s/%s triggered maneuvering rule", encounter_definition->name, platoon_definition->name);
				}
#endif
			}

			if (platoon->maneuver_disable || !platoon->maneuvering)
			{
				boolean defending = !TEST_FLAG(platoon_definition->flags, 2);

				if (platoon->defending != defending &&
					encounter_test_rule(encounter_index, &platoon_definition->attacking_defending_rule))
				{
					platoon->defending = defending;
#ifdef DEBUG
					if (ai_debug.print_rules)
					{
						console_printf(FALSE, "%s/%s triggered %s rule", encounter_definition->name, platoon_definition->name, defending ? "defending" : "attacking");
					}
#endif
				}
			}
		}
	}

	return;
}

static void encounter_update_follow(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	long target_object_index = NONE;
	short target_object_count = 0;
	long target_object_indices[MAXIMUM_FOLLOW_TARGETS];
	real_point3d target_object_position;

	switch (encounter->follow_target_type)
	{
	case _follow_target_ai:
		if (encounter->follow_target_ai_index != NONE)
		{
			struct ai_index_actor_iterator iterator;
			struct actor_datum *actor;

			ai_index_actor_iterator_new(encounter->follow_target_ai_index, &iterator);
			while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL && target_object_count < MAXIMUM_FOLLOW_TARGETS)
			{
				target_object_indices[target_object_count++] = actor->meta.unit_index;
			}
		}
		break;
	case _follow_target_unit:
		if (object_try_and_get_and_verify_type(encounter->follow_target_unit_index, _object_mask_unit))
		{
			target_object_indices[0] = encounter->follow_target_unit_index;
			target_object_count = 1;
		}
		else
		{
			encounter->follow_target_unit_index = NONE;
		}
		break;
	case _follow_target_players:
		{
			struct data_iterator iterator;
			struct player_datum *player;

			data_iterator_new(&iterator, player_data);
			while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
			{
				if (player->unit_index != NONE && target_object_count < MAXIMUM_FOLLOW_TARGETS)
				{
					target_object_indices[target_object_count++] = player->unit_index;
				}
			}
		}
		break;
	}

	if (target_object_count > 0)
	{
		dword squad_source_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SQUADS_PER_ENCOUNTER)];
		dword squad_target_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SQUADS_PER_ENCOUNTER)];
		dword squad_occupied_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_SQUADS_PER_ENCOUNTER)];
		dword total_firing_position_mask = 0;
		short migrating_actor_count = 0;
		dword squad_firing_position_masks[MAXIMUM_SQUADS_PER_ENCOUNTER];
		short squad_index;

		csmemset(squad_source_bitvector, 0, sizeof(squad_source_bitvector));
		csmemset(squad_target_bitvector, 0, sizeof(squad_target_bitvector));
		csmemset(squad_occupied_bitvector, 0, sizeof(squad_occupied_bitvector));

		for (squad_index = 0; squad_index < encounter->squad_count; squad_index++)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);

			if (squad_definition->flags & FLAG(5))
			{
				struct squad_datum *squad = encounter_get_squad(encounter, squad_index);

				BIT_VECTOR_SET_FLAG(squad_source_bitvector, squad_index, TRUE);
				migrating_actor_count += squad->current_count;

				if (squad->automatic_migration_target)
				{
					dword mask = 0;
					short platoon_index;
					boolean defending = FALSE;
					short index;

					BIT_VECTOR_SET_FLAG(squad_target_bitvector, squad_index, TRUE);

					platoon_index = squad_definition->platoon_index;
					if (platoon_index >= 0 && platoon_index < encounter_definition->platoons.count)
					{
						defending = encounter_get_platoon(encounter, platoon_index)->defending;
					}
#ifdef DEBUG
					else if (platoon_index != NONE)
					{
						error(_error_silent, "WARNING: squad %s/%s has an invalid platoon - %d is outside range of [0, %d)", encounter_definition->name, squad_definition->name,
							platoon_index, encounter_definition->platoons.count);
					}
#endif

					if (defending)
					{
						for (index = 0; index < 3; index++)
						{
							mask |= squad_definition->firing_position_groups[3 + index];
						}
					}
					else
					{
						for (index = 0; index < 3; index++)
						{
							mask |= squad_definition->firing_position_groups[index];
						}
					}

					squad_firing_position_masks[squad_index] = mask;
					total_firing_position_mask |= mask;
					if (squad->current_count > 0)
					{
						BIT_VECTOR_SET_FLAG(squad_occupied_bitvector, squad_index, TRUE);
					}
				}
			}
		}

		if (migrating_actor_count > 0 && total_firing_position_mask > 0)
		{
			if (target_object_count == 1)
			{
				target_object_index = target_object_indices[0];
				object_get_origin(target_object_index, &target_object_position);
			}
			else
			{
				real target_object_best_distance_squared[MAXIMUM_FOLLOW_TARGETS];
				real_point3d target_object_positions[MAXIMUM_FOLLOW_TARGETS];
				struct encounter_actor_iterator iterator;
				struct actor_datum *actor;
				short index;

				for (index = 0; index < target_object_count; index++)
				{
					object_get_origin(target_object_indices[index], &target_object_positions[index]);
					target_object_best_distance_squared[index] = REAL_MAX;
				}

				encounter_actor_iterator_new(&iterator, encounter_index);
				while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
				{
					if (BIT_VECTOR_TEST_FLAG(squad_source_bitvector, actor->meta.squad_index))
					{
						for (index = 0; index < target_object_count; index++)
						{
							real distance_squared = distance_squared3d(&actor->input.position.body_position, &target_object_positions[index]);

							target_object_best_distance_squared[index] = MIN(target_object_best_distance_squared[index], distance_squared);
						}
					}
				}

				for (index = 0; index < target_object_count; index++)
				{
					if (target_object_best_distance_squared[index] < REAL_MAX)
					{
						target_object_index = target_object_indices[index];
						target_object_position = target_object_positions[index];
					}
				}
			}

			if (target_object_index != NONE)
			{
				real group_best_distance_squared[MAXIMUM_FIRING_POSITION_GROUPS];
				short firing_position_index;
				short best_squad_index = NONE;
				real best_squad_distance_squared;
				real furthest_occupied_squad_distance_squared;
				short furthest_occupied_squad_index;
				short group_index;
				short squad_index;
				boolean migrate = TRUE;

				for (group_index = 0; group_index < MAXIMUM_FIRING_POSITION_GROUPS; group_index++)
				{
					group_best_distance_squared[group_index] = REAL_MAX;
				}

				for (firing_position_index = 0; firing_position_index < encounter_definition->firing_positions.count; firing_position_index++)
				{
					struct firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, firing_position_index, struct firing_position_definition);

					if (total_firing_position_mask & FLAG(firing_position->group_index))
					{
						real distance_squared = distance_squared3d(&firing_position->position, &target_object_position);

						group_best_distance_squared[firing_position->group_index] = MIN(group_best_distance_squared[firing_position->group_index], distance_squared);
					}
				}

				best_squad_distance_squared = REAL_MAX;
				furthest_occupied_squad_distance_squared = -REAL_MAX;
				furthest_occupied_squad_index = NONE;
				for (squad_index = 0; squad_index < encounter->squad_count; squad_index++)
				{
					if (BIT_VECTOR_TEST_FLAG(squad_target_bitvector, squad_index))
					{
						real distance_squared = REAL_MAX;

						for (group_index = 0; group_index < MAXIMUM_FIRING_POSITION_GROUPS; group_index++)
						{
							if (squad_firing_position_masks[squad_index] & FLAG(group_index))
							{
								distance_squared = MIN(distance_squared, group_best_distance_squared[group_index]);
							}
						}
						if (distance_squared < best_squad_distance_squared)
						{
							best_squad_distance_squared = distance_squared;
							best_squad_index = squad_index;
						}
						if (BIT_VECTOR_TEST_FLAG(squad_occupied_bitvector, squad_index) && distance_squared > furthest_occupied_squad_distance_squared)
						{
							furthest_occupied_squad_distance_squared = distance_squared;
							furthest_occupied_squad_index = squad_index;
						}
					}
				}

				if (best_squad_index != NONE)
				{
					if (furthest_occupied_squad_index != NONE)
					{
						real best_distance = square_root(best_squad_distance_squared);
						real furthest_distance = square_root(furthest_occupied_squad_distance_squared);
						real tolerance = encounter->follow_target_distance > 0.0f ? encounter->follow_target_distance : 2.0f;

						migrate = best_distance < furthest_distance - tolerance;

#ifdef DEBUG
						if (ai_debug.print_automatic_migration)
						{
							struct squad_definition *current_squad = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, furthest_occupied_squad_index, struct squad_definition);
							struct squad_definition *best_squad = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, best_squad_index, struct squad_definition);

							console_printf(FALSE, "%s: current %s/%.1f best %s/%.1f tol %.1f -> %s", encounter_definition->name,
								current_squad == NULL ? "<none>" : current_squad->name,
								furthest_occupied_squad_distance_squared == -REAL_MAX ? -1000.0f : furthest_distance,
								best_squad ? best_squad->name : "<none>",
								best_squad_distance_squared == REAL_MAX ? 1000.0f : best_distance,
								tolerance,
								migrate ? "migrate" : "stay");
						}
#endif
					}

					if (migrate)
					{
						struct encounter_actor_iterator iterator;
						struct actor_datum *actor;

						encounter_actor_iterator_new(&iterator, encounter_index);
						while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
						{
							if (BIT_VECTOR_TEST_FLAG(squad_source_bitvector, actor->meta.squad_index) && actor->meta.squad_index != best_squad_index)
							{
								actor_change_encounter(iterator.index, encounter_index, best_squad_index);
							}
						}
					}
				}
			}
		}
	}

	return;
}

void encounter_attach_actor(
	long actor_index,
	long encounter_index,
	short squad_index,
	boolean has_previous_team)
{
	if (ai_globals->ai_initialized_for_map)
	{
		struct actor_datum *actor = actor_get(actor_index);
		struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
		struct encounter_datum *encounter = encounter_get(encounter_index);
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
		struct squad_datum *squad = encounter_get_squad(encounter, squad_index);
		struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);
		short platoon_index = squad_definition->platoon_index;
		boolean activated = FALSE;

		match_assert(THIS_FILE, 650, actor->meta.encounter_index==NONE);

		actor->meta.disconnected_encounter_index = NONE;
		actor->meta.disconnected_squad_index = NONE;
		actor->meta.next_actor_index = encounter->first_actor_index;
		encounter->first_actor_index = actor_index;
		if (platoon_index < 0 || platoon_index >= encounter_definition->platoons.count)
		{
			platoon_index = NONE;
		}
		actor->meta.encounter_index = encounter_index;
		actor->meta.squad_index = squad_index;
		actor->meta.platoon_index = platoon_index;

		if (actor->meta.active && !actor->meta.dormant)
		{
			encounter_get(encounter_index)->remain_active_timer = 150;
			activated = encounter_activate(encounter_index);
		}
		if (!activated)
		{
			actor_set_active(actor_index, encounter->active);
			if (encounter->active)
			{
				actor_set_dormant(actor_index, FALSE);
			}
		}

		if (actor->meta.unit_index != NONE)
		{
			encounter_attach_unit(encounter_index, actor->meta.unit_index);
		}

		if (actor->meta.team_index != encounter->team_index)
		{
			if (has_previous_team)
			{
				if (encounter->current_count == 0)
				{
					encounter->team_index = actor->meta.team_index;
					ai_update_team_status();
				}
				else
				{
#ifdef DEBUG
					error(_error_silent, "WARNING: actor changing to encounter %s/%s is being forced to change teams", encounter_definition->name, squad_definition->name);
#endif
					actor_set_team(actor_index, encounter->team_index);
				}
			}
			else
			{
				actor_set_team(actor_index, encounter->team_index);
			}
		}

		encounter->original_count++;
		squad->original_count++;
		if (actor->meta.unique_leader)
		{
			encounter->unique_leader_count++;
		}
		if (platoon_index != NONE)
		{
			struct platoon_datum *platoon = encounter_get_platoon(encounter, platoon_index);

			actor->external_orders.defending = platoon->defending;
			actor->emotions.currently_defending = platoon->defending;
			platoon->original_count++;
		}
		encounter->status_dirty = TRUE;
	}

	return;
}

void encounter_update_status(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	boolean non_traitors_visible = FALSE;
	boolean running_post_combat = FALSE;
	boolean been_in_combat = FALSE;
	boolean had_visible_enemies = FALSE;
	struct encounter_actor_iterator iterator;
	struct actor_datum *actor;
	short index;
	boolean recent_enemy;

	encounter->enemy_alive = FALSE;
	encounter->enemy_visible = FALSE;
	encounter->current_fighting_count = 0;
	encounter->current_in_combat_count = 0;
	encounter->current_swarm_count = 0;
	encounter->current_count = 0;
	encounter->current_strength_fraction = 0.0f;

	for (index = 0; index < encounter->squad_count; index++)
	{
		struct squad_datum *squad = encounter_get_squad(encounter, index);

		squad->current_swarm_count = 0;
		squad->current_count = 0;
		squad->current_strength_fraction = 0.0f;
	}
	for (index = 0; index < encounter->platoon_count; index++)
	{
		struct platoon_datum *platoon = encounter_get_platoon(encounter, index);

		platoon->current_swarm_count = 0;
		platoon->current_count = 0;
		platoon->current_strength_fraction = 0.0f;
	}

	encounter_actor_iterator_new(&iterator, encounter_index);
	while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
	{
		struct squad_datum *squad = encounter_get_squad(encounter, actor->meta.squad_index);
		real strength_fraction;
		short count;

		if (actor->meta.unit_index != NONE)
		{
			strength_fraction = unit_get(actor->meta.unit_index)->object.body_vitality;
			count = 1;
		}
		else
		{
			count = actor->meta.swarm_unit_count;
			strength_fraction = (real)count / actor->meta.swarm_original_unit_count;
		}

		if (actor->meta.platoon_index != NONE)
		{
			struct platoon_datum *platoon = encounter_get_platoon(encounter, actor->meta.platoon_index);

			platoon->current_count += count;
			platoon->current_swarm_count += actor->meta.swarm * count;
			platoon->current_strength_fraction += strength_fraction;
		}

		squad->current_count += count;
		squad->current_swarm_count += actor->meta.swarm * count;
		squad->current_strength_fraction += strength_fraction;

		encounter->current_count += count;
		encounter->current_swarm_count += actor->meta.swarm * count;
		encounter->current_in_combat_count += actor_in_combat(iterator.index) * count;
		encounter->current_fighting_count += actor_is_fighting(iterator.index) * count;
		encounter->current_strength_fraction += strength_fraction;

		if (actor->target.target_prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(actor->target.target_prop_index);

			encounter->enemy_target = TRUE;
			if (!game_team_is_ally(actor->meta.team_index, prop->team_index))
			{
				non_traitors_visible = TRUE;
			}
			actor_in_combat(iterator.index);
			if (actor->state.had_visible_enemy)
			{
				been_in_combat = TRUE;
			}
			if (actor->state.been_in_combat)
			{
				had_visible_enemies = TRUE;
			}
			if (actor->state.combat_status >= 7)
			{
				encounter->enemy_visible = TRUE;
				encounter->enemy_alive = TRUE;
			}
			else if (prop->state >= 2 && prop->state <= 3)
			{
				if (!prop->dead)
				{
					encounter->enemy_alive = TRUE;
				}
			}
			else if (!TEST_FLAG(unit_get(prop->unit_index)->object.damage_flags, 2))
			{
				encounter->enemy_alive = TRUE;
			}
		}

		if (actor->external_orders.postcombat_type > 0)
		{
			running_post_combat = TRUE;
		}
	}

	if (non_traitors_visible)
	{
		encounter->enemy_traitor = FALSE;
	}

	recent_enemy = FALSE;
	if (encounter->enemy_visible ||
		(encounter->enemy_visible_timer != NONE && encounter->enemy_visible_timer < 60))
	{
		recent_enemy = TRUE;
	}
	else if (encounter->enemy_alive || (encounter->enemy_alive_timer != NONE && encounter->enemy_alive_timer < 60))
	{
		if (encounter->enemy_visible_timer != NONE && encounter->enemy_visible_timer < 450)
		{
			recent_enemy = TRUE;
		}
	}

	if (recent_enemy)
	{
		encounter->stand_down = FALSE;
		encounter->post_combat = FALSE;
	}
	else if (encounter->stand_down)
	{
		encounter->post_combat = FALSE;
		encounter->prebattle_living_count = encounter->current_count;
		encounter->corpse_ignore_time = game_time_get();
		encounter->enemies_defeated = 0;
		if (!encounter->enemy_target)
		{
			match_assert(THIS_FILE, 2156, !encounter->enemy_visible && !encounter->enemy_alive);
			encounter->enemy_visible_timer = NONE;
			encounter->enemy_alive_timer = NONE;
		}
	}
	else if (encounter->post_combat)
	{
		encounter->post_combat_delay = !running_post_combat;
		if (encounter->post_combat_delay_timer == 0)
		{
			encounter_stand_down(encounter_index);
		}
	}
	else if (been_in_combat && had_visible_enemies)
	{
		encounter_post_combat(encounter_index);
	}
	else
	{
		encounter_stand_down(encounter_index);
	}

	if (encounter->original_count > 0)
	{
		encounter->current_strength_fraction = MAX(0.0f, encounter->current_strength_fraction / encounter->original_count - 0.001f);
	}
	for (index = 0; index < encounter->squad_count; index++)
	{
		struct squad_datum *squad = encounter_get_squad(encounter, index);

		squad->current_strength_fraction = MAX(0.0f, squad->current_strength_fraction / squad->original_count - 0.001f);
	}
	for (index = 0; index < encounter->platoon_count; index++)
	{
		struct platoon_datum *platoon = encounter_get_platoon(encounter, index);

		platoon->current_strength_fraction = MAX(0.0f, platoon->current_strength_fraction / platoon->original_count - 0.001f);
	}

	encounter->status_dirty = FALSE;

	return;
}

void encounters_update_dirty_status(
	void)
{
	struct encounter_iterator iterator;
	struct encounter_datum *encounter;

	encounter_iterator_new(&iterator, FALSE);
	while ((encounter = encounter_iterator_next(&iterator)) != NULL)
	{
		if (encounter->status_dirty)
		{
			encounter_update_status(iterator.index);
		}
	}

	return;
}

void encounter_create(
	long encounter_index,
	short desired_platoon_index,
	short desired_squad_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
		boolean create_all_squads = desired_platoon_index == NONE && desired_squad_index == NONE;
		short squad_index;

#ifdef DEBUG
		if (ai_debug.print_placement)
		{
			if (desired_platoon_index != NONE)
			{
				console_printf(FALSE, "ai_place %s/%s", encounter_definition->name,
					TAG_BLOCK_GET_ELEMENT(&encounter_definition->platoons, desired_platoon_index, struct platoon_definition)->name);
			}
			else if (desired_squad_index != NONE)
			{
				console_printf(FALSE, "ai_place %s/%s", encounter_definition->name,
					TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, desired_squad_index, struct squad_definition)->name);
			}
			else
			{
				console_printf(FALSE, "ai_place %s", encounter_definition->name);
			}
		}
#endif

		for (squad_index = 0; squad_index < encounter_definition->squads.count; squad_index++)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);

			if (create_all_squads || squad_index == desired_squad_index ||
				(squad_definition->platoon_index != NONE && squad_definition->platoon_index == desired_platoon_index))
			{
				short variant_number = 0;
				short count;
				short actor_type;
				short actor_index;

				switch (game_difficulty_level_get())
				{
				case 0:
				case 1:
					count = squad_definition->min_count;
					break;
				case 2:
					count = (squad_definition->max_count + squad_definition->min_count) / 2;
					break;
				case 3:
					count = squad_definition->max_count;
					break;
				default:
					match_halt(THIS_FILE, 1730);
				}

				actor_type = squad_get_actor_type(squad_definition);
				switch (squad_definition->unique_leader_type)
				{
				case 0:
					{
						struct encounter_datum *encounter = encounter_get(encounter_index);
						boolean new_leader = FALSE;

						switch (actor_type)
						{
						case _actor_type_marine:
							if (encounter->unique_leader_count == 0)
							{
								new_leader = encounter->original_count + count >= 4;
							}
							else if (encounter->unique_leader_count == 1)
							{
								new_leader = encounter->original_count + count >= 10;
							}
#ifdef DEBUG
							if (ai_debug.print_placement)
							{
								console_printf(FALSE, "%s/%s: %d current %d leaders, create %d -> %s", encounter_definition->name, squad_definition->name,
									encounter->original_count, encounter->unique_leader_count, count, new_leader ? "new leader" : "no leader");
							}
#endif
							break;
						}
						if (!new_leader)
						{
							break;
						}
					}
				case 2:
					switch (actor_type)
					{
					case _actor_type_marine:
						variant_number = random_range(0, 2) + 100;
						break;
					}
					break;
				case 3:
					switch (actor_type)
					{
					case _actor_type_marine:
						variant_number = 100;
						break;
					}
					break;
				case 4:
					switch (actor_type)
					{
					case _actor_type_marine:
						variant_number = 101;
						break;
					}
					break;
				}

				for (actor_index = 0; actor_index < count; actor_index++)
				{
					encounter_place_actor(encounter_index, squad_index, variant_number, FALSE);
					variant_number = 0;
				}
			}
		}

		encounter_update_status(encounter_index);
		encounters_test_activation();
	}

	return;
}

static void encounter_control_actors(
	long encounter_index)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);
	struct encounter_actor_iterator iterator;
	struct actor_datum *actor;

	encounter_actor_iterator_new(&iterator, encounter_index);
	while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
	{
		boolean defending = FALSE;
		boolean maneuver = FALSE;

		actor->external_orders.stand_down = encounter->stand_down;
		actor->external_orders.playfighting = encounter->playfighting;
		if (!encounter->post_combat)
		{
			actor->external_orders.postcombat_type = 0;
			actor->external_orders.postcombat_prop_index = NONE;
		}
		if (actor->meta.platoon_index != NONE)
		{
			struct platoon_datum *platoon = encounter_get_platoon(encounter, actor->meta.platoon_index);

			defending = platoon->defending;
			maneuver = platoon->maneuvering && !platoon->maneuver_disable;
		}
		actor->external_orders.defending = defending;

		if (maneuver)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, actor->meta.squad_index, struct squad_definition);
			struct platoon_definition *platoon_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->platoons, actor->meta.platoon_index, struct platoon_definition);

			if (squad_definition->maneuver_squad_index >= 0 && squad_definition->maneuver_squad_index < encounter_definition->squads.count)
			{
				actor_change_encounter(iterator.index, encounter_index, squad_definition->maneuver_squad_index);
				actor_stimulus_maneuvering(iterator.index, TEST_FLAG(platoon_definition->flags, 1), TEST_FLAG(platoon_definition->flags, 0));
			}
		}
	}

	encounters_update_dirty_status();

	return;
}

void encounters_create_for_new_map(
	void)
{
	struct scenario *scenario = global_scenario_get();
	struct encounter_iterator iterator;

	encounter_iterator_new(&iterator, FALSE);
	while (encounter_iterator_next(&iterator))
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index), struct encounter_definition);
		boolean initially_created = !TEST_FLAG(encounter_definition->flags, 0);

#ifdef DEBUG
		if (DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_encounter_index) == DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index))
		{
			initially_created = TRUE;
		}
#endif

		if (initially_created)
		{
			encounter_create(iterator.index, NONE, NONE);
		}
	}

	return;
}

void encounters_update(
	void)
{
	long time = game_time_get();
	struct encounter_iterator iterator;
	short time_slice;

	if (time % 30 == 0)
	{
		encounters_update_dirty_status();
		encounters_test_activation();
	}
	time_slice = time % 15;

	encounter_iterator_new(&iterator, TRUE);
	while (encounter_iterator_next(&iterator))
	{
#ifdef DEBUG
		ai_profile.meters[_ai_meter_encounter].current_count++;
#endif
		if ((short)(DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index) % 15) == time_slice)
		{
			encounter_update_status(iterator.index);
			encounter_update_timers(iterator.index);
			encounter_update_respawn(iterator.index);
			encounter_update_squads(iterator.index);
			encounter_update_platoons(iterator.index);
			encounter_update_follow(iterator.index);
			encounter_control_actors(iterator.index);
		}
	}

	return;
}
