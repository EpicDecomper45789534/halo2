/*
AI.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "main/console.h"
#include "math/real_math.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"
#include "objects/objects.h"
#include "objects/damage.h"
#include "units/units.h"
#include "units/unit_definitions.h"
#include "game/game.h"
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

/* ---------- prototypes */

static void ai_place_pending_mounted_weapons(void);
static void ai_flush_spatial_effects(void);
static boolean ai_enemies_endanger_player(boolean attacking);

/* ---------- globals */

extern char const *global_game_team_names[];

struct ai_globals *ai_globals;

/* ---------- code */

void ai_initialize(
	void)
{
	ai_globals = (struct ai_globals *)game_state_malloc("ai globals", NULL, sizeof(struct ai_globals));
	match_assert(THIS_FILE, 122, ai_globals);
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
	match_assert(THIS_FILE, 296, ai_globals);
	ai_globals->ai_active = active;

	return;
}

void ai_globals_dialogue_triggers_enabled(
	boolean enable)
{
	match_assert(THIS_FILE, 305, ai_globals);
	ai_globals->dialogue_triggers_enabled = enable;

	return;
}

void ai_globals_grenades_enabled(
	boolean enable)
{
	match_assert(THIS_FILE, 314, ai_globals);
	ai_globals->grenades_enabled = enable;

	return;
}

void ai_get_major_upgrade_chance(
	short upgrade_type,
	boolean *force_major,
	boolean *is_random,
	real *random_chance)
{
	match_assert(THIS_FILE, 326, force_major && is_random && random_chance);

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
	long squad_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (encounter_index == NONE)
		{
			struct actor_iterator iterator;

			actor_iterator_new(&iterator, FALSE);

			while (actor_iterator_next(&iterator))
			{
				actor_erase(iterator.index);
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
					actor_erase(iterator.index);
				}
			}
		}
	}

	return;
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
				object_index = unit->unit.gunner_object_index;
			}
			else if (unit->unit.driver_object_index != NONE)
			{
				object_index = unit->unit.driver_object_index;
			}

#ifdef DEBUG
			if (!(object_index != NONE && game_connection() == 0 && ai_debug.ignore_player &&
				unit_get(object_index)->unit.player_index != NONE))
#endif
			{
				result = object_index;
			}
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
	if (object_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			if (unit->unit.driver_object_index != NONE)
			{
				object_index = unit->unit.driver_object_index;
			}

			if (object_index != NONE
#ifdef DEBUG
				&& !(game_connection() == 0 && ai_debug.ignore_player && unit_get(object_index)->unit.player_index != NONE)
#endif
				)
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
		else
		{
			error(_error_silent, "WARNING: cannot create mounted weapons for %s, exceeded MAXIMUM_NUMBER_OF_MOUNTED_WEAPON_UNITS",
				tag_name_strip_path(tag_get_name(unit_get(unit_index)->definition_index)));
		}
	}

	return;
}

void ai_handle_deleted_object(
	long deleted_object_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		if (TEST_FLAG(_object_mask_unit, object_get(deleted_object_index)->object.type))
		{
			struct unit_datum *unit = unit_get(deleted_object_index);
			struct data_iterator iterator;
			struct prop_datum *prop;
			short i;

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
		match_assert(THIS_FILE, 1650, volume>=0 && volume<NUMBER_OF_AI_SOUND_VOLUMES);
		match_assert(THIS_FILE, 1651, effect_type>=0 && effect_type<NUMBER_OF_AI_UNIT_EFFECTS);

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

void ai_reconnect_to_structure_bsp(
	void)
{
	short structure_bsp_index = global_structure_bsp_index_get();
	long actor_index = ai_globals->first_encounterless_actor_index;

	while (actor_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);
		long next_actor_index = actor->meta.next_actor_index;

		match_assert(THIS_FILE, 2232, actor->meta.encounterless);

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
	boolean active = ai_globals->ai_initialized_for_map && !ai_profile.disable_ai;
	boolean move_randomly = ai_profile.move_actors_randomly;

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
	real random = real_seed_random(get_global_random_seed_address());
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
