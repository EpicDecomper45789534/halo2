#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_player.h"
#include "ai/character_definitions.h"
#include "ai/clump.h"
#include "ai/props.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "units/units.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\clump.cpp"

static real const k_time_between_clump_state_updates = 1.0f;
static real const k_time_between_clump_perception_updates = 0.1f;
static real const k_irrelevant_disposal_time = 10.0f;
static real const k_irrelevant_disposal_distance = 15.0f;

enum
{
	MAX_PROPS_PER_CLUMP = 50,
	k_max_low_importance_props_per_clump = 20,
	k_max_temp_props = 100,
	k_clump_perception_object_mask = _object_mask_unit | _object_mask_projectile | _object_mask_creature
};

/* ---------- types */

struct clump_state
{
	short state;
	bool (*override)(long, real *, real *);
	short (*next_state)(long, real *, real *);
};

struct temp_prop
{
	short type;
	long object_index;
	short importance;
	long existing_prop_index;
};

/* ---------- prototypes */

void clump_deactivate(long clump_index);
long new_clump(real_point3d *origin, short team_index);
void clump_delete(long clump_index);
int __cdecl clump_qsort_compare_temp_props(void const *p1, void const *p2);
void recursive_clump_consider_object(long object_index, clump_datum *clump, temp_prop *prop_list, short *prop_list_count);
static short clump_consider_object(long object_index, clump_datum *clump, long existing_prop_index, temp_prop *prop, bool forced);
void clump_new_prop_init(clump_datum *clump, prop_datum *prop, short type, short importance, long object_index);
long clump_new_prop(clump_datum *clump, long object_index);
long clump_new_prop(clump_datum *clump, temp_prop *tprop);
long clump_new_prop_internal(clump_datum *original_clump, short importance);
long clump_new_prop(clump_datum *clump, prop_datum *original);
static void clump_new_prop_absorb(prop_datum *new_prop, prop_datum *old_prop);
static bool clump_prop_acknowledged_by_someone(long prop_index);
void clump_reset_combat_state(long clump_index);
short clump_state_idle_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_postcombat_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_searching_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_state_searching_override(long clump_index, real *member_state_array, real *cumulative_state_array);
short clump_state_attacking_next_state(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_state_attacking_override(long clump_index, real *member_state_array, real *cumulative_state_array);
bool clump_dialogue_team_prop_immediate(long clump_index, long prop_index, long actor_index);

/* ---------- globals */

s_data_array *clump_data;

short global_clump_state_combat_status_mapping[k_clump_state_count] =
{
	_actor_combat_status_asleep,
	_actor_combat_status_asleep,
	_actor_combat_status_alert,
	_actor_combat_status_active
};

char *clump_state_names[k_clump_state_count] =
{
	"Idle",
	"Postcombat",
	"Searching",
	"Attacking"
};

char *salience_names[NUMBER_OF_CLUMP_IMPORTANCES] =
{
	"ignore",
	"minimal",
	"moderate",
	"extreme",
	"-NO PROPS ALLOWED-"
};

clump_state global_clump_states[k_clump_state_count] =
{
	{ _clump_state_idle, NULL, clump_state_idle_next_state },
	{ _clump_state_postcombat, NULL, clump_state_postcombat_next_state },
	{ _clump_state_searching, clump_state_searching_override, clump_state_searching_next_state },
	{ _clump_state_attacking, clump_state_attacking_override, clump_state_attacking_next_state }
};

static profile_section ai_clump_update_section = { "ai_clump_update", NONE, true };
static profile_section ai_clump_update_activation_section = { "ai_clump_update_activation", NONE, true };
static profile_section ai_clumps_update_state_section = { "ai_clumps_update_state", NONE, true };
static profile_section ai_clump_update_position_section = { "ai_clump_update_position", NONE, true };
static profile_section ai_clumps_update_membership_section = { "ai_clumps_update_membership", NONE, true };
static profile_section ai_clump_update_perception_section = { "ai_clump_update_perception", NONE, true };
static profile_section ai_clump_consider_object_section = { "ai_clump_consider_object", NONE, true };
static profile_section ai_clump_refresh_props_state_refresh_section = { "ai_clump_refresh_props_state_refresh", NONE, true };
static profile_section ai_clump_refresh_props_section = { "ai_clump_refresh_props", NONE, true };
static profile_section ai_clump_update_state_section = { "ai_clump_update_state", NONE, true };

/* ---------- code */

void clumps_initialize(void)
{
	clump_data = data_new("clump", 20, sizeof(clump_datum), 0, THIS_FILE, 96, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 97, clump_data);
}

void clump_activate(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->active = true;
	clump->importance_threshold = _clump_importance_minimal;
}

void clump_deactivate(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->active = false;
	clump->last_active_time = game_time_get() - 1;
}

void clump_mark_relevance(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	clump->last_relevance_time = game_time_get();
}

long new_clump(real_point3d *origin, short team_index)
{
	long new_clump_index = datum_new(clump_data);

	if (new_clump_index == NONE)
	{
		long old_clump_index;
		long old_time;
		clump_iterator iterator;
		clump_datum *clump;

		clump_iterator_new(&iterator);
		old_clump_index = NONE;
		old_time = LONG_MAX;
		while ((clump = clump_iterator_next(&iterator)) != NULL)
		{
			if (clump->last_active_time < old_time)
			{
				old_time = clump->last_active_time;
				old_clump_index = iterator.index;
			}
		}
		if (old_clump_index != NONE)
		{
			if (AI_DEBUG_ENABLED(naimad_spew))
			{
				error(_error_silent, "Reallocating clump memory ...");
			}
			clump_delete(old_clump_index);
			new_clump_index = datum_new(clump_data);
		}
	}

	if (new_clump_index != NONE)
	{
		clump_datum *clump = clump_get(new_clump_index);
		short c;

		set_real_point3d(&clump->position, origin->x, origin->y, origin->z);
		clump->num_members = 0;
		clump->team_index = team_index;
		clump->first_actor_index = NONE;
		clump->first_prop_index = NONE;
		clump->active = true;
		clump->refresh_timer = 0;
		clump->last_active_time = game_time_get();
		clump->behavior_state = _clump_state_idle;
		clump->behavior_state_timer = game_time_get();
		clump->enemy_sighted_vocalized = false;
		clump->last_new_enemy_sighted_time = NONE;
		clump->last_relevance_time = NONE;
		clump->contains_disposable = false;
		clump->max_clump_perception_distance = 50.0f;
		clump->importance_threshold = _clump_importance_minimal;
		clump->death_count = 0;
		for (c = 0; c < k_clump_behavior_check_timer_count; c++)
		{
			clump->behavior_check_timer[c] = NONE;
		}
	}
	return new_clump_index;
}

void clump_remove_actor(long clump_index, long actor_index)
{
	clump_datum *clump = clump_get(clump_index);
	long *actor_ref;

	match_assert(THIS_FILE, 793, clump);
	actor_ref = &clump->first_actor_index;
	while (*actor_ref != NONE)
	{
		actor_datum *actor = actor_get(*actor_ref);
		if (*actor_ref == actor_index)
		{
			actor_prop_ref_iterator iterator;
			prop_ref_datum *prop_ref;

			*actor_ref = actor->meta.clump_next_actor_index;
			actor->meta.clump_index = NONE;
			actor_prop_ref_iterator_new(&iterator, actor_index);
			while ((prop_ref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				clump_remove_prop_ref(prop_ref);
			}
			clump->num_members = clump->num_members - 1;
			break;
		}
		actor_ref = &actor->meta.clump_next_actor_index;
	}
}

int __cdecl clump_qsort_compare_temp_props(void const *p1, void const *p2)
{
	temp_prop const *tp1 = (temp_prop const *)p1;
	temp_prop const *tp2 = (temp_prop const *)p2;

	if (tp1->importance > tp2->importance)
	{
		return -1;
	}
	if (tp1->importance < tp2->importance)
	{
		return 1;
	}
	if (tp1->existing_prop_index != NONE && tp2->existing_prop_index == NONE)
	{
		return -1;
	}
	return 1;
}

void recursive_clump_consider_object(long object_index, clump_datum *clump, temp_prop *prop_list, short *prop_list_count)
{
	while (object_index != NONE && *prop_list_count < k_max_temp_props)
	{
		object_datum *object = object_get(object_index);
		short importance = clump_consider_object(object_index, clump, NONE, &prop_list[*prop_list_count], false);

		if (importance >= clump->importance_threshold)
		{
			(*prop_list_count)++;
		}
		if (object->object.first_child_object_index != NONE)
		{
			recursive_clump_consider_object(object->object.first_child_object_index, clump, prop_list, prop_list_count);
		}
		object_index = object->object.next_object_index;
	}
}

static short clump_consider_object(long object_index, clump_datum *clump, long existing_prop_index, temp_prop *prop, bool forced)
{
	short result = _clump_importance_ignore;
	short ptype = _prop_type_unused;
	bool unknown_prop = false;
	object_datum *object;

	profile_enter(ai_clump_consider_object_section);
	object = object_try_and_get(object_index);
	if (object != NULL && (prop == NULL || object_mark(object_index)))
	{
		real_point3d object_position;
		real distance_squared;

		if (existing_prop_index != NONE)
		{
			prop_datum *existing_prop = PROP_GET(existing_prop_index);
			forced = existing_prop->forced_retention_time > game_time_get();
		}
		object_get_origin(object_index, &object_position);
		distance_squared = distance_squared3d(&clump->position, &object_position);
		if (forced || distance_squared < 2500.0)
		{
			switch (object->object.object_identifier.get_type())
			{
			case _object_type_vehicle:
				{
					unit_datum *vehicle = (unit_datum *)object;
					if (vehicle->unit.actor_index == NONE)
					{
						result = _clump_importance_minimal;
						ptype = _prop_type_vehicle;
						break;
					}
				}
				// fall through
			case _object_type_biped:
				{
					unit_datum *unit = (unit_datum *)object;
					bool dead = unit->object.damage_flags.test(_object_dead_bit);
					actor_datum *actor = NULL;
					bool enemy = false;
					bool is_player = false;
					short team_index;

					if (unit->unit.actor_index != NONE)
					{
						actor = actor_get(unit->unit.actor_index);
						team_index = actor->meta.team_index;
					}
					else if (unit->unit.player_index != NONE)
					{
						player_datum *player = player_get(unit->unit.player_index);
						team_index = player->configuration.team_index;
						is_player = true;
					}
					else
					{
						team_index = unit->unit.team_index;
					}

					if (team_index == clump->team_index)
					{
						enemy = false;
					}
					else
					{
						enemy = game_team_is_enemy(team_index, clump->team_index);
					}

					if (dead)
					{
						if (enemy)
						{
							ptype = _prop_type_enemy_body;
						}
						else
						{
							ptype = _prop_type_friend_body;
						}
						result = _clump_importance_minimal;
					}
					else if (enemy)
					{
						result = _clump_importance_extreme;
						ptype = _prop_type_enemy;
					}
					else
					{
						ptype = _prop_type_friend;
						if (is_player)
						{
							result = _clump_importance_extreme;
						}
					}
				}
				break;
			case _object_type_creature:
				{
					creature_datum *creature = (creature_datum *)object;
					if (creature->creature.ai_state_type == _ai_creature_state_swarm)
					{
						swarm_creature_state *creature_state = creature->creature.ai_state_type == _ai_creature_state_swarm
							? (swarm_creature_state *)OBJECT_HEADER_BLOCK_GET(object_index, creature, &creature->creature.ai_state_storage)
							: NULL;
						bool enemy;

						match_assert(THIS_FILE, 1342, creature_state);
						enemy = game_team_is_enemy(creature->creature.team_index, clump->team_index);
						if (enemy)
						{
							ptype = _prop_type_enemy;
							result = _clump_importance_extreme;
						}
						else
						{
							ptype = _prop_type_friend;
							result = _clump_importance_ignore;
						}
						if (creature_state->swarm_index != NONE)
						{
							swarm_creature_iterator iterator;
							creature_datum *other;

							swarm_creature_iterator_new(creature_state->swarm_index, &iterator);
							while ((other = swarm_creature_iterator_next(&iterator)) != NULL)
							{
								object_mark(iterator.creature_index);
							}
						}
					}
				}
				break;
			case _object_type_projectile:
				{
					struct projectile_definition *projectile_definition = projectile_definition_get(object->definition_index);
					if (match_assert_return(THIS_FILE, 1374, projectile_definition)->projectile.danger_radius > 0.0f)
					{
						projectile_datum *projectile = (projectile_datum *)object;
						if (projectile->object.parent_object_index == NONE || projectile->projectile.flags.test(_projectile_counting_down_bit))
						{
							result = _clump_importance_extreme;
							ptype = _prop_type_danger_zone;
						}
					}
				}
				break;
			default:
				unknown_prop = true;
				break;
			}

			if (!forced && result > 0)
			{
				real distance = square_root(distance_squared);
				if (existing_prop_index != NONE && clump_prop_acknowledged_by_someone(existing_prop_index))
				{
					result -= (short)(distance / (2.0f * clump->max_clump_perception_distance / 3.0f));
				}
				else
				{
					result -= (short)(distance / (clump->max_clump_perception_distance / 3.0f));
				}
				result = result > 0 ? result : 0;
			}
		}
	}

	if (prop != NULL && !unknown_prop)
	{
		prop->type = ptype;
		prop->existing_prop_index = existing_prop_index;
		prop->object_index = object_index;
		prop->importance = result;
	}
	profile_exit(ai_clump_consider_object_section);
	return result;
}

long clump_new_prop(clump_datum *clump, long object_index)
{
	temp_prop prop;

	object_marker_begin();
	clump_consider_object(object_index, clump, NONE, &prop, true);
	object_marker_end();
	return clump_new_prop(clump, &prop);
}

long clump_new_prop(clump_datum *clump, temp_prop *tprop)
{
	long prop_index = clump_new_prop_internal(clump, tprop->importance);

	if (prop_index != NONE)
	{
		prop_datum *prop = PROP_GET(prop_index);
		clump_new_prop_init(clump, prop, tprop->type, tprop->importance, tprop->object_index);
	}
	return prop_index;
}

long clump_new_prop(clump_datum *clump, prop_datum *original)
{
	long prop_index = NONE;
	prop_datum prop_copy = *original;

	prop_index = clump_new_prop_internal(clump, original->importance);
	if (prop_index != NONE)
	{
		prop_datum *new_prop = PROP_GET(prop_index);
		clump_new_prop_init(clump, new_prop, prop_copy.type, prop_copy.importance, prop_copy.object_index);
		clump_new_prop_absorb(new_prop, &prop_copy);
	}
	return prop_index;
}

static void clump_new_prop_absorb(prop_datum *new_prop, prop_datum *old_prop)
{
	new_prop->status = old_prop->status;
	new_prop->damage_inflicted = old_prop->damage_inflicted;
	new_prop->damage_sustained = old_prop->damage_sustained;
	csmemcpy(&new_prop->state, &old_prop->state, sizeof(prop_state));
	new_prop->current_pursuit_index = old_prop->current_pursuit_index;
	new_prop->num_discarded_areas = old_prop->num_discarded_areas;
	new_prop->pursuit_area = old_prop->pursuit_area;
	csmemcpy(new_prop->discarded_pursuit_areas, old_prop->discarded_pursuit_areas, sizeof(new_prop->discarded_pursuit_areas));
	new_prop->sighted = old_prop->sighted;
	new_prop->vocalized_investigate = old_prop->vocalized_investigate;
	new_prop->vocalized_pursuit = old_prop->vocalized_pursuit;
	new_prop->vocalized_pursuit_failure = old_prop->vocalized_pursuit_failure;
	new_prop->vocalized_remind = old_prop->vocalized_remind;
	new_prop->greeted = old_prop->greeted;
	new_prop->resurrecting = old_prop->resurrecting;
	new_prop->last_fight_vocalize_time = old_prop->last_fight_vocalize_time;
}

void clump_remove_prop_ref(prop_ref_datum *prop_ref);

static bool clump_prop_acknowledged_by_someone(long prop_index)
{
	bool result = false;
	prop_datum *prop = PROP_GET(prop_index);

	if (prop->status >= _prop_status_acknowledged)
	{
		result = true;
	}
	else
	{
		prop_ref_datum *pref;
		clump_prop_ref_iterator iterator;

		clump_prop_ref_iterator_new(&iterator, prop_index);
		while ((pref = clump_prop_ref_iterator_next(&iterator)) != NULL)
		{
			if (pref->status >= _prop_status_acknowledged)
			{
				result = true;
				break;
			}
		}
	}
	return result;
}

void clump_reset_state(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->behavior_state = _clump_state_idle;
	clump->behavior_state_timer = 0;
}

void clump_reset_combat_state(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);

	clump->enemy_sighted_vocalized = false;
}

short clump_state_idle_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	clump_datum *clump = clump_get(clump_index);

	clump->death_count = 0;
	return NONE;
}

short clump_state_postcombat_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	clump_datum *clump = clump_get(clump_index);

	if (game_ticks_to_seconds((real)(game_time_get() - clump->behavior_state_timer)) > 30.0f)
	{
		clump_reset_combat_state(clump_index);
		return _clump_state_idle;
	}
	return NONE;
}

short clump_state_searching_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	short result = NONE;

	if (cumulative_state_array[_prop_class_disregarded_orphan] == 0.0f)
	{
		result = _clump_state_postcombat;
	}
	return result;
}

bool clump_state_searching_override(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return cumulative_state_array[_prop_class_inspected_orphan] > 0.0;
}

short clump_state_attacking_next_state(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	short result = NONE;

	if (cumulative_state_array[_prop_class_disregarded_orphan] == 0.0)
	{
		result = _clump_state_postcombat;
	}
	else if (cumulative_state_array[_prop_class_certain_orphan] == 0.0f)
	{
		result = _clump_state_searching;
	}
	return result;
}

bool clump_state_attacking_override(long clump_index, real *member_state_array, real *cumulative_state_array)
{
	return cumulative_state_array[_prop_class_certain_orphan] > 0.0;
}

bool clump_request_grenade_throw(long actor_index, long clump_index)
{
	bool result = false;

	if (clump_index != NONE)
	{
#ifdef DEBUG
		clump_datum *clump = clump_get(clump_index);
		clump->grenade_throw_actor_index = actor_index;
		clump->grenade_throw_request_time = game_time_get();
#endif
		result = true;
	}
	return result;
}

void clump_notify_grenade_throw(long actor_index, long clump_index)
{
	if (clump_index != NONE)
	{
		clump_datum *clump = clump_get(clump_index);
		clump->last_grenade_throw_time = game_time_get();
	}
}

void clump_notify_death(long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	clump->death_count++;
}

bool clump_prop_found_allow_vocalization(long actor_index, long clump_index, long prop_index)
{
	bool result = true;

	if (clump_index != NONE)
	{
		result = !clump_dialogue_team_prop_immediate(clump_index, prop_index, actor_index);
	}
	return result;
}

short clump_calculate_postombat_result(long clump_index)
{
	short clump_dialogue_team;
	real dead_count;
	real living_count;
	clump_iterator iterator;
	clump_datum *clump = clump_get(clump_index);
	short result;

	living_count = 0.0f;
	dead_count = 0.0f;
	clump_dialogue_team = dialogue_team_get(clump->team_index);
	clump_iterator_new(&iterator);
	while ((clump = clump_iterator_next(&iterator)) != NULL)
	{
		if (dialogue_team_get(clump->team_index) == clump_dialogue_team)
		{
			living_count += (real)clump->num_members;
			dead_count += (real)clump->death_count;
		}
	}
	if (dead_count < 0.2f * living_count)
	{
		result = _clump_postcombat_won;
	}
	else if (dead_count < 0.8f * living_count)
	{
		result = _clump_postcombat_neutral;
	}
	else
	{
		result = _clump_postcombat_lost;
	}
	return result;
}

void clump_actor_iterator_new(clump_actor_iterator *iterator, long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	iterator->next_index = clump->first_actor_index;
}

void clump_actor_iterator_new(clump_actor_iterator *iterator, clump_datum *clump)
{
	iterator->next_index = clump->first_actor_index;
}

void clump_prop_iterator_new(clump_prop_iterator *iterator, long clump_index)
{
	clump_datum *clump = clump_get(clump_index);
	iterator->next_index = clump->first_prop_index;
}

void clump_iterator_new(clump_iterator *iterator)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(clump_data);
	}
}

clump_datum *clump_iterator_next(clump_iterator *iterator)
{
	clump_datum *clump = NULL;

	if (ai_globals->ai_initialized_for_map)
	{
		if (iterator->iterator.next())
		{
			clump = iterator->iterator.get_datum();
		}
		iterator->index = iterator->iterator.get_index();
	}
	return clump;
}

void actor_prop_ref_iterator_new(actor_prop_ref_iterator *iterator, long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	iterator->next_index = actor->meta.first_prop_ref_index;
}

prop_ref_datum *actor_prop_ref_iterator_next(actor_prop_ref_iterator *iterator)
{
	prop_ref_datum *result = NULL;

	if (iterator->next_index != NONE)
	{
		result = PROP_REF_GET(iterator->next_index);
		iterator->index = iterator->next_index;
		iterator->next_index = result->actor_next_prop_ref_index;
	}
	return result;
}

void clump_prop_ref_iterator_new(clump_prop_ref_iterator *iterator, long prop_index)
{
	prop_datum *prop = PROP_GET(prop_index);
	iterator->next_index = prop->first_prop_ref_index;
}

prop_ref_datum *clump_prop_ref_iterator_next(clump_prop_ref_iterator *iterator)
{
	prop_ref_datum *result = NULL;

	if (iterator->next_index != NONE)
	{
		result = PROP_REF_GET(iterator->next_index);
		iterator->index = iterator->next_index;
		iterator->next_index = result->clump_next_prop_ref_index;
	}
	return result;
}

void actor_remove_prop_ref(prop_ref_datum *prop_ref)
{
	actor_datum *actor = actor_get(prop_ref->actor_index);
	long pref_index = NONE;

	if (prop_ref->actor_prev_prop_ref_index == NONE)
	{
		prop_ref_datum *first = PROP_REF_GET(actor->meta.first_prop_ref_index);
		match_assert(THIS_FILE, 1985, first == prop_ref);
		pref_index = actor->meta.first_prop_ref_index;
		actor->meta.first_prop_ref_index = prop_ref->actor_next_prop_ref_index;
	}
	else
	{
		prop_ref_datum *prev = PROP_REF_GET(prop_ref->actor_prev_prop_ref_index);
		pref_index = prev->actor_next_prop_ref_index;
		prev->actor_next_prop_ref_index = prop_ref->actor_next_prop_ref_index;
	}
	if (prop_ref->actor_next_prop_ref_index != NONE)
	{
		prop_ref_datum *next = PROP_REF_GET(prop_ref->actor_next_prop_ref_index);
		next->actor_prev_prop_ref_index = prop_ref->actor_prev_prop_ref_index;
	}
	match_assert(THIS_FILE, 2004, pref_index != NONE);
	actor_flush_prop(prop_ref->actor_index, pref_index);
	prop_ref->actor_index = NONE;
	prop_ref->actor_prev_prop_ref_index = NONE;
	prop_ref->actor_next_prop_ref_index = NONE;
}

void actor_remove_unacknowledged_prop_refs(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref;
	actor_prop_ref_iterator pref_iterator;

	match_assert(THIS_FILE, 2308, actor->meta.clump_index == NONE);
	actor_prop_ref_iterator_new(&pref_iterator, actor_index);
	while ((pref = actor_prop_ref_iterator_next(&pref_iterator)) != NULL)
	{
		if (pref->status <= _prop_status_unacknowledged)
		{
			match_assert(THIS_FILE, 2316, pref->tracking_index==NONE);
			actor_remove_prop_ref(pref);
			datum_delete(prop_ref_data, pref_iterator.index);
		}
	}
}

actor_datum *clump_actor_iterator_next(clump_actor_iterator *iterator)
{
	actor_datum *result = NULL;

	if (iterator->next_index != NONE)
	{
		result = actor_get(iterator->next_index);
		match_assert(THIS_FILE, 2837, result);
		iterator->index = iterator->next_index;
		iterator->next_index = result->meta.clump_next_actor_index;
	}
	return result;
}

real score_clump(actor_datum *actor, clump_datum *clump)
{
	real dist = distance3d(&actor->input.position.body_position, &clump->position);
	short result;

	if (dist > 6.0)
	{
		return 0.0f;
	}
	if (dist < 2.5)
	{
		return 1.0f;
	}
	result = (short)(clump->num_members * 10.0 / dist);
	return (real)(result > 1.0 ? 1.0 : result);
}
