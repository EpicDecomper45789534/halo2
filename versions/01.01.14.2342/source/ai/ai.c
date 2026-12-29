/*
AI.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "main/main.h"
#include "math/real_math.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_files.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/collision_usage.h"
#include "objects/damage.h"
#include "units/units.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "game/game.h"
#include "game/players.h"
#include "game/game_time.h"
#include "game/game_globals.h"
#include "game/game_allegiance.h"
#include "scenario/scenario.h"
#include "ai/ai.h"
#include "ai/actions.h"
#include "ai/actors.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/encounters.h"
#include "ai/path.h"
#include "ai/props.h"

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\ai.c"

/* ---------- constants */

enum
{
	MAXIMUM_LINE_OF_FIRE_PILLS = 32,
	MAXIMUM_BALLISTIC_DEBUG_PILLS = 16,
	MAXIMUM_BALLISTIC_DEBUG_POINTS = 64,
	MAXIMUM_POTENTIALLY_RELEASABLE_ENTRIES = 256
};

/* ---------- types */

struct line_of_fire_pill
{
#ifdef DEBUG
	boolean hit;
#endif
	boolean sphere;
	real_point3d base;
	real_vector3d height;
	long prop_index;
	long unit_index;
	real width;
};

struct potentially_releasable_entry
{
	boolean encounterless_actor;
	long index;
	long last_active_time;
};

struct potentially_releasable_storage
{
	short count;
	short next_entry_index;
	struct potentially_releasable_entry entries[MAXIMUM_POTENTIALLY_RELEASABLE_ENTRIES];
};

/* ---------- prototypes */

void action_obey_flush_command_indices(long actor_index);
static void ai_place_pending_mounted_weapons(void);
static void ai_flush_spatial_effects(void);
static boolean ai_enemies_endanger_player(boolean attacking);
static int potentially_releasable_entry_compare(void const *a, void const *b);
static void ai_generate_line_of_fire_pill(long unit_index, long prop_index, struct line_of_fire_pill *pill);
static short ai_find_line_of_fire_friend_pills(long actor_index, short maximum_count, struct line_of_fire_pill *pills);

/* ---------- globals */

extern char const *global_game_team_names[];

struct ai_globals *ai_globals;

TAG_ENUM(ai_sound_volume_enum, NUMBER_OF_AI_SOUND_VOLUMES)
{
	"silent",
	"medium",
	"loud",
	"shout",
	"quiet"
};

/* ---------- code */

void ai_initialize(
	void)
{
	ai_globals = (struct ai_globals *)game_state_malloc("ai globals", NULL, sizeof(struct ai_globals));
	match_assert(THIS_FILE, 140, ai_globals);
	csmemset(ai_globals, 0, sizeof(struct ai_globals));

	ai_debug_initialize();
	ai_profile_initialize();
	paths_initialize();
	actors_initialize();
	props_initialize();
	encounters_initialize();
	ai_script_initialize();
	ai_communication_initialize();
	actor_move_initialize();

	return;
}

void ai_dispose(
	void)
{
	ai_communication_dispose();
	ai_script_dispose();
	encounters_dispose();
	props_dispose();
	actors_dispose();
	paths_dispose();
	ai_profile_dispose();
	ai_debug_dispose();

	return;
}

void ai_dispose_from_old_map(
	void)
{
	ai_communication_dispose_from_old_map();
	ai_script_dispose_from_old_map();
	encounters_dispose_from_old_map();
	props_dispose_from_old_map();
	actors_dispose_from_old_map();
	paths_dispose_from_old_map();
	ai_profile_dispose_from_old_map();
	ai_debug_dispose_from_old_map();

	ai_globals->ai_initialized_for_map = FALSE;

	return;
}

void ai_place(
	void)
{
	encounters_create_for_new_map();

	return;
}

void ai_globals_ai_active(
	boolean active)
{
	match_assert(THIS_FILE, 314, ai_globals);
	ai_globals->ai_active = active;

	return;
}

void ai_globals_dialogue_triggers_enabled(
	boolean enable)
{
	match_assert(THIS_FILE, 323, ai_globals);
	ai_globals->dialogue_triggers_enabled = enable;

	return;
}

void ai_globals_grenades_enabled(
	boolean enable)
{
	match_assert(THIS_FILE, 332, ai_globals);
	ai_globals->grenades_enabled = enable;

	return;
}

void ai_get_major_upgrade_chance(
	short upgrade_type,
	boolean *force_major,
	boolean *is_random,
	real *random_chance)
{
	match_assert(THIS_FILE, 344, force_major && is_random && random_chance);

	switch (upgrade_type)
	{
	case 3:
		*is_random = FALSE;
		*force_major = FALSE;
		break;
	case 4:
		*is_random = FALSE;
		*force_major = TRUE;
		break;
	case 1:
		*is_random = TRUE;
		*random_chance = game_difficulty_get_value(29);
		break;
	case 2:
		*is_random = TRUE;
		*random_chance = game_difficulty_get_value(30);
		break;
	default:
		*is_random = TRUE;
		*random_chance = game_difficulty_get_value(28);
		break;
	}

	return;
}

boolean ai_adjust_damage(
	long owner_actor_index,
	struct damage_data *damage_data,
	real *damage)
{
	boolean result = FALSE;

	if (owner_actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(owner_actor_index);

		if (TEST_FLAG(damage_data->flags, 3) && actor->control.burst_damage_modifier > 0.0f)
		{
			*damage *= actor->control.burst_damage_modifier;
			result = TRUE;
		}

		if (actor->external_orders.playfighting)
		{
			*damage *= 0.3f;
			result = TRUE;
		}
	}

	return result;
}

void ai_erase(
	long encounter_index,
	long platoon_index,
	long squad_index,
	boolean delete_immediately)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (encounter_index == NONE)
		{
			struct actor_iterator iterator;

			actor_iterator_new(&iterator, FALSE);

			while (actor_iterator_next(&iterator))
			{
				actor_erase(iterator.index, delete_immediately);
			}
		}
		else
		{
			struct encounter_actor_iterator iterator;
			struct actor_datum *actor;

			encounter_actor_iterator_new(&iterator, encounter_index);

			while (actor = encounter_actor_iterator_next(&iterator))
			{
				if ((platoon_index == NONE || actor->meta.platoon_index == platoon_index) &&
					(squad_index == NONE || actor->meta.squad_index == squad_index))
				{
					actor_erase(iterator.index, delete_immediately);
				}
			}
		}
	}

	return;
}

boolean ai_release_inactive_swarms(
	char *result_description,
	boolean *more_to_release)
{
	short swarm_unit_count = 0;
	struct actor_iterator iterator;
	struct actor_datum *actor;

	match_assert(THIS_FILE, 503, result_description && more_to_release);

	actor_iterator_new(&iterator, FALSE);

	while (actor = actor_iterator_next(&iterator))
	{
		if (actor->meta.swarm && !actor->meta.active && actor->meta.last_active_time != NONE)
		{
			swarm_unit_count += actor->meta.swarm_unit_count;
			actor_erase(iterator.index, TRUE);
		}
	}

	sprintf(result_description, "%d swarm units", swarm_unit_count);
	*more_to_release = FALSE;

	return swarm_unit_count > 0;
}

static int potentially_releasable_entry_compare(
	void const *a,
	void const *b)
{
	struct potentially_releasable_entry const *entry_a = (struct potentially_releasable_entry const *)a;
	struct potentially_releasable_entry const *entry_b = (struct potentially_releasable_entry const *)b;

	if (entry_b->last_active_time < entry_a->last_active_time)
	{
		return 1;
	}
	else if (entry_b->last_active_time > entry_a->last_active_time)
	{
		return -1;
	}
	else if (entry_a->encounterless_actor > entry_b->encounterless_actor)
	{
		return -1;
	}

	return entry_a->encounterless_actor < entry_b->encounterless_actor;
}

void ai_find_inactive_encounters(
	void *working_memory,
	word working_memory_size)
{
	struct potentially_releasable_storage *storage = (struct potentially_releasable_storage *)working_memory;

	match_assert(THIS_FILE, 558, working_memory_size >= sizeof(struct potentially_releasable_storage));

	storage->count = 0;
	storage->next_entry_index = 0;

	{
		struct encounter_actor_iterator iterator;
		struct actor_datum *actor;

		encounter_actor_iterator_new(&iterator, NONE);

		while ((actor = encounter_actor_iterator_next(&iterator)) != NULL &&
			storage->count < MAXIMUM_POTENTIALLY_RELEASABLE_ENTRIES)
		{
			if (!actor->meta.active && actor->meta.last_active_time != NONE)
			{
				storage->entries[storage->count].encounterless_actor = TRUE;
				storage->entries[storage->count].index = iterator.index;
				storage->entries[storage->count].last_active_time = actor->meta.last_active_time;
				storage->count++;
			}
		}
	}

	{
		struct encounter_iterator iterator;
		struct encounter_datum *encounter;

		encounter_iterator_new(&iterator, FALSE);

		while ((encounter = encounter_iterator_next(&iterator)) != NULL &&
			storage->count < MAXIMUM_POTENTIALLY_RELEASABLE_ENTRIES)
		{
			if (!encounter->active && encounter->current_count > 0 && encounter->last_active_time != NONE)
			{
				storage->entries[storage->count].encounterless_actor = FALSE;
				storage->entries[storage->count].index = iterator.index;
				storage->entries[storage->count].last_active_time = encounter->last_active_time;
				storage->count++;
			}
		}
	}

	if (storage->count > 0)
	{
		qsort(storage->entries, storage->count, sizeof(struct potentially_releasable_entry), potentially_releasable_entry_compare);
	}

	return;
}

boolean ai_release_inactive_encounters(
	char *result_description,
	boolean *more_to_release,
	void *working_memory,
	word working_memory_size)
{
	struct potentially_releasable_storage *storage = (struct potentially_releasable_storage *)working_memory;
	boolean result = FALSE;

	match_assert(THIS_FILE, 624, result_description && more_to_release);
	match_assert(THIS_FILE, 625, working_memory_size >= sizeof(struct potentially_releasable_storage));

	if (storage->next_entry_index < storage->count)
	{
		struct potentially_releasable_entry *entry = &storage->entries[storage->next_entry_index];

		if (entry->encounterless_actor)
		{
			struct actor_datum *actor = actor_get(entry->index);

			sprintf(result_description, "encounterless-actor %s",
				tag_name_strip_path(tag_get_name(actor->meta.variant_definition_index)));
			actor_erase(entry->index, TRUE);
		}
		else
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
				DATUM_INDEX_TO_ABSOLUTE_INDEX(entry->index), struct encounter_definition);
			struct encounter_datum *encounter = encounter_get(entry->index);

			sprintf(result_description, "encounter %s (%d units)", encounter_definition->name, encounter->current_count);
			ai_erase(entry->index, NONE, NONE, TRUE);
		}

		storage->next_entry_index++;
		result = TRUE;
	}

	*more_to_release = storage->next_entry_index < storage->count;

	return result;
}

boolean ai_try_vehicle_eviction(
	long actor_index,
	long requesting_unit_index,
	boolean actually_evict)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (requesting_unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(requesting_unit_index);

		if (unit->unit.player_index != NONE && !game_team_is_enemy(unit->object.owner_team_index, actor->meta.team_index))
		{
			result = TRUE;

			if (actually_evict)
			{
				actor_stimulus_vehicle_eviction(actor_index);
			}
		}
	}

	return result;
}

long ai_get_responsible_unit(
	long object_index,
	boolean responsible_for_weapon_fire)
{
	long result = NONE;

	if (object_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			if (responsible_for_weapon_fire && unit->unit.gunner_object_index != NONE)
			{
				result = unit->unit.gunner_object_index;
			}
			else if (unit->unit.driver_object_index != NONE)
			{
				result = unit->unit.driver_object_index;
			}
			else
			{
				result = object_index;
			}

#ifdef DEBUG
			if (result != NONE && game_connection() == 0 && ai_debug.ignore_player &&
				unit_get(result)->unit.player_index != NONE)
			{
				result = NONE;
			}
#endif
		}
	}

	return result;
}

void ai_handle_death(
	long unit_index,
	long owner_object_index,
	short damage_category)
{
	long responsible_unit_index = ai_get_responsible_unit(owner_object_index, damage_category != 9);
	short type = 0;

	if (unit_index == responsible_unit_index)
	{
		type = 1;
	}
	else if (responsible_unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_datum *responsible_unit = unit_get(responsible_unit_index);

		type = game_team_is_enemy(unit->object.owner_team_index, responsible_unit->object.owner_team_index) ? 3 : 2;
	}

	ai_communication_event(0, unit_index, responsible_unit_index, type, damage_category, NONE, NULL);
	ai_conversation_unit_died(unit_index, FALSE);
	encounters_unit_died(unit_index);

	return;
}

boolean ai_handle_killing_spree(
	long unit_index,
	short killing_spree_count)
{
	struct unit_datum *unit = unit_get(unit_index);
	short threshold = unit->unit.player_index != NONE ? 5 : 3;
	boolean result = FALSE;

#ifdef DEBUG
	if (ai_debug.print_killing_sprees)
	{
		char name[512];

		if (unit->unit.player_index == NONE)
		{
			ai_debug_describe_actor(unit->unit.actor_index, unit_index, TRUE, name, sizeof(name));
		}
		else
		{
			sprintf(name, "player%d", unit->unit.player_index & 0xffff);
		}

		console_printf(FALSE, "%s killing spree: %d", name, killing_spree_count);
	}
#endif

	if (killing_spree_count >= threshold)
	{
		ai_communication_event(1, unit_index, NONE, NONE, NONE, NONE, NULL);
		result = TRUE;
	}

	return result;
}

void ai_handle_allegiance_status_changed(
	short team1_index,
	short team2_index,
	boolean broken,
	boolean permanently_broken)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;

#ifdef DEBUG
	if (ai_debug.print_allegiance)
	{
		console_printf(FALSE, "allegiance between teams %s and %s %s%s",
			global_game_team_names[team1_index],
			global_game_team_names[team2_index],
			broken ? "broken" : "reformed",
			permanently_broken ? " permanently" : "");
	}
#endif

	actor_iterator_new(&iterator, TRUE);

	while (actor = actor_iterator_next(&iterator))
	{
		short team_index = actor->meta.team_index;
		short other_team_index;

		if (team_index == team1_index)
		{
			other_team_index = team2_index;
		}
		else if (team_index == team2_index)
		{
			other_team_index = team1_index;
		}
		else
		{
			other_team_index = NONE;
		}

		if (other_team_index != NONE)
		{
			struct prop_iterator prop_iterator;
			struct prop_datum *prop;

			prop_iterator_new(&prop_iterator, iterator.index);

			while (prop = prop_iterator_next(&prop_iterator))
			{
				if (prop->team_index == other_team_index)
				{
					if (!permanently_broken)
					{
						prop->ally = TRUE;
						prop->ally_status_changed = TRUE;
					}

					if (!broken || permanently_broken)
					{
						prop->enemy = broken;
						prop->unopposable_enemy = actor_compute_prop_unopposable(iterator.index, prop_iterator.index);
						prop->target_weight = actor_compute_prop_target_weight(iterator.index, prop_iterator.index);
					}
				}
			}
		}
	}

	return;
}

void ai_handle_allegiance_broken_notification(
	short team1_index,
	short team2_index,
	boolean broken)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;

#ifdef DEBUG
	if (ai_debug.print_allegiance)
	{
		console_printf(FALSE, "allegiance between teams %s and %s communicated as %s",
			global_game_team_names[team1_index],
			global_game_team_names[team2_index],
			broken ? "broken" : "reformed");
	}
#endif

	actor_iterator_new(&iterator, TRUE);

	while (actor = actor_iterator_next(&iterator))
	{
		short team_index = actor->meta.team_index;
		short other_team_index;

		if (team_index == team1_index)
		{
			other_team_index = team2_index;
		}
		else if (team_index == team2_index)
		{
			other_team_index = team1_index;
		}
		else
		{
			other_team_index = NONE;
		}

		if (other_team_index != NONE)
		{
			struct prop_iterator prop_iterator;
			struct prop_datum *prop;

			prop_iterator_new(&prop_iterator, iterator.index);

			while (prop = prop_iterator_next(&prop_iterator))
			{
				if (prop->team_index == other_team_index)
				{
					prop->ally = TRUE;
					prop->ally_status_changed = FALSE;
					prop->enemy = broken;
					prop->unopposable_enemy = actor_compute_prop_unopposable(iterator.index, prop_iterator.index);
					prop->target_weight = actor_compute_prop_target_weight(iterator.index, prop_iterator.index);
				}
			}
		}
	}

	game_allegiance_notify_change(team1_index, team2_index);

	return;
}

void ai_update_team_status(
	void)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;

	actor_iterator_new(&iterator, TRUE);

	while (actor = actor_iterator_next(&iterator))
	{
		struct prop_iterator prop_iterator;
		struct prop_datum *prop;

		prop_iterator_new(&prop_iterator, iterator.index);

		while (prop = prop_iterator_next(&prop_iterator))
		{
			prop->team_index = unit_get(prop->unit_index)->object.owner_team_index;
			prop->enemy = game_team_is_enemy(actor->meta.team_index, prop->team_index);
			prop->ally = game_team_is_ally(actor->meta.team_index, prop->team_index);
			prop->unopposable_enemy = actor_compute_prop_unopposable(iterator.index, prop_iterator.index);
			prop->target_weight = actor_compute_prop_target_weight(iterator.index, prop_iterator.index);
		}
	}

	return;
}

void ai_handle_bump(
	long biped_index,
	long object_index,
	real_vector3d const *old_velocity)
{
	object_index = ai_get_responsible_unit(object_index, FALSE);

	if (object_index != NONE)
	{
		struct unit_datum *other_unit = unit_get(object_index);

		if (other_unit->object.type == 0)
		{
			struct unit_datum *biped = unit_get(biped_index);

			if (biped->unit.actor_index != NONE)
			{
				long prop_index = prop_get_base_by_unit_index(biped->unit.actor_index, object_index, TRUE, FALSE);

				if (prop_index != NONE)
				{
					actor_handle_unit_effect(biped->unit.actor_index, prop_index, 0);
				}
			}

			if (other_unit->unit.actor_index != NONE)
			{
				long prop_index = prop_get_base_by_unit_index(other_unit->unit.actor_index, biped_index, TRUE, FALSE);

				if (prop_index != NONE)
				{
					actor_handle_unit_effect(other_unit->unit.actor_index, prop_index, 0);
				}
			}
		}
	}

	return;
}

void ai_handle_damage(
	long unit_index,
	long shooter_object_index,
	short damage_category,
	real fraction,
	real_vector3d *damage_velocity,
	boolean delayed)
{
	struct unit_datum *unit = unit_get(unit_index);
	long responsible_unit_index = ai_get_responsible_unit(shooter_object_index, damage_category != 9);
	struct unit_datum *responsible_unit = responsible_unit_index == NONE ? NULL : unit_get(responsible_unit_index);
	short type;

	if (!delayed && damage_category != 1 && unit->unit.actor_index != NONE)
	{
		actor_handle_damage(unit->unit.actor_index, responsible_unit_index, fraction, damage_velocity);
	}

	type = 0;

	if (unit_index == responsible_unit_index)
	{
		type = 1;
	}
	else if (responsible_unit)
	{
		type = game_team_is_enemy(unit->object.owner_team_index, responsible_unit->object.owner_team_index) ? 3 : 2;
	}

	if (!delayed && type == 2)
	{
		ai_communication_event(3, unit_index, responsible_unit_index, 2, damage_category, NONE, NULL);
	}
	else if (fraction >= 0.3f)
	{
		ai_communication_event(2, unit_index, responsible_unit_index, type, damage_category, NONE, NULL);
	}

	if (responsible_unit)
	{
		game_allegiance_provoke(responsible_unit->object.owner_team_index, unit->object.owner_team_index);
	}

	return;
}

static void ai_place_pending_mounted_weapons(
	void)
{
	short i;

	for (i = 0; i < ai_globals->mounted_weapon_unit_count; i++)
	{
		long unit_index = ai_globals->mounted_weapon_unit_indices[i];
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		short seat_index;

		for (seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
		{
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, struct unit_seat);

			if (seat->built_in_actor_reference.index != NONE)
			{
				struct actor_starting_location_definition starting_location;
				long actor_index;

				csmemset(&starting_location, 0, sizeof(starting_location));
				starting_location.command_list_index = NONE;
				object_get_origin(unit_index, &starting_location.position);

				actor_index = actor_place(seat->built_in_actor_reference.index, NONE, NONE, &starting_location, FALSE, 0);

				if (actor_index != NONE)
				{
					struct actor_datum *actor = actor_get(actor_index);

					unit_enter_seat(actor->meta.unit_index, unit_index, seat_index);
				}
			}
		}
	}

	ai_globals->mounted_weapon_unit_count = 0;

	return;
}

void ai_create_mounted_weapons_for_unit(
	long unit_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (ai_globals->mounted_weapon_unit_count < 8)
		{
			ai_globals->mounted_weapon_unit_indices[ai_globals->mounted_weapon_unit_count] = unit_index;
			ai_globals->mounted_weapon_unit_count++;
		}
#ifdef DEBUG
		else
		{
			error(_error_silent, "WARNING: cannot create mounted weapons for %s, exceeded MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS",
				tag_name_strip_path(tag_get_name(unit_get(unit_index)->definition_index)));
		}
#endif
	}

	return;
}

void ai_handle_deleted_object(
	long deleted_object_index)
{
	struct data_iterator iterator;
	struct prop_datum *prop;
	short i;

	if (ai_globals->ai_initialized_for_map)
	{
		if (TEST_FLAG(_object_mask_unit, object_get(deleted_object_index)->object.type))
		{
			struct unit_datum *unit = unit_get(deleted_object_index);

			if (unit->unit.actor_index != NONE)
			{
				actor_delete(unit->unit.actor_index, FALSE);
			}
			else if (unit->unit.swarm_actor_index != NONE)
			{
				actor_swarm_unit_died(unit->unit.swarm_actor_index, deleted_object_index);
			}

			data_iterator_new(&iterator, prop_data);

			while (prop = data_iterator_next(&iterator))
			{
				if (prop->unit_index == deleted_object_index)
				{
					actor_switch_props(prop->owner_actor_index, iterator.index, NONE);
					prop_delete(prop->owner_actor_index, iterator.index);
				}
				else if (prop->vehicle_index == deleted_object_index)
				{
					prop->vehicle_index = NONE;
					prop->dangerous_vehicle_driver = FALSE;
					prop->vehicle_gunner = FALSE;
				}
			}

			ai_conversation_unit_died(deleted_object_index, TRUE);

			for (i = 0; i < ai_globals->mounted_weapon_unit_count; i++)
			{
				if (ai_globals->mounted_weapon_unit_indices[i] == deleted_object_index)
				{
					ai_globals->mounted_weapon_unit_count--;

					if (ai_globals->mounted_weapon_unit_count > 0)
					{
						ai_globals->mounted_weapon_unit_indices[i] = ai_globals->mounted_weapon_unit_indices[ai_globals->mounted_weapon_unit_count];
					}
				}
			}
		}
	}

	return;
}

void ai_handle_unit_effect(
	long owner_unit_index,
	short effect_type,
	short volume)
{
	if (ai_globals->ai_initialized_for_map)
	{
		match_assert(THIS_FILE, 1833, volume>=0 && volume<NUMBER_OF_AI_SOUND_VOLUMES);
		match_assert(THIS_FILE, 1834, effect_type>=0 && effect_type<NUMBER_OF_AI_UNIT_EFFECTS);

		if (owner_unit_index != NONE && volume > 0)
		{
			struct unit_datum *unit = unit_get(owner_unit_index);
			long time = game_time_get();

			if (
#ifdef DEBUG
				!(game_connection() == 0 && ai_debug.ignore_player && unit->unit.player_index != NONE) &&
#endif
				(effect_type > unit->unit.last_unit_effect_type || time > unit->unit.game_time_at_last_unit_effect + 30))
			{
				unit->unit.last_unit_effect_type = effect_type;
				unit->unit.game_time_at_last_unit_effect = time;

				if (unit->object.type == 1)
				{
					long child_index = unit->object.first_child_object_index;

					while (child_index != NONE)
					{
						struct object_datum *child = object_get(child_index);

						if (child->object.type == 0)
						{
							actors_handle_unit_effect(child_index, effect_type, volume);
						}

						child_index = child->object.next_object_index;
					}
				}
				else if (unit->object.type == 0)
				{
					actors_handle_unit_effect(owner_unit_index, effect_type, volume);
				}
			}
		}
	}

	return;
}

void ai_handle_enter_vehicle(
	long unit_index,
	long vehicle_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.actor_index != NONE)
	{
		ai_communication_event(36, unit_index, NONE, NONE, NONE, NONE, NULL);
	}

	return;
}

void ai_handle_exit_vehicle(
	long unit_index,
	long vehicle_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(unit->unit.actor_index);

		if (!actor->emotions.last_vehicle_exit_forced)
		{
			ai_communication_event(37, unit_index, NONE, NONE, NONE, NONE, NULL);
		}

		actor->emotions.last_vehicle_exit_forced = FALSE;
	}

	return;
}

static void ai_flush_spatial_effects(
	void)
{
	ai_globals->spatial_effects_last_index = 0;
	ai_globals->spatial_effects_first_index = 0;
	csmemset(ai_globals->spatial_effects, 0, sizeof(ai_globals->spatial_effects));

	return;
}

void ai_disconnect_from_structure_bsp(
	void)
{
	struct scenario *scenario = global_scenario_get();
	short encounter_index;
	long actor_index;

	for (encounter_index = 0; encounter_index < scenario->ai_encounters.count; encounter_index++)
	{
		struct encounter_datum *encounter = encounter_get(encounter_index);

		if (encounter->active && encounter->current_count > 0)
		{
			struct encounter_actor_iterator iterator;
			struct actor_datum *actor;

			encounter_actor_iterator_new(&iterator, encounter_index);
			while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
			{
				boolean transition = FALSE;
#ifdef DEBUG
				char description[256];

				ai_debug_describe_actor(iterator.index, NONE, TRUE, description, sizeof(description));
#endif

				if (actor->target.target_prop_index != NONE && actor->target.target_type >= 5)
				{
					struct prop_datum *target_prop = prop_get(actor->target.target_prop_index);

					if (target_prop->state >= 4 && target_prop->state <= 5)
					{
						match_assert(THIS_FILE, 2233, target_prop->parent_prop_index != NONE);
						target_prop = prop_get(target_prop->parent_prop_index);
					}

					if (target_prop->player &&
						actor->state.uncertain_combat_timer != NONE &&
						actor->state.uncertain_combat_timer < 90 &&
						target_prop->distance < 10.0f)
					{
						transition = TRUE;
					}
				}
				else if (!game_team_is_enemy(actor->meta.team_index, 1))
				{
					struct prop_iterator prop_iterator;
					struct prop_datum *prop;

					prop_iterator_new(&prop_iterator, iterator.index);
					while ((prop = prop_iterator_next(&prop_iterator)) != NULL)
					{
						if (prop->player && (prop->visibility >= 2 || prop->distance < 3.0f))
						{
							transition = TRUE;
						}
					}
				}

				if (!transition)
				{
					continue;
				}

				if (actor->meta.swarm)
				{
					struct swarm_datum *swarm;
					unsigned long *pvs;
					long components_outside_pvs[MAXIMUM_NUMBER_OF_UNITS_PER_SWARM];
					short components_outside_pvs_count;
					short component_index;

					if (actor->meta.swarm_cache_index == NONE)
					{
						continue;
					}

					swarm = swarm_get(actor->meta.swarm_cache_index);
					pvs = players_get_combined_pvs();
					components_outside_pvs_count = 0;

					for (component_index = 0; component_index < swarm->unit_count; component_index++)
					{
						long unit_index = swarm->unit_indices[component_index];
						long parent_object_index = object_get_ultimate_parent(unit_index);
						struct object_datum *object = (struct object_datum *)object_get_and_verify_type(parent_object_index, NONE);
						short cluster_index = object->object.location.cluster_index;

						if (cluster_index == NONE || !BIT_VECTOR_TEST_FLAG(pvs, cluster_index))
						{
							match_assert(THIS_FILE, 2283, components_outside_pvs_count < MAXIMUM_NUMBER_OF_UNITS_PER_SWARM);
							components_outside_pvs[components_outside_pvs_count++] = swarm->unit_indices[component_index];
						}
					}

					if (components_outside_pvs_count == 0)
					{
#ifdef DEBUG
						if (ai_debug.print_bsp_transition)
						{
							error(_error_silent, "%s: all swarm inside PVS, transition unchanged", description);
						}
#endif
					}
					else if (components_outside_pvs_count == swarm->unit_count)
					{
#ifdef DEBUG
						if (ai_debug.print_bsp_transition)
						{
							error(_error_silent, "%s: no units inside PVS, do not transition", description);
						}
#endif
						continue;
					}
					else
					{
						short unit_count = swarm->unit_count;
						short reattached_count = 0;

						for (component_index = 0; component_index < components_outside_pvs_count; component_index++)
						{
							long unit_index = components_outside_pvs[component_index];

							actor_swarm_detach_from_unit(iterator.index, unit_index);
							if (actor_create_for_unit(TRUE, unit_index, actor->meta.variant_definition_index, actor->meta.encounter_index,
								actor->meta.squad_index, FALSE, iterator.index, FALSE, 2, 0, NONE, 0) == NONE)
							{
								object_delete(unit_index);
							}
							else
							{
								reattached_count++;
							}
						}

#ifdef DEBUG
						if (ai_debug.print_bsp_transition)
						{
							error(_error_silent, "%s: %d of %d units outside PVS, reattached %d%s",
								description,
								components_outside_pvs_count,
								unit_count,
								reattached_count,
								reattached_count < components_outside_pvs_count ? " (deleted some)" : "");
						}
#endif
					}
				}

				if (transition)
				{
#ifdef DEBUG
					if (ai_debug.print_bsp_transition)
					{
						error(_error_silent, "%s: disconnect and transition to new bsp", description);
					}
#endif
					actor->meta.disconnected_encounter_index = encounter_index;
					actor->meta.disconnected_squad_index = actor->meta.squad_index;
					actor_flush_position_indices(iterator.index);
					encounter_detach_actor(iterator.index, FALSE);
					encounterless_attach_actor(iterator.index);
				}
			}
		}

		encounter_force_deactivate(encounter_index);
	}

	actor_index = ai_globals->first_encounterless_actor_index;
	while (actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);
		long next_actor_index = actor->meta.next_actor_index;
		struct prop_iterator prop_iterator;
		struct prop_datum *prop;

		match_assert(THIS_FILE, 2378, actor->meta.encounterless);
		actor_flush_structure_indices(actor_index);

		prop_iterator_new(&prop_iterator, actor_index);
		while ((prop = prop_iterator_next(&prop_iterator)) != NULL)
		{
			prop->body_location.cluster_index = NONE;
			prop->body_location.leaf_index = NONE;
			prop->pathfinding_surface_index = NONE;
		}

		actor_index = next_actor_index;
	}

	return;
}

void ai_reconnect_to_structure_bsp(
	void)
{
	short structure_bsp_index = global_structure_bsp_index_get();
	long actor_index = ai_globals->first_encounterless_actor_index;

	while (actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);
		long next_actor_index = actor->meta.next_actor_index;

		match_assert(THIS_FILE, 2415, actor->meta.encounterless);

		if (actor->meta.disconnected_encounter_index != NONE)
		{
			struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
				DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.disconnected_encounter_index), struct encounter_definition);

			if (encounter->runtime_structure_bsp_reference_index == structure_bsp_index)
			{
				encounterless_detach_actor(actor_index);
				encounter_attach_actor(actor_index, actor->meta.disconnected_encounter_index, actor->meta.disconnected_squad_index, TRUE);
			}
		}

		actor_index = next_actor_index;
	}

	return;
}

long ai_get_race_from_team_index(
	short team_index)
{
	long result = 0;

	if (team_index == 1)
	{
		result = 1;
	}
	else if (team_index == 2)
	{
		result = 2;
	}
	else if (team_index == 3)
	{
		result = 4;
	}
	else if (team_index == 4)
	{
		result = 0x38;
	}
	else if (team_index == 5)
	{
		result = 0x40;
	}

	return result;
}

void ai_initialize_for_new_map(
	void)
{
	csmemset(ai_globals, 0, sizeof(struct ai_globals));
	ai_globals->ai_active = TRUE;
	ai_globals->ai_has_control_data = TRUE;
	ai_globals->first_encounterless_actor_index = NONE;
	ai_globals->grenades_enabled = TRUE;
	ai_globals->dialogue_triggers_enabled = TRUE;
	csmemset(ai_globals->last_chatter_time, NONE, sizeof(ai_globals->last_chatter_time));
	csmemset(ai_globals->last_talk_time, NONE, sizeof(ai_globals->last_talk_time));
	csmemset(ai_globals->last_shout_time, NONE, sizeof(ai_globals->last_shout_time));

	ai_debug_initialize_for_new_map();
	ai_profile_initialize_for_new_map();
	paths_initialize_for_new_map();
	actors_initialize_for_new_map();
	props_initialize_for_new_map();
	encounters_initialize_for_new_map();
	ai_script_initialize_for_new_map();
	ai_communication_initialize_for_new_map();
	ai_flush_spatial_effects();

	ai_globals->ai_initialized_for_map = TRUE;

	return;
}

void ai_update(
	void)
{
#ifdef DEBUG
	boolean active = ai_globals->ai_initialized_for_map && !ai_profile.disable_ai;
	boolean move_randomly = ai_profile.move_actors_randomly;
#else
	boolean active = ai_globals->ai_initialized_for_map;
	boolean move_randomly = FALSE;
#endif

	profile_function_enter(ai_update)

	if (active)
	{
		ai_debug_update();
		ai_profile_update();
		ai_place_pending_mounted_weapons();

		if (move_randomly)
		{
			actors_move_randomly();
			ai_globals->ai_has_control_data = TRUE;
		}
		else if (ai_globals->ai_active)
		{
			ai_conversation_update();
			encounters_update();
			actors_update();
			ai_globals->ai_has_control_data = TRUE;
		}
		else if (ai_globals->ai_has_control_data)
		{
			actors_freeze();
			ai_globals->ai_has_control_data = FALSE;
		}
	}

	profile_function_exit(ai_update)

	return;
}

boolean ai_consider_major_upgrade(
	long encounter_index,
	short squad_index,
	real chance)
{
	struct encounter_datum *encounter = encounter_get(encounter_index);
	struct squad_datum *squad = encounter_get_squad(encounter, squad_index);
	real error_bias = ai_globals->major_upgrade_error * (-1.0f / 3.0f);
	real squad_error_bias = -squad->major_upgrade_error;
	real bias = fabs(error_bias) > fabs(squad_error_bias) ? error_bias : squad_error_bias;
	real random = real_random();
	real threshold = bias + chance;
	boolean upgrade = random < threshold;
	real delta = (real)upgrade - chance;

	squad->major_upgrade_error += delta;
	ai_globals->major_upgrade_error += delta;

#ifdef DEBUG
	if (ai_debug.print_major_upgrade)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
			DATUM_INDEX_TO_ABSOLUTE_INDEX(encounter_index), struct encounter_definition);

		console_printf(FALSE, csprintf(temporary, "%s/%s major upgrade chance %.2f: %s (g %.2f s %.2f -> chance %.2f rand %.2f err %.2f)",
			encounter_definition->name,
			TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition)->name,
			chance,
			upgrade ? "YES" : "NO",
			error_bias,
			squad_error_bias,
			threshold,
			random,
			delta));
		error(_error_silent, "%s", temporary);
	}
#endif

	return upgrade;
}

static void ai_generate_line_of_fire_pill(
	long unit_index,
	long prop_index,
	struct line_of_fire_pill *pill)
{
	real height, width;

	biped_get_physics_pill(unit_index, &pill->base, &height, &width);

	pill->sphere = height == 0.0f;
	set_real_vector3d(&pill->height, 0.0f, 0.0f, height);
	pill->prop_index = prop_index;
	pill->unit_index = unit_index;
#ifdef DEBUG
	pill->hit = FALSE;
#endif
	pill->width = width + 0.15f;

	return;
}

static short ai_find_line_of_fire_friend_pills(
	long actor_index,
	short maximum_count,
	struct line_of_fire_pill *pills)
{
	struct actor_datum *actor = actor_get(actor_index);
	short count = 0;

	if (actor->meta.encounter_index != NONE)
	{
		struct encounter_actor_iterator iterator;
		struct actor_datum *friend_actor;

		encounter_actor_iterator_new(&iterator, actor->meta.encounter_index);
		while ((friend_actor = encounter_actor_iterator_next(&iterator)) != NULL)
		{
			if (iterator.index != actor_index &&
				count < maximum_count &&
				friend_actor->meta.unit_index != NONE &&
				friend_actor->input.vehicle_index == NONE)
			{
				ai_generate_line_of_fire_pill(friend_actor->meta.unit_index,
					prop_get_active_by_unit_index(actor_index, friend_actor->meta.unit_index), &pills[count]);
				count++;
			}
		}
	}

	{
		struct prop_iterator prop_iterator;
		struct prop_datum *prop;

		prop_iterator_new(&prop_iterator, actor_index);
		while ((prop = prop_iterator_next(&prop_iterator)) != NULL)
		{
			if (!prop->enemy && !prop->dead && prop->state == 3 && prop->vehicle_index == NONE)
			{
				struct object_datum *object = (struct object_datum *)object_get_and_verify_type(prop->unit_index, NONE);

				if (TEST_FLAG(_object_mask_biped, object->object.type))
				{
					if (actor->meta.encounter_index != NONE && prop->actor_index != NONE &&
						actor_get(prop->actor_index)->meta.encounter_index == actor->meta.encounter_index)
					{
						continue;
					}

					if (count < maximum_count)
					{
						ai_generate_line_of_fire_pill(prop->unit_index, prop_iterator.index, &pills[count]);
						count++;
					}
				}
			}
		}
	}

	return count;
}

boolean ai_test_line_of_fire(
	long actor_index,
	long ignore_unit_index,
	real_point3d const *origin,
	real_vector3d const *vector,
	long *prop_index_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct line_of_fire_pill pills[MAXIMUM_LINE_OF_FIRE_PILLS];
	boolean result;
	long hit_prop_index;
	short count;
	short pill_index;

#ifdef DEBUG
	ai_profile.meters[_ai_meter_line_of_fire].current_count++;
#endif

	result = TRUE;
	hit_prop_index = NONE;
	count = ai_find_line_of_fire_friend_pills(actor_index, MAXIMUM_LINE_OF_FIRE_PILLS, pills);

	for (pill_index = 0; pill_index < count; pill_index++)
	{
		if (pills[pill_index].unit_index != ignore_unit_index)
		{
			boolean hit;

			if (pills[pill_index].sphere)
			{
				hit = fast_vector_intersects_sphere(origin, vector, &pills[pill_index].base, (pills[pill_index].width));
			}
			else
			{
				hit = vector_intersects_pill3d(origin, vector, &pills[pill_index].base, &pills[pill_index].height, pills[pill_index].width);
			}

			if (hit)
			{
				result = FALSE;
				hit_prop_index = pills[pill_index].prop_index;
#ifdef DEBUG
				pills[pill_index].hit = TRUE;
#endif
				break;
			}
		}
	}

#ifdef DEBUG
	if (ai_debug.render_lineoffire)
	{
		ai_debug_lineoffire_new(origin, vector);
		for (pill_index = 0; pill_index < count; pill_index++)
		{
			ai_debug_lineoffire_addpill(&pills[pill_index].base, &pills[pill_index].height, pills[pill_index].width, pills[pill_index].hit);
		}
		ai_debug_lineoffire_success(result);
	}
#endif

	if (prop_index_reference)
	{
		*prop_index_reference = hit_prop_index;
	}

	return result;
}

short ai_test_line_of_sight(
	real_point3d const *p0,
	short p0_cluster_index,
	real_point3d const *p1,
	short p1_cluster_index,
	short mode,
	boolean test_line_of_fire,
	long ignore_object_index,
	boolean ignore_vehicles)
{
	short result;

#ifdef DEBUG
	if (ai_debug.render_lineofsight)
	{
		ai_debug_lineofsight(p0, p0_cluster_index, p1, p1_cluster_index);
	}
#endif

	collision_log_begin_user(THIS_FILE, 658, _collision_user_ai_lineofsight);
#ifdef DEBUG
	ai_profile.meters[_ai_meter_line_of_sight].current_count++;
#endif

	if (p0_cluster_index != NONE && p1_cluster_index != NONE && !scenario_test_pvs(p0_cluster_index, p1_cluster_index))
	{
		result = 4;
	}
	else
	{
		unsigned long flags = 0xC2A3;
		struct collision_result collision;
		real collision_t;
		boolean clear_line_of_sight;
		real fog;

#ifdef DEBUG
		if (!game_connection() && ai_debug.fast_los)
		{
			flags = 0x23;
		}
#endif

		if (test_line_of_fire)
		{
			flags |= 0x10;
		}
		else
		{
			flags |= 4;
		}

		if (ignore_vehicles)
		{
			flags &= ~0x200;
		}

#ifdef DEBUG
		ai_profile.meters[_ai_meter_collision_vector].current_count++;
#endif
		if (!collision_test_line(flags, p0, p1, ignore_object_index, &collision))
		{
			clear_line_of_sight = TRUE;
		}
		else
		{
			clear_line_of_sight = FALSE;
			collision_t = collision.t;
		}

		result = NONE;
		fog = scenario_fog_at_point(&collision.start_location, p0, &collision.point);

		if (!(fog > 0.8f))
		{
			boolean occluded = FALSE;

			if (fog > 0.6f)
			{
				occluded = TRUE;
			}
			else if (mode != 0)
			{
				real_vector3d perpendicular;

				set_real_vector3d(&perpendicular, p0->y - p1->y, p1->x - p0->x, 0.0f);
				if (normalize3d(&perpendicular) == 0.0f)
				{
					perpendicular = *global_forward3d;
				}

				if (mode == 1)
				{
					real_point3d p0a;
					real_point3d p0b;

					p0a.x = p0->x + perpendicular.i * 0.25f;
					p0a.y = p0->y + perpendicular.j * 0.25f;
					p0a.z = p0->z + perpendicular.k * 0.25f;
					p0b.x = p0->x - perpendicular.i * 0.25f;
					p0b.y = p0->y - perpendicular.j * 0.25f;
					p0b.z = p0->z - perpendicular.k * 0.25f;

					if (clear_line_of_sight)
					{
#ifdef DEBUG
						ai_profile.meters[_ai_meter_collision_vector].current_count++;
#endif
						occluded = collision_test_line(flags, &p0a, p1, ignore_object_index, &collision);
						if (!occluded)
						{
#ifdef DEBUG
							ai_profile.meters[_ai_meter_collision_vector].current_count++;
#endif
							occluded = collision_test_line(flags, &p0b, p1, ignore_object_index, &collision);
						}
					}
					else
					{
#ifdef DEBUG
						ai_profile.meters[_ai_meter_collision_vector].current_count++;
#endif
						occluded = !collision_test_line(flags, &p0a, p1, ignore_object_index, &collision);
						if (!occluded)
						{
#ifdef DEBUG
							ai_profile.meters[_ai_meter_collision_vector].current_count++;
#endif
							occluded = !collision_test_line(flags, &p0b, p1, ignore_object_index, &collision);
						}
					}
				}
				else if (clear_line_of_sight)
				{
					real_point3d p1a;
					real_point3d p1b;
					real_point3d p1c;

					point_from_line3d(p1, &perpendicular, 0.1f, &p1a);
					point_from_line3d(p1, &perpendicular, -0.1f, &p1b);
					point_from_line3d(p1, global_down3d, 0.1f, &p1c);

#ifdef DEBUG
					ai_profile.meters[_ai_meter_collision_vector].current_count++;
#endif
					occluded = collision_test_line(flags, &p1a, p0, ignore_object_index, &collision);
					if (!occluded)
					{
#ifdef DEBUG
						ai_profile.meters[_ai_meter_collision_vector].current_count++;
#endif
						occluded = collision_test_line(flags, &p1b, p0, ignore_object_index, &collision);
					}
					if (!occluded)
					{
#ifdef DEBUG
						ai_profile.meters[_ai_meter_collision_vector].current_count++;
#endif
						occluded = collision_test_line(flags, &p1c, p0, ignore_object_index, &collision);
					}
				}
			}

			if (occluded)
			{
				result = 1;
			}
			else if (clear_line_of_sight)
			{
				result = 0;
			}
		}

		if (result == NONE)
		{
			real total_distance = square_root(distance_squared3d(p0, p1));

			if (total_distance < 1.0f)
			{
				result = 4;
			}
			else if (total_distance * collision_t < 1.0f)
			{
				result = 2;
			}
			else if ((1.0f - collision_t) * total_distance < 4.0f)
			{
				result = 3;
			}
			else
			{
				result = 4;
			}
		}
	}

	collision_log_end_user(THIS_FILE, 825);

	return result;
}

boolean ai_test_ballistic_line_of_fire(
	long actor_index,
	real_point3d const *origin,
	real arc_time,
	real_vector3d const *arc_initial_velocity,
	real arc_acceleration,
	long ignore_object_index,
	boolean ignore_vehicles)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct line_of_fire_pill pills[MAXIMUM_LINE_OF_FIRE_PILLS];
	short count;
	short pill_index;
	unsigned long flags;
	real_point3d point;
	real_point3d next_point;
	real_vector3d velocity;
	real_vector3d pill_vector;
	real time;
	real next_time;
	boolean result;

	collision_log_begin_user(THIS_FILE, 849, _collision_user_ai_lineoffire);
	count = ai_find_line_of_fire_friend_pills(actor_index, MAXIMUM_LINE_OF_FIRE_PILLS, pills);

#ifdef DEBUG
	if (!ai_debug.ballistic_lineoffire_freeze)
	{
		ai_debug.ballistic_valid = TRUE;
		ai_debug.ballistic_origin = *origin;
		ai_debug.ballistic_initial_velocity = *arc_initial_velocity;
		ai_debug.ballistic_numpoints = 0;
		ai_debug.ballistic_numpills = MIN(count, MAXIMUM_BALLISTIC_DEBUG_PILLS);

		for (pill_index = 0; pill_index < ai_debug.ballistic_numpills; pill_index++)
		{
			ai_debug.ballistic_pillbase[pill_index] = pills[pill_index].base;
			ai_debug.ballistic_pilldirectedheight[pill_index] = pills[pill_index].height;
			ai_debug.ballistic_pillwidth[pill_index] = pills[pill_index].width;
		}
	}
#endif

	flags = 0xC2B3;
	if (ignore_vehicles)
	{
		flags = 0xC0B3;
	}
	point = *origin;
	velocity = *arc_initial_velocity;
	time = 0.0f;
	next_time = MIN(6.0f, arc_time);

	do
	{
		struct collision_result collision;

#ifdef DEBUG
		if (!ai_debug.ballistic_lineoffire_freeze && ai_debug.ballistic_numpoints < MAXIMUM_BALLISTIC_DEBUG_POINTS)
		{
			ai_debug.ballistic_points[ai_debug.ballistic_numpoints++] = point;
		}
#endif

		point_from_line3d(&point, &velocity, (next_time - time), &next_point);
		next_point.z += SQR(next_time - time) * arc_acceleration * 0.5f;

		result = !collision_test_line(flags, &point, &next_point, ignore_object_index, &collision);
		if (!result)
		{
			break;
		}

		vector_from_points3d(&point, &next_point, &pill_vector);
		for (pill_index = 0; pill_index < count; pill_index++)
		{
			if (vector_intersects_pill3d(&point, &pill_vector, &pills[pill_index].base, &pills[pill_index].height, pills[pill_index].width))
			{
				result = FALSE;
				break;
			}
		}
		if (!result)
		{
			break;
		}

		velocity.k += (next_time - time) * arc_acceleration;
		point = next_point;
		time = next_time;
		next_time += 6.0f;
		if (next_time > arc_time)
		{
			next_time = arc_time;
		}
	}
	while (time < arc_time);

#ifdef DEBUG
	if (!ai_debug.ballistic_lineoffire_freeze && ai_debug.ballistic_numpoints < MAXIMUM_BALLISTIC_DEBUG_POINTS)
	{
		ai_debug.ballistic_points[ai_debug.ballistic_numpoints++] = next_point;
	}

	if (!ai_debug.ballistic_lineoffire_freeze)
	{
		ai_debug.ballistic_success = result;
	}
#endif

	collision_log_end_user(THIS_FILE, 961);

	return result;
}

void ai_handle_editing(
	long encounter_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		struct scenario *scenario = global_scenario_get();

		if ((short)encounter_index >= 0 && (short)encounter_index < scenario->ai_encounters.count)
		{
			struct encounter_datum *encounter = encounter_get(encounter_index);
			struct encounter_definition *definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters,
				encounter_index & 0xFFFF, struct encounter_definition);
			short squad_delta = (short)(definition->squads.count - encounter->squad_count);
			short platoon_delta = (short)(definition->platoons.count - encounter->platoon_count);
			struct encounter_actor_iterator iterator;
			struct actor_datum *actor;

			if (squad_delta != 0)
			{
				struct encounter_datum *last_encounter = encounter_get(scenario->ai_encounters.count - 1);
				short total = last_encounter->squad_count + last_encounter->squad_base;

				match_vassert(THIS_FILE, 1712, total + squad_delta <= MAXIMUM_SQUADS_PER_MAP,
					csprintf(temporary, "editing caused an overflow of MAXIMUM_SQUADS_PER_MAP (%d)", MAXIMUM_SQUADS_PER_MAP));
				csmemmove(&squad_array[encounter->squad_base + definition->squads.count],
					&squad_array[encounter->squad_base + encounter->squad_count],
					total - encounter->squad_base - encounter->squad_count);
				if (squad_delta > 0)
				{
					csmemset(&squad_array[encounter->squad_base + encounter->squad_count], 0, squad_delta * sizeof(struct squad_datum));
				}
				encounter->squad_count += squad_delta;
			}

			if (platoon_delta != 0)
			{
				struct encounter_datum *last_encounter = encounter_get(scenario->ai_encounters.count - 1);
				short total = last_encounter->platoon_count + last_encounter->platoon_base;

				match_vassert(THIS_FILE, 1732, total + platoon_delta <= MAXIMUM_PLATOONS_PER_MAP,
					csprintf(temporary, "editing caused an overflow of MAXIMUM_PLATOONS_PER_MAP (%d)", MAXIMUM_PLATOONS_PER_MAP));
				csmemmove(&platoon_array[encounter->platoon_base + definition->platoons.count],
					&platoon_array[encounter->platoon_base + encounter->platoon_count],
					total - encounter->platoon_base - encounter->platoon_count);
				if (platoon_delta > 0)
				{
					csmemset(&platoon_array[encounter->platoon_base + encounter->platoon_count], 0, platoon_delta * sizeof(struct platoon_datum));
				}
				encounter->platoon_count += platoon_delta;
			}

			if (squad_delta != 0 || platoon_delta != 0)
			{
				short adjust_index;

				for (adjust_index = encounter_index + 1; adjust_index < scenario->ai_encounters.count; adjust_index++)
				{
					struct encounter_datum *adjust_encounter = encounter_get(adjust_index);

					adjust_encounter->squad_base += squad_delta;
					match_assert(THIS_FILE, 1756, adjust_encounter->squad_base >= encounter->squad_base + encounter->squad_count);
					match_assert(THIS_FILE, 1757, adjust_encounter->squad_base + adjust_encounter->squad_count <= MAXIMUM_SQUADS_PER_MAP);
					adjust_encounter->platoon_base += platoon_delta;
					match_assert(THIS_FILE, 1760, adjust_encounter->platoon_base >= encounter->platoon_base + encounter->platoon_count);
					match_assert(THIS_FILE, 1761, adjust_encounter->platoon_base + adjust_encounter->platoon_count <= MAXIMUM_PLATOONS_PER_MAP);
				}
			}

			encounter_actor_iterator_new(&iterator, encounter_index);
			while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
			{
				boolean killed = FALSE;

				if (actor->meta.squad_index < 0 || actor->meta.squad_index >= definition->squads.count)
				{
					if (definition->squads.count != 0)
					{
						struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&definition->squads, 0, struct squad_definition);

						actor->meta.squad_index = 0;
						actor->meta.platoon_index = squad_definition->platoon_index;
						if (squad_definition->platoon_index < 0 || squad_definition->platoon_index >= definition->platoons.count)
						{
							actor->meta.platoon_index = NONE;
						}
					}
					else
					{
						actor_kill(iterator.index, FALSE, FALSE);
						killed = TRUE;
					}
				}

				if (!killed)
				{
					if (actor->meta.platoon_index < 0 || actor->meta.platoon_index >= definition->platoons.count)
					{
						actor->meta.platoon_index = NONE;
					}

					if (actor->state.command_list_index < 0 || actor->state.command_list_index >= scenario->ai_command_lists.count)
					{
						actor->state.command_list_index = NONE;
					}

					if (actor->state.action == 11)
					{
						action_obey_flush_command_indices(iterator.index);
					}

					actor_flush_position_indices(iterator.index);
				}
			}
		}
		else
		{
			struct actor_iterator iterator;

#ifdef DEBUG
			ai_debug.selected_encounter_index = NONE;
#endif
			actor_iterator_new(&iterator, FALSE);
			while (actor_iterator_next(&iterator))
			{
				actor_kill(iterator.index, FALSE, FALSE);
			}

			ai_dispose_from_old_map();
			ai_initialize_for_new_map();
		}
	}

	return;
}

static boolean ai_enemies_endanger_player(
	boolean attacking)
{
	long time = game_time_get();
	struct data_iterator iterator;
	struct prop_datum *prop;

	data_iterator_new(&iterator, prop_data);

	while (prop = data_iterator_next(&iterator))
	{
		if (prop->player && prop->enemy && unit_get(prop->unit_index)->unit.player_index != NONE)
		{
			struct actor_datum *actor = actor_get(prop->owner_actor_index);
			long unit_index = actor->meta.swarm ? actor->meta.swarm_unit_index : actor->meta.unit_index;
			struct unit_definition *unit_definition = unit_definition_get(unit_get(unit_index)->definition_index);
			boolean harmless = FALSE;

			if (TEST_FLAG(unit_definition->unit.flags, 19) && prop->distance > 4.0f)
			{
				harmless = TRUE;
			}

			if (!(attacking && actor->control.fire_state == 0 && actor->state.action != _actor_action_charge && prop->distance > 15.0f) &&
				!harmless)
			{
				if (!(prop->state >= 4 && prop->state <= 5) && prop->last_visible_time != NONE && prop->last_visible_time + 90 >= time)
				{
					return TRUE;
				}

				if (!(prop->state >= 4 && prop->state <= 5) && prop->distance < 4.0f)
				{
					return TRUE;
				}

				if (actor->target.target_prop_index == iterator.index)
				{
					if (prop->state >= 2 && prop->state <= 3)
					{
						return TRUE;
					}

					if (prop->state >= 4 && prop->state <= 5)
					{
						struct prop_datum *parent_prop;

						if (prop->definitely_located)
						{
							return TRUE;
						}

						parent_prop = prop_get(prop->parent_prop_index);

						if (prop->state == 4 && prop->distance < 12.0f &&
							distance_squared3d(&parent_prop->body_position, &prop->body_position) < 16.0f)
						{
							return TRUE;
						}
					}
				}
			}
		}
	}

	return FALSE;
}

boolean ai_enemies_can_see_player(
	void)
{
	return ai_enemies_endanger_player(FALSE);
}

boolean ai_enemies_attacking_player(
	void)
{
	return ai_enemies_endanger_player(TRUE);
}

#pragma optimize("", off)
void ai_handle_spatial_effect(
	long object_index,
	real_point3d const *position,
	short effect_type,
	short volume,
	short count)
{
	if (ai_globals->ai_initialized_for_map)
	{
		long current_time = game_time_get();

		match_assert(THIS_FILE, 2062, count>0);
		match_assert(THIS_FILE, 2063, volume>=0 && volume<NUMBER_OF_AI_SOUND_VOLUMES);
		match_assert(THIS_FILE, 2064, effect_type>=0 && effect_type<NUMBER_OF_AI_SPATIAL_EFFECTS);

		if (volume > 0)
		{
			long resubmit_start_time = current_time - 30;
			long repeating_start_time = current_time - 30;
			long discard_start_time = repeating_start_time - 90;
			struct ai_spatial_effect *spatial_effect = NULL;
			boolean submit = TRUE;
			short empty_effect_index = NONE;
			short effect_index;

			for (effect_index = ai_globals->spatial_effects_first_index; effect_index != ai_globals->spatial_effects_last_index; effect_index = (effect_index + 1) & 31)
			{
				boolean redundant = FALSE;

				if (effect_type == ai_globals->spatial_effects[effect_index].type &&
					distance_squared3d(&ai_globals->spatial_effects[effect_index].position, position) < 1.0f)
				{
					redundant = TRUE;
				}

				if (ai_globals->spatial_effects[effect_index].last_tick <= discard_start_time)
				{
					ai_globals->spatial_effects[effect_index].type = NONE;
					if (effect_index == ai_globals->spatial_effects_first_index)
					{
						ai_globals->spatial_effects_first_index = (effect_index + 1) & 31;
					}
					else
					{
						empty_effect_index = effect_index;
					}
				}
				else if (redundant)
				{
					spatial_effect = &ai_globals->spatial_effects[effect_index];
					spatial_effect->count = spatial_effect->count + 1;
					submit = spatial_effect->last_tick < resubmit_start_time;

					if (spatial_effect->last_tick < repeating_start_time)
					{
						spatial_effect->position = *position;
						match_assert(THIS_FILE, 2119, submit);
					}
					else
					{
						real weight = 1.0f / spatial_effect->count;
						real one_minus_weight = 1.0f - weight;

						spatial_effect->position.x = one_minus_weight * spatial_effect->position.x + weight * position->x;
						spatial_effect->position.y = one_minus_weight * spatial_effect->position.y + weight * position->y;
						spatial_effect->position.z = one_minus_weight * spatial_effect->position.z + weight * position->z;
					}
					break;
				}
			}

			if (!spatial_effect)
			{
#ifdef DEBUG
				short distance_to_effect;
				short distance_to_end_of_queue;
#endif

				if (empty_effect_index == NONE)
				{
					effect_index = ai_globals->spatial_effects_last_index;
					ai_globals->spatial_effects_last_index = (ai_globals->spatial_effects_last_index + 1) & 31;
					if (ai_globals->spatial_effects_last_index == ai_globals->spatial_effects_first_index)
					{
						ai_globals->spatial_effects_first_index = (ai_globals->spatial_effects_first_index + 1) & 31;
					}
				}
				else
				{
					effect_index = empty_effect_index;
				}

#ifdef DEBUG
				distance_to_effect = (effect_index - ai_globals->spatial_effects_first_index + 32) & 31;
				distance_to_end_of_queue = (ai_globals->spatial_effects_last_index - ai_globals->spatial_effects_first_index + 32) & 31;
				match_assert(THIS_FILE, 2161, (distance_to_effect >= 0) && (distance_to_effect < distance_to_end_of_queue));
#endif

				spatial_effect = &ai_globals->spatial_effects[effect_index];
				spatial_effect->position = *position;
				spatial_effect->last_tick = current_time;
				spatial_effect->type = effect_type;
				spatial_effect->count = 1;
			}

			if (submit)
			{
				actors_handle_spatial_effect(object_index, spatial_effect->type, &spatial_effect->position, volume, spatial_effect->count);
			}
		}
	}

	return;
}
#pragma optimize("", on)
