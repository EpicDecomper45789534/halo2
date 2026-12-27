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
#undef memset
#include "achievements/achievement_manager.h"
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
#include "game/cheats.h"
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
#include "game/player_cached_unit_data.h"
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

void player_build_axes_from_desired_facing(real_vector3d const *desired_facing_vector, real_vector3d const *current_facing_vector, real_vector3d *axes);
bool player_evaluate_interaction(long player_index, s_player_interaction const *interaction, s_player_interaction *current_interaction);
bool player_try_to_drop_weapon(long player_index, unsigned long action_flags, bool primary_weapon);
void player_set_user(long player_index, long user_index);
void player_set_controller(long player_index, e_controller_index controller_index);
#ifdef DEBUG
void players_verify(void);
#else
#define players_verify() ((void)0)
#endif
void players_coop_update_respawn(void);
void player_validate_configuration(long player_index, s_player_configuration *configuration_data);
void player_reset(long player_index, bool initial_creation, game_player_options const *options);
static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position, real_point3d const *vehicle_position);
bool player_teleport_internal(long player_index, long source_unit_index, real_point3d const *position, bool play_coop_spawn_effect);
void player_leave_game_internal(long player_index);
static void player_powerup_on(long player_index, short powerup_type);
static void player_powerup_additional(long player_index, short powerup_type);
void players_death_status_update(void);
long players_build_weapon_from_persistent_campaign_data(s_persistent_campaign_weapon const *campaign_weapon, long unit_index, bool *invalid_weapon_found);

/* ---------- globals */

s_data_array *player_data;
players_global_data *players_globals;
long override_player_character_type = NONE;

static profile_section profile_section_players_update_before_game = { "players_update_before_game", NONE, true };
static profile_section profile_section_players_update_after_game = { "players_update_after_game", NONE, true };

static profile_section profile_section_player_died = { "player_died", NONE, true };
static profile_section profile_section_player_predict_spawn = { "player_predict_spawn", NONE, true };

bool disable_player_rotation = false;
bool debug_render_player_teleport;
bool debug_render_players;
real player_rotation_scale = k_player_movement_facing_change_scale;

/* ---------- code */

void players_dispose(void)
{
	if (player_data != NULL)
	{
		player_data = NULL;
	}

	if (players_globals != NULL)
	{
		players_globals = NULL;
	}
}

void player_positions_initialize_for_new_structure_bsp(void)
{
	if (players_globals->bsp_switch_trigger_volume_index != NONE)
	{
		scenario const *scenario = global_scenario_get();
		scenario_bsp_switch_trigger_volume *trigger = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 444, scenario)->bsp_switch_trigger_volumes, players_globals->bsp_switch_trigger_volume_index, scenario_bsp_switch_trigger_volume);
		player_datum const *switching_player = player_get(players_globals->bsp_switch_player_index);

		match_assert(THIS_FILE, 447, trigger);

		if (trigger->cutscene_flag_indices[1] != NONE)
		{
			real_vector3d offset;
			real_point3d const *destination = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 455, scenario)->cutscene_flags, trigger->cutscene_flag_indices[1], scenario_cutscene_flag)->position;
			real_point3d const *source;

			if (trigger->cutscene_flag_indices[0] != NONE)
			{
				source = &TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 460, scenario)->cutscene_flags, trigger->cutscene_flag_indices[0], scenario_cutscene_flag)->position;
			}
			else
			{
				scenario_trigger_volume *trigger_volume = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 464, scenario)->trigger_volumes, trigger->trigger_volume_index, scenario_trigger_volume);

				match_assert(THIS_FILE, 467, trigger_volume && trigger_volume->object_name_index==NONE);
				source = &trigger_volume->position;
			}

			vector_from_points3d(source, destination, &offset);
			object_marker_begin();

			{
				c_data_iterator<player_datum> player_iterator;
				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					player_datum *player = player_iterator.get_datum();

					if (player->unit_index != NONE)
					{
						long object_index = object_get_ultimate_parent(player->unit_index);

						if (object_mark(object_index))
						{
							real_point3d origin;

							object_get_origin(object_index, &origin);
							point_from_line3d(&origin, &offset, 1.0f, &origin);
							object_set_position(object_index, &origin, NULL, NULL, NULL);
						}
					}
				}
			}

			object_marker_end();
		}

		if (players_globals->players_in_game_count > 1)
		{
			bool use_good_point = false;
			bool use_good_vehicle_point = false;
			real_point3d safe_point;
			real_point3d vehicle_garage_point;

			if (trigger->cutscene_flag_indices[2] != NONE)
			{
				scenario_cutscene_flag *cutscene_flag = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 514, scenario)->cutscene_flags, trigger->cutscene_flag_indices[2], scenario_cutscene_flag);
				real offset = 0.0f;
				real_point3d test_point = cutscene_flag->position;

				/* an original bug: neither offset nor point changes, so a flag inside of a wall makes this loop endless */
				while (offset < 0.3f)
				{
					if (!collision_test_point(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &test_point, NONE, NONE))
					{
						use_good_point = true;
						safe_point = test_point;
						break;
					}
				}
			}

			if (trigger->cutscene_flag_indices[3] != NONE)
			{
				scenario_cutscene_flag *cutscene_flag = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 533, scenario)->cutscene_flags, trigger->cutscene_flag_indices[3], scenario_cutscene_flag);
				match_assert(THIS_FILE, 534, cutscene_flag);
				real offset = 0.0f;
				real_point3d test_point = cutscene_flag->position;

				/* an original bug: neither offset nor point changes, so a flag inside of a wall makes this loop endless */
				while (offset < 0.3f)
				{
					if (!collision_test_point(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &test_point, NONE, NONE))
					{
						use_good_vehicle_point = true;
						vehicle_garage_point = test_point;
						vehicle_garage_point.z += 1.0f;
						break;
					}
				}
			}

			{
				real_point3d biped_position;
				real height;
				real width;

				biped_get_physics_pill(switching_player->unit_index, &biped_position, &height, &width);

				if (use_good_point)
				{
					safe_point.z += width;
				}
				else if (!collision_test_point(FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_front_facing_surfaces_bit), &biped_position, NONE, NONE))
				{
					safe_point = biped_position;
					use_good_point = true;
				}
			}

			if (use_good_point)
			{
				c_data_iterator<player_datum> player_iterator;
				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					long player_index = player_iterator.get_index();

					if (player_index != players_globals->bsp_switch_player_index)
					{
						ai_handle_player_bsp_teleport(player_index, global_structure_bsp_index_get());
						player_teleport_on_bsp_switch(player_index, switching_player->unit_index, &safe_point, use_good_vehicle_point ? &vehicle_garage_point : NULL);
					}
				}
			}
			else
			{
				error(_error_silent, "### WARNING couldn't find a safe point in the bsp to teleport to");
			}
		}

		players_globals->bsp_switch_trigger_volume_index = NONE;
	}

	{
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			player->cluster_index = NONE;
		}
	}

	players_death_status_update();
}

long player_new(long player_array_index, game_player_options const *options)
{
	match_assert(THIS_FILE, 685, player_array_index>=0 && player_array_index<k_maximum_players);
	match_assert(THIS_FILE, 687, options);
	match_assert(THIS_FILE, 688, options->valid);

	players_verify();

	long player_index = datum_new_at_absolute_index(player_data, player_array_index);

	if (player_index != NONE)
	{
		player_reset(player_index, true, options);
		player_get(player_index)->spawn_count = 0;

		if (!options->player_left_game)
		{
			players_globals->players_in_game_count += 1;
			simulation_player_joined_game(player_index);
			ai_player_state_create(player_index);
			game_engine_player_added(player_index);
		}

		players_verify();
	}
	else
	{
		error(_error_silent, "### ERROR player_new() failed at index #%d", player_index);
	}

	return player_index;
}

void player_set_configuration(long player_index, s_player_configuration const *configuration_data);

void player_validate_configuration(long player_index, s_player_configuration *configuration_data)
{
	scenario const *scenario = global_scenario_get();
	s_game_globals *globals = scenario_get_game_globals();

	if (game_is_campaign())
	{
		long player_character_type = _player_character_type_masterchief;

		for (long starting_location_index = 0; starting_location_index < scenario->players.count; starting_location_index++)
		{
			scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 735, scenario)->players, starting_location_index, scenario_player);

			if (starting_location->campaign_player_type != NONE)
			{
				player_character_type = starting_location->campaign_player_type;
				break;
			}
		}

		configuration_data->team_index = _campaign_team_player;
		configuration_data->appearance.player_character_type = (e_player_character_type)player_character_type;
	}
	else if (game_is_multiplayer())
	{
		e_player_character_type player_character_type;

		switch (configuration_data->appearance.player_character_type)
		{
		case _player_character_type_dervish:
		case _player_character_type_elite:
			player_character_type = _player_character_type_elite;
			break;
		default:
			player_character_type = _player_character_type_spartan;
			break;
		}

		configuration_data->appearance.player_character_type = player_character_type;
	}

	if (override_player_character_type >= 0 && override_player_character_type < k_player_character_type_count)
	{
		configuration_data->appearance.player_character_type = (e_player_character_type)override_player_character_type;
	}

	if (configuration_data->appearance.player_character_type != NONE)
	{
		configuration_data->appearance.player_character_type = (e_player_character_type)PIN(configuration_data->appearance.player_character_type, 0, globals->player_representation.count - 1);
	}

	if (configuration_data->displayed_skill != NONE)
	{
		configuration_data->displayed_skill = PIN(configuration_data->displayed_skill, 0, k_maximum_player_skill_level);
	}

	if (configuration_data->overall_skill != NONE)
	{
		configuration_data->overall_skill = PIN(configuration_data->overall_skill, 0, k_maximum_player_skill_level);
	}

	configuration_data->handicap_level = PIN(configuration_data->handicap_level, 0, k_maximum_player_handicap);

	if (!IN_RANGE(configuration_data->bungienet_user_role, 0, k_bungienet_user_count - 1))
	{
		configuration_data->bungienet_user_role = _bungienet_user_unknown;
	}

	game_engine_player_configuration_cleanup(player_index, configuration_data);

	match_assert(THIS_FILE, 817, configuration_data->team_index==NONE || (configuration_data->team_index>=0 && configuration_data->team_index<k_maximum_teams));
	match_assert(THIS_FILE, 818, configuration_data->appearance.player_character_type==NONE || (configuration_data->appearance.player_character_type>=0 && configuration_data->appearance.player_character_type<globals->player_representation.count));
}

void player_left_game(long player_index)
{
	player_leave_game_internal(player_index);
	players_verify();
}

void player_copy_object_appearance(long player_index, long object_index)
{
	player_datum *player = player_get(player_index);
	object_datum *object = object_get(object_index);

	if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit))
	{
		unit_datum *unit = (unit_datum *)object;
		unit->unit.team_index = player->configuration.team_index;
	}

	object->object.emblem_info = player->configuration.appearance.emblem_info;
	if (false)
	{
		object->object.emblem_info.flags.set(_emblem_info_flag_always_visible, true);
	}

	{
		real_rgb_color change_colors[NUMBER_OF_OBJECT_CHANGE_COLORS];

		if (game_engine_get_change_colors(&player->configuration.appearance, player->configuration.team_index, change_colors))
		{
			object_set_base_change_color_by_index(object_index, _object_change_color_primary, &change_colors[_object_change_color_primary]);
			object_set_base_change_color_by_index(object_index, _object_change_color_secondary, &change_colors[_object_change_color_secondary]);
			object_set_base_change_color_by_index(object_index, _object_change_color_tertiary, &change_colors[_object_change_color_tertiary]);
			object_set_base_change_color_by_index(object_index, _object_change_color_quaternary, &change_colors[_object_change_color_quaternary]);
		}
		else
		{
			object_set_initial_change_colors(object_index, 0, NULL);
		}
	}

	if (false)
	{
		object_set_base_change_color_by_index(object_index, _object_change_color_primary, global_real_rgb_black);
		object_set_base_change_color_by_index(object_index, _object_change_color_secondary, global_real_rgb_red);
	}
}

void player_setup_object_appearance(long player_index, object_placement_data *out_placement_data)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 983, out_placement_data);

	out_placement_data->emblem_info = player->configuration.appearance.emblem_info;
	if (false)
	{
		out_placement_data->emblem_info.flags.set(_emblem_info_flag_always_visible, true);
	}

	if (game_engine_get_change_colors(&player->configuration.appearance, player->configuration.team_index, out_placement_data->change_color_overrides))
	{
		out_placement_data->change_color_override_mask |= MASK(NUMBER_OF_OBJECT_CHANGE_COLORS);
	}

	if (false)
	{
		out_placement_data->change_color_override_mask |= FLAG(_object_change_color_primary) | FLAG(_object_change_color_secondary);
		out_placement_data->change_color_overrides[_object_change_color_primary] = *global_real_rgb_black;
		out_placement_data->change_color_overrides[_object_change_color_secondary] = *global_real_rgb_red;
	}
}

void player_swap(long player1_index, long player2_index)
{
	player_datum *player1 = (player_datum *)datum_try_and_get_absolute(player_data, player1_index);
	player_datum *player2 = (player_datum *)datum_try_and_get_absolute(player_data, player2_index);
	player_datum player1_copy;
	player_datum player2_copy;
	long player1_old_index = NONE;
	long player1_new_index = NONE;
	long player2_old_index = NONE;
	long player2_new_index = NONE;

	match_assert(THIS_FILE, 1179, player1!=NULL || player2!=NULL);

	if (player1 != NULL)
	{
		match_assert(THIS_FILE, 1184, TEST_BIT(player1->flags, _player_left_game_bit));
		match_assert(THIS_FILE, 1185, player1->unit_index==NONE);

		player1_old_index = datum_absolute_index_to_index(player_data, player1_index);
		player1_copy = *player1;
		datum_delete(player_data, player1_old_index);
	}

	if (player2 != NULL)
	{
		match_assert(THIS_FILE, 1194, TEST_BIT(player2->flags, _player_left_game_bit));
		match_assert(THIS_FILE, 1195, player2->unit_index==NONE);

		player2_old_index = datum_absolute_index_to_index(player_data, player2_index);
		player2_copy = *player2;
		datum_delete(player_data, player2_old_index);
	}

	if (player1_old_index != NONE)
	{
		player1_new_index = datum_new_at_absolute_index(player_data, player2_index);
		player1 = player_get(player1_new_index);
		*player1 = player1_copy;
		player1->identifier = (short)DATUM_INDEX_TO_IDENTIFIER(player1_new_index);
	}

	if (player2_old_index != NONE)
	{
		player2_new_index = datum_new_at_absolute_index(player_data, player1_index);
		player2 = player_get(player2_new_index);
		*player2 = player2_copy;
		player2->identifier = (short)DATUM_INDEX_TO_IDENTIFIER(player2_new_index);
	}

	game_engine_player_indices_swapped(player1_index, player2_index);

	if (player1_old_index != NONE)
	{
		game_engine_player_changed_indices(player1_old_index, player1_new_index);
		ai_player_state_delete(player1_old_index);
		ai_player_state_create(player1_new_index);
	}

	if (player2_old_index != NONE)
	{
		game_engine_player_changed_indices(player2_old_index, player2_new_index);
		ai_player_state_delete(player2_old_index);
		ai_player_state_create(player2_new_index);
	}

	players_verify();
}

void player_delete(long player_index)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 1251, TEST_BIT(player->flags, _player_left_game_bit));

	ai_player_state_delete(player_index);
	player_set_unit_index(player_index, NONE);
	player_set_user(player_index, NONE);
	player_set_controller(player_index, k_no_controller);
	datum_delete(player_data, player_index);
	game_engine_player_deleted(player_index);
	objects_handle_deleted_player(player_index);
	players_verify();
}

bool players_get_local_machine(s_machine_identifier *local_machine_identifier)
{
	match_assert(THIS_FILE, 1461, local_machine_identifier);

	if (players_globals->local_machine_exists)
	{
		*local_machine_identifier = players_globals->local_machine_identifier;
	}

	return players_globals->local_machine_exists;
}

s_machine_identifier const *players_get_machine_identifier(long machine_index)
{
	match_assert(THIS_FILE, 1558, machine_index>=0 && machine_index<k_maximum_machines);
	match_assert(THIS_FILE, 1559, TEST_BIT(players_globals->machine_valid_mask, machine_index));

	return &players_globals->machine_identifiers[machine_index];
}

void player_build_aiming_vector_from_facing(long player_index, real_euler_angles2d const *desired_facing_angles, real_vector3d *aiming_vector)
{
	player_datum const *player = player_get(player_index);

	vector3d_from_euler_angles2d(aiming_vector, desired_facing_angles);
	if (player->unit_index != NONE)
	{
		unit_adjust_first_person_camera(player->unit_index, aiming_vector);
	}
}

bool player_compute_emblem_function_value(long player_index, string_id function_name, real *function_value)
{
	real result = 0.0f;
	bool success = false;

	if (player_index != NONE)
	{
		player_datum const *player = player_get(player_index);
		s_player_appearance const *player_appearance = &player->configuration.appearance;

		success = player_appearance_compute_emblem_function_value(player_appearance, function_name, &result);
	}

	*function_value = result;

	return success;
}

bool player_appearance_compute_emblem_function_value(s_player_appearance const *player_appearance, string_id function_name, real *function_value)
{
	match_assert(THIS_FILE, 1770, player_appearance);

	real result = 0.0f;
	bool success = false;

	switch (function_name)
	{
	case _string_id_emblem_foreground_index:
		result = (real)player_appearance->emblem_info.foreground_emblem_index / k_number_of_foreground_emblems;
		break;
	case _string_id_emblem_background_index:
		result = (real)player_appearance->emblem_info.background_emblem_index / k_number_of_background_emblems;
		break;
	case _string_id_emblem_toggle_foreground:
		result = player_appearance->emblem_info.flags.test(_emblem_info_flag_alternate_foreground_channel_off) ? 0.0f : 1.0f;
		break;
	case _string_id_emblem_foreground_map_scale_x:
		result = player_appearance->emblem_info.flags.test(_emblem_info_flag_flip_foreground) ? 1.0f : -1.0f;
		break;
	case _string_id_emblem_background_map_scale_x:
		result = player_appearance->emblem_info.flags.test(_emblem_info_flag_flip_background) ? 1.0f : -1.0f;
		break;
	case _string_id_emblem_active:
		result = 1.0f;
		break;
	}

	success = true;
	*function_value = result;

	return success;
}

short players_get_respawn_failure(void)
{
	return players_globals->respawn_failure_reason;
}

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

bool player_action_context_valid(s_player_action_context const *action_context)
{
	bool valid = true;

	valid = valid && action_context;
	valid = valid && player_interaction_valid(&action_context->interaction);

	return valid;
}

void players_coop_update_respawn(void)
{
	players_globals->respawn_failure_reason = _player_respawn_failure_none;

	if (players_globals->coop_respawn_timer > 0 && !cinematic_in_progress())
	{
		players_globals->coop_respawn_timer--;
	}

	if (players_globals->coop_respawn_desired)
	{
		long dangerous_object_index = NONE;

		if (game_in_editor())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_editor;
		}
		else if (cinematic_in_progress())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_cinematic;
		}
		else if (players_globals->coop_respawn_forced)
		{
			/* respawn no matter what */
		}
		else if (players_globals->coop_respawn_timer > 0)
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_waiting;
		}
		else if (game_is_lost())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_game_lost;
		}
		else if (any_unit_is_dangerous(&dangerous_object_index))
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_combat;
		}
		else if (ai_enemies_attacking_player())
		{
			players_globals->respawn_failure_reason = _player_respawn_failure_enemies;
		}

		if (players_globals->respawn_failure_reason == _player_respawn_failure_none)
		{
			c_data_iterator<player_datum> player_iterator;
			long safe_unit_index = NONE;
			real_point3d safe_position;

			player_iterator.begin(player_data);
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				if (player->unit_index != NONE)
				{
					long parent_unit_index = object_get_ultimate_parent(player->unit_index);
					bool is_airborne = false;

					if (parent_unit_index == player->unit_index)
					{
						biped_datum *biped = biped_try_and_get(player->unit_index);

						if (biped)
						{
							is_airborne = biped_in_airborne_state(player->unit_index);
						}
					}
					else
					{
						vehicle_datum *vehicle = vehicle_try_and_get(parent_unit_index);

						if (vehicle)
						{
							is_airborne = vehicle->vehicle.airborne_ticks > 0;
						}
					}

					if (!is_airborne)
					{
						unit_datum *unit = unit_get(player->unit_index);

						safe_unit_index = player->unit_index;
						safe_position = unit->object.bounding_sphere_center;
					}
					else
					{
						players_globals->respawn_failure_reason = _player_respawn_failure_moving;
					}
				}
			}

			if (safe_unit_index != NONE)
			{
				bool failed_to_spawn = false;

				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					player_datum *player = player_iterator.get_datum();

					if (!TEST_BIT(player->flags, _player_left_game_bit)
						&& TEST_BIT(player->flags, _player_active_in_game_bit)
						&& player->unit_index == NONE)
					{
						bool player_spawned = player_spawn(player_iterator.get_index());

						player_spawned = player_spawned && player_teleport(player_iterator.get_index(), safe_unit_index, &safe_position);
						if (!player_spawned)
						{
							failed_to_spawn = true;
						}
					}
				}

				if (!failed_to_spawn)
				{
					players_globals->coop_respawn_desired = false;
				}
			}
		}
	}
}

bool players_user_is_active(long user_index)
{
	bool active = false;

	if (user_index != NONE)
	{
		match_assert(THIS_FILE, 2838, user_index>=0 && user_index<k_number_of_users);
		active = players_globals->player_user_mapping[user_index] != NONE;
	}

	return active;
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

long player_index_from_controller_index(e_controller_index controller_index)
{
	long player_index = NONE;

	if (controller_index != NONE)
	{
		match_assert(THIS_FILE, 2916, controller_index>=0 && controller_index<k_number_of_controllers);
		player_index = players_globals->player_controller_mapping[controller_index];
	}

	return player_index;
}

long player_index_from_user_index(long user_index)
{
	long player_index = NONE;

	if (user_index != NONE)
	{
		match_assert(THIS_FILE, 2930, user_index>=0 && user_index<k_number_of_users);
		player_index = players_globals->player_user_mapping[user_index];
	}

	return player_index;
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

void player_died(long player_index);

bool players_all_are_dead(void)
{
	return players_globals->all_dead;
}

bool players_any_are_dead(void)
{
	return players_globals->any_dead;
}

bool players_any_are_in_the_air(long *dangerous_object_index)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			{
				long ultimate_parent_object_index = object_get_ultimate_parent(player->unit_index);
				object_datum *ultimate_parent_object = object_get(ultimate_parent_object_index);

				if (ultimate_parent_object->object.flags.test(_object_outside_of_map_bit))
				{
					*dangerous_object_index = player->unit_index;
					return true;
				}
			}

			if (unit->object.parent_object_index == NONE)
			{
				if (unit->object.object_identifier.get_type() == _object_type_biped)
				{
					biped_datum *biped = (biped_datum *)unit;

					if (biped_in_airborne_state(player->unit_index) || biped->biped.flags.test(_biped_airborne_bit))
					{
						*dangerous_object_index = player->unit_index;
						return true;
					}
				}
				else if (unit->object.object_identifier.get_type() == _object_type_vehicle && ((vehicle_datum *)unit)->vehicle.airborne_ticks > 0)
				{
					*dangerous_object_index = player->unit_index;
					return true;
				}
			}
			else
			{
				vehicle_datum *vehicle = vehicle_try_and_get(object_get_root_object(unit->object.parent_object_index));

				if (vehicle)
				{
					vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

					if (vehicle_definition->vehicle.flags.test(_vehicle_kills_riders_at_terminal_velocity_bit) && vehicle->vehicle.airborne_ticks > 0)
					{
						*dangerous_object_index = unit->object.parent_object_index;
						return true;
					}
				}
			}
		}
	}

	return false;
}

void player_input_enable(bool enable)
{
	players_globals->input_inhibited = !enable;
}

bool player_input_enabled(void)
{
	return !players_globals->input_inhibited;
}

void player_input_mostly_inhibit(bool inhibit)
{
	players_globals->input_mostly_inhibited = inhibit;
}

static void player_teleport_on_bsp_switch(long player_index, long source_unit_index, real_point3d const *position, real_point3d const *vehicle_position)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);
		bool success = false;

		if (unit->object.parent_object_index != NONE &&
			object_get_ultimate_parent(unit->object.parent_object_index) != object_get_ultimate_parent(source_unit_index))
		{
			long ultimate_parent_index = object_get_ultimate_parent(player->unit_index);

			if (vehicle_position &&
				TEST_FLAG(_object_mask_vehicle, object_get_type(ultimate_parent_index)) &&
				vehicle_can_be_teleported(ultimate_parent_index) &&
				player_teleport_internal(player_index, NONE, vehicle_position, true))
			{
				success = true;
			}
			else
			{
				unit_action_submit(player->unit_index, _unit_action_vehicle_exit_immediate);
			}
		}

		if (!success && unit->object.parent_object_index == NONE)
		{
			success = player_teleport_internal(player_index, source_unit_index, position, true);
		}
		else
		{
			success = true;
		}

		if (!success)
		{
			players_globals->coop_respawn_desired = true;
			players_globals->coop_respawn_forced = true;
			players_globals->coop_respawn_timer = 0;
		}
	}
}

bool player_teleport(long player_index, long source_unit_index, real_point3d const *position)
{
	player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;
	biped_datum *biped = biped_try_and_get(unit_index);
	bool success = false;

	if (biped)
	{
		real_point3d offset_position;

		if (biped->object.parent_object_index != NONE)
		{
			unit_action_submit(unit_index, _unit_action_vehicle_exit_immediate);
		}

		point_from_line3d(position, global_up3d, (get_havok_constants()->havok_collision_tolerance), &offset_position);
		success = player_teleport_internal(player_index, source_unit_index, &offset_position, false);
	}

	return success;
}

bool player_active_camouflage_on(void)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->unit.active_camouflage == 1.0f)
			{
				return true;
			}
		}
	}

	return false;
}

bool player_flashlight_on(void)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->unit.integrated_light_power == 1.0f)
			{
				return true;
			}
		}
	}

	return false;
}

long find_best_starting_location_index(long player_index, long unit_definition_index, bool use_seed, bool predicted_spawn)
{
	player_datum *player = player_get(player_index);
	scenario *scenario = global_scenario_get();
	short best_starting_location_index = NONE;
	real best_starting_location_rating = -1000.0f;
	short starting_location_index;
	unsigned long destructively_modified_random_seed;
	s_spawn_influencer_proxy_collection proxy_collection;
	unsigned long const *game_instance_bits = (unsigned long const *)&game_options_get()->game_instance;
	destructively_modified_random_seed = (game_instance_bits[0] ^ game_instance_bits[1] ^ FLAG(DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index))) + player->spawn_count;

	game_engine_populate_spawn_influencer_proxy_collection(player_index, &proxy_collection);

	for (starting_location_index = 0; starting_location_index < scenario->players.count; starting_location_index++)
	{
		scenario_player *starting_location = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3432, scenario)->players, starting_location_index, scenario_player);
		real rating = game_engine_rate_starting_location(player_index, starting_location, use_seed, &destructively_modified_random_seed, &proxy_collection);

		if (rating > best_starting_location_rating && game_engine_validate_starting_location(player_index, unit_definition_index, starting_location))
		{
			best_starting_location_index = starting_location_index;
			best_starting_location_rating = rating;
		}
	}

	if (!predicted_spawn && best_starting_location_index != NONE)
	{
		player->spawn_count++;
	}

	return best_starting_location_index;
}

bool player_spawn(long player_index);

void player_build_axes_from_desired_facing(
	real_vector3d const *desired_facing_vector,
	real_vector3d const *current_facing_vector,
	real_vector3d *axes)
{
	match_assert(THIS_FILE, 4710, desired_facing_vector);
	match_assert(THIS_FILE, 4711, current_facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 4712, desired_facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 4713, current_facing_vector);

	axes[0] = *desired_facing_vector;
	axes[0].k = 0.0f;

	if (normalize3d(&axes[0]) == 0.0f)
	{
		axes[0] = *current_facing_vector;
		axes[0].k = 0.0f;

		if (normalize3d(&axes[0]) == 0.0f)
		{
			axes[0] = *global_forward3d;
		}
	}

	set_real_vector3d(&axes[1], -axes[0].j, axes[0].i, 0.0f);
}

void players_compute_combined_pvs(unsigned long *combined_pvs, bool local_only, long *activation_reason)
{
	structure_bsp *structure_bsp = global_structure_bsp_get();
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);

	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();

		if (local_only && player->user_index == NONE)
		{
		}
		else if (player->cluster_index != NONE)
		{
			unsigned long player_active_pvs[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
			long pvs_size_bytes = BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count) * sizeof(unsigned long);

			match_assert(THIS_FILE, 4908, pvs_size_bytes<=sizeof(player_active_pvs));

			structure_bsp_compute_cluster_active_pvs(structure_bsp, player->cluster_index, player_active_pvs, (short)pvs_size_bytes);

			if (activation_reason)
			{
				unsigned long const *player_pvs = structure_bsp_get_cluster_pvs(structure_bsp, player->cluster_index);
				long cluster_index;

				for (cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
				{
					if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4919, combined_pvs), cluster_index) && BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4920, player_pvs), cluster_index))
					{
						if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 4676, player_active_pvs), cluster_index))
						{
							activation_reason[cluster_index] = _cluster_activation_reason_player_pvs;
						}
						else
						{
							activation_reason[cluster_index] = _cluster_activation_reason_player_pvs_inactive;
						}
					}
				}
			}

			bit_vector_or(structure_bsp->clusters.count, combined_pvs, player_active_pvs, combined_pvs);
		}
	}
}

void player_approve_pickup_weapon(long player_index, long weapon_index, unit_weapon_pickup_result *pickup_result)
{
	player_datum *player = player_get(player_index);
	unit_datum *unit = unit_get(player->unit_index);
	long current_weapon_indices[k_unit_weapon_set_count];
	long desired_weapon_indices[k_unit_weapon_set_count];
	long inventory_weapon_count = 0;

	match_assert(THIS_FILE, 5008, pickup_result);

	for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
	{
		current_weapon_indices[weapon_set_index] = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);
		desired_weapon_indices[weapon_set_index] = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.desired_weapon_set.weapon_indices[weapon_set_index]);

		if (current_weapon_indices[weapon_set_index] != NONE && weapon_must_be_readied(current_weapon_indices[weapon_set_index]))
		{
			pickup_result->can_pick_up[weapon_set_index] = false;
			pickup_result->can_swap_for_current[weapon_set_index] = false;
		}
	}

	if (unit->object.parent_object_index != NONE)
	{
		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			pickup_result->can_pick_up[weapon_set_index] = false;
			pickup_result->can_swap_for_current[weapon_set_index] = false;
		}
	}

	for (long inventory_index = 0; inventory_index < k_maximum_weapons_per_unit; inventory_index++)
	{
		long inventory_weapon_index = unit->unit.weapon_object_indices[inventory_index];

		if (inventory_weapon_index != NONE && weapon_counts_towards_inventory_limit(inventory_weapon_index))
		{
			bool weapon_counts = true;

			if (weapon_can_be_dual_wielded(weapon_index)
				&& inventory_weapon_index == current_weapon_indices[_unit_weapon_set_secondary]
				&& inventory_weapon_index == desired_weapon_indices[_unit_weapon_set_secondary])
			{
				weapon_counts = false;
			}

			if (weapon_counts)
			{
				inventory_weapon_count++;
			}
		}
	}

	if (inventory_weapon_count >= 2)
	{
		for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
		{
			if (weapon_set_index == _unit_weapon_set_secondary)
			{
				if (current_weapon_indices[weapon_set_index] != NONE && weapon_counts_towards_inventory_limit(current_weapon_indices[weapon_set_index]))
				{
					pickup_result->can_pick_up[weapon_set_index] = false;
				}
			}
			else if (weapon_counts_towards_inventory_limit(weapon_index))
			{
				pickup_result->can_pick_up[weapon_set_index] = false;

				if (current_weapon_indices[weapon_set_index] != NONE && !weapon_counts_towards_inventory_limit(current_weapon_indices[weapon_set_index]))
				{
					pickup_result->can_swap_for_current[weapon_set_index] = false;
				}
			}
		}
	}
}

bool player_evaluate_interaction(long player_index, s_player_interaction const *interaction, s_player_interaction *current_interaction)
{
	player_datum *player = player_get(player_index);
	bool success = false;

	match_assert(THIS_FILE, 5444, interaction);
	match_assert(THIS_FILE, 5445, current_interaction);
	match_assert(THIS_FILE, 5446, player_interaction_valid(interaction));
	match_assert(THIS_FILE, 5447, player_interaction_valid(current_interaction));
	match_assert(THIS_FILE, 5448, object_try_and_get(interaction->object_index)!=NULL);
	match_assert(THIS_FILE, 5449, player->unit_index!=NONE);

	if (interaction->type > current_interaction->type)
	{
		success = true;
	}
	else if (interaction->type == current_interaction->type)
	{
		real_point3d unit_origin;
		real_point3d old_object_origin;
		real_point3d new_object_origin;

		object_get_origin(player->unit_index, &unit_origin);
		object_get_origin(current_interaction->object_index, &old_object_origin);
		object_get_origin(interaction->object_index, &new_object_origin);

		success = distance_squared3d(&unit_origin, &new_object_origin) < distance_squared3d(&unit_origin, &old_object_origin);
	}

	if (success)
	{
		*current_interaction = *interaction;
	}

	return success;
}

bool player_interaction_exists(long player_index, unsigned long object_type_mask, s_player_interaction const *interaction)
{
	object_datum const *object;
	bool interaction_exists = false;

	match_assert(THIS_FILE, 5746, player_interaction_valid(interaction));

	object = (object_datum const *)object_try_and_get_unsafe_and_verify_type(interaction->object_index, _object_mask_all);
	if (object != NULL)
	{
		interaction_exists = TEST_MASK(FLAG(object_get_type(interaction->object_index)), object_type_mask);
	}

	return interaction_exists;
}

bool player_try_to_drop_weapon(long player_index, unsigned long action_flags, bool primary_weapon)
{
	player_datum const *player = player_get(player_index);
	bool handled = false;

	if (player->unit_index != NONE)
	{
		long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
		long weapon_index = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

		if (weapon_index != NONE)
		{
			if (primary_weapon || TEST_BIT(action_flags, _player_action_drop_weapon_bit))
			{
				if (game_is_predicted())
				{
					simulation_request_drop_weapon(player->unit_index, (short)weapon_set_index);
					handled = true;
				}
				else
				{
					handled = unit_action_submit(player->unit_index, primary_weapon ? _unit_action_primary_weapon_drop : _unit_action_secondary_weapon_drop);
				}
			}
			else
			{
				handled = true;
			}
		}
	}

	return handled;
}

bool player_handle_powerup(long player_index, short powerup_type, short duration_in_ticks)
{
	player_datum *player = player_get(player_index);
	bool handled = false;

	match_assert(THIS_FILE, 6289, powerup_type>=0 && powerup_type<k_player_powerup_count);

	if (powerup_type == _player_powerup_active_camouflage)
	{
		long unit_index = player->unit_index;
		unit_datum *unit = unit_get(unit_index);

		if (unit->unit.flags.test(_unit_active_camouflaged_bit))
		{
			return false;
		}
	}

	if (player->powerup_durations[powerup_type] == 0)
	{
		player_powerup_on(player_index, powerup_type);
	}
	else if (game_is_multiplayer())
	{
	}
	else
	{
		player_powerup_additional(player_index, powerup_type);
	}

	player->powerup_durations[powerup_type] += duration_in_ticks;
	handled = true;

	return handled;
}

void player_handle_powerup_minor(long player_index, short powerup_type, short minor_duration)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 6334, powerup_type>=0 && powerup_type<k_player_powerup_count);

	if (player->powerup_durations[powerup_type] == 0)
	{
		player_powerup_on(player_index, powerup_type);
	}

	player->powerup_durations[powerup_type] = MAX(player->powerup_durations[powerup_type], minor_duration);
}

void player_suppress_action(long player_index, bool action_type)
{
	player_datum *player = player_get(player_index);

	if (action_type)
	{
		SET_FLAG(player->flags, _player_action_suppress_primary_bit, true);
	}
	else
	{
		SET_FLAG(player->flags, _player_action_suppress_secondary_bit, true);
		if (player->user_index != NONE)
		{
			if (player->user_index != NONE)
				{
					player_control_suppress_rotate_weapons(player->user_index);
				}
		}
	}
}

void player_notify_vehicle_ejection_finished(long player_index)
{
	if (!game_is_predicted())
	{
		player_datum *player = player_get(player_index);

		SET_FLAG(player->flags, _player_vehicle_entrance_ban_bit, true);
		player->vehicle_ban_timer = (short)game_seconds_to_ticks_round(k_ejection_vehicle_ban_time);
		simulation_action_game_engine_player_update((short)DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index), FLAG(_simulation_game_engine_player_update_vehicle_entrance_ban_bit));
	}
}

static void player_powerup_on(long player_index, short powerup_type)
{
	player_datum *player = player_get(player_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		unit_active_camouflage_enable(player->unit_index, 1.0f, false);
		break;
	}
}

static void player_powerup_additional(long player_index, short powerup_type)
{
	player_datum *player = player_get(player_index);

	switch (powerup_type)
	{
	case _player_powerup_active_camouflage:
		unit_active_camouflage_enable(player->unit_index, 1.0f, true);
		break;
	}
}

void players_death_status_update(void)
{
	c_data_iterator<player_datum> player_iterator;

	players_globals->all_dead = true;
	players_globals->any_dead = false;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player->unit_index != NONE)
		{
			players_globals->all_dead = false;
		}
		else if (TEST_FLAG(player->flags, _player_initial_spawn_bit))
		{
			players_globals->all_dead = false;
		}
		else
		{
			players_globals->any_dead = true;
		}
	}
}

void players_validate_configuration(void)
{
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		long player_index = player_iterator.get_index();
		player_datum const *player = player_iterator.get_datum();
		s_player_configuration configuration = player->desired_configuration;

		player_set_configuration(player_index, &configuration);
	}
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

long players_build_weapon_from_persistent_campaign_data(s_persistent_campaign_weapon const *campaign_weapon, long unit_index, bool *invalid_weapon_found)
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

void players_handle_deleted_object(long object_index)
{
	object_datum const *object = object_get(object_index);

	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player->unit_index == object_index)
			{
				player_died(player_iterator.get_index());
			}

			if (player->aim_assist_object_index == object_index)
			{
				player->aim_assist_object_index = NONE;
			}

			if (player->dead_unit_index == object_index)
			{
				player->dead_unit_index = NONE;
			}
		}
	}

	player_control_handle_deleted_object(object_index);
}

void players_debug_render(void)
{
	/* nothing is left of what this did */
	if (debug_render_players)
	{
	}

	if (debug_render_players)
	{
		rectangle2d bounds = render.camera.window_bounds;
		char textstring[2048];
		c_data_iterator<player_datum> player_iterator;

		bounds.x0 += 320;
		csnzprintf(textstring, sizeof(textstring), "a.p.i:team index:name:status|n");

		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			char name[80];
			char const *status = "playing";
			player_datum const *player = player_iterator.get_datum();

			if (TEST_FLAG(player->flags, _player_left_game_bit))
			{
				status = "quit";
			}
			else if (!TEST_FLAG(player->flags, _player_active_in_game_bit))
			{
				status = "connecting";
			}
			else if (player->configuration.is_griefer != 0)
			{
				status = "GRIEFER!";
			}

			wchar_string_to_ascii_string(player->configuration.name, name, NUMBEROF(name));
			csnzappendf(textstring, sizeof(textstring), "%d:%d:%s:%s|n", DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()), player->configuration.team_index, name, status);
		}

		draw_string_set_font(_terminal_font);
		draw_string_set_format(_text_style_plain, _text_justification_left, 0);
		draw_string_set_color(global_real_argb_white);
		draw_string_set_shadow_color(global_real_argb_black);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, textstring);
	}
}

void test_player_teleport(long user_index, long source_user_index)
{
	long unit_index = player_get_unit_index_from_user_index(user_index);
	long source_unit_index = player_get_unit_index_from_user_index(source_user_index);

	if (unit_index != NONE && source_unit_index != NONE)
	{
		player_teleport_internal(player_index_from_unit_index(unit_index), source_unit_index, &unit_get(source_unit_index)->object.bounding_sphere_center, false);
	}
}

char const *player_identifier_get_string(s_player_identifier const *player_id)
{
	static char player_id_string[3 * sizeof(s_player_identifier) + 1];

	for (long byte_index = 0; byte_index < NUMBEROF(player_id->identifier); byte_index++)
	{
		_snprintf_s(&player_id_string[3 * byte_index], sizeof(player_id_string) - 3 * byte_index, _TRUNCATE, "%02x%c", player_id->identifier[byte_index], byte_index == NUMBEROF(player_id->identifier) - 1 ? '\0' : ':');
	}

	return player_id_string;
}

void player_set_unlicensed(long user_index)
{
	match_assert(THIS_FILE, 7866, user_index >= 0 && user_index < k_number_of_users);

	long player_index = player_index_from_user_index(user_index);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player)
		{
			SET_BIT(player->flags, _player_unlicensed_bit, true);
		}
	}
}

/* The campaign's characters have their own versions in multiplayer. */

/* the name is a guess of 22 */
bool player_data_is_valid(void)
{
	return player_data && player_data->valid;
}

void player_set_configuration(long player_index, s_player_configuration const *configuration_data)
{
	player_datum *player = player_get(player_index);
	s_player_configuration previous_desired_configuration;
	s_player_configuration previous_configuration;
	s_player_configuration clean_configuration_data;

	match_assert(THIS_FILE, 832, configuration_data);

	previous_desired_configuration = player->desired_configuration;
	previous_configuration = player->configuration;

	player->desired_configuration = *configuration_data;

	clean_configuration_data = *configuration_data;
	player_validate_configuration(player_index, &clean_configuration_data);
	game_engine_player_prepare_to_change_team(player_index, clean_configuration_data.team_index);
	player->configuration = clean_configuration_data;

	NETWORK_EVENT(_network_event_level_message, ("game:players: player 0x%08X set configuration (team previous desired/actual %d/%d new desired/actual %d/%d)",
		player_index,
		previous_desired_configuration.team_index,
		previous_configuration.team_index,
		player->desired_configuration.team_index,
		player->configuration.team_index));

	if (ustrncmp(previous_configuration.name, player->configuration.name, NUMBEROF(previous_configuration.name)) != 0)
	{
		game_engine_player_changed_names(player_index, previous_configuration.name, player->configuration.name);
	}

	if (previous_configuration.team_index != player->configuration.team_index)
	{
		game_engine_player_changed_teams(player_index, previous_configuration.team_index, player->configuration.team_index);
	}

	if (previous_configuration.handicap_level != player->configuration.handicap_level)
	{
		game_engine_player_changed_handicap_levels(player_index, previous_configuration.handicap_level, player->configuration.handicap_level);
	}

	if (player->unit_index != NONE)
	{
		player_copy_object_appearance(player_index, player->unit_index);
	}
}

static void player_set_user(long player_index, long user_index)
{
	player_datum *player = player_get(player_index);

	if (player->user_index != user_index)
	{
		if (user_index == NONE)
		{
			match_assert(THIS_FILE, 3802, player->user_index>=0 && player->user_index<k_number_of_users);
			match_assert(THIS_FILE, 3803, players_globals->player_user_mapping[player->user_index]==player_index);

			player_control_set_unit_index(player->user_index, NONE);
#ifndef TAG_BUILD
			first_person_weapon_detach_unit(player->user_index);
#endif

			match_assert(THIS_FILE, 3809, players_globals->player_user_count>0);
			players_globals->player_user_mapping[player->user_index] = NONE;
			players_globals->player_user_count--;
			player->user_index = NONE;
		}
		else
		{
			match_assert(THIS_FILE, 3816, user_index>=0 && user_index<k_number_of_users);
			match_assert(THIS_FILE, 3819, players_globals->player_user_mapping[user_index]==NONE);

			player_set_user(player_index, NONE);

			match_assert(THIS_FILE, 3826, player->user_index==NONE);
			player->user_index = (short)user_index;

			match_assert(THIS_FILE, 3829, players_globals->player_user_count<k_number_of_users);
			players_globals->player_user_mapping[user_index] = player_index;
			players_globals->player_user_count++;

			player_control_set_unit_index(player->user_index, player->unit_index);
#ifndef TAG_BUILD
			first_person_weapon_new_unit(player->user_index, player->unit_index, player->configuration.appearance.player_character_type);
#endif
		}
	}
}

static void player_set_controller(long player_index, e_controller_index controller_index)
{
	player_datum *player = player_get(player_index);

	if (player->controller_index != controller_index)
	{
		if (controller_index == k_no_controller)
		{
			match_assert(THIS_FILE, 3854, player->controller_index>=0 && player->controller_index<k_number_of_controllers);
			match_assert(THIS_FILE, 3855, players_globals->player_controller_mapping[player->controller_index]==player_index);

			match_assert(THIS_FILE, 3857, players_globals->player_controller_count>0);
			players_globals->player_controller_mapping[player->controller_index] = NONE;
			players_globals->player_controller_count--;
			player->controller_index = k_no_controller;
		}
		else
		{
			match_assert(THIS_FILE, 3864, controller_index>=0 && controller_index<k_number_of_controllers);
			match_assert(THIS_FILE, 3867, players_globals->player_controller_mapping[controller_index]==NONE);

			player_set_controller(player_index, k_no_controller);

			match_assert(THIS_FILE, 3874, player->controller_index==k_no_controller);
			player->controller_index = controller_index;

			match_assert(THIS_FILE, 3877, players_globals->player_controller_count<k_number_of_controllers);
			players_globals->player_controller_mapping[controller_index] = player_index;
			players_globals->player_controller_count++;
		}
	}
}

bool player_appearance_valid(s_player_appearance const *player_appearance)
{
	bool valid = true;

	for (long change_color_index = 0; change_color_index < k_object_change_color_count; change_color_index++)
	{
		valid = valid && player_appearance->change_color_index[change_color_index].in_range();
	}
	valid = valid && player_appearance->player_character_type.in_range();
	valid = valid && player_appearance->emblem_info.foreground_emblem_index >= 0 && player_appearance->emblem_info.foreground_emblem_index < k_number_of_foreground_emblems;
	valid = valid && player_appearance->emblem_info.background_emblem_index >= 0 && player_appearance->emblem_info.background_emblem_index < k_number_of_background_emblems;
	valid = valid && player_appearance->emblem_info.flags.valid();

	return valid;
}




bool player_action_valid(player_action const *action)
{
	bool valid = true;

	valid = valid && action;
	valid = valid && VALID_BITS(action->control_flags, k_unit_control_flags_count);
	valid = valid && valid_real(action->desired_facing_angles.pitch);
	valid = valid && valid_real(action->desired_facing_angles.yaw);
	valid = valid && valid_real(action->primary_trigger);
	valid = valid && valid_real(action->secondary_trigger);
	valid = valid && action->primary_trigger >= 0.0f && action->primary_trigger <= 1.0f;
	valid = valid && valid_real_vector2d(&action->throttle);
	valid = valid && action->throttle.i >= -1.0f && action->throttle.i <= 1.0f;
	valid = valid && action->throttle.j >= -1.0f && action->throttle.j <= 1.0f;
	valid = valid
		&& (action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] == NONE
			|| (action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] >= 0
				&& action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] < k_maximum_weapons_per_unit));
	valid = valid
		&& (action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] == NONE
			|| (action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] >= 0
				&& action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] < k_maximum_weapons_per_unit));
	valid = valid
		&& (action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] == NONE
			|| action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] != action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary]);
	valid = valid
		&& (action->desired_grenade_index == NONE
			|| (action->desired_grenade_index >= 0 && action->desired_grenade_index < k_unit_grenade_types_count));
	valid = valid
		&& (action->desired_zoom_level == NONE
			|| (action->desired_zoom_level >= 0 && action->desired_zoom_level < k_maximum_weapon_zoom_levels));
	valid = valid && VALID_BITS(action->action_flags, k_player_action_flag_count);
	valid = valid && aim_assist_targeting_valid(&action->aim_assist_data);
	valid = valid && player_action_context_valid(&action->action_context);

	return valid;
}

void player_handle_weapon_added(long player_index, short weapon_inventory_index)
{
	player_datum const *player = player_get(player_index);

	if (player->user_index != NONE)
	{
		player_control_handle_weapon_added(player->user_index, weapon_inventory_index);
	}
}

void player_handle_weapon_put_away(long player_index, short weapon_set_index)
{
	player_datum const *player = player_get(player_index);

	if (player->user_index != NONE)
	{
		player_control_handle_weapon_put_away(player->user_index, weapon_set_index);
	}
}

void player_positions_initialize(void)
{
}

void player_positions_dispose(void)
{
}

void player_positions_initialize_for_new_map(void)
{
}

void player_positions_dispose_from_old_map(void)
{
}

void player_positions_dispose_from_old_structure_bsp(void)
{
}

static s_cached_unit_data g_cached_unit_data[k_maximum_players];

__declspec(noinline) s_cached_unit_data *player_get_cached_unit_data(long player_index)
{
	if (player_index == NONE)
	{
		return NULL;
	}

	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 272, absolute_player_index>=0 && absolute_player_index<k_maximum_players);

	return &g_cached_unit_data[absolute_player_index];
}

long player_find_cached_unit_for_weapon(long weapon_index)
{
	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (g_cached_unit_data[player_index].weapon_index == weapon_index)
		{
			return g_cached_unit_data[player_index].unit_index;
		}
	}

	return NONE;
}

void player_set_unit_index(long player_index, long unit_index)
{
	player_datum *player = player_get(player_index);

	if (player->unit_index != unit_index)
	{
		if (player->unit_index != NONE)
		{
			unit_datum *old_unit = unit_get(player->unit_index);

			if (player->user_index != NONE)
			{
				player_control_set_unit_index(player->user_index, NONE);
#ifndef TAG_BUILD
				first_person_weapon_detach_unit(player->user_index);
#endif
			}

			old_unit->unit.player_index = NONE;
			old_unit->unit.last_player_index = player_index;
			simulation_action_object_update(player->unit_index, FLAG(_simulation_unit_update_control_bit));
			unit_set_actively_controlled(player->unit_index, false);
			player->unit_index = NONE;
		}

#ifndef TAG_BUILD
		if (player->user_index != NONE)
		{
			new_hud_clear_user_last_known_good(player->user_index);
		}
#endif

		player->latched_control_flags = 0;
		player->latched_action_flags = 0;
		player->sprint_timer = 0;
		player->sprint_decay_timer = 0;

		if (unit_index != NONE)
		{
			unit_datum *new_unit = unit_get(unit_index);

			match_assert(THIS_FILE, 1614, new_unit->unit.player_index==NONE);

			new_unit->unit.player_index = player_index;
			new_unit->unit.last_player_index = NONE;
			simulation_action_object_update(unit_index, FLAG(_simulation_unit_update_control_bit));
			unit_set_actively_controlled(unit_index, true);
			player->unit_index = unit_index;
			player->dead_unit_index = NONE;

			s_cached_unit_data *cached_unit_data = player_get_cached_unit_data(player_index);

			if (cached_unit_data)
			{
				memset(cached_unit_data, 0, sizeof(*cached_unit_data));
			}

			if (player->user_index != NONE)
			{
				player_control_set_unit_index(player->user_index, unit_index);
#ifndef TAG_BUILD
				first_person_weapon_new_unit(player->user_index, unit_index, player->configuration.appearance.player_character_type);
#endif
				game_engine_user_has_new_unit_index(player->user_index);
			}

			if (current_game_engine())
			{
				new_unit->object.shield_vitality = game_engine_get_player_value(player_index, _player_value_shield_vitality);
			}
		}

		players_death_status_update();
	}
}

bool player_handle_interaction_held(long player_index, unsigned long action_flags, s_player_interaction const *interaction)
{
	player_datum const *player = player_get(player_index);
	bool handled = false;
	long action_flag = 0;

	match_assert(THIS_FILE, 6033, player_interaction_valid(interaction));

	switch (interaction->type)
	{
	case _player_interaction_touch_device:
		if (player_interaction_exists(player_index, _object_mask_device, interaction))
		{
			if (TEST_BIT(action_flags, _player_action_touch_device_bit))
			{
				if (game_is_predicted())
				{
#ifndef TAG_BUILD
					simulation_request_touch_device(player->unit_index, interaction->object_index);
#endif
					player_training_device_touched(interaction->object_index, player_index);
				}
				else
				{
					device_touched(interaction->object_index, player->unit_index);
					player_training_device_touched(interaction->object_index, player_index);
				}

				if (player->user_index != NONE)
				{
					player_control_suppress_rotate_weapons(player->user_index);
				}
			}

			handled = true;
		}
		break;

	case _player_interaction_enter_vehicle:
		if (action_flag == 0)
		{
			action_flag = _player_action_enter_vehicle_bit;
		}
		do { } while (0); /* the original has an empty loop here, a macro that says that the case goes on */

	case _player_interaction_board_vehicle:
		if (action_flag == 0)
		{
			action_flag = _player_action_board_vehicle_bit;
		}
		do { } while (0); /* the original has an empty loop here, a macro that says that the case goes on */

	case _player_interaction_evict_from_vehicle:
		if (action_flag == 0)
		{
			action_flag = _player_action_evict_from_vehicle_bit;
		}

		if (player_interaction_exists(player_index, _object_mask_unit, interaction))
		{
			unit_datum const *interaction_unit = unit_get(interaction->object_index);
			unit_definition const *interaction_unit_definition = unit_definition_get(interaction_unit->definition_index);
			match_assert(THIS_FILE, 6081, interaction_unit_definition);
			if (interaction_unit->object.object_identifier.get_type() == _object_type_vehicle)
			{
				vehicle_definition const *vehicle = vehicle_definition_get(interaction_unit->definition_index);

				if (ice_cream_flavor_available(25) && vehicle && action_flag != _player_action_board_vehicle_bit &&
					!TEST_BIT(FLAG(_vehicle_type_human_plane) | FLAG(_vehicle_type_alien_fighter), vehicle->vehicle.type))
				{
					break;
				}
			}

			short seat_index = interaction->seat_index;

			if (seat_index >= 0 && seat_index < interaction_unit_definition->unit.seats.count)
			{
				long occupant_unit_index = NONE;
				bool boarding_seat = false;

				if (unit_can_enter_seat(player->unit_index, interaction->object_index, interaction->seat_index, &occupant_unit_index, &boarding_seat))
				{
					if (TEST_BIT(action_flags, action_flag))
					{
						if (game_is_predicted())
						{
#ifndef TAG_BUILD
							simulation_request_unit_enter_vehicle(player->unit_index, interaction->object_index, seat_index);
#endif
						}
						else
						{
							unit_action_request request;

							request.type = _unit_action_vehicle_enter;
							request.vehicle_enter.vehicle_index = interaction->object_index;
							request.vehicle_enter.seat_index = seat_index;
							request.vehicle_enter.immediate = false;
							request.vehicle_enter.force_entry = false;
							unit_action_submit(player->unit_index, &request);
						}
					}

					handled = true;
				}
				else if (occupant_unit_index != NONE)
				{
#ifndef TAG_BUILD
					if (TEST_BIT(action_flags, action_flag))
					{
						unit_datum const *unit = unit_get(occupant_unit_index);

						if (game_is_predicted())
						{
						}
						else if (unit->unit.actor_index != NONE)
						{
							ai_try_vehicle_eviction(unit->unit.actor_index, player->unit_index, true);
						}
					}

#endif
					handled = true;
				}
			}
			else
			{
				error(_error_silent, "player_handle_interaction_held: player 0x%08X interaction type %d object 0x%08X seat index #%d outside range [0, %d)", player_index, interaction->type, interaction->object_index, seat_index, interaction_unit_definition->unit.seats.count);
			}
		}
		break;

	case _player_interaction_trade_weapon:
		if (TEST_BIT(action_flags, _player_action_trade_weapon_bit))
		{
			if (game_is_predicted())
			{
			}
			else
			{
				unit_action_request request;

				request.type = _unit_action_weapon_trade;
				request.weapon_trade.player_index = player_index;
				handled = unit_action_submit(interaction->object_index, &request);
			}
		}
		break;
	}

	return handled;
}

void player_over_shield_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE)
		{
			static long screen_flash_type = _screen_flash_type_invert;
			static long fade_function = 0;
			static real duration = 2.0f;
			static real max_intensity = 1.0f;
			static real alpha = 0.0f;
			static real red = 0.8f;
			static real green = 0.0f;
			static real blue = 0.8f;
			screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = (short)fade_function;
			screen_flash.type = (short)screen_flash_type;
			screen_flash.priority = _screen_flash_high_priority;
			screen_flash.duration = duration;
			screen_flash.max_intensity = max_intensity;
			screen_flash.screen_flash_color.alpha = alpha;
			screen_flash.screen_flash_color.red = red;
			screen_flash.screen_flash_color.green = green;
			screen_flash.screen_flash_color.blue = blue;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

void player_active_camo_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE)
		{
			static long screen_flash_type = _screen_flash_type_darken;
			static long fade_function = 0;
			static real duration = 2.0f;
			static real max_intensity = 1.0f;
			static real alpha = 0.0f;
			static real red = 0.35f;
			static real green = 0.35f;
			static real blue = 0.0f;
			screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = (short)fade_function;
			screen_flash.type = (short)screen_flash_type;
			screen_flash.priority = _screen_flash_high_priority;
			screen_flash.duration = duration;
			screen_flash.max_intensity = max_intensity;
			screen_flash.screen_flash_color.alpha = alpha;
			screen_flash.screen_flash_color.red = red;
			screen_flash.screen_flash_color.green = green;
			screen_flash.screen_flash_color.blue = blue;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

void player_health_pack_screen_effect(long player_index)
{
	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->user_index != NONE)
		{
			screen_flash_definition screen_flash = { 0 };

			screen_flash.fade_function = 1;
			screen_flash.type = _screen_flash_type_tint;
			screen_flash.priority = _screen_flash_high_priority;
			screen_flash.duration = 2.0f;
			screen_flash.max_intensity = 0.5f;
			screen_flash.screen_flash_color.alpha = 1.0f;
			screen_flash.screen_flash_color.red = 0.917647f;
			screen_flash.screen_flash_color.green = 0.917647f;
			screen_flash.screen_flash_color.blue = 0.917647f;
			player_effect_screen_flash(player->user_index, &screen_flash, 1.0f);
		}
	}
}

void player_handle_powerup_equipment(long player_index, long equipment_index)
{
	player_datum const *player = player_get(player_index);
	equipment_datum const *equipment = equipment_get(equipment_index);
	object_header_datum const *object_header = object_header_get(equipment_index);
	equipment_definition const *equipment_definition = equipment_definition_get(equipment->definition_index);
	match_assert(THIS_FILE, 6199, equipment_definition);
	short powerup_duration = (short)game_seconds_to_ticks_round(equipment_definition->equipment.powerup_duration);
	bool object_being_deleted = false;

	if (TEST_FLAG(object_header->flags, _object_header_being_deleted_bit))
	{
		object_being_deleted = true;
	}

	if (powerup_duration > 0 && !object_being_deleted)
	{
		bool picked_up = false;

		if (equipment_definition->equipment.powerup_type == _equipment_powerup_double_speed)
		{
			picked_up = true;
		}
		else if (equipment_definition->equipment.powerup_type == _equipment_powerup_over_shield)
		{
			picked_up = object_double_charge_shield(player->unit_index);

			if (picked_up)
			{
				player_over_shield_screen_effect(player_index);
			}
		}
		else if (equipment_definition->equipment.powerup_type == _equipment_powerup_health)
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

			switch (equipment_definition->equipment.powerup_type)
			{
			case _equipment_powerup_active_camouflage:
				player_powerup_type = _player_powerup_active_camouflage;
				break;
			case _equipment_powerup_full_spectrum_vision:
				player_powerup_type = _player_powerup_full_spectrum_vision;
				break;
			default:
				match_unreachable(THIS_FILE, 6248);
			}

			picked_up = player_handle_powerup(player_index, player_powerup_type, powerup_duration);

			if (picked_up && _player_powerup_active_camouflage == player_powerup_type)
			{
				player_active_camo_screen_effect(player_index);
			}
		}

		if (picked_up)
		{
			long definition_index = equipment_get(equipment_index)->definition_index;

#ifndef TAG_BUILD
			hud_picked_up_powerup(player->user_index, definition_index);
#endif
			simulation_action_pickup_powerup(player->unit_index, definition_index);

			if (player->user_index != NONE)
			{
				equipment_handle_pickup(equipment_index);
			}

			object_delete(equipment_index);
		}
	}
}

void player_interaction_clear(s_player_interaction *interaction)
{
	match_assert(THIS_FILE, 1968, interaction);

	memset(interaction, 0, sizeof(*interaction));
	interaction->object_index = NONE;
}

void player_action_context_clear(s_player_action_context *action_context)
{
	match_assert(THIS_FILE, 1995, action_context);

	memset(action_context, 0, sizeof(*action_context));
	player_interaction_clear(&action_context->interaction);
	action_context->melee_target_unit_index = NONE;
}

void player_action_clear(player_action *action)
{
	s_aim_assist_targeting_result *aim_assist = &action->aim_assist_data;

	match_assert(THIS_FILE, 2020, action);

	memset(action, 0, sizeof(*action));
	action->desired_weapon_set.set_identifier = NONE;
	action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] = NONE;
	action->desired_weapon_set.weapon_indices[_unit_weapon_set_secondary] = NONE;
	action->desired_grenade_index = NONE;
	action->desired_zoom_level = NONE;
	aim_assist_targeting_clear(aim_assist);
	player_action_context_clear(&action->action_context);
}

void player_consider_vehicle_interaction(long player_index, long vehicle_index, s_player_action_context *result)
{
	player_datum *player = player_get(player_index);
	vehicle_datum *vehicle = vehicle_get(vehicle_index);

	if (!vehicle->object.damage_flags.test(_object_dead_bit))
	{
		if (!vehicle_is_flipped(vehicle_index))
		{
			if (!unit_is_overcharging_weapon(player->unit_index) && !TEST_BIT(player->flags, _player_vehicle_entrance_ban_bit))
			{
				long found_unit_index = NONE;
				short found_seat_index = NONE;
				short nearby_seat_result = unit_find_nearby_seat(player->unit_index, vehicle_index, &found_unit_index, &found_seat_index);

				if (nearby_seat_result != _unit_nearby_seat_result_none)
				{
					s_player_interaction interaction;

					match_assert(THIS_FILE, 5504, found_unit_index!=NONE);
					match_assert(THIS_FILE, 5505, found_seat_index!=NONE);

					memset(&interaction, 0, sizeof(interaction));

					switch (nearby_seat_result)
					{
					case _unit_nearby_seat_result_empty:
						interaction.type = _player_interaction_enter_vehicle;
						break;
					case _unit_nearby_seat_result_occupied_by_friend:
						interaction.type = _player_interaction_evict_from_vehicle;
						break;
					case _unit_nearby_seat_result_boarding:
						interaction.type = _player_interaction_board_vehicle;
						break;
					}

					interaction.object_index = found_unit_index;
					interaction.seat_index = found_seat_index;
					player_evaluate_interaction(player_index, &interaction, &result->interaction);
				}
			}
		}
		else if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);
			real maximum_distance = 0.2f;

			if (!vehicle->vehicle.flags.test(_vehicle_upending_bit)
				&& vehicle->unit.motion_control_unit_index == NONE
				&& distance_squared3d(&unit->object.bounding_sphere_center, &vehicle->object.bounding_sphere_center) < SQR(vehicle->object.bounding_sphere_radius + unit->object.bounding_sphere_radius + maximum_distance))
			{
				s_player_interaction interaction;

				memset(&interaction, 0, sizeof(interaction));
				interaction.type = _player_interaction_flip_vehicle;
				interaction.object_index = vehicle_index;
				player_evaluate_interaction(player_index, &interaction, &result->interaction);
			}
		}
	}
}

void player_consider_biped_interaction(long player_index, long biped_index, s_player_action_context *result)
{
	player_datum const *player = player_get(player_index);
	biped_datum const *biped = biped_get(biped_index);

	if (TEST_BIT(_object_mask_biped, object_get_type(player->unit_index)) && !biped->object.damage_flags.test(_object_dead_bit))
	{
		if (game_team_is_enemy(player->configuration.team_index, biped->unit.team_index))
		{
			result->melee_target_unit_index = biped_calculate_better_melee_target(player->unit_index, biped_index, result->melee_target_unit_index);

			if (!unit_is_overcharging_weapon(player->unit_index) && !TEST_BIT(player->flags, _player_vehicle_entrance_ban_bit) &&
				biped_definition_get(biped->definition_index)->unit.seats.count > 0)
			{
				long found_unit_index = NONE;
				short found_seat_index = NONE;
				short nearby_seat_result = unit_find_nearby_seat(player->unit_index, biped_index, &found_unit_index, &found_seat_index);

				if (nearby_seat_result != _unit_nearby_seat_result_none)
				{
					s_player_interaction interaction;

					match_assert(THIS_FILE, 5588, found_unit_index!=NONE);
					match_assert(THIS_FILE, 5589, found_seat_index!=NONE);

					memset(&interaction, 0, sizeof(interaction));

					switch (nearby_seat_result)
					{
					case _unit_nearby_seat_result_empty:
						interaction.type = _player_interaction_enter_vehicle;
						break;
					case _unit_nearby_seat_result_occupied_by_friend:
						interaction.type = _player_interaction_evict_from_vehicle;
						break;
					case _unit_nearby_seat_result_boarding:
						interaction.type = _player_interaction_board_vehicle;
						break;
					default:
						return;
					}

					interaction.object_index = found_unit_index;
					interaction.seat_index = found_seat_index;
					player_evaluate_interaction(player_index, &interaction, &result->interaction);
				}
			}
		}
		else if (biped_can_trade_weapon_with_player(player_index, biped_index))
		{
			s_player_interaction interaction;

			memset(&interaction, 0, sizeof(interaction));
			interaction.type = _player_interaction_trade_weapon;
			interaction.object_index = biped_index;
			player_evaluate_interaction(player_index, &interaction, &result->interaction);
		}
	}
}

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
void *shell_get_game_engine(void);

class c_player_profile_scope
{
public:
	explicit c_player_profile_scope(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_player_profile_scope()
	{
		profile_exit();
	}
};

struct s_player_game_engine
{
	struct s_vtable
	{
		void *unknown[0x340 / sizeof(void *)];
		void (*set_boolean)(s_player_game_engine *, char const *, bool, bool, long);
	} *vtable;
};

static void player_consider_control_interaction(long player_index, long control_index, s_player_action_context *result)
{
	player_datum const *player = player_get(player_index);
	unit_datum const *unit = unit_get(player->unit_index);
	control_datum const *control = control_get(control_index);
	real_point3d camera;

	unit_get_camera_position(player->unit_index, &camera);

	if (fast_vector_intersects_sphere(&camera, &unit->unit.aiming_vector, &control->object.bounding_sphere_center, (control->object.bounding_sphere_radius))
		&& device_frontfacing(control_index, &camera, &unit->unit.aiming_vector)
		&& device_can_change_position(control_index))
	{
		s_player_interaction interaction;

		memset(&interaction, 0, sizeof(interaction));
		interaction.type = _player_interaction_touch_device;
		interaction.object_index = control_index;
		player_evaluate_interaction(player_index, &interaction, &result->interaction);
	}
}

static void player_consider_weapon_interaction(long player_index, long weapon_index, s_player_action_context *result)
{
	player_datum const *player = player_get(player_index);
	unit_datum const *unit = unit_get(player->unit_index);
	weapon_datum const *weapon = weapon_get(weapon_index);
	bool multiplayer_weapon = weapon_get_multiplayer_type(weapon_index) != _weapon_multiplayer_type_none;
	real search_distance = unit->object.bounding_sphere_radius + k_examine_nearby_object_bonus + (multiplayer_weapon ? k_examine_nearby_object_multiplayer_bonus : 0.0f);

	if (!weapon->item.flags.test(_item_in_unit_inventory_bit)
		&& weapon->item.ignore_object_index != player->unit_index
		&& distance_squared3d(&unit->object.bounding_sphere_center, &weapon->object.bounding_sphere_center) < search_distance * search_distance)
	{
		unit_weapon_pickup_result pickup_result;

		if (unit_can_pickup_weapon(player->unit_index, weapon_index, &pickup_result))
		{
			s_player_interaction interaction;
			long pick_up_flags = 0;
			s_player_interaction original_interaction;

			if (pickup_result.can_pick_up[_unit_weapon_set_primary])
			{
				SET_FLAG(pick_up_flags, _player_pick_up_weapon_primary_add_bit, true);
			}
			else if (pickup_result.can_swap_for_current[_unit_weapon_set_primary])
			{
				SET_FLAG(pick_up_flags, _player_pick_up_weapon_primary_swap_bit, true);
			}

			if (pickup_result.can_pick_up[_unit_weapon_set_secondary])
			{
				SET_FLAG(pick_up_flags, _player_pick_up_weapon_secondary_add_bit, true);
			}
			else if (pickup_result.can_swap_for_current[_unit_weapon_set_secondary])
			{
				SET_FLAG(pick_up_flags, _player_pick_up_weapon_secondary_swap_bit, true);
			}

			memset(&interaction, 0, sizeof(interaction));
			interaction.type = multiplayer_weapon ? _player_interaction_pick_up_multiplayer_weapon : _player_interaction_pick_up_weapon;
			interaction.object_index = weapon_index;
			interaction.pick_up_flags = (byte)pick_up_flags;
			original_interaction = result->interaction;

			if (player_evaluate_interaction(player_index, &interaction, &result->interaction) && game_is_multiplayer() && !unit_can_reach_item(player->unit_index, weapon_index))
			{
				result->interaction = original_interaction;
			}
		}
	}
}

void player_find_action_context(long player_index, s_player_action_context *out_action_context)
{
	c_player_profile_scope profile_scope_player_find_action_context(L"player_find_action_context");
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 5314, out_action_context);

	short previous_interaction_type = out_action_context->interaction.type;
	player_action_context_clear(out_action_context);

	if (player->unit_index != NONE)
	{
		unit_datum *unit = unit_get(player->unit_index);

		if (unit->object.parent_object_index == NONE)
		{
			unsigned long const exclude_type_mask = _object_mask_garbage | _object_mask_projectile | _object_mask_sound_scenery | _object_mask_creature;
			real const maximum_vehicle_radius = 3.0f;
			real const normal_search_radius = unit->object.bounding_sphere_radius + k_examine_nearby_object_bonus + k_examine_nearby_object_multiplayer_bonus;
			real const vehicle_search_radius = normal_search_radius + maximum_vehicle_radius;
			unsigned long object_type_masks[2] = { _object_mask_weapon, ~(unsigned long)_object_mask_weapon };
			real search_radii[2] = { normal_search_radius, vehicle_search_radius };

			/* the weapons first, then everything else */
			for (long pass_index = 0; pass_index < NUMBEROF(object_type_masks); pass_index++)
			{
				unsigned long object_type_mask = object_type_masks[pass_index];
				real search_radius = search_radii[pass_index];
				long object_indices[64];
				long object_count = objects_in_sphere(
					0,
					object_type_mask & ~exclude_type_mask,
					&unit->object.location,
					&unit->object.bounding_sphere_center,
					search_radius,
					object_indices,
					NUMBEROF(object_indices));

				for (long index = 0; index < object_count; index++)
				{
					object_datum *object = object_get(object_indices[index]);
					e_object_type object_type = object->object.object_identifier.get_type();

					if (TEST_BIT(exclude_type_mask, object_type))
					{
						continue;
					}
					else if (TEST_BIT(_object_mask_weapon | _object_mask_machine | _object_mask_control, object_type)
						&& !point_in_sphere(&unit->object.bounding_sphere_center, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius + normal_search_radius))
					{
						continue;
					}

					switch (object_type)
					{
					case _object_type_weapon:
						player_consider_weapon_interaction(player_index, object_indices[index], out_action_context);
						break;

					case _object_type_control:
						player_consider_control_interaction(player_index, object_indices[index], out_action_context);
						break;

					case _object_type_vehicle:
						player_consider_vehicle_interaction(player_index, object_indices[index], out_action_context);
						break;

					case _object_type_biped:
						player_consider_biped_interaction(player_index, object_indices[index], out_action_context);
						break;

					default:
					{
						long child_object_index = object->object.first_child_object_index;

						while (child_object_index != NONE && object_count < NUMBEROF(object_indices))
						{
							object_datum *child_object = object_get(child_object_index);

							object_indices[object_count] = child_object_index;
							object_count++;
							child_object_index = child_object->object.next_object_index;
						}

						break;
					}
					}
				}
			}
		}
	}

	if (previous_interaction_type != out_action_context->interaction.type)
	{
		s_player_game_engine *engine = static_cast<s_player_game_engine *>(shell_get_game_engine());
		if (engine)
		{
			engine->vtable->set_boolean(engine, "/enableSingleInteract", out_action_context->interaction.type != _player_interaction_none, true, 0);
		}
	}
}

bool player_try_to_swap_weapons(long player_index, unsigned long action_flags, bool primary_weapon, s_player_interaction const *interaction)
{
	player_datum const *player = player_get(player_index);
	bool handled = false;

	match_assert(THIS_FILE, 5766, player_interaction_valid(interaction));

	if ((interaction->type == _player_interaction_pick_up_weapon || interaction->type == _player_interaction_pick_up_multiplayer_weapon)
		&& player_interaction_exists(player_index, _object_mask_weapon, interaction))
	{
		long weapon_index = interaction->object_index;
		weapon_datum const *weapon = weapon_get(weapon_index);

		if (weapon->item.inventory_unit_index == NONE)
		{
			unit_weapon_pickup_result pickup_result;

			if (unit_can_pickup_weapon(player->unit_index, weapon_index, &pickup_result))
			{
				long add_weapon_mode = NONE;

				if (primary_weapon)
				{
					if (pickup_result.can_pick_up[_unit_weapon_set_primary])
					{
						add_weapon_mode = _unit_add_weapon_as_primary_weapon;
					}
					else if (pickup_result.can_swap_for_current[_unit_weapon_set_primary])
					{
						add_weapon_mode = _unit_add_weapon_swap_for_primary_weapon;
					}
				}
				else
				{
					if (pickup_result.can_pick_up[_unit_weapon_set_secondary])
					{
						add_weapon_mode = _unit_add_weapon_as_secondary_weapon;
					}
					else if (pickup_result.can_swap_for_current[_unit_weapon_set_secondary])
					{
						add_weapon_mode = _unit_add_weapon_swap_for_secondary_weapon;
					}
				}

				if (add_weapon_mode != NONE)
				{
					bool secondary_weapon = !primary_weapon;
					bool primary_requested = TEST_BIT(action_flags, _player_action_pick_up_primary_weapon_bit) && primary_weapon && interaction->type == _player_interaction_pick_up_weapon;
					bool primary_multiplayer_requested = TEST_BIT(action_flags, _player_action_pick_up_primary_multiplayer_weapon_bit) && primary_weapon && interaction->type == _player_interaction_pick_up_multiplayer_weapon;
					bool secondary_requested = TEST_BIT(action_flags, _player_action_pick_up_secondary_weapon_bit) && secondary_weapon && interaction->type == _player_interaction_pick_up_weapon;
					bool secondary_multiplayer_requested = TEST_BIT(action_flags, _player_action_pick_up_secondary_multiplayer_weapon_bit) && secondary_weapon && interaction->type == _player_interaction_pick_up_multiplayer_weapon;

					if (game_is_predicted())
					{
#ifndef TAG_BUILD
						if (primary_requested || primary_multiplayer_requested || secondary_requested || secondary_multiplayer_requested)
						{
							simulation_request_pickup_weapon(player->unit_index, weapon_index, (short)add_weapon_mode);
						}
#endif
						handled = true;
					}
					else
					{
						unit_action_request request;

						memset(&request, 0, sizeof(request));
						request.type = _unit_action_weapon_pickup;
						request.weapon_pickup.weapon_index = weapon_index;
						request.weapon_pickup.add_weapon_mode = (short)add_weapon_mode;

						if (primary_requested || primary_multiplayer_requested || secondary_requested || secondary_multiplayer_requested)
						{
#ifndef TAG_BUILD
							s_achievement_event_weapon_picked_up event(weapon_index);

							achievement_manager::get()->handle_event(&event, player_index);

#endif
							if (unit_action_submit(player->unit_index, &request))
							{
								handled = true;
							}
							else
							{
								error(_error_silent, "### ERROR player_handle_swap_weapons 0x%08X couldn't add weapon %s to inventory", player_index, tag_name_strip_path(tag_get_name(weapon->definition_index)));
							}
						}
						else
						{
							handled = true;
						}
					}
				}
			}
		}
	}

	return handled;
}
