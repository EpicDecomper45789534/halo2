/*
PLAYERS.C

*/

/* ---------- headers */

#include <math.h>
#include <stddef.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_scenario_definitions.h"
#include "camera/observer.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "input/input.h"
#include "interface/hud.h"
#include "interface/hud_messaging.h"
#include "interface/hud_unit.h"
#include "interface/hud_weapon.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "items/equipment.h"
#include "items/equipment_definitions.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "units/bipeds.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\players.c"

enum
{
	MAXIMUM_NUMBER_OF_PLAYERS = 16,
	MAXIMUM_NUMBER_OF_TEAMS = 16,
	MAXIMUM_NUMBER_OF_MACHINES = 4,
	MAXIMUM_PLAYERS_PER_MACHINE = 4,
	MAXIMUM_WEAPONS_PER_PLAYER = 2,
	NETWORK_GAME_MAXIMUM_PLAYER_COUNT = 16
};

/* ---------- types */

struct team_datum
{
	short identifier;
	short pad;
	long unused[15];
};

/* ---------- prototypes */

static void machine_add_player(long machine_index, long player_index);
static long is_player_in_trigger(long unit_index, short switch_trigger_index);
static void player_pseudo_kill(long player_index, long source_unit_index);
static long create_weapon(struct starting_weapon_info const *weapon_info, long owner_object_index);
static void players_compute_combined_pvs(unsigned long *combined_pvs, boolean local_only);
static short players_compute_local_player_count(void);
static void player_examine_nearby_unit(long player_index, long unit_index);
static void player_reset_action_result(long player_index);
static boolean player_handle_weapon_swap(long player_index);
static void player_over_shield_screen_effect(long player_index);
static void player_active_camo_screen_effect(long player_index);
static void player_health_pack_screen_effect(long player_index);
static void player_powerup_on(long player_index, short powerup_type);
static void player_powerup_additional(long player_index, short powerup_type);
static void player_powerup_off(long player_index, short powerup_type);
static boolean player_teleport_internal(long player_index, long source_unit_index, real_point3d const *position);
static void player_spawn(long player_index);
static void player_set_action_result(long player_index, short action_result, long action_object_index, short action_seat_index);
static boolean player_handle_action(long player_index);
static void player_update_powerups(long player_index);
static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position);
static void player_examine_nearby_vehicle(long player_index, long vehicle_index);
static void player_examine_nearby_device(long player_index, long device_index);
static void player_handle_powerup_equipment(long player_index, long equipment_index);
static void player_examine_nearby_item(long player_index, long item_index);
static void player_examine_nearby_objects(long player_index);

/* ---------- globals */

struct data_array *player_data;
struct data_array *team_data;
struct players_global_data *players_globals;

boolean debug_render_player_teleport;

static long machine_player_lists[MAXIMUM_NUMBER_OF_MACHINES][MAXIMUM_PLAYERS_PER_MACHINE];

/* ---------- code */

void players_initialize(void)
{
	player_data = game_state_data_new("players", MAXIMUM_NUMBER_OF_PLAYERS, sizeof(struct player_datum));
	team_data = game_state_data_new("teams", MAXIMUM_NUMBER_OF_TEAMS, sizeof(struct team_datum));
	players_globals = game_state_malloc("players globals", NULL, sizeof(struct players_global_data));
	csmemset(players_globals->local_player_indices, NONE, sizeof(players_globals->local_player_indices));
	players_globals->local_player_network_identifier = NONE;
	players_globals->local_player_count = 0;
	player_control_initialize();
}

void players_initialize_for_new_map(void)
{
	player_control_dispose();
	csmemset(players_globals, 0, sizeof(struct players_global_data));
	csmemset(players_globals->local_player_indices, NONE, sizeof(players_globals->local_player_indices));
	csmemset(players_globals->local_player_failed_teleport_unit_indices, NONE, sizeof(players_globals->local_player_failed_teleport_unit_indices));
	players_globals->local_player_network_identifier = NONE;
	players_globals->input_inhibited = FALSE;
	players_globals->players_are_double_speed_duration = 0;
	players_globals->all_dead = FALSE;
	players_globals->bsp_switch_trigger_index = NONE;
	players_globals->respawn_failure_reason = _player_respawn_failure_none;
	data_make_valid(player_data);
	data_make_valid(team_data);
	csmemset(machine_player_lists, NONE, sizeof(machine_player_lists));
}

void players_dispose_from_old_map(void)
{
	data_make_invalid(player_data);
	data_make_invalid(team_data);
}

void players_dispose(void)
{
	if (player_data)
	{
		player_data = NULL;
	}

	if (team_data)
	{
		team_data = NULL;
	}

	if (players_globals)
	{
		players_globals = NULL;
	}
}

long *machine_get_player_list(long machine_index)
{
	return machine_player_lists[DATUM_INDEX_TO_ABSOLUTE_INDEX(machine_index)];
}

static void machine_add_player(long machine_index, long player_index)
{
	long *player_list = machine_get_player_list(machine_index);
	long i;

	for (i = 0; i < MAXIMUM_PLAYERS_PER_MACHINE; i++)
	{
		if (player_list[i] == NONE)
		{
			player_list[i] = player_index;
			break;
		}
	}

	match_vassert(THIS_FILE, 240, i != MAXIMUM_PLAYERS_PER_MACHINE, "failed to create a player");
}

boolean local_player_exists(long local_player_index)
{
	struct data_iterator iterator;
	struct player_datum *player;
	boolean exists = FALSE;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->local_player_index == local_player_index)
		{
			exists = TRUE;
			break;
		}
	}

	return exists;
}

long find_unused_local_player_index(void)
{
	long local_player_index = NONE;
	long i;

	for (i = 0; i < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; i++)
	{
		if (input_has_gamepad((short)i) && !local_player_exists(i))
		{
			local_player_index = i;
			break;
		}
	}

	if (local_player_index == NONE)
	{
		for (i = 0; i < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; i++)
		{
			if (!local_player_exists(i))
			{
				return i;
			}
		}
	}

	return local_player_index;
}

void player_delete(long player_index)
{
	datum_delete(player_data, player_index);
}

short players_get_respawn_failure(void)
{
	return players_globals->respawn_failure_reason;
}

long local_player_get_player_index(short local_player_index)
{
	match_assert(THIS_FILE, 943, local_player_index>=NONE && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	return local_player_index == NONE ? NONE : players_globals->local_player_indices[local_player_index];
}

void local_player_set_player_index(short local_player_index, long player_index)
{
	match_assert(THIS_FILE, 952, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	if (players_globals->local_player_indices[local_player_index] != NONE)
	{
		player_get(players_globals->local_player_indices[local_player_index])->local_player_index = NONE;
	}

	players_globals->local_player_indices[local_player_index] = player_index;

	if (player_index != NONE)
	{
		player_get(players_globals->local_player_indices[local_player_index])->local_player_index = local_player_index;
	}
}

short local_player_count(void)
{
	return players_globals->local_player_count;
}

short local_player_get_next(short local_player_index)
{
	short next_index = NONE;
	short i;

	for (i = 0; i < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; i++)
	{
		if (players_globals->local_player_indices[i] != NONE && i > local_player_index && (i < next_index || next_index == NONE))
		{
			next_index = i;
		}
	}

	return next_index;
}

long player_index_from_unit_index(long unit_index)
{
	struct data_iterator iterator;
	struct player_datum *player;
	long player_index = NONE;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index == unit_index)
		{
			player_index = iterator.index;
		}
	}

	return player_index;
}

void player_died(long player_index)
{
	struct data_iterator iterator;
	struct player_datum *player = player_get(player_index);

	player->dead_unit_index = player->unit_index;
	player->unit_index = NONE;

	if (player->local_player_index != NONE)
	{
		player_control_new_unit(player->local_player_index, NONE);
	}

	players_globals->all_dead = TRUE;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index != NONE)
		{
			players_globals->all_dead = FALSE;
		}
	}
}

boolean players_are_all_dead(void)
{
	return players_globals->all_dead;
}

void players_set_local_player_unit(short local_player_index, long unit_index)
{
	long old_unit_index = player_control_get_unit_index(local_player_index);
	struct player_datum *player;

	match_assert(THIS_FILE, 1060, game_connection()==_game_connection_local);

	if (old_unit_index != NONE)
	{
		unit_get(old_unit_index)->unit.player_index = NONE;
		unit_set_actively_controlled(old_unit_index, FALSE);
	}

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		unit_set_actively_controlled(unit_index, TRUE);
		unit->unit.player_index = local_player_get_player_index(local_player_index);
	}

	player = player_get(local_player_get_player_index(local_player_index));
	player->unit_index = unit_index;
	player->dead_unit_index = NONE;
	player_control_new_unit(local_player_index, unit_index);
}

unsigned long *players_get_combined_pvs_local(void)
{
	return players_globals->combined_pvs_local;
}

unsigned long *players_get_combined_pvs(void)
{
	return players_globals->combined_pvs;
}

void player_input_enable(boolean enable)
{
	players_globals->input_inhibited = !enable;
}

boolean player_input_enabled(void)
{
	return !players_globals->input_inhibited;
}

boolean any_player_is_in_the_air(void)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(player->unit_index);

			struct object_datum *root_object = object_get_and_verify_type(object_get_ultimate_parent(player->unit_index), NONE);

			if (TEST_FLAG(root_object->object.flags, _object_outside_of_map_bit))
			{
				return TRUE;
			}

			if (unit->object.parent_object_index == NONE)
			{
				if (unit->object.type == _object_type_biped)
				{
					if (biped_flying_through_air(player->unit_index))
					{
						return TRUE;
					}
				}
				else if (unit->object.type == _object_type_vehicle && ((struct vehicle_datum *)unit)->vehicle.airborne_ticks > 2)
				{
					return TRUE;
				}
			}
			else
			{
				struct vehicle_datum *vehicle = vehicle_try_and_get(unit->object.parent_object_index);

				if (vehicle)
				{
					struct vehicle_definition *definition = vehicle_definition_get(vehicle->definition_index);

					if (TEST_FLAG(definition->unit.flags, 6) && vehicle->vehicle.airborne_ticks > 2)
					{
						return TRUE;
					}
				}
			}
		}
	}

	return FALSE;
}

boolean any_player_is_dead(void)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index == NONE)
		{
			return TRUE;
		}
	}

	return FALSE;
}

static long is_player_in_trigger(long unit_index, short switch_trigger_index)
{
	struct scenario_bsp_switch_trigger_volume *switch_trigger = switch_trigger_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->bsp_switch_trigger_volumes, switch_trigger_index, struct scenario_bsp_switch_trigger_volume);

	return switch_trigger_index != NONE && scenario_trigger_volume_test_object(switch_trigger->trigger_volume_index, unit_index);
}

static void player_pseudo_kill(long player_index, long source_unit_index)
{
	struct player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		long unit_index;
		struct unit_datum *unit;
		long weapon_index;

		if (game_engine_can_score())
		{
			game_statistics_record_kill(player->unit_index, NONE, NONE, NONE);
		}

		players_globals->local_player_failed_teleport_unit_indices[player->local_player_index] = player->unit_index;
		player_died(player_index);

		unit_index = players_globals->local_player_failed_teleport_unit_indices[player->local_player_index];
		unit = unit_get(unit_index);
		weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);

		unit->unit.player_index = NONE;
		object_deactivate(unit_index);
		object_set_visibility(unit_index, FALSE);

		if (weapon_index != NONE)
		{
			object_set_visibility(weapon_index, FALSE);
		}

		if (source_unit_index != NONE)
		{
			player->dead_unit_index = source_unit_index;
		}

		players_globals->all_dead = FALSE;
	}
}

void player_control_fix_for_loaded_game_state(void)
{
	short controller_index = player_ui_get_single_player_local_player_controller(0);

	if (controller_index == NONE)
	{
		controller_index = 0;
	}

	if (local_player_get_player_index(controller_index) == NONE)
	{
		if (player_spawn_count == 1)
		{
			short i;

			for (i = 0; i < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; i++)
			{
				long player_index = local_player_get_player_index(i);

				if (player_index != NONE)
				{
					struct player_datum *player = player_get(player_index);

					local_player_set_player_index(i, NONE);
					player_control_new_unit(i, NONE);
					local_player_set_player_index(controller_index, player_index);
					player_control_new_unit(controller_index, player->unit_index);
					hud_fix_weapon_data(i, controller_index);
					hud_fix_unit_data(i, controller_index);
					error(_error_silent, "corrected player control for restored saved game");
					break;
				}
			}

			if (i == MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
			{
				error(_error_silent, "failed to correct player control for restored saved game... probably won't be able to control the player");
			}
		}
		else
		{
			error(_error_silent, "tried to fix broken player control for a game w/ player_spawn_count= %d... but we don't allow restored games for anything other than player_spawn_count= 1", player_spawn_count);
		}
	}
}

short player_get_starting_location_count(void)
{
	struct scenario *scenario = global_scenario_get();
	short count = (short)scenario->players.count;

#ifdef DEBUG
	if (ai_debug.selected_encounter_index != NONE)
	{
		struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_encounter_index), struct encounter_definition);

		if (encounter->player_starting_locations.count > 0)
		{
			count = (short)encounter->player_starting_locations.count;
		}
	}
#endif

	return count;
}

struct scenario_player *player_get_starting_location(short starting_location_index)
{
	struct scenario *scenario = global_scenario_get();
	struct scenario_player *starting_location = NULL;

	if (starting_location_index >= 0 && starting_location_index < scenario->players.count)
	{
		starting_location = TAG_BLOCK_GET_ELEMENT(&scenario->players, starting_location_index, struct scenario_player);
	}

#ifdef DEBUG
	if (ai_debug.selected_encounter_index != NONE)
	{
		struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_encounter_index), struct encounter_definition);

		if (starting_location_index >= 0 && starting_location_index < encounter->player_starting_locations.count)
		{
			short bsp_index;

			starting_location = TAG_BLOCK_GET_ELEMENT(&encounter->player_starting_locations, starting_location_index, struct scenario_player);
			bsp_index = encounter->runtime_structure_bsp_reference_index;

			if (bsp_index >= 0 && bsp_index < scenario->structure_bsp_references.count)
			{
				starting_location->bsp_index = bsp_index;
			}
		}
	}
#endif

	return starting_location;
}

void placement_data_set_change_color(struct object_placement_data *placement_data, real_rgb_color const *color)
{
	long change_color_index;

	for (change_color_index = 0; change_color_index < NUMBER_OF_OBJECT_CHANGE_COLORS; change_color_index++)
	{
		placement_data->change_colors[change_color_index] = *color;
	}
}

static long create_weapon(struct starting_weapon_info const *weapon_info, long owner_object_index)
{
	long weapon_index = NONE;

	if (weapon_info->weapon.index != NONE)
	{
		struct object_placement_data placement_data;

		object_placement_data_new(&placement_data, weapon_info->weapon.index, owner_object_index);
		weapon_index = object_new(&placement_data);

		if (weapon_index != NONE)
		{
			struct weapon_datum *weapon = weapon_get(weapon_index);

			weapon->weapon.magazines[0].rounds_total = weapon_info->rounds_total;
			weapon->weapon.magazines[0].rounds_loaded = weapon_info->rounds_loaded;
		}
	}

	return weapon_index;
}

static void players_compute_combined_pvs(unsigned long *combined_pvs, boolean local_only)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();

	csmemset(combined_pvs, 0, sizeof(players_globals->combined_pvs));

	if (!game_in_editor())
	{
		short activating_cluster_index = objects_get_activating_cluster_index();
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);
		while ((player = data_iterator_next(&iterator)) != NULL)
		{
			if (!local_only || player->local_player_index != NONE)
			{
				if (player->unit_index != NONE)
				{
					long parent_index = object_get_ultimate_parent(player->unit_index);
					struct object_datum *parent = object_get(parent_index);

					if (parent->object.location.cluster_index != NONE)
					{
						player->cluster_index = parent->object.location.cluster_index;
					}
				}

				if (player->cluster_index != NONE)
				{
					bit_vector_or((short)structure_bsp->clusters.count, combined_pvs, structure_bsp_get_cluster_pvs(structure_bsp, player->cluster_index), combined_pvs);
				}
			}
		}

		if (activating_cluster_index != NONE)
		{
			bit_vector_or((short)structure_bsp->clusters.count, combined_pvs, structure_bsp_get_cluster_pvs(structure_bsp, activating_cluster_index), combined_pvs);
		}
	}
	else
	{
		short cluster_index = scenario_leaf_index_from_point(&observer_get_camera(0)->position) != NONE ? TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, scenario_leaf_index_from_point(&observer_get_camera(0)->position) & 0x7fffffff, struct structure_leaf)->cluster_index : NONE;

		if (cluster_index != NONE)
		{
			bit_vector_or((short)structure_bsp->clusters.count, combined_pvs, structure_bsp_get_cluster_pvs(structure_bsp, cluster_index), combined_pvs);
		}
	}
}

static short players_compute_local_player_count(void)
{
	short count = 0;
	short i;

	for (i = 0; i < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; i++)
	{
		if (players_globals->local_player_indices[i] != NONE)
		{
			count++;
		}
	}

	return count;
}

static void player_examine_nearby_unit(long player_index, long unit_index)
{
}

boolean unit_should_autopick_weapon(long unit_index, long weapon_index)
{
	struct weapon_datum *weapon = weapon_try_and_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	short weapon_count = unit_get_weapon_count(unit_index);

	if ((unit_approve_weapon_pickup(unit_index, weapon_index) && TEST_FLAG(definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit))
		|| weapon_count == 0
		|| (!game_engine_running() && unit_approve_weapon_pickup(unit_index, weapon_index) && weapon_count < MAXIMUM_WEAPONS_PER_PLAYER)
		|| game_engine_force_autopickup(unit_index, weapon_index))
	{
		return TRUE;
	}

	return FALSE;
}

static void player_reset_action_result(long player_index)
{
	struct player_datum *player = player_get(player_index);

	player->action_result = _player_action_result_none;
	player->action_object_index = NONE;
}

static boolean player_handle_weapon_swap(long player_index)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = unit_get(player->unit_index);
	boolean handled = FALSE;

	switch (player->action_result)
	{
	case _player_action_result_add_weapon_to_inventory:
		if (unit_add_weapon_to_inventory(player->unit_index, player->action_object_index, _unit_add_weapon_as_current_weapon))
		{
			hud_picked_up_weapon(player->local_player_index, weapon_get(player->action_object_index)->definition_index);
		}
		break;
	case _player_action_result_swap_for_weapon:
		if (unit_drop_current_weapon(player->unit_index, TRUE) && unit_add_weapon_to_inventory(player->unit_index, player->action_object_index, _unit_add_weapon_as_current_weapon))
		{
			hud_picked_up_weapon(player->local_player_index, weapon_get(player->action_object_index)->definition_index);
			player_control_unzoom(player->unit_index);
		}

		handled = TRUE;
		break;
	}

	return handled;
}

static void player_over_shield_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (player->local_player_index != NONE)
		{
			static long screen_flash_type = 5;
			static long fade_function = 0;
			static real duration = 2.0f;
			static real max_intensity = 1.0f;
			static real alpha = 0.0f;
			static real red = 0.8f;
			static real green = 0.0f;
			static real blue = 0.8f;
			struct screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = (short)fade_function;
			screen_flash.type = (short)screen_flash_type;
			screen_flash.priority = 2;
			screen_flash.duration = duration;
			screen_flash.max_intensity = max_intensity;
			screen_flash.zero_scale_factor = 0.0f;
			screen_flash.screen_flash_color.alpha = alpha;
			screen_flash.screen_flash_color.red = red;
			screen_flash.screen_flash_color.green = green;
			screen_flash.screen_flash_color.blue = blue;
			player_effect_screen_flash(player_index, &screen_flash, 1.0f);
		}
	}
}

static void player_active_camo_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (player->local_player_index != NONE)
		{
			static long screen_flash_type = 2;
			static long fade_function = 0;
			static real duration = 2.0f;
			static real max_intensity = 1.0f;
			static real alpha = 0.0f;
			static real red = 0.35f;
			static real green = 0.35f;
			static real blue = 0.0f;
			struct screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = (short)fade_function;
			screen_flash.type = (short)screen_flash_type;
			screen_flash.priority = 2;
			screen_flash.duration = duration;
			screen_flash.max_intensity = max_intensity;
			screen_flash.zero_scale_factor = 0.0f;
			screen_flash.screen_flash_color.alpha = alpha;
			screen_flash.screen_flash_color.red = red;
			screen_flash.screen_flash_color.green = green;
			screen_flash.screen_flash_color.blue = blue;
			player_effect_screen_flash(player_index, &screen_flash, 1.0f);
		}
	}
}

static void player_health_pack_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (player->local_player_index != NONE)
		{
			struct screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = 1;
			screen_flash.type = 6;
			screen_flash.priority = 2;
			screen_flash.duration = 2.0f;
			screen_flash.max_intensity = 0.5f;
			screen_flash.zero_scale_factor = 0.0f;
			screen_flash.screen_flash_color.alpha = 1.0f;
			screen_flash.screen_flash_color.red = 0.917647f;
			screen_flash.screen_flash_color.green = 0.917647f;
			screen_flash.screen_flash_color.blue = 0.917647f;
			player_effect_screen_flash(player_index, &screen_flash, 1.0f);
		}
	}
}

static void player_powerup_on(long player_index, short powerup_type)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = unit_get(player->unit_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, TRUE);
		unit->unit.cause_for_camo_regrowth = 0;
		break;
	}
}

static void player_powerup_additional(long player_index, short powerup_type)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = unit_get(player->unit_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_super_camouflaged_bit, TRUE);
		break;
	}
}

static void player_powerup_off(long player_index, short powerup_type)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = unit_get(player->unit_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, FALSE);
		break;
	}
}

void players_handle_deleted_object(long object_index)
{
	struct object_datum *object = object_get(object_index);

	if (TEST_FLAG(_object_mask_unit, object->object.type))
	{
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);
		while ((player = data_iterator_next(&iterator)) != NULL)
		{
			if (player->unit_index == object_index)
			{
				player_died(iterator.index);
			}
		}
	}
}

long player_new(long machine_index, long player_index, short local_player_index, struct network_player const *network_player_data)
{
	long index;

	if (player_index == NONE)
	{
		index = datum_new(player_data);
	}
	else
	{
		index = datum_new_at_index(player_data, player_index);
	}

	match_assert(THIS_FILE, 309, ((local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)) || (local_player_index==NONE));

	if (index != NONE)
	{
		struct player_datum *player = player_get(index);
		unsigned short const *name = L"";

		if (network_player_data)
		{
			name = network_player_data->name;
		}

		ustrncpy(player->name, name, MAXIMUM_PLAYER_NAME_LENGTH - 1);
		player->name[MAXIMUM_PLAYER_NAME_LENGTH - 1] = 0;
		player->local_player_index = local_player_index;
		player->unit_index = NONE;
		player->dead_unit_index = NONE;
		player->squad_index = NONE;
		player->cluster_index = NONE;
		player->aim_assist_unit_index = NONE;
		player->multiplayer.speed_multiplier = 1.0f;
		player->team_index = 1;
		player_reset_action_result(index);
		player->quit_out_of_game_time = NONE;
		player->quit_out_of_game = FALSE;

		if (network_player_data)
		{
			csmemcpy(&player->network_player_data, network_player_data, sizeof(player->network_player_data));
		}
	}

	machine_add_player(machine_index, index);

	return index;
}

void player_add_equipment(long unit_index, short starting_profile_index, boolean reset)
{
	if (unit_index != NONE && starting_profile_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(unit_index);

		if (unit->unit.player_index != NONE)
		{
			struct scenario *scenario = global_scenario_get();
			struct scenario_starting_profile *profile = TAG_BLOCK_GET_ELEMENT(&scenario->starting_profiles, starting_profile_index, struct scenario_starting_profile);
			long weapon_index;
			short grenade_type;

			if (reset)
			{
				unit_delete_all_weapons(unit_index);
				unit->object.body_vitality = unit->object.shield_vitality = 0.0f;

				for (grenade_type = 0; grenade_type < 2; grenade_type++)
				{
					unit->unit.grenade_counts[grenade_type] = 0;
				}
			}

			if (profile->starting_weapons[0].weapon.index != NONE)
			{
				weapon_index = create_weapon(&profile->starting_weapons[0], unit_index);

				if (weapon_index != NONE && !unit_add_weapon_to_inventory(unit_index, weapon_index, reset ? _unit_add_weapon_as_current_weapon : _unit_add_weapon_normally))
				{
					error(_error_silent, "Could not attach starting weapon to player");
					object_delete(weapon_index);
				}
			}

			if (profile->starting_weapons[1].weapon.index != NONE)
			{
				weapon_index = create_weapon(&profile->starting_weapons[1], unit_index);

				if (weapon_index != NONE && !unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_normally))
				{
					error(_error_silent, "Could not attach starting weapon to player");
					object_delete(weapon_index);
				}
			}

			unit->object.shield_vitality += profile->starting_shield;
			unit->object.body_vitality += profile->starting_health;

			for (grenade_type = 0; grenade_type < 2; grenade_type++)
			{
				unit->unit.grenade_counts[grenade_type] += profile->starting_grenade_counts[grenade_type];
			}
		}
	}
}

void player_aiming_vector_from_facing(long player_index, real_vector3d *forward, real_euler_angles2d const *facing)
{
	struct player_datum *player = player_get(player_index);

	vector3d_from_euler_angles2d(forward, facing);

	if (player->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(player->unit_index);

		if (unit->object.parent_object_index != NONE)
		{
			struct vehicle_datum *vehicle = vehicle_try_and_get(unit->object.parent_object_index);

			if (vehicle)
			{
				struct vehicle_definition *definition = vehicle_definition_get(vehicle->definition_index);
				struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

				if (!TEST_FLAG(seat->flags, 4))
				{
					real_matrix4x3 matrix;

					cross_product3d(&vehicle->object.up, global_right3d, &matrix.forward);

					if (normalize3d(&matrix.forward) == 0.0f)
					{
						cross_product3d(&vehicle->object.up, global_down3d, &matrix.forward);
						normalize3d(&matrix.forward);
					}

					matrix4x3_rotation_from_vectors(&matrix, &matrix.forward, &vehicle->object.up);
					matrix4x3_transform_normal(&matrix, forward, forward);
				}
			}
		}
	}
}

static boolean player_teleport_internal(long player_index, long source_unit_index, real_point3d const *position)
{
	static real_point3d const adjustment_weights[] =
	{
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.70710677f, -0.70710677f, 0.0f },
		{ 0.70710677f, 0.70710677f, 0.0f },
		{ 0.57735026f, 0.57735026f, 0.57735026f },
		{ 0.57735026f, 0.57735026f, -0.57735026f },
		{ 0.57735026f, -0.57735026f, 0.57735026f },
		{ 0.57735026f, -0.57735026f, -0.57735026f }
	};
	struct player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;
	struct biped_datum *biped = biped_get(unit_index);
	boolean success = FALSE;

	if (source_unit_index != NONE)
	{
		match_assert(THIS_FILE, 1275, source_unit_index==NONE || local_player_count()>1);
	}

	if (source_unit_index != NONE && object_get_ultimate_parent(source_unit_index) != source_unit_index)
	{
		long source_ultimate_parent_index = object_get_ultimate_parent(source_unit_index);
		struct unit_datum *source_unit = unit_get(source_unit_index);
		struct object_datum *source_parent_object = object_get(source_ultimate_parent_index);
		real_vector3d best_adjustment_vector = source_parent_object->object.translational_velocity;

		best_adjustment_vector.k = 0.0f;
		source_unit_index = source_ultimate_parent_index;

		if (magnitude_squared3d(&best_adjustment_vector) > 0.0f)
		{
		}
		else if (source_parent_object->object.forward.k < 0.70710677f)
		{
			best_adjustment_vector = source_parent_object->object.forward;
		}
		else
		{
			best_adjustment_vector = source_parent_object->object.up;
		}

		best_adjustment_vector.k = 0.0f;

		{
			real safe_width = biped_definition_get(biped->definition_index)->biped.collision_radius;
			real scale = safe_width * 3.0f + source_parent_object->object.bounding_sphere_radius;
			real_matrix4x3 adjustment_matrix;
			short weight_index;

			match_assert(THIS_FILE, 1317, magnitude3d(&best_adjustment_vector));
			match_assert(THIS_FILE, 1318, scale);

			negate_vector3d(&best_adjustment_vector, &best_adjustment_vector);
			normalize3d(&best_adjustment_vector);
			matrix4x3_from_point_and_vectors(&adjustment_matrix, &source_parent_object->object.bounding_sphere_center, &best_adjustment_vector, global_up3d);
			adjustment_matrix.scale = scale;

			for (weight_index = 0; weight_index < NUMBEROF(adjustment_weights) && !success; weight_index++)
			{
				short random_direction;
				real_point3d anchor_point;

				matrix4x3_transform_point(&adjustment_matrix, &adjustment_weights[weight_index], &anchor_point);
				success = biped_fix_position(unit_index, source_unit_index, &anchor_point, NULL, 2.0f, FALSE, FALSE, TRUE);

				if (!success)
				{
					for (random_direction = 0; random_direction < 8 && !success; random_direction++)
					{
						real_vector3d random_offset = *global_zero_vector3d;
						real_point3d new_position;

						random_direction3d(&random_offset);
						point_from_line3d(&anchor_point, &random_offset, safe_width, &new_position);
						success = biped_fix_position(unit_index, source_unit_index, &new_position, NULL, 2.0f, FALSE, FALSE, TRUE);
					}
				}
			}
		}
	}
	else
	{
		success = biped_fix_position(unit_index, source_unit_index, position, NULL, 2.0f, FALSE, FALSE, TRUE);
	}

	player->cluster_index = NONE;

	if (success)
	{
		struct scenario *scenario = global_scenario_get();
		short trigger_volume_index;

		match_assert(THIS_FILE, 1386, player->unit_index!=NONE);

		for (trigger_volume_index = 0; trigger_volume_index < scenario->bsp_switch_trigger_volumes.count; trigger_volume_index++)
		{
			struct scenario_bsp_switch_trigger_volume *switch_trigger = TAG_BLOCK_GET_ELEMENT(&scenario->bsp_switch_trigger_volumes, trigger_volume_index, struct scenario_bsp_switch_trigger_volume);

			if (switch_trigger->source_bsp_index == global_structure_bsp_index && scenario_trigger_volume_test_object(switch_trigger->trigger_volume_index, player->unit_index))
			{
				success = FALSE;
				break;
			}
		}
	}

	if (success)
	{
		biped->object.translational_velocity = *global_zero_vector3d;

		if (source_unit_index != NONE)
		{
			real_vector3d forward = unit_get(source_unit_index)->object.forward;
			struct biped_datum *source_biped = biped_try_and_get(source_unit_index);
			long effect_definition_index;

			if (source_biped && source_biped->biped.elevator_object_index != NONE)
			{
				biped->biped.elevator_object_index = source_biped->biped.elevator_object_index;
				biped->biped.elevator_ticks = source_biped->biped.elevator_ticks;
			}

			biped->unit.desired_facing_vector = forward;
			biped->unit.desired_aiming_vector = forward;
			biped->unit.desired_looking_vector = forward;

			if (player->local_player_index != NONE)
			{
				player_control_set_facing(player->local_player_index, &forward);
			}

			effect_definition_index = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information)->coop_respawn_effect.index;

			if (effect_definition_index != NONE)
			{
				players_compute_combined_pvs(players_globals->combined_pvs, FALSE);
				effect_new_from_object(effect_definition_index, unit_index, unit_index, NONE, 0.0f, 0.0f, NULL, NULL);
			}
		}
	}
	else
	{
		error(_error_silent, "couldn't teleport player into a valid location");
		match_assert(THIS_FILE, 1451, player->local_player_index!=NONE);
		player_pseudo_kill(player_index, source_unit_index);
	}

	return success;
}

boolean player_teleport(long player_index, long source_unit_index, real_point3d const *position)
{
	long unit_index = player_get(player_index)->unit_index;
	struct biped_datum *biped = biped_try_and_get(unit_index);
	boolean success = FALSE;

	if (biped)
	{
		if (biped->object.parent_object_index != NONE)
		{
			unit_exit_seat_end(unit_index);
		}

		success = player_teleport_internal(player_index, source_unit_index, position);
	}

	return success;
}

long find_best_starting_location_index(long player_index)
{
	short count = player_get_starting_location_count();
	short best_starting_location_index = NONE;
	real best_starting_location_rating = 0.0f;
	short starting_location_index;

	for (starting_location_index = 0; starting_location_index < count; starting_location_index++)
	{
		struct scenario_player *starting_location = player_get_starting_location(starting_location_index);
		real rating = game_engine_get_starting_location_rating(player_index, starting_location);

		rating *= pow(real_seed_random_range(get_global_random_seed_address(), 0.0f, 1.0f), 0.5f);

		if (rating > best_starting_location_rating)
		{
			best_starting_location_index = starting_location_index;
			best_starting_location_rating = rating;
		}
	}

	return best_starting_location_index;
}

static void player_spawn(long player_index)
{
	struct player_datum *player = player_get(player_index);
	long unit_index = NONE;

	if (!game_engine_running())
	{
		if (player->local_player_index != NONE)
		{
			unit_index = players_globals->local_player_failed_teleport_unit_indices[player->local_player_index];
			players_globals->local_player_failed_teleport_unit_indices[player->local_player_index] = NONE;

			if (unit_index != NONE && TEST_FLAG(unit_get(unit_index)->object.damage_flags, _object_dead_bit))
			{
				object_delete(unit_index);
				unit_index = NONE;
			}
		}
	}

	if (!game_engine_running() && unit_index != NONE)
	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);

		match_assert(THIS_FILE, 1850, player->local_player_index!=NONE);

		object_activate(unit_index);
		object_set_visibility(unit_index, TRUE);
		players_set_local_player_unit(player->local_player_index, unit_index);

		if (weapon_index != NONE)
		{
			object_set_visibility(weapon_index, TRUE);
		}
	}
	else
	{
		struct scenario *scenario = global_scenario_get();
		short starting_location_index;

#ifdef DEBUG
		if (ai_debug.selected_encounter_index != NONE)
		{
			struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_debug.selected_encounter_index), struct encounter_definition);
		}
#endif

		starting_location_index = (short)find_best_starting_location_index(player_index);

		if (starting_location_index != NONE)
		{
			struct game_globals *game_globals = scenario_get_game_globals();
			struct game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information);

			if (player_information->player_unit.index != NONE)
			{
				struct object_placement_data placement_data;
				struct scenario_player *starting_location = player_get_starting_location(starting_location_index);
				long unit_tag_index;
				long spawned_unit_index;
				real_rgb_color color;

				if (game_engine_running())
				{
					unit_tag_index = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information)->player_unit.index;
				}
				else
				{
					unit_tag_index = player_information->player_unit.index;
				}

				object_placement_data_new(&placement_data, unit_tag_index, NONE);
				placement_data.position = starting_location->position;
				vector3d_from_angle(&placement_data.forward, starting_location->facing);
				placement_data.up = *global_up3d;
				color = game_engine_player_get_change_color(player_index);
				placement_data_set_change_color(&placement_data, &color);
				spawned_unit_index = object_new(&placement_data);

				if (spawned_unit_index != NONE)
				{
					struct unit_datum *unit = unit_try_and_get(spawned_unit_index);

					if (unit)
					{
						struct player_datum *spawned_player = player_get(player_index);

						unit->object.owner_player_index = player_index;
						unit->object.owner_team_index = (short)spawned_player->team_index;
						unit->unit.player_index = player_index;
						spawned_player->unit_index = spawned_unit_index;
						unit_set_actively_controlled(spawned_unit_index, TRUE);

						if (spawned_player->local_player_index != NONE)
						{
							player_control_new_unit(spawned_player->local_player_index, spawned_unit_index);
						}

						if (!game_engine_running())
						{
							struct scenario *spawn_scenario = global_scenario_get();

							if (spawn_scenario->starting_profiles.count > 1 && spawned_player->statistics.deaths > 0)
							{
								player_add_equipment(spawned_player->unit_index, 1, TRUE);
							}
							else if (spawn_scenario->starting_profiles.count)
							{
								player_add_equipment(spawned_player->unit_index, 0, TRUE);
							}
						}
					}
				}
			}
		}
	}

	csmemset(player->powerup_durations, 0, sizeof(player->powerup_durations));
	player_reset_action_result(player_index);

	if (player->local_player_index != NONE)
	{
		observer_obsolete_position(player->local_player_index);
	}
}

static void player_set_action_result(long player_index, short action_result, long action_object_index, short action_seat_index)
{
	struct player_datum *player = player_get(player_index);
	boolean replace;

	if (action_result == _player_action_result_flip_vehicle)
	{
		replace = TRUE;
	}
	else if (player->action_result == action_result)
	{
		real_point3d *unit_position = &object_get(player->unit_index)->object.position;
		real_point3d *old_position = &object_get(player->action_object_index)->object.position;
		real_point3d *new_position = &object_get(action_object_index)->object.position;

		if (distance3d(unit_position, old_position) > distance3d(unit_position, new_position))
		{
			replace = TRUE;
		}
		else
		{
			replace = FALSE;
		}
	}
	else if (action_result > player->action_result)
	{
		replace = TRUE;
	}
	else
	{
		replace = FALSE;
	}

	if (replace)
	{
		player->action_result = action_result;
		player->action_object_index = action_object_index;
		player->action_seat_index = action_seat_index;
	}
}

static boolean player_handle_action(long player_index)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *player_unit = unit_get(player->unit_index);
	boolean handled = FALSE;

	switch (player->action_result)
	{
	case _player_action_result_touch_device:
		device_touched(player->action_object_index, player->unit_index);
		handled = TRUE;
		break;
	case _player_action_result_swap_for_powerup:
		unit_drop_current_equipment(player->unit_index);

		if (unit_add_equipment_to_inventory(player->unit_index, player->action_object_index, _unit_add_weapon_normally))
		{
			hud_picked_up_powerup(player->local_player_index, equipment_get(player->action_object_index)->definition_index);
		}

		handled = TRUE;
		break;
	case _player_action_result_enter_vehicle:
	case _player_action_result_evict_from_vehicle:
	{
		long occupant_unit_index = NONE;

		if (unit_can_enter_seat(player->unit_index, player->action_object_index, player->action_seat_index, &occupant_unit_index))
		{
			unit_enter_seat(player->unit_index, player->action_object_index, player->action_seat_index);
		}
		else if (occupant_unit_index != NONE)
		{
			struct unit_datum *occupant_unit = unit_get(occupant_unit_index);

			if (occupant_unit->unit.actor_index != NONE)
			{
				ai_try_vehicle_eviction(occupant_unit->unit.actor_index, player->unit_index, TRUE);
			}
		}
		break;
	}
	case _player_action_result_flip_vehicle:
	{
		struct unit_datum *unit = unit_get(player->unit_index);
		struct vehicle_datum *vehicle = vehicle_get(player->action_object_index);

		unit->unit.last_vehicle_index = player->action_object_index;
		unit->unit.game_time_at_last_vehicle_exit = game_time_get();

		if (fabs(vehicle->object.forward.k) > 0.70710677f)
		{
			vehicle->vehicle.upending_type = _vehicle_upending_along_left + (vehicle->object.forward.k < 0.0f ? 1 : 0);
		}
		else
		{
			real_vector3d vector;
			real_matrix4x3 vehicle_matrix;
			real_matrix4x3 player_matrix;

			vector_from_points3d(&object_get_world_matrix(player->unit_index, &player_matrix)->position, &object_get_world_matrix(player->action_object_index, &vehicle_matrix)->position, &vector);
			cross_product3d(global_up3d, &vector, &vector);
			vehicle->vehicle.upending_type = _vehicle_upending_along_back + (dot_product3d(&vector, &vehicle->object.forward) > 0.0f ? 1 : 0);
		}

		SET_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit, TRUE);
		vehicle->vehicle.upending_ticks = 0;
		handled = TRUE;
		break;
	}
	}

	return handled;
}

boolean player_handle_powerup(long player_index, short powerup_type, short duration_in_ticks)
{
	struct player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 2798, powerup_type>=0 && powerup_type<NUMBER_OF_PLAYER_POWERUPS);

	if (powerup_type == _player_powerup_active_camouflage)
	{
		long unit_index = player->unit_index;
		struct unit_datum *unit = unit_get(unit_index);

		if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
		{
			return FALSE;
		}
	}

	if (player->powerup_durations[powerup_type] == 0)
	{
		player_powerup_on(player_index, powerup_type);
	}
	else if (!game_engine_running())
	{
		player_powerup_additional(player_index, powerup_type);
	}

	player->powerup_durations[powerup_type] += duration_in_ticks;

	return TRUE;
}

void player_handle_powerup_minor(long player_index, short powerup_type, short minor_duration)
{
	struct player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 2841, powerup_type>=0 && powerup_type<NUMBER_OF_PLAYER_POWERUPS);

	if (player->powerup_durations[powerup_type] == 0)
	{
		player_powerup_on(player_index, powerup_type);
	}

	player->powerup_durations[powerup_type] = MAX(player->powerup_durations[powerup_type], minor_duration);
}

static void player_update_powerups(long player_index)
{
	struct player_datum *player = player_get(player_index);
	short powerup_type;

	for (powerup_type = 0; powerup_type < NUMBER_OF_PLAYER_POWERUPS; powerup_type++)
	{
		if (player->powerup_durations[powerup_type] > 0)
		{
			player->powerup_durations[powerup_type] -= 1;

			if (player->powerup_durations[powerup_type] == 0)
			{
				player_powerup_off(player_index, powerup_type);
			}
		}
	}
}

void players_debug_render(void)
{
	if (debug_render_player_teleport)
	{
		short local_player_index;
		short i;

		for (i = 0, local_player_index = local_player_get_next(NONE); i < 2 && local_player_index != NONE; i++, local_player_index = local_player_get_next(local_player_index))
		{
			if (local_player_get_player_index(local_player_index) != NONE)
			{
				long unit_index = player_get(local_player_get_player_index(local_player_index))->unit_index;

				if (unit_index != NONE)
				{
					struct unit_datum *unit = unit_get(unit_index);
					real_point3d good_point;
					real ignored;

					biped_get_physics_pill(unit_index, &good_point, &ignored, &ignored);

					if (biped_fix_position(NONE, unit_index, &good_point, &good_point, 2.0f, FALSE, TRUE, TRUE))
					{
						struct biped_definition *biped_definition = biped_definition_get(unit->definition_index);
						real_point3d base;
						real width;
						real height;
						real_vector3d height_vector;
						struct collision_result collision;

						biped_get_physics_pill(unit_index, &base, &height, &width);
						good_point.z += biped_definition->biped.collision_radius;
						scale_vector3d(global_up3d, height, &height_vector);

						if (collision_test_pill(0x4029, &good_point, &height_vector, width, unit_index, &collision))
						{
							render_debug_pill(FALSE, &good_point, &height_vector, width, global_real_argb_red);
						}
						else
						{
							render_debug_pill(FALSE, &good_point, &height_vector, width, global_real_argb_green);
						}
					}
				}
			}
		}
	}
}

#define local_player_get_unit_index(index) (local_player_get_player_index(index) == NONE ? NONE : player_get(local_player_get_player_index(index))->unit_index)

void debug_player_teleport(short local_player_index, short source_local_player_index)
{
	long unit_index = local_player_get_unit_index(local_player_index);
	long source_unit_index = local_player_get_unit_index(source_local_player_index);

	if (unit_index != NONE && source_unit_index != NONE)
	{
		player_teleport_internal(player_index_from_unit_index(unit_index), source_unit_index, &unit_get(source_unit_index)->object.bounding_sphere_center);
	}
}

boolean players_respawn_coop(void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	long source_unit_index;
	boolean success = FALSE;

	players_globals->respawn_failure_reason = _player_respawn_failure_none;

	if (!players_globals->force_respawn && (dangerous_projectiles_near_player() || any_unit_is_dangerous()))
	{
		players_globals->respawn_failure_reason = _player_respawn_failure_combat;
	}
	else if (!players_globals->force_respawn && ai_enemies_attacking_player())
	{
		players_globals->respawn_failure_reason = _player_respawn_failure_enemies;
	}
	else
	{
		source_unit_index = NONE;

		data_iterator_new(&iterator, player_data);
		while ((player = data_iterator_next(&iterator)) != NULL)
		{
			if (player->unit_index != NONE)
			{
				long parent_index = object_get_ultimate_parent(player->unit_index);
				boolean moving = FALSE;

				if (parent_index == player->unit_index)
				{
					struct biped_datum *biped = biped_try_and_get(player->unit_index);

					if (biped)
					{
						moving = TEST_FLAG(biped->biped.flags, _biped_airborne_bit);
					}
				}
				else
				{
					struct vehicle_datum *vehicle = vehicle_try_and_get(parent_index);

					if (vehicle)
					{
						moving = vehicle->vehicle.airborne_ticks > 0;
					}
				}

				if (!moving)
				{
					source_unit_index = player->unit_index;
				}
				else
				{
					players_globals->respawn_failure_reason = _player_respawn_failure_moving;
				}
			}
		}

		if (source_unit_index != NONE)
		{
			success = TRUE;

			data_iterator_new(&iterator, player_data);
			while ((player = data_iterator_next(&iterator)) != NULL)
			{
				if (player->unit_index == NONE)
				{
					player_spawn(iterator.index);

					if (player->unit_index != NONE)
					{
						success = player_teleport(iterator.index, source_unit_index, &object_get(source_unit_index)->object.bounding_sphere_center);
					}
					else
					{
						success = FALSE;
					}
				}
			}
		}

		players_globals->force_respawn = players_globals->force_respawn && !success;

		if (success)
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_none;
		}
	}

	return success;
}

static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position)
{
	struct player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;
	struct biped_datum *biped = biped_try_and_get(unit_index);

	match_assert(THIS_FILE, 1227, player_index!=NONE);
	match_assert(THIS_FILE, 1228, position);

	if (biped)
	{
		short trigger_index = players_globals->bsp_switch_trigger_index;
		struct scenario_bsp_switch_trigger_volume *switch_trigger = trigger_index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->bsp_switch_trigger_volumes, trigger_index, struct scenario_bsp_switch_trigger_volume);
		boolean outside = trigger_index != NONE && !scenario_trigger_volume_test_object(switch_trigger->trigger_volume_index, unit_index);

		if (scenario_leaf_index_from_point(&biped->object.bounding_sphere_center) == NONE || outside)
		{
			boolean success = FALSE;

			if (biped->object.parent_object_index != NONE && biped->object.parent_object_index != biped_get(source_unit_index)->object.parent_object_index)
			{
				unit_exit_seat_end(unit_index);
			}

			if (biped->object.parent_object_index == NONE)
			{
				success = player_teleport_internal(player_index, source_unit_index, position);
			}
			else
			{
				success = TRUE;
			}

			players_globals->force_respawn = !success;
		}
	}
}

void players_reconnect_to_structure_bsp(void)
{
	if (players_globals->bsp_switch_trigger_index != NONE && local_player_count() > 1)
	{
		struct scenario *scenario = global_scenario_get();
		struct scenario_bsp_switch_trigger_volume *switch_trigger = TAG_BLOCK_GET_ELEMENT(&scenario->bsp_switch_trigger_volumes, players_globals->bsp_switch_trigger_index, struct scenario_bsp_switch_trigger_volume);
		long source_unit_index = NONE;
		boolean found = FALSE;
		boolean using_safe_flag = FALSE;
		real_point3d good_point;

		if (switch_trigger->safe_flag_index != NONE)
		{
			real offset = 0.0f;

			good_point = TAG_BLOCK_GET_ELEMENT(&scenario->cutscene_flags, switch_trigger->safe_flag_index, struct scenario_cutscene_flag)->position;

			while (offset < 0.3f && collision_test_point(0x4029, &good_point, NONE))
			{
				good_point.z += 0.05f;
				offset += 0.05f;
			}

			using_safe_flag = offset < 0.3f;
		}

		{
			struct data_iterator iterator;
			struct player_datum *player;

			data_iterator_new(&iterator, player_data);
			while ((player = data_iterator_next(&iterator)) != NULL && !found)
			{
				if (player->unit_index != NONE && is_player_in_trigger(player->unit_index, players_globals->bsp_switch_trigger_index))
				{
					real_point3d biped_good_point;
					real ignored;
					real width;

					biped_get_physics_pill(player->unit_index, &biped_good_point, &ignored, &width);

					if ((scenario_leaf_index_from_point(&biped_good_point) != NONE ? TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, scenario_leaf_index_from_point(&biped_good_point) & 0x7fffffff, struct structure_leaf)->cluster_index : NONE) != NONE)
					{
						if (!using_safe_flag)
						{
							good_point = biped_good_point;
						}
						else
						{
							good_point.z += width;
						}

						source_unit_index = player->unit_index;
						found = TRUE;
					}
				}
			}
		}

		if (!found)
		{
			match_vassert(THIS_FILE, 1598, found, "no players in the bsp");
		}
		else
		{
			short local_player_index = local_player_get_next(NONE);

			while (local_player_index != NONE)
			{
				long player_index = local_player_get_player_index(local_player_index);
				struct player_datum *player = player_get(player_index);

				if (player->unit_index != NONE && player->unit_index != source_unit_index)
				{
					player_teleport_on_bsp_switch(player_index, source_unit_index, &good_point);
					player_get(player_index)->cluster_index = NONE;
				}

				local_player_index = local_player_get_next(local_player_index);
			}
		}

		players_globals->bsp_switch_trigger_index = NONE;
	}

	{
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);
		while ((player = data_iterator_next(&iterator)) != NULL)
		{
			player->cluster_index = NONE;
		}
	}
}

static void player_examine_nearby_vehicle(long player_index, long vehicle_index)
{
	struct player_datum *player = player_get(player_index);
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);

	if (!TEST_FLAG(vehicle->object.damage_flags, _object_dead_bit))
	{
		struct game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, struct game_globals_player_control);
		real minimum_flipping_cosine = cosine(_pi / 2.0f - player_control->minimum_vehicle_flipping_angle);

		if (vehicle_get(vehicle_index)->object.up.k > minimum_flipping_cosine)
		{
			if (!unit_overcharged(player->unit_index) && magnitude_squared3d(&unit_get(player->unit_index)->object.translational_velocity) < 0.01f && magnitude_squared3d(&vehicle_get(vehicle_index)->object.angular_velocity) < 0.01f)
			{
				short seat_index = NONE;

				switch (unit_find_nearby_seat(player->unit_index, vehicle_index, &seat_index))
				{
				case 2:
					match_assert(THIS_FILE, 2108, seat_index != NONE);
					player_set_action_result(player_index, _player_action_result_enter_vehicle, vehicle_index, seat_index);
					break;
				case 1:
					match_assert(THIS_FILE, 2113, seat_index != NONE);
					player_set_action_result(player_index, _player_action_result_evict_from_vehicle, vehicle_index, seat_index);
					break;
				}
			}
		}
		else if (!TEST_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit) && vehicle->unit.driver_object_index == NONE)
		{
			player_set_action_result(player_index, _player_action_result_flip_vehicle, vehicle_index, NONE);
		}
	}
}

static void player_examine_nearby_device(long player_index, long device_index)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = unit_get(player->unit_index);
	struct device_datum *device = device_get(device_index);
	real_point3d camera;

	unit_get_camera_position(player->unit_index, &camera);

	if (fast_vector_intersects_sphere(&camera, &unit->unit.aiming_vector, &device->object.bounding_sphere_center, (real)(device->object.bounding_sphere_radius))
		&& device_frontfacing(device_index, &camera, &unit->unit.aiming_vector)
		&& device_can_change_position(device_index))
	{
		player_set_action_result(player_index, _player_action_result_touch_device, device_index, NONE);
	}
}

static void player_handle_powerup_equipment(long player_index, long equipment_index)
{
	struct player_datum *player = player_get(player_index);
	struct item_datum *equipment = equipment_get(equipment_index);
	struct equipment_definition *definition = equipment_definition_get(equipment->definition_index);
	short duration_in_ticks = (short)(definition->equipment.powerup_duration * TICKS_PER_SECOND);

	if (duration_in_ticks > 0)
	{
		boolean picked_up = FALSE;

		if (definition->equipment.powerup_type == _equipment_powerup_double_speed)
		{
			players_globals->players_are_double_speed_duration += duration_in_ticks;
			game_set_players_are_double_speed(TRUE);
			picked_up = TRUE;
		}
		else if (definition->equipment.powerup_type == _equipment_powerup_over_shield)
		{
			picked_up = object_double_charge_shield(player->unit_index);

			if (picked_up)
			{
				player_over_shield_screen_effect(player_index);
			}
		}
		else if (definition->equipment.powerup_type == _equipment_powerup_health)
		{
			picked_up = object_restore_body(player->unit_index);

			if (picked_up)
			{
				player_health_pack_screen_effect(player_index);
			}
		}
		else
		{
			short player_powerup_type;

			switch (definition->equipment.powerup_type)
			{
			case _equipment_powerup_active_camouflage:
				player_powerup_type = _player_powerup_active_camouflage;
				break;
			case _equipment_powerup_full_spectrum_vision:
				player_powerup_type = _player_powerup_over_shield;
				break;
			default:
				match_halt(THIS_FILE, 2763);
				break;
			}

			picked_up = player_handle_powerup(player_index, player_powerup_type, duration_in_ticks);

			if (picked_up && player_powerup_type == _player_powerup_active_camouflage)
			{
				player_active_camo_screen_effect(player_index);
			}
		}

		if (picked_up)
		{
			hud_picked_up_powerup(player->local_player_index, equipment_get(equipment_index)->definition_index);

			if (player->local_player_index != NONE)
			{
				equipment_handle_pickup(equipment_index);
			}

			object_delete(equipment_index);
		}
	}
}

void players_update_before_game(void)
{
	static struct profile_section profile_section_players_update_before_game = { "players_update_before_game", NONE, TRUE };

	struct player_action actions[MAXIMUM_NUMBER_OF_PLAYERS];

	profile_enter(profile_section_players_update_before_game);

	if (update_client_dequeue(actions))
	{
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);
		while ((player = data_iterator_next(&iterator)) != NULL)
		{
			short action_index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index);
			struct player_action *action = &actions[action_index];

			match_assert(THIS_FILE, 598, action_index>=0 && action_index<NETWORK_GAME_MAXIMUM_PLAYER_COUNT);
			match_assert_valid_real(THIS_FILE, 603, action->desired_facing.pitch);
			match_assert_valid_real(THIS_FILE, 604, action->desired_facing.yaw);
			match_assert_valid_real_vector2d(THIS_FILE, 605, &action->throttle);
			match_assert_valid_real(THIS_FILE, 606, action->primary_trigger);
			match_assert(THIS_FILE, 608, (NONE == action->desired_weapon_index) || ((action->desired_weapon_index >= 0) && (action->desired_weapon_index <= MAXIMUM_WEAPONS_PER_UNIT)));
			match_assert(THIS_FILE, 609, (NONE == action->desired_grenade_index) || ((action->desired_grenade_index >= 0) && (action->desired_grenade_index <= NUMBER_OF_UNIT_GRENADE_TYPES)));
			match_assert(THIS_FILE, 610, (NONE == action->desired_zoom_level) || ((action->desired_zoom_level >= 0)));

			if (player->unit_index == NONE && !game_in_editor())
			{
				if (game_engine_running())
				{
					if (game_engine_should_spawn_player(iterator.index))
					{
						game_engine_prespawn_player_update(iterator.index);
						player_spawn(iterator.index);

						if (player->unit_index != NONE)
						{
							game_engine_postspawn_player_update(iterator.index);
						}
						else
						{
							player->respawn_timer = 1;
						}
					}
				}
				else if (!main_menu_is_active())
				{
					if (player->statistics.deaths == 0)
					{
						player_spawn(iterator.index);
					}
					else if (!players_globals->all_dead)
					{
						main_respawn(players_globals->force_respawn);
					}
				}
			}

			if (player->unit_index != NONE && unit_controllable(player->unit_index))
			{
				struct unit_datum *unit = unit_get(player->unit_index);

				if (!players_globals->input_inhibited)
				{
					if (TEST_FLAG(action->control_flags, _unit_control_action_bit) && unit->object.parent_object_index == NONE && !player_handle_action(iterator.index))
					{
						SET_FLAG(action->control_flags, _unit_control_weapon_reload_bit, TRUE);
					}

					if (TEST_FLAG(action->control_flags, _unit_control_swap_weapons_bit) && unit->object.parent_object_index == NONE)
					{
						if (!player->swapped_weapons)
						{
							player->swapped_weapons = player_handle_weapon_swap(iterator.index);
						}
					}
					else
					{
						player->swapped_weapons = FALSE;
					}

					if (TEST_FLAG(action->control_flags, _unit_control_use_equipment_bit) && unit->unit.equipment_object_index != NONE)
					{
						player_handle_powerup_equipment(iterator.index, unit->unit.equipment_object_index);
						unit_delete_current_equipment(player->unit_index);
					}

					{
						long weapon_index = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_index);

						if (weapon_index != NONE && weapon_must_be_readied(weapon_index))
						{
							if (TEST_FLAG(action->control_flags, _unit_control_weapon_primary_trigger_bit) || TEST_FLAG(action->control_flags, _unit_control_weapon_secondary_trigger_bit))
							{
								unit_drop_current_weapon(player->unit_index, TRUE);
							}

							action->desired_weapon_index = unit->unit.current_weapon_index;
						}
					}

					{
						struct unit_control_data control_data;

						control_data.control_flags = (word)action->control_flags;
						player_aiming_vector_from_facing(iterator.index, &control_data.aiming_vector, &action->desired_facing);
						control_data.facing_vector = control_data.looking_vector = control_data.aiming_vector;
						control_data.throttle.i = action->throttle.i;
						control_data.throttle.j = action->throttle.j;
						control_data.throttle.k = 0.0f;
						control_data.primary_trigger = action->primary_trigger;
						control_data.animation_state = 3;
						control_data.weapon_index = action->desired_weapon_index;
						control_data.grenade_index = action->desired_grenade_index;
						control_data.zoom_level = action->desired_zoom_level;
						control_data.aiming_speed = 0;

						match_assert(THIS_FILE, 739, (NONE == control_data.weapon_index) || ((control_data.weapon_index >= 0) && (control_data.weapon_index <= MAXIMUM_WEAPONS_PER_UNIT)));
						match_assert(THIS_FILE, 740, (NONE == control_data.grenade_index) || ((control_data.grenade_index >= 0) && (control_data.grenade_index <= NUMBER_OF_UNIT_GRENADE_TYPES)));
						match_assert(THIS_FILE, 741, (NONE == control_data.zoom_level) || ((control_data.zoom_level >= 0)));

						unit_control(player->unit_index, &control_data);
					}
				}
				else if (unit->unit.swarm_actor_index == NONE && unit->unit.actor_index == NONE)
				{
					struct unit_control_data control_data;

					control_data.animation_state = 3;
					control_data.aiming_speed = 0;
					control_data.control_flags = 0;
					control_data.weapon_index = NONE;
					control_data.grenade_index = NONE;
					control_data.zoom_level = NONE;
					control_data.throttle = *global_zero_vector3d;
					control_data.primary_trigger = 0.0f;
					control_data.facing_vector = unit->unit.desired_facing_vector;
					control_data.aiming_vector = unit->unit.desired_aiming_vector;
					control_data.looking_vector = unit->unit.desired_looking_vector;
					unit_control(player->unit_index, &control_data);
				}
			}
		}

		players_compute_combined_pvs(players_globals->combined_pvs_local, TRUE);
		players_compute_combined_pvs(players_globals->combined_pvs, FALSE);
		players_globals->local_player_count = players_compute_local_player_count();
	}
	else
	{
		match_halt(THIS_FILE, 779);
	}

	profile_exit(profile_section_players_update_before_game);
}

static void player_examine_nearby_item(long player_index, long item_index)
{
	struct player_datum *player = player_get(player_index);
	struct unit_datum *unit = unit_get(player->unit_index);
	struct item_datum *item = item_get(item_index);

	if (item->object.parent_object_index == NONE && item->item.ignore_object_index != player->unit_index)
	{
		short weapon_index;

		for (weapon_index = 0; weapon_index < MAXIMUM_WEAPONS_PER_UNIT; weapon_index++)
		{
			long unit_weapon_index = unit->unit.weapon_object_indices[weapon_index];
			short rounds_picked_up;

			if (unit_weapon_index != NONE && weapon_handle_potential_inventory_item(unit_weapon_index, item_index, player->local_player_index, &rounds_picked_up))
			{
				if (rounds_picked_up > 0)
				{
					hud_picked_up_ammunition(player->local_player_index, weapon_get(unit_weapon_index)->definition_index, rounds_picked_up);
				}
				break;
			}
		}

		{
			struct item_datum *equipment = (struct item_datum *)object_try_and_get_and_verify_type(item_index, _object_mask_equipment);

			if (equipment)
			{
				struct equipment_definition *definition = equipment_definition_get(equipment->definition_index);

				if (definition->equipment.powerup_type == _equipment_powerup_grenade)
				{
					if (unit_add_grenade_to_inventory(player->unit_index, item_index))
					{
						hud_picked_up_grenade(player->local_player_index, equipment->definition_index);
					}
				}
				else if (definition->equipment.powerup_type != _equipment_powerup_none)
				{
					long current_equipment_index = unit_get_current_equipment(player->unit_index);

					if (current_equipment_index == NONE)
					{
						player_handle_powerup_equipment(player_index, item_index);
					}
					else
					{
						struct item_datum *current_equipment = equipment_get(current_equipment_index);
						struct equipment_definition *current_definition = equipment_definition_get(equipment->definition_index);

						if (definition->equipment.powerup_type != current_definition->equipment.powerup_type)
						{
							player_set_action_result(player_index, _player_action_result_swap_for_powerup, item_index, NONE);
						}
					}
				}
			}
		}

		{
			struct weapon_datum *weapon = weapon_try_and_get(item_index);

			if (weapon && unit_can_use_weapon(player->unit_index, item_index))
			{
				struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
				boolean any_trigger_is_down = TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit) || TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_secondary_trigger_bit);
				long current_weapon_index = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_index);
				long weapon_count = unit_get_weapon_count(player->unit_index);
				boolean too_full_to_swap_weapons = FALSE;

				if (weapon_count >= MAXIMUM_WEAPONS_PER_PLAYER && current_weapon_index != NONE && !TEST_FLAG(definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit))
				{
					struct weapon_datum *current_weapon = weapon_get(current_weapon_index);
					struct weapon_definition *current_definition = weapon_definition_get(current_weapon->definition_index);

					if (TEST_FLAG(current_definition->weapon.flags, _weapon_doesnt_count_toward_maximum_bit))
					{
						too_full_to_swap_weapons = TRUE;
					}
				}

				if (any_trigger_is_down && TEST_FLAG(definition->weapon.flags, 3))
				{
				}
				else if (unit_should_autopick_weapon(player->unit_index, item_index))
				{
					if (unit_add_weapon_to_inventory(player->unit_index, item_index, _unit_add_weapon_as_current_weapon))
					{
						hud_picked_up_weapon(player->local_player_index, weapon_get(item_index)->definition_index);
						player_control_unzoom(player->unit_index);
					}
				}
				else if (!too_full_to_swap_weapons && unit_approve_weapon_swap(player->unit_index, item_index))
				{
					struct weapon_datum *current_weapon = weapon_try_and_get(current_weapon_index);

					if (weapon_count == 1 && current_weapon && current_weapon->definition_index != weapon->definition_index)
					{
						player_set_action_result(player_index, _player_action_result_add_weapon_to_inventory, item_index, NONE);
					}
					else
					{
						player_set_action_result(player_index, _player_action_result_swap_for_weapon, item_index, NONE);
					}
				}
			}
		}
	}
}

static void player_examine_nearby_objects(long player_index)
{
	struct player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(player->unit_index);

		if (unit->object.parent_object_index == NONE)
		{
			long object_indices[16];
			short object_count = objects_in_sphere(0, _object_mask_biped | _object_mask_vehicle | _object_mask_weapon | _object_mask_equipment | _object_mask_garbage | _object_mask_control, &unit->object.location, &unit->object.bounding_sphere_center, unit->object.bounding_sphere_radius, object_indices, NUMBEROF(object_indices));
			short object_index;

			for (object_index = 0; object_index < object_count; object_index++)
			{
				switch (object_get(object_indices[object_index])->object.type)
				{
				case _object_type_biped:
					player_examine_nearby_unit(player_index, object_indices[object_index]);
					break;
				case _object_type_vehicle:
					player_examine_nearby_vehicle(player_index, object_indices[object_index]);
					break;
				case _object_type_weapon:
				case _object_type_equipment:
					player_examine_nearby_item(player_index, object_indices[object_index]);
					break;
				case _object_type_control:
					player_examine_nearby_device(player_index, object_indices[object_index]);
					break;
				}
			}
		}
	}
}

void players_update_after_game(void)
{
	static struct profile_section profile_section_players_update_after_game = { "players_update_after_game", NONE, TRUE };
	static boolean lost_map = FALSE;

	struct data_iterator iterator;
	struct player_datum *player;

	profile_enter(profile_section_players_update_after_game);

	if (players_globals->players_are_double_speed_duration > 0)
	{
		players_globals->players_are_double_speed_duration -= 1;

		if (players_globals->players_are_double_speed_duration == 0)
		{
			game_set_players_are_double_speed(FALSE);
		}
	}

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (!player->is_blocking_teleporter)
		{
			if (player->telefrag_timeout > 0)
			{
				player->telefrag_timeout--;
			}
		}
		else if (player->telefrag_timeout >= 3 * TICKS_PER_SECOND)
		{
			if (player->unit_index != NONE && !TEST_FLAG(unit_get(player->unit_index)->object.damage_flags, _object_die_act_of_god_bit))
			{
				if (player->local_player_index != NONE)
				{
					hud_print_message(player->local_player_index, game_engine_get_multiplayer_text(183));
				}

				player_telefrag_effect_stop(iterator.index);
				unit_kill(player->unit_index);
			}
		}
		else
		{
			player_telefrag_effect_start(iterator.index, player->telefrag_timeout / (real)(3 * TICKS_PER_SECOND));
		}

		player->is_blocking_teleporter = FALSE;

		if (player->unit_index != NONE)
		{
			player_update_powerups(iterator.index);

			if (player->unit_index != NONE &&
				!TEST_FLAG(((struct object_datum *)object_get_and_verify_type(object_get_ultimate_parent(player->unit_index), NONE))->object.flags, _object_outside_of_map_bit))
			{
				struct scenario *scenario = global_scenario_get();
				short trigger_volume_index;

				for (trigger_volume_index = 0; trigger_volume_index < scenario->bsp_switch_trigger_volumes.count; trigger_volume_index++)
				{
					struct scenario_bsp_switch_trigger_volume *switch_trigger = TAG_BLOCK_GET_ELEMENT(&scenario->bsp_switch_trigger_volumes, trigger_volume_index, struct scenario_bsp_switch_trigger_volume);

					if (switch_trigger->source_bsp_index == global_structure_bsp_index && scenario_trigger_volume_test_object(switch_trigger->trigger_volume_index, player->unit_index))
					{
						if (players_globals->local_player_triggered_switch != NONE && players_globals->local_player_triggered_switch != player->local_player_index)
						{
							error(_error_silent, "!!!WARNING!!! teleported player triggering a bsp switch!!!");
						}

						players_globals->bsp_check_recursive_switch_ticks = 0;
						players_globals->local_player_triggered_switch = player->local_player_index;
						players_globals->bsp_switch_trigger_index = trigger_volume_index;
						main_switch_structure_bsp(switch_trigger->destination_bsp_index);
					}
				}
			}
		}

		player_reset_action_result(iterator.index);
		player_examine_nearby_objects(iterator.index);
	}

	if (players_globals->local_player_triggered_switch != NONE)
	{
		players_globals->bsp_check_recursive_switch_ticks++;

		if (players_globals->bsp_check_recursive_switch_ticks > 12)
		{
			players_globals->local_player_triggered_switch = NONE;
			players_globals->bsp_check_recursive_switch_ticks = 0;
		}
	}

	if (players_globals->all_dead)
	{
		if (!game_engine_running() && !lost_map)
		{
			main_lost_map();
			lost_map = TRUE;
		}
	}
	else if (lost_map)
	{
		lost_map = FALSE;
	}

	profile_exit(profile_section_players_update_after_game);
}
