#include "mcc/vista.h"

/* ---------- headers */

/* The original was compiled with a precompiled header. Its contents are not known; the optimizer orders two calls here by the number of declarations
   it has seen, and these bring enough of them. */
#ifdef _XBOX
#include "cseries/system_headers.h"
#include <xonline.h>
#include <string>
#endif

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "achievements/achievement_manager.h"
#endif
#include "ai/ai.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "data_mining/data_mining.h"
#include "devices/device_controls.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_grief.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/multiplayer_game_hopper.h"
#include "game/player_control.h"
#include "game/player_training.h"
#include "game/players.h"
#include "input/input_xbox.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/motion_sensor.h"
#include "interface/new_hud.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_utilities.h"
#include "items/equipment.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_game.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_visibility_collection.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state_procs.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/game_interface/simulation_game_units.h"
#include "simulation/simulation.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "simulation/simulation.h"
#include "simulation/simulation_update.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/unicode.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\players.cpp"

static real const k_player_coop_respawn_time = 3.0f;
static real const k_player_maximum_tracking_time = 5.0f;
static real const k_player_telefrag_time = 3.0f;
static real const k_player_movement_facing_change_scale = 0.1f;
static real const k_minimum_dash_range = 0.9f;
static real const k_maximum_time_player_unit_in_illegal_position = 0.5f;
static real const k_examine_nearby_object_bonus = 0.3f;
static real const k_examine_nearby_object_multiplayer_bonus = 0.1f;
static real const k_sword_exploit_timer_length = 1.1f;
static real const k_ejection_vehicle_ban_time = 2.0f;

enum
{
	k_maximum_player_handicap = 3
};

enum
{
	k_player_action_primary_mask =
		FLAG(_player_action_primary_press_bit) |
		FLAG(_player_action_primary_held_bit) |
		FLAG(_player_action_primary_initiate_bit) |
		FLAG(_player_action_primary_release_bit),

	k_player_action_secondary_mask =
		FLAG(_player_action_secondary_press_bit) |
		FLAG(_player_action_secondary_held_bit) |
		FLAG(_player_action_secondary_initiate_bit) |
		FLAG(_player_action_secondary_release_bit)
};

enum
{
	_remap_pass_match_identifier = 0,
	_remap_pass_match_controller,
	_remap_pass_match_local,
	_remap_pass_match_any,
	k_number_of_remap_passes,

	k_number_of_remap_controller_passes = 3,
	k_number_of_remap_user_passes = 2
};

unsigned __int64 const k_unit_control_latch_mask =
	FLAG_64(_unit_control_vision_mode_bit) |
	FLAG_64(_unit_control_use_equipment_bit) |
	FLAG_64(_unit_control_melee_attack_bit) |
	FLAG_64(_unit_control_melee_lunge_bit) |
	FLAG_64(_unit_control_primary_weapon_power_toggle_bit) |
	FLAG_64(_unit_control_secondary_weapon_power_toggle_bit) |
	FLAG_64(_unit_control_throw_grenade_bit) |
	FLAG_64(_unit_control_reload_bit);

/* ---------- types */

struct players_global_data
{
	long players_in_game_count;
	bool all_dead;
	bool any_dead;
	bool input_inhibited;
	bool input_mostly_inhibited;
	short player_user_count;
	short player_controller_count;
	long player_user_mapping[k_number_of_users];
	long player_controller_mapping[k_number_of_controllers];
	unsigned long machine_valid_mask;
	s_machine_identifier machine_identifiers[k_maximum_machines];
	bool local_machine_exists;
	s_machine_identifier local_machine_identifier;
	long local_machine_index;
	short respawn_failure_reason;
	bool coop_respawn_desired;
	bool coop_respawn_forced;
	long coop_respawn_timer;
	short bsp_switch_trigger_volume_index;
	short bsp_switch_check_recursive_ticks;
	long bsp_switch_player_index;
	long pseudo_killed_unit_index;
	unsigned long combined_pvs[16];
	unsigned long combined_pvs_local[16];
};

/* ---------- prototypes */

static void player_submit_actions(long player_index, long unit_index, player_action *action);
static void player_submit_control(long player_index, long unit_index, player_action *action);
static void player_build_facing_vector_from_throttle(long player_index, real_vector3d const *desired_aiming_vector, real_vector2d const *desired_throttle, real_vector3d *out_facing_vector, real_vector3d *out_throttle);
static void player_build_axes_from_desired_facing(real_vector3d const *desired_facing_vector, real_vector3d const *current_facing_vector, real_vector3d *axes);
static bool player_should_rotate_facing(long player_index);
static void player_suppress_control(long player_index, long unit_index);
static void player_examine_nearby_objects(long player_index);
static void player_examine_nearby_item(long player_index, long item_index);
static bool player_should_auto_pickup_weapon(long player_index, long weapon_index);
static void player_consider_vehicle_interaction(long player_index, long vehicle_index, s_player_action_context *result);
static bool player_evaluate_interaction(long player_index, s_player_interaction const *interaction, s_player_interaction *current_interaction);
static void player_consider_biped_interaction(long player_index, long biped_index, s_player_action_context *result);
static void player_consider_control_interaction(long player_index, long control_index, s_player_action_context *result);
static void player_consider_weapon_interaction(long player_index, long weapon_index, s_player_action_context *result);
static bool player_try_to_swap_weapons(long player_index, unsigned long action_flags, bool primary_weapon, s_player_interaction const *interaction);
static bool player_try_to_put_away_weapon(long player_index, unsigned long action_flags, bool primary_weapon);
static bool player_try_to_drop_weapon(long player_index, unsigned long action_flags, bool primary_weapon);
static bool player_handle_interaction_press(long player_index, unsigned long action_flags, s_player_interaction const *interaction);
static bool player_handle_interaction_held(long player_index, unsigned long action_flags, s_player_interaction const *interaction);
static void player_handle_powerup_equipment(long player_index, long equipment_index);
static void player_set_user(long player_index, long user_index);
static void player_set_controller(long player_index, e_controller_index controller_index);
#ifdef DEBUG
static void players_verify(void);
#else
#define players_verify() ((void)0)
#endif
static void players_remap_local_machine(s_machine_identifier const *local_machine_identifier, game_player_options const *local_players);
static e_player_character_type player_remap_character_type(e_player_character_type character_type);
static void players_coop_desire_respawn(void);
static void players_coop_update_respawn(void);
static void player_mostly_input_inhibit(long player_index, player_action *action);
static void players_update_activation(void);
static void player_validate_configuration(long player_index, s_player_configuration *configuration_data);
static void player_reset(long player_index, bool initial_creation, game_player_options const *options);
static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position, real_point3d const *vehicle_position);
static bool player_teleport_internal(long player_index, long source_unit_index, real_point3d const *position, bool play_coop_spawn_effect);
static void player_pseudo_kill(long player_index, long source_unit_index);
static void player_user_mapping_reset(void);
static void player_leave_game_internal(long player_index);
static void player_update_powerups(long player_index);
static void player_powerup_on(long player_index, short powerup_type);
static void player_powerup_additional(long player_index, short powerup_type);
static void player_powerup_off(long player_index, short powerup_type);
static void players_death_status_update(void);
static void players_store_persistent_weapon(long weapon_index, s_persistent_campaign_weapon *campaign_weapon);
static long players_build_weapon_from_persistent_campaign_data(s_persistent_campaign_weapon const *campaign_weapon, long unit_index, bool *invalid_weapon_found);
static void player_predict_spawn(long player_index);
static void find_player_character_unit_and_variant_info(long player_index, long *out_unit_definition_index, string_id *out_unit_variant_name);
static void player_prepare_action(long player_index, player_action *action);

/* ---------- globals */

s_data_array *player_data;
players_global_data *players_globals;
long override_player_character_type = NONE;

static profile_section profile_section_players_update_before_game = { "players_update_before_game", NONE, true };
static profile_section profile_section_players_update_after_game = { "players_update_after_game", NONE, true };

static profile_section profile_section_player_died = { "player_died", NONE, true };
static profile_section profile_section_player_find_action_context = { "player_find_action_context", NONE, true };
static profile_section profile_section_player_predict_spawn = { "player_predict_spawn", NONE, true };

bool disable_player_rotation = false;
bool debug_render_player_teleport;
bool debug_render_players;
real player_rotation_scale = k_player_movement_facing_change_scale;

/* ---------- code */

bool player_interaction_valid(s_player_interaction const *interaction)
{
	bool valid = true;

	valid = valid && interaction;
	valid = valid && interaction->type >= 0 && interaction->type < k_player_interaction_count;
	if (valid && interaction->type != _player_interaction_none)
	{
		valid = valid && interaction->object_index != NONE;
	}

	return valid;
}

long players_user_active_count(void)
{
	return players_globals->player_user_count;
}

long players_first_active_user(void)
{
	return players_next_active_user(NONE);
}

long players_next_active_user(long user_index)
{
	long next_user_index = NONE;

	if (user_index == NONE)
	{
		user_index = 0;
	}
	else
	{
		user_index++;
	}

	for (long test_user_index = user_index; test_user_index < k_number_of_users; test_user_index++)
	{
		if (players_globals->player_user_mapping[test_user_index] != NONE)
		{
			next_user_index = test_user_index;
			break;
		}
	}

	return next_user_index;
}

long player_index_from_absolute_player_index(long player_index)
{
	return datum_absolute_index_to_index(player_data, player_index);
}

long player_index_from_unit_index(long unit_index)
{
	unit_datum const *unit = unit_try_and_get(unit_index);
	long player_index = NONE;

	if (unit)
	{
		player_index = unit->unit.player_index;
	}

	return player_index;
}

bool player_input_enabled(void)
{
	return !players_globals->input_inhibited;
}

bool players_arm_unit_from_persistent_campaign_data(s_persistent_campaign_player const *campaign_player, long unit_index)
{
	bool success = false;

	if (campaign_player->valid)
	{
		unit_datum *unit = unit_get(unit_index);

		unit_delete_all_weapons(unit_index);

		bool invalid_weapon_found = false;
		long primary_weapon_index = players_build_weapon_from_persistent_campaign_data(&campaign_player->primary_weapon, unit_index, &invalid_weapon_found);
		long secondary_weapon_index = players_build_weapon_from_persistent_campaign_data(&campaign_player->secondary_weapon, unit_index, &invalid_weapon_found);
		long backpack_weapon_index = players_build_weapon_from_persistent_campaign_data(&campaign_player->backpack_weapon, unit_index, &invalid_weapon_found);

		success = !invalid_weapon_found;

		for (long grenade_type = 0; grenade_type < k_unit_grenade_types_count; grenade_type++)
		{
			unit->unit.grenade_counts[grenade_type] = 0;
			unit->unit.grenade_counts[grenade_type] = campaign_player->grenade_counts[grenade_type];
		}

		if (primary_weapon_index != NONE)
		{
			if (unit_add_weapon_to_inventory(unit_index, primary_weapon_index, _unit_add_weapon_silently))
			{
			}
			else
			{
				object_delete(primary_weapon_index);
				primary_weapon_index = NONE;
				success = false;
			}
		}

		if (backpack_weapon_index != NONE)
		{
			if (unit_add_weapon_to_inventory(unit_index, backpack_weapon_index, _unit_add_weapon_silently))
			{
			}
			else
			{
				object_delete(backpack_weapon_index);
				backpack_weapon_index = NONE;
				success = false;
			}
		}

		if (secondary_weapon_index != NONE)
		{
			if (unit_add_weapon_to_inventory(unit_index, secondary_weapon_index, _unit_add_weapon_as_secondary_weapon_silently))
			{
			}
			else
			{
				object_delete(secondary_weapon_index);
				secondary_weapon_index = NONE;
				success = false;
			}
		}
	}

	return success;
}

static long players_build_weapon_from_persistent_campaign_data(s_persistent_campaign_weapon const *campaign_weapon, long unit_index, bool *invalid_weapon_found)
{
	long definition_index = NONE;
	long weapon_index = NONE;

	if (campaign_weapon->damage_reporting_type != _damage_reporting_type_unknown)
	{
		tag_iterator iterator;

		tag_iterator_new(&iterator, WEAPON_DEFINITION_TAG);

		long this_definition_index = tag_iterator_next(&iterator);
		while (this_definition_index != NONE)
		{
			weapon_definition *weapon_def = weapon_definition_get(this_definition_index);

			if (weapon_def->weapon.barrels.count > 0)
			{
				weapon_barrel_definition const *barrel_def = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 6556, weapon_def)->weapon.barrels, 0, weapon_barrel_definition);

				if (barrel_def->projectile.index != NONE)
				{
					projectile_definition const *projectile_def = projectile_definition_get(barrel_def->projectile.index);

					if (campaign_weapon->damage_reporting_type == projectile_def->projectile.damage_reporting_type)
					{
						definition_index = this_definition_index;
						break;
					}
				}
				else if (barrel_def->damage_effect.index != NONE)
				{
					if (campaign_weapon->damage_reporting_type == barrel_def->damage_effect_reporting_type)
					{
						definition_index = this_definition_index;
						break;
					}
				}
			}

			if (campaign_weapon->damage_reporting_type == weapon_def->weapon.melee_damage_reporting_type)
			{
				definition_index = this_definition_index;
				break;
			}

			this_definition_index = tag_iterator_next(&iterator);
		}
	}

	if (definition_index != NONE)
	{
		object_placement_data placement_data;

		object_placement_data_new(&placement_data, definition_index, unit_index, NULL);
		weapon_index = object_new(&placement_data);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			weapon_definition const *weapon_definition = weapon_definition_get(weapon->definition_index);

			if (weapon_definition->weapon.magazines.count > 0)
			{
				weapon_magazine *magazine = &weapon->weapon.magazines[0];

				magazine->rounds_loaded = campaign_weapon->rounds_loaded;
				magazine->rounds_inventory = campaign_weapon->rounds_inventory;
			}

			weapon->weapon.age = 1.0f - campaign_weapon->battery / 100.0f;
		}
		else
		{
			*invalid_weapon_found = true;
		}
	}
	else if (campaign_weapon->damage_reporting_type != _damage_reporting_type_unknown)
	{
		*invalid_weapon_found = true;
	}

	return weapon_index;
}

#ifdef DEBUG
#endif

#ifdef DEBUG
#endif

char const *player_identifier_get_string(s_player_identifier const *player_id)
{
	static char player_id_string[3 * sizeof(s_player_identifier) + 1];

	for (long byte_index = 0; byte_index < NUMBEROF(player_id->identifier); byte_index++)
	{
		_snprintf_s(&player_id_string[3 * byte_index], sizeof(player_id_string) - 3 * byte_index, _TRUNCATE, "%02x%c", player_id->identifier[byte_index], byte_index == NUMBEROF(player_id->identifier) - 1 ? '\0' : ':');
	}

	return player_id_string;
}

#ifdef _XBOX

#endif

/* The campaign's characters have their own versions in multiplayer. */

/* the name is a guess of 22 */
