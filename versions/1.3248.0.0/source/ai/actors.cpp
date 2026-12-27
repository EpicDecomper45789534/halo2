#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_structures.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_orders.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#ifdef TAG_BUILD
#include "ai/ai_scenario_definitions.h"
#endif
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/gravemind.h"
#include "ai/joint_behavior.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/hashtable.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_owner.h"
#include "objects/object_early_movers.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/simulation.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actors.cpp"

enum
{
	k_actor_firing_position_hash_buckets = 1024,
	k_actor_firing_position_hash_maximum_elements = 256,
	k_maximum_character_variants = 64
};

/* ---------- prototypes */

long actor_new(long character_definition_index);
long swarm_actor_create(long swarm_index, long character_definition_index, long squad_index, bool initially_braindead);
long actor_create_internal(long unit_index, long swarm_index, long character_definition_index, long squad_index, bool initially_braindead);
static void actor_customize_unit(long character_definition_index, long unit_index, long primary_weapon_index, long secondary_weapon_index, short grenade_type);
static void actor_attach_unit(long actor_index, long unit_index);
static void actor_detach_from_unit(long actor_index);
static void actor_handle_deleted_actor(long actor_index, long deleted_actor_index);
bool actor_is_leaping(long actor_index);
long actor_target_unit_index(long actor_index);
void actor_flush_structure_indices(long actor_index);
static void actor_freeze(long actor_index);
static void actor_freeze_unit(long actor_index, long unit_index);
static void actor_randomly_control_unit(long actor_index, long unit_index);
static void actor_preupdate(long actor_index);
static void actor_update(long actor_index);
#ifdef DEBUG
static void actor_debug_preupdate(long actor_index);
#endif
static bool actor_general_update(long actor_index);
static void actor_memory_update(long actor_index);
static void actor_get_timeslices(long actor_index);
static void actor_clear_output(long actor_index);
static void actor_input_update(long actor_index);
static void actor_clear_orders(long actor_index);
static void actor_unit_control(long actor_index);
bool actor_is_active(actor_datum *actor);

/* ---------- globals */

long global_updating_actor_index = NONE;
short g_combat_status_values[NUMBER_OF_ACTOR_COMBAT_STATUS_LEVELS] =
{
	_actor_combat_status_asleep,
	_actor_combat_status_idle,
	_actor_combat_status_alert,
	_actor_combat_status_active,
	_actor_combat_status_uninspected,
	_actor_combat_status_definite,
	_actor_combat_status_certain,
	_actor_combat_status_visible,
	_actor_combat_status_clear_los,
	_actor_combat_status_dangerous
};
short g_movement_mode_numbers[k_actor_movement_mode_count] =
{
	_actor_movement_mode_patrol,
	_actor_movement_mode_asleep,
	_actor_movement_mode_combat,
	_actor_movement_mode_flee,
	_actor_movement_mode_flaming,
	_actor_movement_mode_stunned,
	_actor_movement_mode_berserk
};
long g_movement_mode_names[k_actor_movement_mode_count] =
{
	_string_id_patrol,
	_string_id_asleep,
	_string_id_combat,
	_string_id_flee,
	_string_id_flaming,
	_string_id_stunned,
	_string_id_berserk
};

static profile_section g_profile_actor_delete = { "actor_delete", NONE, true };
static profile_section g_profile_actor_died = { "actor_died", NONE, true };
static profile_section g_profile_ai_general_output = { "ai_general_output", NONE, true };
static profile_section g_profile_ai_general_behavior = { "ai_general_behavior", NONE, true };
static profile_section g_profile_ai_general_processing = { "ai_general_processing", NONE, true };
static profile_section g_profile_ai_general_input = { "ai_general_input", NONE, true };
static profile_section g_profile_ai_general_actor_update = { "ai_general_actor_update", NONE, true };

s_data_array *actor_data;
c_hash_table<long, long> g_actor_firing_position_hash;

/* ---------- code */

long actor_new(
	long character_definition_index)
{
	long actor_index = NONE;
	if (character_definition_index != NONE)
	{
		actor_index = datum_new(actor_data);
		if (actor_index != NONE)
		{
			actor_datum *actor = actor_get(actor_index);
			character_general_properties *general_properties = character_definition_general_properties_get(character_definition_index);
			actor->meta.character_definition_index = character_definition_index;
			actor->meta.swarm = TEST_BIT(general_properties->flags, _character_general_swarm_bit);
			actor->meta.type = general_properties->type;
			actor->meta.unit_index = NONE;
			actor->meta.swarm_index = NONE;
			actor->meta.squadless = false;
			actor->meta.squad_index = NONE;
			actor->meta.prevehicle_squad_index = NONE;
			actor->meta.target_squad_index = NONE;
			actor->meta.squad_adoption_timeout = NONE;
			actor->meta.squad_limbo = false;
			actor->meta.frozen = true;
			actor->meta.active = false;
			actor->meta.disposable = false;
			actor->meta.last_active_time = NONE;
			actor->meta.last_in_pvs_time = NONE;
			actor->meta.spawn_time = game_time_get();
			actor->meta.pathfinding_service_timer = 0;
			actor->meta.perception_service_timer = 0;
			actor->meta.first_prop_ref_index = NONE;
			for (short c = 0; c < MAXIMUM_TRACKED_PROPS_PER_ACTOR; c++)
			{
				actor->meta.tracks[c] = NONE;
			}
			actor->meta.clump_index = NONE;
			actor->meta.structure_bsp_index = global_structure_bsp_index_get();
			actor->situation.highest_prop_class_prop_index = NONE;
			actor->firing_positions.current_position_index = FP_REF_NONE;
			actor->firing_positions.search_areas_available = false;
			actor->firing_positions.dynamic_firing_set_index = NONE;
			actor->firing_positions.dynamic_firing_set_support_object_index = NONE;
			actor->firing_positions.dynamic_firing_set_support_object_inaccessible_ticks = NONE;
			actor_clear_discarded_firing_positions(actor_index, false);
			actor->state.mode = _actor_mode_alert;
			actor->state.combat_status = _actor_combat_status_idle;
			actor->state.combat_status_timer = 0;
			actor->state.searching = false;
			actor->state.group_searching = false;
			actor->state.flying = TEST_BIT(general_properties->flags, _character_general_flying_bit);
			actor->state.arrived = false;
			actor->state.blind = false;
			actor->state.disallow_retreating = false;
			actor->state.carrying_turret = false;
			actor->state.suppress_combat = false;
			actor->state.berserk = false;
			actor->state.played_berserk_animation = false;
			actor->state.disallow_vehicle_use = false;
			csmemset(actor->state.behavior_states, 0, sizeof(actor->state.behavior_states));
			for (short c = 0; c < MAX_BEHAVIOR_LAYERS; c++)
			{
				actor->state.behavior_states[c].behavior_index = NONE;
				actor->state.behavior_states[c].activation_time = NONE;
			}
			actor->state.leaf_layer = NONE;
			if (!actor->meta.swarm)
			{
				behavior_change(actor_index, 0, _root_behavior, NULL);
			}
			else
			{
				behavior_change(actor_index, 0, _swarm_root_behavior, NULL);
			}
			for (short c = 0; c < NUMBER_OF_BEHAVIOR_CHECK_TIMERS; c++)
			{
				actor->state.behavior_check_timer[c] = NONE;
			}
			for (short c = 0; c < MAXIMUM_BEHAVIOR_STIMULI; c++)
			{
				behavior_stimulus *stimulus = &actor->state.stimuli[c];
				stimulus->behavior_index = NONE;
			}
			for (short invitation_index = 0; invitation_index < MAXIMUM_ACTOR_INVITATIONS; invitation_index++)
			{
				actor->state.invitation[invitation_index].invited_to_join = NONE;
			}
			actor->commands.first_command_script_index = NONE;
			actor->commands.active_list = NONE;
			actor->input.pathfinding_sector_index = NONE;
			actor->input.root_vehicle_index = NONE;
			actor->input.gunning_unit_index = NONE;
			actor->input.player_weighting_valid = false;
			actor->input.driver = false;
			actor->input.gunner = false;
			actor->input.passenger = false;
			actor->input.vehicle_driver_type = 0;
			csmemset(&actor->emotions, 0, sizeof(actor->emotions));
			actor->emotions.last_vehicle_charge_time = NONE;
			actor->emotions.ignorant_of_broken_surfaces = false;
			actor_path_clear(actor_index);
			actor->control.moving = false;
			actor->control.moving_forced_by_aiming = false;
			actor->control.perch_attach_time = NONE;
			actor->control.weapon_flags = 0;
			actor->control.fire_state = _actor_fire_state_holding;
			actor->control.fire_state_timer = 0;
			actor->control.moved_since_last_burst = true;
			actor->control.last_burst_start_time = NONE;
			actor->control.burst_distance = 0.0f;
			actor->control.blocked_projectiles_count = 0;
			actor->control.burst_disable_timer = 0;
			actor->control.trigger_delay_timer = 0;
			actor->control.blocked_timer = 0;
			actor->control.current_fire_target_timer = 0;
			actor->control.current_fire_target_prop_index = NONE;
			actor->control.grenade_request_ticks = 0;
			actor->control.grenade_last_throw_time = NONE;
			actor->control.grenade_current_prop_index = NONE;
			actor->control.grenade_aim_at_prop = false;
			actor->control.burst_aim_by_vector_velocity = 0.0f;
			actor->control.accuracy = 1.0f;
			actor->control.weapon_lowered = false;
			actor->control.glance_timer = 0;
			actor->control.posing = false;
			actor->control.pose_timer = NONE;
			actor->control.desired_aiming_vector = *global_forward3d;
			actor->control.desired_facing_vector = *global_forward3d;
			actor->control.desired_looking_vector = *global_forward3d;
			actor->control.aiming_succeeded = true;
			actor->control.zig_zag_ticks = 0;
			actor->control.persistent_movement_override_valid = false;
			actor->control.freeze_ticks = 0;
			actor->control.pending_impulse = 0;
			actor->control.pending_impulse_turn = false;
			csmemset(&actor->control.turn, 0, sizeof(actor->control.turn));
			actor->control.stuck = false;
			actor->control.stuck_ticks = 0;
			actor->control.stuck_point = *global_origin3d;
			actor->control.last_hop_time = NONE;
			actor->control.isolation_count = 0;
			actor->control.exact_movement = false;
			actor->control.overcomes_oversteer = false;
			actor->target.target_prop_index = NONE;
			actor->target.target_marker = _string_id_empty_string;
			actor->target.target_region_chosen_this_tick = false;
			actor->target.since_any_target_visible_timer = NONE;
			actor->target.retreat_target_prop_index = NONE;
			actor->target.target_occluding_object_index = NONE;
			actor->target.loose_target_selection = false;
			actor->memory.recent_vehicle_index = NONE;
			actor->memory.recent_seat_index = NONE;
			actor->memory.recent_vehicle_exit_ticks = NONE;
			actor->memory.recent_vehicle_flipped = false;
			actor->memory.disallow_vehicle_exit_ticks = (short)game_seconds_integer_to_ticks(10);
			actor->memory.recent_vehicle_disallow_ticks = NONE;
			actor->memory.vehicle_turtling_time = 0;
			actor->memory.recent_dead_peer_time = NONE;
			actor->memory.ignored_obstacle_object_index = NONE;
			actor->memory.ignored_obstacle_ticks = 0;
			actor->memory.ticks_since_enemy_engaged = 0;
			actor->memory.last_damage_vocalization_time = NONE;
			actor->memory.player_looking_at_me = false;
			actor->memory.player_looking_ticks = 0;
			actor->memory.player_looking_index = NONE;
			actor->memory.flurry_damage = 0.0f;
			actor->memory.player_index_interested = NONE;
			actor->memory.player_interested_ticks = 0;
			actor->memory.player_uninterested_ticks = 0;
#ifdef DEBUG
			{
				actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
				csmemset(actor_debug, 0, sizeof(actor_debug_info));
				actor_debug->last_path_refresh = NONE;
				actor_debug->aim_last_time = NONE;
				actor_debug->vehicle_avoidance_time = NONE;
				actor_debug->last_melee_time = NONE;
				actor_debug->grenade_eval_time = NONE;
				actor_debug->danger_avoidance_time = NONE;
				actor_debug->charge_last_time = NONE;
				actor_debug->vision_last_time = NONE;
				actor_debug->acknowledgement_player_current_state = NONE;
			}
#endif
			if (actor_uses_gravemind(actor_index))
			{
				gravemind_register_actor(actor_index);
			}
		}
	}
	return actor_index;
}

long actor_create(
	long unit_index,
	long character_definition_index,
	long squad_index,
	bool initially_braindead)
{
	return actor_create_internal(unit_index, NONE, character_definition_index, squad_index, initially_braindead);
}

long actor_create_internal(
	long unit_index,
	long swarm_index,
	long character_definition_index,
	long squad_index,
	bool initially_braindead)
{
	long actor_index = NONE;
	squad_datum *squad = NULL;
	if (squad_index != NONE)
	{
		squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), squad_datum);
	}
	if ((unit_index != NONE || swarm_index != NONE) && character_definition_index != NONE)
	{
		actor_index = actor_new(character_definition_index);
		if (actor_index != NONE)
		{
			actor_datum *actor = actor_get(actor_index);
			unit_datum *unit = NULL;
			squad_definition *sdef = NULL;
			if (unit_index != NONE)
			{
				actor_attach_unit(actor_index, unit_index);
			}
			else if (swarm_index != NONE)
			{
				actor_attach_swarm(actor_index, swarm_index);
			}
			if (squad_index == NONE)
			{
				squadless_attach_actor(actor_index);
			}
			else
			{
				if (DATUM_INDEX_TO_IDENTIFIER(squad_index) == 0)
				{
					squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index) | (squad->identifier << 16);
				}
				squad_attach_actor(actor_index, (short)squad_index, false);
			}
			unit = unit_index != NONE ? unit_get(unit_index) : NULL;
			if (squad_index != NONE)
			{
				sdef = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			}
			if (sdef && sdef->team_index != _campaign_team_default)
			{
				actor_set_team(actor_index, sdef->team_index);
			}
			else if (unit && unit->unit.team_index != _game_team_none && unit->unit.team_index != _campaign_team_default)
			{
				actor_set_team(actor_index, unit->unit.team_index);
			}
			else
			{
				actor_set_team(actor_index, g_actor_type_default_team[actor->meta.type]);
			}
			if (squad && squad->team_index == _campaign_team_default && actor->meta.team_index != _campaign_team_default)
			{
				squad->team_index = (char)actor->meta.team_index;
			}
			if (initially_braindead)
			{
				actor->state.mode = _actor_mode_braindead;
			}
			else
			{
				actor->state.mode = _actor_mode_alert;
			}
			actor_input_update(actor_index);
			if (actor->input.position.body_location.cluster_index == NONE)
			{
				if (actor->meta.squad_index != NONE)
				{
					struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), struct squad_definition);
					error(_error_silent, "AI WARNING: Actor spawned outside the BSP in squad %s!", squad_definition->name);
				}
				else
				{
					error(_error_silent, "AI WARNING: Squadless actor spawned outside the BSP!");
				}
				if (actor->meta.swarm_index != NONE)
				{
					actor_detach_swarm(actor_index);
				}
				actor_delete(actor_index, false);
				actor_index = NONE;
			}
		}
	}
	return actor_index;
}

static void actor_attach_unit(
	long actor_index,
	long unit_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 1121, !actor->meta.swarm);
	if (unit->unit.actor_index == actor_index)
	{
		return;
	}
	if (unit->unit.actor_index != NONE)
	{
		actor_delete(unit->unit.actor_index, false);
	}
	if (actor->meta.unit_index != NONE)
	{
		actor_detach_from_unit(actor_index);
	}
	match_assert(THIS_FILE, 1140, actor->meta.unit_index == NONE);
	match_assert(THIS_FILE, 1141, unit->unit.actor_index == NONE);
	actor->meta.unit_index = unit_index;
	unit->unit.actor_index = actor_index;
	unit_set_actively_controlled(unit_index, true);
}

void actor_set_team(
	long actor_index,
	short team_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->meta.team_index = team_index;
	if (actor->meta.swarm)
	{
		swarm_set_team(actor->meta.swarm_index, team_index);
	}
	else if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		unit->unit.team_index = team_index;
	}
}

bool actor_set_active(
	long actor_index,
	bool active)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = true;
	if (actor->meta.active != active)
	{
		if (active)
		{
			if (actor_runtime_within_structure_bsp(actor_index))
			{
				if (actor->meta.clump_index != NONE)
				{
					clump_datum *clump = clump_get(actor->meta.clump_index);
					if (!clump->active)
					{
						clump_activate(actor->meta.clump_index);
					}
				}
			}
			else
			{
				success = false;
			}
		}
		if (success)
		{
			if (active)
			{
				actor->meta.active = true;
				ai_globals->active_ai_count++;
			}
			else
			{
				actor->meta.active = false;
				actor->meta.last_active_time = game_time_get();
				ai_globals->active_ai_count--;
			}
		}
	}
	return success;
}

static void actor_detach_from_unit(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		long unit_index = actor->meta.unit_index;
		match_assert(THIS_FILE, 1381, unit->unit.actor_index == actor_index);
		unit->unit.actor_index = NONE;
		actor->meta.unit_index = NONE;
		unit_set_actively_controlled(unit_index, false);
	}
}

bool actor_runtime_within_structure_bsp(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	if (actor->meta.unit_index != NONE)
	{
		long object_index = object_get_ultimate_parent(actor->meta.unit_index);
		object_datum *object = object_get(object_index);
		if (!object->object.flags.test(_object_outside_of_map_bit) && !object->object.flags.test(_object_in_limbo_bit))
		{
			success = true;
		}
	}
	else if (actor->meta.swarm_index != NONE)
	{
		swarm_creature_iterator iterator;
		swarm_creature_iterator_new(actor->meta.swarm_index, &iterator);
		creature_datum *creature;
		while ((creature = swarm_creature_iterator_next(&iterator)) != NULL)
		{
			long object_index = object_get_ultimate_parent(iterator.creature_index);
			object_datum *object = object_get(object_index);
			if (!object->object.flags.test(_object_outside_of_map_bit) && !object->object.flags.test(_object_in_limbo_bit))
			{
				success = true;
				break;
			}
		}
	}
	return success;
}

void actor_delete(
	long actor_index,
	bool died)
{
	profile_enter(g_profile_actor_delete);
	actor_datum *actor = actor_get(actor_index);
	match_assert(THIS_FILE, 1685, actor_index != global_updating_actor_index);
#ifdef DEBUG
	if (ai_debug.selected_actor_index == actor_index)
	{
		ai_debug.selected_actor_index = NONE;
	}
	if (ai_debug.aiming_validity_actor_index == actor_index)
	{
		ai_debug.aiming_validity_actor_index = NONE;
	}
#endif
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->deactivate)
		{
			behavior->deactivate(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL);
		}
	}
	actor->state.leaf_layer = NONE;
	cs_remove_all(actor_index);
	for (short invitation_index = 0; invitation_index < MAXIMUM_ACTOR_INVITATIONS; invitation_index++)
	{
		if (actor->state.invitation[invitation_index].invited_to_join != NONE)
		{
			joint_decline(actor_index, invitation_index);
		}
	}
	if (actor->meta.squadless)
	{
		squadless_detach_actor(actor_index);
	}
	else
	{
		squad_detach_actor(actor_index, died);
	}
	if (actor->meta.clump_index != NONE)
	{
		clump_remove_actor(actor->meta.clump_index, actor_index);
	}
	{
		actor_prop_ref_iterator iterator;
		prop_ref_datum const *pref;

		actor_prop_ref_iterator_new(&iterator, actor_index);
		while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
		{
			actor_flush_prop(actor_index, iterator.index);
			prop_ref_delete(NONE, NONE, iterator.index);
		}
	}
	actor->meta.first_prop_ref_index = NONE;
	{
		c_data_iterator<prop_datum> prop_iterator;

		prop_iterator.begin(prop_data);
		while (prop_iterator.next())
		{
			prop_datum *prop = prop_iterator.get_datum();
			if (prop->actor_index == actor_index)
			{
				prop->actor_index = NONE;
			}
		}
	}
	{
		actor_iterator iterator;
		actor_datum const *other;

		actor_iterator_new(&iterator, false);
		while ((other = actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other)
			{
				actor_handle_deleted_actor(iterator.index, actor_index);
			}
		}
	}
	actor_set_current_firing_position(actor_index, FP_REF_NONE);
	if (actor->firing_positions.dynamic_firing_set_index != NONE)
	{
		dynamic_firing_set_discard(actor_index);
	}
	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_index != NONE)
		{
			actor_detach_swarm(actor_index);
		}
	}
	else
	{
		if (actor->meta.unit_index != NONE)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			if (unit->object.object_identifier.get_type() == _object_type_biped)
			{
				biped_datum *biped = (biped_datum *)unit;
				biped->biped.character_definition_index = actor->meta.character_definition_index;
			}
		}
		actor_detach_from_unit(actor_index);
	}
	if (actor_uses_gravemind(actor_index))
	{
		gravemind_handle_death(actor_index, died);
	}
	actor_set_active(actor_index, false);
	ai_debug_actor_deleted(actor_index);
	datum_delete(actor_data, actor_index);
	profile_exit(g_profile_actor_delete);
}

static void actor_handle_deleted_actor(
	long actor_index,
	long deleted_actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->stimuli.cover_friend_actor_index == deleted_actor_index)
	{
		actor->stimuli.cover_friend_actor_index = NONE;
	}
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->flush_actor)
		{
			behavior->flush_actor(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL, deleted_actor_index);
		}
	}
}

bool actor_is_fighting(
	long actor_index)
{
	return actor_executing(actor_index, _engage_behavior);
}

bool actor_uses_gravemind(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
	if (general_properties)
	{
		result = TEST_BIT(general_properties->flags, _character_general_gravemind_bit);
	}
	return result;
}

void actor_flush_prop(
	long actor_index,
	long prop_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index == prop_index)
	{
		actor->target.target_prop_index = NONE;
	}
	if (actor->situation.highest_prop_class_prop_index == prop_index)
	{
		actor->situation.highest_prop_class_prop_index = NONE;
	}
	if (actor->target.retreat_target_prop_index == prop_index)
	{
		actor->target.retreat_target_prop_index = NONE;
	}
	if (actor->danger_zone.pref_index == prop_index)
	{
		actor->danger_zone.pref_index = NONE;
		actor->danger_zone.danger_type = _actor_danger_zone_none;
	}
	if (actor->control.current_fire_target_type == _actor_fire_target_prop && actor->control.current_fire_target_prop_index == prop_index)
	{
		actor->control.current_fire_target_prop_index = NONE;
		actor->control.current_fire_target_type = _actor_fire_target_none;
	}
	if (actor->control.grenade_current_prop_index == prop_index)
	{
		actor->control.grenade_current_prop_index = NONE;
	}
	if (actor->stimuli.surprise_prop_index == prop_index)
	{
		actor->stimuli.surprise_prop_index = NONE;
	}
	if (actor->control.path.destination_orders.destination_type == _destination_prop && actor->control.path.destination_orders.prop.prop_index == prop_index)
	{
		actor->control.path.destination_orders.destination_type = _destination_none;
		actor->control.path.destination_orders.ignore_target_object_index = NONE;
	}
	if (actor->control.glance_direction.type == _direction_specification_prop && actor->control.glance_direction.prop_index == prop_index)
	{
		actor->control.glance_direction.prop_index = NONE;
	}
	if (actor->control.idle_major_direction.type == _direction_specification_prop && actor->control.idle_major_direction.prop_index == prop_index)
	{
		actor->control.idle_major_direction.prop_index = NONE;
	}
	if (actor->control.idle_minor_direction.type == _direction_specification_prop && actor->control.idle_minor_direction.prop_index == prop_index)
	{
		actor->control.idle_minor_direction.prop_index = NONE;
	}
	if (actor->meta.swarm && actor->meta.swarm_index != NONE)
	{
		swarm_flush_prop(actor->meta.swarm_index, prop_index);
	}
	for (short layer_index = 0; layer_index <= actor->state.leaf_layer; layer_index++)
	{
		Behavior *behavior = (Behavior *)global_behavior_list[actor->state.behavior_states[layer_index].behavior_index];
		if (behavior->flush_prop)
		{
			behavior->flush_prop(actor_index, layer_index < MAX_BEHAVIOR_LAYERS ? &actor->state.behavior_states[layer_index] : NULL, prop_index);
		}
	}
}

void actor_erase(
	long actor_index,
	bool immediate)
{
	actor_datum *actor = actor_get(actor_index);
	long unit_index = actor->meta.unit_index;
	long swarm_index = actor->meta.swarm_index;
	actor_died(actor_index);
	if (unit_index != NONE)
	{
		if (immediate)
		{
			object_delete_immediately(unit_index);
		}
		else
		{
			object_delete(unit_index);
		}
	}
	else if (swarm_index != NONE)
	{
		swarm_delete(swarm_index);
	}
}

void actor_kill(
	long actor_index,
	bool silent,
	bool delayed)
{
	actor_datum *actor = actor_get(actor_index);
	long squad_index = actor->meta.squad_index;
	if (actor->meta.swarm)
	{
		if (actor->meta.swarm_index != NONE)
		{
			swarm_kill(actor->meta.swarm_index, silent);
		}
	}
	else
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (silent)
		{
			unit->object.damage_flags.set(_object_die_act_of_god_silent_bit, true);
		}
		else
		{
			unit->object.damage_flags.set(_object_die_act_of_god_bit, true);
		}
		object_wake(actor->meta.unit_index);
	}
	if (!delayed)
	{
		actor_delete(actor_index, true);
		if (squad_index != NONE)
		{
			squad_update_status(squad_index);
		}
	}
}

void actor_died(
	long actor_index)
{
	profile_enter(g_profile_actor_died);
	actor_datum *actor = actor_get(actor_index);
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	if (actor->state.mode == _actor_mode_combat && actor->state.combat_status >= _actor_combat_status_active && actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (unit_controllable(actor->meta.unit_index) && unit->unit.weapon_drop_delay_ticks > 0)
		{
			if (unit_get_current_primary_weapon(actor->meta.unit_index) != NONE ||
				unit_get_current_secondary_weapon(actor->meta.unit_index) != NONE)
			{
				real chance;
				if (weapon_properties)
				{
					chance = PIN(weapon_properties->death_wildfire_chance, 0.1f, 0.6f);
				}
				else
				{
					chance = 0.1f;
				}
				if (actor->state.berserk || (actor->control.current_fire_target_type > _actor_fire_target_none && actor->control.current_fire_target_distance < 3.0f))
				{
					real new_chance = MIN(4.0f * chance, 0.6f);
					chance = MAX(chance, new_chance);
				}
				if (_real_random(get_random_seed_address(), "ai-wildfire-chance", THIS_FILE, 2492) < chance)
				{
					real wildfire_time;
					if (!weapon_properties || weapon_properties->death_wildfire_time == 0.0f)
					{
						wildfire_time = _real_random_range(get_random_seed_address(), "ai-wildfire-time", THIS_FILE, 2500, 0.8f, 1.3f);
					}
					else
					{
						wildfire_time = PIN(weapon_properties->death_wildfire_time, 0.8f, 1.3f);
					}
					short drop_ticks = (short)game_seconds_to_ticks_round(wildfire_time);
					unit_persistent_control(actor->meta.unit_index, drop_ticks, FLAG(_unit_control_primary_weapon_primary_trigger_bit) | FLAG(_unit_control_secondary_weapon_primary_trigger_bit));
					unit->unit.weapon_drop_delay_ticks = (char)drop_ticks;
				}
			}
		}
	}
	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		short grenade_type = unit_get_current_grenade_type(actor->meta.unit_index);
		character_grenade_properties *grenade_properties = character_grenade_properties_get(actor->meta.character_definition_index, grenade_type);
		long weapon_indices[k_unit_weapon_set_count];
		weapon_indices[_unit_weapon_set_primary] = unit_get_current_primary_weapon(actor->meta.unit_index);
		weapon_indices[_unit_weapon_set_secondary] = unit_get_current_secondary_weapon(actor->meta.unit_index);
		if (!ice_cream_flavor_available(_ice_cream_flavor_catch))
		{
			if (!ai_globals->grenades_enabled || (grenade_properties && _real_random(get_random_seed_address(), "ai-drop-grenades", THIS_FILE, 2528) < grenade_properties->dont_drop_grenades_chance))
			{
				csmemset(unit->unit.grenade_counts, 0, sizeof(unit->unit.grenade_counts));
			}
		}
		if (weapon_properties)
		{
			for (long weapon_set_index = 0; weapon_set_index < k_unit_weapon_set_count; weapon_set_index++)
			{
				if (weapon_indices[weapon_set_index] != NONE)
				{
					if (weapon_properties->weapon_loaded_lower_bound > 0.0f || weapon_properties->weapon_loaded_upper_bound > 0.0f)
					{
						real weapon_amount = _real_random_range(get_random_seed_address(), "ai-drop-loaded-ammo", THIS_FILE, 2546, weapon_properties->weapon_loaded_lower_bound, weapon_properties->weapon_loaded_upper_bound);
						if (ice_cream_flavor_available(_ice_cream_flavor_famine))
						{
							weapon_amount /= 2.0f;
						}
						weapon_set_current_amount(weapon_indices[weapon_set_index], weapon_amount);
					}
					if (weapon_properties->weapon_ammo_lower_bound > 0 || weapon_properties->weapon_ammo_upper_bound > 0)
					{
						short ammo_counts[MAXIMUM_NUMBER_OF_MAGAZINES_PER_WEAPON];
						csmemset(ammo_counts, 0, sizeof(ammo_counts));
						ammo_counts[0] = _random_range(get_random_seed_address(), "ai-drop-ammo", THIS_FILE, 2559, weapon_properties->weapon_ammo_lower_bound, weapon_properties->weapon_ammo_upper_bound + 1);
						if (ice_cream_flavor_available(_ice_cream_flavor_famine))
						{
							ammo_counts[0] /= 2.0f;
						}
						weapon_set_total_rounds(weapon_indices[weapon_set_index], ammo_counts);
					}
				}
			}
		}
	}
	if (actor->meta.clump_index != NONE)
	{
		clump_notify_death(actor->meta.clump_index);
	}
	actor_delete(actor_index, true);
	profile_exit(g_profile_actor_died);
}

void actors_freeze(
	void)
{
	actor_iterator iterator;
	actor_iterator_new(&iterator, true);
	while (actor_iterator_next(&iterator))
	{
		actor_freeze(iterator.index);
	}
}

static void actor_freeze(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm && actor->meta.swarm_index != NONE)
	{
		swarm_freeze(actor->meta.swarm_index);
	}
	else
	{
		actor_freeze_unit(actor_index, actor->meta.unit_index);
	}
	actor->meta.frozen = true;
}

static void actor_freeze_unit(
	long actor_index,
	long unit_index)
{
	unit_control_data control_data;
	unit_control_clear(&control_data);
	control_data.animation_seat = _string_id_patrol;
	control_data.aiming_speed = _unit_aiming_speed_casual;
	unit_get_facing_vector(unit_index, &control_data.facing_vector);
	unit_get_aiming_vector(unit_index, &control_data.aiming_vector);
	unit_get_looking_vector(unit_index, &control_data.looking_vector);
	unit_control(unit_index, &control_data);
	unit_set_actively_controlled(unit_index, false);
}

#ifdef DEBUG
#endif

void actor_relinquish_pathfinding_timeslice(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	actor->meta.pathfinding_timeslice = false;
}

void actor_input_sample_position(
	long actor_index,
	long object_index,
	actor_position_data *position)
{
	object_datum *object = object_get(object_index);
	object_get_origin(object_index, &position->body_position);
	position->body_facing = object->object.forward;
	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_get_head_position(object_index, &position->head_position);
	}
	else
	{
		position->head_position = position->body_position;
	}
	object_get_velocities(object_index, &position->velocity, NULL);
	{
		long parent_object_index = object_get_ultimate_parent(object_index);
		object_datum *parent_object = object_get(parent_object_index);
		position->body_location = parent_object->object.location;
	}
}

void actor_estimate_position(
	long object_index,
	short estimate_mode,
	real_point3d const *body_position,
	real_vector3d const *desired_facing_vector,
	real_vector3d const *desired_gun_offset,
	real_point3d *estimated_position)
{
	object_datum *object = object_get(object_index);
	if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
	{
		unit_estimate_position(object_index, estimate_mode, body_position, desired_facing_vector, desired_gun_offset, estimated_position);
	}
	else
	{
		*estimated_position = object->object.bounding_sphere_center;
	}
}

static void actor_input_update(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.swarm)
	{
		swarm_input_update(actor->meta.swarm_index);
	}
	else
	{
		character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
		match_assert(THIS_FILE, 3447, general_properties);
		unit_datum *actor_unit = unit_get(actor->meta.unit_index);
		long parent_object_index = actor_unit->object.parent_object_index;
		object_datum *parent_object = parent_object_index == NONE ? NULL : object_get(parent_object_index);
		short object_type = actor_unit->object.object_identifier.get_type();
		actor_input_sample_position(actor_index, actor->meta.unit_index, &actor->input.position);
		{
			real_point3d center_of_mass;
			unit_get_body_position(actor->meta.unit_index, &center_of_mass);
			actor->input.underwater = scenario_location_underwater(&actor->input.position.body_location, &center_of_mass, NULL);
		}
		actor->state.flying = TEST_BIT(general_properties->flags, _character_general_flying_bit) ||
			(object_type == _object_type_biped && biped_get_movement_type(actor->meta.unit_index) == c_character_physics_component::_mode_flying);
		{
			long vehicle_index = NONE;
			actor->input.driver = false;
			actor->input.passenger = false;
			actor->input.gunner = false;
			actor->input.boarding = false;
			actor->input.root_vehicle_index = NONE;
			actor->input.vehicle_driver_type = _actor_vehicle_driver_none;
			actor->input.gunning_unit_index = NONE;
			if (parent_object && parent_object->object.object_identifier.get_type() == _object_type_vehicle)
			{
				vehicle_index = parent_object_index;
			}
			else if (actor_unit->object.object_identifier.get_type() == _object_type_vehicle)
			{
				vehicle_index = actor->meta.unit_index;
			}
			if (vehicle_index != NONE)
			{
				long root_vehicle_index = ai_get_root_vehicle(vehicle_index);
				vehicle_datum *root_vehicle = vehicle_get(root_vehicle_index);
				actor->input.root_vehicle_index = root_vehicle_index;
				if (root_vehicle->unit.motion_control_unit_index == actor->meta.unit_index)
				{
					struct vehicle_definition *vehicle_definition = vehicle_definition_get(root_vehicle->definition_index);
					if (vehicle_definition->vehicle.type != _vehicle_type_turret)
					{
						actor->input.driver = true;
						actor->input.vehicle_driver_type = _actor_vehicle_driver_unknown;
						if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_enable_bit))
						{
							if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_flying_bit))
							{
								actor->state.flying = true;
								if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_can_sidestep_bit))
								{
									actor->input.vehicle_driver_type = _actor_vehicle_driver_nondirectional_flying;
								}
								else
								{
									actor->input.vehicle_driver_type = _actor_vehicle_driver_directional_flying;
								}
							}
							else if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_can_sidestep_bit))
							{
								actor->input.vehicle_driver_type = _actor_vehicle_driver_nondirectional_ground;
							}
							else if (vehicle_definition->vehicle.type == _vehicle_type_human_jeep || vehicle_definition->vehicle.type == _vehicle_type_human_tank || vehicle_definition->vehicle.type == _vehicle_type_human_boat)
							{
								actor->input.vehicle_driver_type = _actor_vehicle_driver_directional_ground;
							}
						}
					}
				}
			}
			if (actor_unit->object.parent_object_index != NONE && TEST_BIT(_object_mask_unit, object_get_type(actor_unit->object.parent_object_index)))
			{
				unit_datum *parent_unit = unit_get(actor_unit->object.parent_object_index);
				if (parent_unit->unit.weapon_control_unit_index == actor->meta.unit_index)
				{
					long gunned_unit_index = NONE;
					long weapon_index = unit_get_active_primary_weapon(actor_unit->object.parent_object_index, &gunned_unit_index);
					if (weapon_index != NONE)
					{
						weapon_datum *weapon = weapon_get(weapon_index);
						character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
						if (weapon_properties)
						{
							actor->input.gunner = true;
							actor->input.gunning_unit_index = gunned_unit_index;
							match_assert(THIS_FILE, 3560, gunned_unit_index != NONE);
						}
					}
				}
				if (!actor->input.gunner && !actor->input.driver && actor_unit->unit.parent_seat_index != NONE)
				{
					unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
					match_assert(THIS_FILE, 3569, parent_unit_definition);
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, actor_unit->unit.parent_seat_index, unit_seat);
					actor->input.boarding = seat->flags.test(_unit_seat_boarding_bit);
				}
			}
			if (actor_unit->object.parent_object_index != NONE)
			{
				actor->input.passenger = !actor->input.driver;
			}
		}
		if (actor_pathfinding_available(actor_index))
		{
			actor->input.pathfinding_sector_index = NONE;
			actor->input.pathfinding_location_valid = false;
		}
		actor->input.in_midair = false;
		if (actor_unit->object.object_identifier.get_type() == _object_type_biped && actor->input.root_vehicle_index == NONE)
		{
			biped_datum *biped = biped_get(actor->meta.unit_index);
			if (game_ticks_to_seconds((real)biped->biped.airborne_ticks) >= 0.2f &&
				unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_none)
			{
				actor->input.in_midair = true;
			}
		}
		if (actor->input.driver)
		{
			unit_get_facing_vector(actor->input.root_vehicle_index, &actor->input.facing_vector);
		}
		else
		{
			unit_get_facing_vector(actor->meta.unit_index, &actor->input.facing_vector);
		}
		if (!actor->state.flying)
		{
			if (normalize2d((real_vector2d *)&actor->input.facing_vector) > 0.0f)
			{
				actor->input.facing_vector.k = 0.0f;
			}
			else
			{
				actor->input.facing_vector = *global_forward3d;
			}
		}
		if (actor->input.gunner)
		{
			unit_datum *unit = unit_get(actor->input.gunning_unit_index);
			bool fixed_gun = false;
			if (object_get_type(actor->input.gunning_unit_index) == _object_type_vehicle)
			{
				struct vehicle_definition *vehicle_definition = vehicle_definition_get(unit->definition_index);
				fixed_gun = vehicle_definition->vehicle.flags.test(_vehicle_ai_weapon_cannot_rotate_bit);
			}
			if (fixed_gun)
			{
				unit_get_facing_vector(actor->input.gunning_unit_index, &actor->input.aiming_vector);
			}
			else
			{
				actor->input.aiming_vector = unit->unit.aiming_vector;
			}
		}
		else
		{
			actor->input.aiming_vector = actor_unit->unit.aiming_vector;
		}
		actor->input.looking_vector = actor_unit->unit.looking_vector;
		cross_product3d(global_up3d, &actor->input.looking_vector, &actor->input.looking_left_vector);
		normalize3d(&actor->input.looking_left_vector);
		cross_product3d(&actor->input.looking_vector, &actor->input.looking_left_vector, &actor->input.looking_up_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3699, &actor->input.facing_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3700, &actor->input.aiming_vector);
		match_assert_valid_real_normal3d(THIS_FILE, 3701, &actor->input.looking_vector);
		if (!actor->state.flying)
		{
			match_assert_valid_real_normal2d(THIS_FILE, 3704, (real_vector2d *) &actor->input.facing_vector);
			match_assert(THIS_FILE, 3705, realcmp(actor->input.facing_vector.k, 0.0f));
		}
		actor->input.body_vitality = actor_unit->object.body_vitality;
		actor->input.shield_vitality = actor_unit->object.shield_vitality;
		actor->input.recent_body_damage = actor_unit->object.recent_body_damage;
		actor->input.recent_shield_damage = actor_unit->object.recent_shield_damage;
	}
	actor->input.scariness = actor_get_inherent_scariness(actor->meta.unit_index);
	actor->input.player_weighting_valid = false;
}

bool actor_is_active(
	actor_datum *actor)
{
	return actor->meta.active;
}

long actor_handle_berserk_weapon_change(
	long character_definition_index)
{
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(character_definition_index);
	long weapon_index = NONE;
	if (charge_properties)
	{
		weapon_index = charge_properties->berserk_weapon.index;
	}
	return weapon_index;
}

void actor_iterator_new(
	actor_iterator *iterator,
	bool active_only)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(actor_data);
		iterator->active_only = active_only;
	}
}

actor_datum *actor_iterator_next(
	actor_iterator *iterator)
{
	actor_datum *actor = NULL;
	if (ai_globals->ai_initialized_for_map)
	{
		while (iterator->iterator.next())
		{
			if (!iterator->active_only || actor_is_active(iterator->iterator.m_datum))
			{
				actor = iterator->iterator.m_datum;
				break;
			}
		}
		iterator->index = iterator->iterator.get_index();
	}
	return actor;
}

void actor_nearby_actors_iterator_new(
	actor_nearby_actors_iterator *iterator,
	real_point3d const *origin,
	real distance,
	short team_index,
	short search_type)
{
	iterator->distance = distance;
	iterator->distance_squared = SQR(distance);
	iterator->team_index = team_index;
	iterator->type = search_type;
	iterator->origin = *origin;
	iterator->clump_index = NONE;
	iterator->actor_index = NONE;
	clump_iterator_new(&iterator->clump_iterator);
	iterator->clump_index = NONE;
}
