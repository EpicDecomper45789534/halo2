#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/behavior.h"
#include "ai/squads.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/player_control.h"
#include "game/player_training.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/new_hud_dashlights.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\unit_action_system.cpp"

static real const k_fire_timer_length = 0.3f;
static real const k_smash_forward_velocity = 0.3f;
static real const k_unit_interpolation_time_short = 0.1f;
static real const k_unit_interpolation_time_medium = 0.2f;
static real const k_grenade_fumble_velocity_lower_bound = 0.6f;
static real const k_grenade_fumble_velocity_upper_bound = 1.4f;
static real const k_vehicle_seat_impulse_time = 0.2f;
static real const k_melee_dash_maximum_time = 2.0f;
static real const k_melee_dash_lunge_time = 0.15f;
static real const k_melee_airborne_dash_lunge_time = 0.22f;
static real const k_smash_default_key_time = 0.8f;

/* ---------- macros */

#define unit_action_state_get(unit_index, unit) ((s_unit_action_state *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &(unit)->unit.action_storage))

/* ---------- types */

struct s_unit_action_definition
{
	bool (*submit)(long unit_index, unit_action_request const *request);
	bool (*update)(long unit_index, long action_type);
	void (*finished)(long unit_index, long action_type);
	void (*interrupt)(long unit_index, long action_type);
};

struct s_unit_action_player_melee_strike
{
	string_id melee_action;
	e_unit_messages first_person_weapon_message;
	string_id first_person_weapon_attack_animation;
};

/* ---------- prototypes */

bool unit_action_weapon_reload_submit_helper(long unit_index, unit_action_request const *request);
bool unit_action_weapon_reload_update_helper(long unit_index, long action_type);
void unit_action_weapon_reload_interrupt_helper(long unit_index, long action_type);
bool unit_action_weapon_reaction_submit_helper(long unit_index, unit_action_request const *request);
bool unit_action_throw_grenade_submit(long unit_index, unit_action_request const *request);
bool unit_action_throw_grenade_update(long unit_index, long action_type);
void unit_action_throw_grenade_interrupt(long unit_index, long action_type);
bool unit_action_weapon_switch_submit(long unit_index, unit_action_request const *request);
void unit_action_weapon_put_away_end(long unit_index, bool primary_weapon);
bool unit_action_weapon_drop_submit(long unit_index, unit_action_request const *request);
bool unit_action_weapon_pickup_submit(long unit_index, unit_action_request const *request);
bool unit_action_weapon_trade_submit(long unit_index, unit_action_request const *request);
bool unit_action_open_submit(long unit_index, unit_action_request const *request);
bool unit_action_vehicle_animation_submit(long unit_index, string_id animation_name);
bool unit_action_close_submit(long unit_index, unit_action_request const *request);
bool unit_action_ai_impulse_submit(long unit_index, unit_action_request const *request);
bool unit_action_melee_ai_submit(long unit_index, unit_action_request const *request);
bool unit_action_melee_animation(long unit_index, long animation_name, bool align_facing, real_vector2d const *alignment_vector, c_animation_channel const **animation_channel);
bool unit_action_melee_player_submit(long unit_index, unit_action_request const *request);
bool unit_action_melee_player_update(long unit_index, long action_type);
void unit_action_melee_player_interrupt(long unit_index, long action_type);
void unit_action_vehicle_entry_finished(long unit_index, long action_type);
bool unit_action_vehicle_entry_update(long unit_index, long action_type);
bool unit_action_vehicle_entry_submit(long unit_index, unit_action_request const *request);
bool unit_action_vehicle_exit_submit(long unit_index, unit_action_request const *request);
bool unit_action_exit_seat(long unit_index);
void unit_action_exit_seat_end(long unit_index, bool exit_to_standing);
void unit_action_vehicle_exit_finished(long unit_index, long action_type);
bool unit_action_vehicle_exit_immediate_submit(long unit_index, unit_action_request const *request);
bool unit_action_vehicle_exit_update(long unit_index, long action_type);
bool unit_action_vehicle_board_submit(long unit_index, unit_action_request const *request);
void unit_action_vehicle_board_finished(long unit_index, long action_type);
bool unit_action_vehicle_board_update(long unit_index, long action_type);
bool unit_action_vehicle_ejection_submit(long unit_index, unit_action_request const *request);
void unit_action_vehicle_ejection_finished(long unit_index, long action_type);
void unit_action_vehicle_ejection_interrupt(long unit_index, long action_type);
bool unit_action_vehicle_ejection_update(long unit_index, long action_type);
bool unit_action_vehicle_flip_submit(long unit_index, unit_action_request const *request);
bool unit_action_climb_attach_submit(long unit_index, unit_action_request const *request);
void unit_action_climb_attach_finished(long unit_index, long action_type);
bool unit_action_climb_detach_submit(long unit_index, unit_action_request const *request);
void unit_action_climb_detach_finished(long unit_index, long action_type);
bool unit_action_wall_lean_submit(long unit_index, unit_action_request const *request);
bool unit_action_wall_lean_open_submit(long unit_index, unit_action_request const *request);
bool unit_action_set_posture_submit(long unit_index, unit_action_request const *request);
bool unit_action_posture_exit_submit(long unit_index, unit_action_request const *request);
void unit_action_posture_exit_end(long unit_index);
void unit_action_posture_exit_end(long unit_index, string_id mode_name, string_id state_name);
void unit_action_posture_exit_finished(long unit_index, long action_type);
bool unit_action_flight_posture_exit_submit(long unit_index, unit_action_request const *request);
void unit_action_flight_posture_exit_finished(long unit_index, long action_type);
bool unit_action_smash_submit(long unit_index, unit_action_request const *request);
bool unit_action_smash_update(long unit_index, long action_type);
bool unit_action_vault_submit(long unit_index, unit_action_request const *request);
void unit_action_vault_finished(long unit_index, long action_type);
bool unit_action_hoist_submit(long unit_index, unit_action_request const *request);
void unit_action_hoist_finished(long unit_index, long action_type);
bool unit_action_takeoff_submit(long unit_index, unit_action_request const *request);
void unit_action_takeoff_finished(long unit_index, long action_type);
bool unit_action_land_submit(long unit_index, unit_action_request const *request);
void unit_action_land_finished(long unit_index, long action_type);
bool unit_action_perch_submit(long unit_index, unit_action_request const *request);
bool unit_action_perch_jump_submit(long unit_index, unit_action_request const *request);
void unit_action_perch_jump_finished(long unit_index, long action_type);
bool unit_action_leap_submit(long unit_index, unit_action_request const *request);
void unit_action_leap_finished(long unit_index, long action_type);
bool unit_action_resurrect_submit(long unit_index, unit_action_request const *request);
bool unit_action_resurrect_update(long unit_index, long action_type);
bool unit_action_emit_ai_submit(long vehicle_index, unit_action_request const *request);
bool unit_action_emit_ai_update(long unit_index, long action_type);
bool unit_action_berserk_submit(long unit_index, unit_action_request const *request);
bool unit_action_berserk_update(long unit_index, long action_type);
bool unit_action_flurry_submit(long unit_index, unit_action_request const *request);
bool unit_action_deploy_turret_submit(long unit_index, unit_action_request const *request);
bool unit_action_deploy_turret_update(long unit_index, long action_type);
void unit_action_deploy_turret_finished(long unit_index, long action_type);
void unit_align_facing(long unit_index, real_vector2d const *alignment_vector);
void unit_align_facing_to_aiming(long unit_index);
void unit_action_send_message_to_first_person(long unit_index, e_unit_messages unit_message);

/* ---------- globals */

static s_unit_action_definition unit_action_weapon_reload_definition =
{
	unit_action_weapon_reload_submit_helper,
	unit_action_weapon_reload_update_helper,
	NULL,
	unit_action_weapon_reload_interrupt_helper
};

static s_unit_action_definition unit_action_weapon_reaction_definition =
{
	unit_action_weapon_reaction_submit_helper,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_weapon_switch_definition =
{
	unit_action_weapon_switch_submit,
	unit_action_weapon_switch_update,
	unit_action_weapon_switch_finished,
	unit_action_weapon_switch_interrupt
};

static s_unit_action_definition unit_action_weapon_drop_definition =
{
	unit_action_weapon_drop_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_weapon_pickup_definition =
{
	unit_action_weapon_pickup_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_weapon_trade_definition =
{
	unit_action_weapon_trade_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_grenade_definition =
{
	unit_action_throw_grenade_submit,
	unit_action_throw_grenade_update,
	NULL,
	unit_action_throw_grenade_interrupt
};

static s_unit_action_definition unit_action_open_definition =
{
	unit_action_open_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_close_definition =
{
	unit_action_close_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_ai_impulse_definition =
{
	unit_action_ai_impulse_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_melee_ai_definition =
{
	unit_action_melee_ai_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_melee_player_definition =
{
	unit_action_melee_player_submit,
	unit_action_melee_player_update,
	NULL,
	unit_action_melee_player_interrupt
};

static s_unit_action_definition unit_action_vehicle_entry_definition =
{
	unit_action_vehicle_entry_submit,
	unit_action_vehicle_entry_update,
	unit_action_vehicle_entry_finished,
	NULL
};

static s_unit_action_definition unit_action_vehicle_exit_definition =
{
	unit_action_vehicle_exit_submit,
	unit_action_vehicle_exit_update,
	unit_action_vehicle_exit_finished,
	NULL
};

static s_unit_action_definition unit_action_vehicle_exit_immediate_definition =
{
	unit_action_vehicle_exit_immediate_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_vehicle_board_definition =
{
	unit_action_vehicle_board_submit,
	unit_action_vehicle_board_update,
	unit_action_vehicle_board_finished,
	NULL
};

static s_unit_action_definition unit_action_vehicle_ejection_definition =
{
	unit_action_vehicle_ejection_submit,
	unit_action_vehicle_ejection_update,
	unit_action_vehicle_ejection_finished,
	unit_action_vehicle_ejection_interrupt
};

static s_unit_action_definition unit_action_vehicle_flip_definition =
{
	unit_action_vehicle_flip_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_climb_attach_definition =
{
	unit_action_climb_attach_submit,
	NULL,
	unit_action_climb_attach_finished,
	NULL
};

static s_unit_action_definition unit_action_climb_detach_definition =
{
	unit_action_climb_detach_submit,
	NULL,
	unit_action_climb_detach_finished,
	NULL
};

static s_unit_action_definition unit_action_wall_lean_definition =
{
	unit_action_wall_lean_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_wall_lean_open_definition =
{
	unit_action_wall_lean_open_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_posture_definition =
{
	unit_action_set_posture_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_posture_exit_definition =
{
	unit_action_posture_exit_submit,
	NULL,
	unit_action_posture_exit_finished,
	NULL
};

static s_unit_action_definition unit_action_flight_posture_exit_definition =
{
	unit_action_flight_posture_exit_submit,
	NULL,
	unit_action_flight_posture_exit_finished,
	NULL
};

static s_unit_action_definition unit_action_smash_definition =
{
	unit_action_smash_submit,
	unit_action_smash_update,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_vault_definition =
{
	unit_action_vault_submit,
	NULL,
	unit_action_vault_finished,
	NULL
};

static s_unit_action_definition unit_action_hoist_definition =
{
	unit_action_hoist_submit,
	NULL,
	unit_action_hoist_finished,
	NULL
};

static s_unit_action_definition unit_action_takeoff_definition =
{
	unit_action_takeoff_submit,
	NULL,
	unit_action_takeoff_finished,
	NULL
};

static s_unit_action_definition unit_action_perch_definition =
{
	unit_action_perch_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_perch_jump_definition =
{
	unit_action_perch_jump_submit,
	NULL,
	unit_action_perch_jump_finished,
	NULL
};

static s_unit_action_definition unit_action_land_definition =
{
	unit_action_land_submit,
	NULL,
	unit_action_land_finished,
	NULL
};

static s_unit_action_definition unit_action_leap_definition =
{
	unit_action_leap_submit,
	NULL,
	unit_action_leap_finished,
	NULL
};

static s_unit_action_definition unit_action_resurrect_definition =
{
	unit_action_resurrect_submit,
	unit_action_resurrect_update,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_emit_ai_definition =
{
	unit_action_emit_ai_submit,
	unit_action_emit_ai_update,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_berserk_definition =
{
	unit_action_berserk_submit,
	unit_action_berserk_update,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_flurry_definition =
{
	unit_action_flurry_submit,
	NULL,
	NULL,
	NULL
};

static s_unit_action_definition unit_action_deploy_turret_definition =
{
	unit_action_deploy_turret_submit,
	unit_action_deploy_turret_update,
	unit_action_deploy_turret_finished,
	NULL
};

static s_unit_action_definition *unit_action_definitions[k_unit_action_count] =
{
	&unit_action_weapon_reload_definition,
	&unit_action_weapon_reload_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_switch_definition,
	&unit_action_weapon_drop_definition,
	&unit_action_weapon_reload_definition,
	&unit_action_weapon_reload_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_switch_definition,
	&unit_action_weapon_drop_definition,
	&unit_action_weapon_pickup_definition,
	&unit_action_weapon_trade_definition,
	&unit_action_grenade_definition,
	&unit_action_open_definition,
	&unit_action_close_definition,
	&unit_action_ai_impulse_definition,
	&unit_action_melee_ai_definition,
	&unit_action_melee_player_definition,
	&unit_action_vehicle_entry_definition,
	&unit_action_vehicle_exit_definition,
	&unit_action_vehicle_exit_immediate_definition,
	&unit_action_vehicle_board_definition,
	&unit_action_vehicle_ejection_definition,
	&unit_action_vehicle_flip_definition,
	&unit_action_climb_attach_definition,
	&unit_action_climb_detach_definition,
	&unit_action_wall_lean_definition,
	&unit_action_wall_lean_open_definition,
	&unit_action_posture_definition,
	&unit_action_posture_exit_definition,
	&unit_action_flight_posture_exit_definition,
	&unit_action_smash_definition,
	&unit_action_vault_definition,
	&unit_action_hoist_definition,
	&unit_action_takeoff_definition,
	&unit_action_perch_definition,
	&unit_action_perch_jump_definition,
	&unit_action_land_definition,
	&unit_action_leap_definition,
	&unit_action_resurrect_definition,
	&unit_action_emit_ai_definition,
	&unit_action_berserk_definition,
	&unit_action_flurry_definition,
	&unit_action_deploy_turret_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition,
	&unit_action_weapon_reaction_definition
};

static profile_section profile_section_unit_action_submit = { "unit_action_submit", NONE, true };

static s_unit_action_player_melee_strike const k_melee_player_strikes[] =
{
	{ _string_id_melee_strike_1, _unit_message_melee_strike_1, _string_id_melee_strike_1 },
	{ _string_id_melee_strike_2, _unit_message_melee_strike_2, _string_id_melee_strike_2 },
	{ _string_id_melee_strike_3, _unit_message_melee_strike_3, _string_id_melee_strike_3 },
	{ _string_id_melee_strike_4, _unit_message_melee_strike_4, _string_id_melee_strike_4 }
};

static profile_section profile_section_unit_action_exit_seat_end = { "unit_action_exit_seat_end", NONE, true };

/* ---------- code */

bool unit_action_validate_animation(long unit_index, string_id animation_name, bool *combat_animation)
{
	bool result = false;

	if (combat_animation)
	{
		*combat_animation = false;
	}

	if (unit_animation_test_seat_and_impulse(unit_index, _string_id_current, animation_name))
	{
		result = true;
	}
	else if (unit_animation_test_seat_and_state(unit_index, _string_id_current, animation_name))
	{
		result = true;
	}
	else if (combat_animation)
	{
		string_id current_mode;
		string_id current_state;

		if (unit_animation_get_seat_and_state(unit_index, &current_mode, &current_state) && current_mode == _string_id_patrol)
		{
			if (unit_animation_test_seat_and_impulse(unit_index, _string_id_combat, animation_name))
			{
				result = true;
				*combat_animation = true;
			}
			else if (unit_animation_test_seat_and_state(unit_index, _string_id_combat, animation_name))
			{
				result = true;
				*combat_animation = true;
			}
		}
	}

	return result;
}

bool unit_action_weapon_reload_update_helper(long unit_index, long action_type)
{
	long current_weapon_index;
	short magazine_index;
	bool result = false;

	switch (action_type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_primary_weapon_secondary_reload:
		current_weapon_index = unit_get_current_primary_weapon(unit_index);
		break;

	case _unit_action_secondary_weapon_primary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		current_weapon_index = unit_get_current_secondary_weapon(unit_index);
		break;

	default:
		match_unreachable(THIS_FILE, 1014);
		break;
	}

	switch (action_type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_secondary_weapon_primary_reload:
		magazine_index = 0;
		break;

	case _unit_action_primary_weapon_secondary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		magazine_index = 1;
		break;

	default:
		match_unreachable(THIS_FILE, 1030);
		break;
	}

	if (current_weapon_index != NONE)
	{
		result = weapon_reloading(current_weapon_index, magazine_index);
	}

	return result;
}

void unit_action_weapon_reload_interrupt_helper(long unit_index, long action_type)
{
	long current_weapon_index;

	switch (action_type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_primary_weapon_secondary_reload:
		current_weapon_index = unit_get_current_primary_weapon(unit_index);
		break;

	case _unit_action_secondary_weapon_primary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		current_weapon_index = unit_get_current_secondary_weapon(unit_index);
		break;

	default:
		match_unreachable(THIS_FILE, 1061);
		break;
	}

	if (current_weapon_index != NONE)
	{
		weapon_stop_reload(current_weapon_index);
	}
}

void unit_action_weapon_put_away_end(long unit_index, bool primary_weapon)
{
	long weapon_set_index = primary_weapon ? _unit_weapon_set_primary : _unit_weapon_set_secondary;
	long current_weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_set_index]);

	if (current_weapon_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);

		weapon_stop_reload(current_weapon_index);
		weapon_put_away(current_weapon_index, false, true);
		weapon_unready(current_weapon_index);
		item_hide_inventory(current_weapon_index);
		unit->unit.current_weapon_set.weapon_indices[weapon_set_index] = NONE;
		unit_action_send_message_to_first_person(unit_index, primary_weapon ? _unit_message_unready_primary : _unit_message_unready_secondary);
		unit_verify_inventory(unit_index);
	}
}

bool unit_action_vehicle_animation_submit(long unit_index, string_id animation_name)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = unit_animation_start_action(unit_index, animation_name, k_unit_animation_current_weapon_config, 0.0f, NULL);
	long child_object_index = unit->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);

		if (child_object->object.flags.test(_object_created_with_parent_bit)
			&& TEST_MASK(FLAG(object_get_type(child_object_index)), _object_mask_unit)
			&& unit_action_vehicle_animation_submit(child_object_index, animation_name))
		{
			result = true;
		}

		child_object_index = child_object->object.next_object_index;
	}

	return result;
}

bool unit_action_melee_animation(long unit_index, long animation_name, bool align_facing, real_vector2d const *alignment_vector, c_animation_channel const **animation_channel_reference)
{
	bool result = false;
	c_animation_channel const *animation_channel = NULL;

	if (unit_animation_start_action(unit_index, (string_id)animation_name, k_unit_animation_current_weapon_config, 0.0f, &animation_channel))
	{
		unit_datum *unit = unit_get(unit_index);

		if (!align_facing)
		{
			object_reset_interpolation(unit_index);
		}

		c_model_animation const *melee_animation = animation_channel->get_animation();
		match_assert(THIS_FILE, 2791, melee_animation);

		if (melee_animation->animation_type == _animation_base)
		{
			if (unit->object.parent_object_index != NONE)
			{
				/* the seat decides about the facing */
			}
			else if (alignment_vector)
			{
				unit_align_facing(unit_index, alignment_vector);
			}
			else
			{
				unit_align_facing_to_aiming(unit_index);
			}
		}

		result = true;
	}

	if (animation_channel_reference)
	{
		*animation_channel_reference = animation_channel;
	}

	return result;
}

bool unit_action_vehicle_entry_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped) && game_ticks_to_seconds(unit->unit.impulse_vehicle_from_seat_ticks) < k_vehicle_seat_impulse_time)
	{
		biped_impulse_vehicle_seat(unit_index, _biped_seat_impulse_enter);
		unit->unit.impulse_vehicle_from_seat_ticks++;
	}

	return true;
}

bool unit_action_exit_seat(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		long parent_unit_index = unit->object.parent_object_index;
		long old_seat_index = unit->unit.parent_seat_index;

		unit_prepare_to_change_seats(unit_index);

		if (unit->object.object_identifier.get_type() == _object_type_vehicle)
		{
			unit_action_exit_seat_end(unit_index, false);
			result = true;
		}
		else if (unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_exit, 0.0f, FLAG(_allow_default_state_bit)))
		{
			object_set_hidden(unit_index, false);
			simulation_action_unit_exit_vehicle(unit_index);
			result = true;
		}

		if (result)
		{
			unit_seat_try_opening(parent_unit_index, old_seat_index, false, false);
		}
	}

	return result;
}

bool unit_action_vehicle_board_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped) && game_ticks_to_seconds(unit->unit.impulse_vehicle_from_seat_ticks) < k_vehicle_seat_impulse_time)
	{
		biped_impulse_vehicle_seat(unit_index, _biped_seat_impulse_enter);
		unit->unit.impulse_vehicle_from_seat_ticks++;
	}

	e_unit_animation_key_frame_status keyframe_status = unit_animation_get_primary_key_frame_status(unit_index);

	if (keyframe_status != _unit_animation_key_frame_status_future)
	{
		unit_evict_parent_seat_occupant(unit_index, false, false);
	}

	return true;
}

void unit_action_land_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index, _string_id_combat, _string_id_idle);

	if (object_get_type(unit_index) == _object_type_biped)
	{
		biped_enter_ground_physics(unit_index);
	}
}

bool unit_action_leap_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (!unit_animation_prevents_impulse(unit_index))
	{
		unit_datum *unit = unit_get(unit_index);
		bool airborne = false;

		if (unit->object.object_identifier.get_type() == _object_type_biped)
		{
			airborne = biped_in_airborne_state(unit_index);
		}

		if (!airborne && unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_leap_start, k_unit_interpolation_time_short, 0))
		{
			if (request->leap.align_facing)
			{
				unit_align_facing(unit_index, &request->leap.alignment_vector);
			}

			result = true;
		}
	}

	return result;
}

void unit_action_leap_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		biped_jump(unit_index);
	}
}

/* empty in the tools */

void unit_align_facing(long unit_index, real_vector2d const *alignment_vector)
{
	unit_datum *unit = unit_get(unit_index);

	if (unit->object.parent_object_index == NONE)
	{
		match_assert_valid_real_normal2d(THIS_FILE, 6385, alignment_vector);
		set_real_vector3d(&unit->object.forward, alignment_vector->i, alignment_vector->j, 0.0f);
		unit->object.up = *global_up3d;
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 6389, &unit->object.forward, &unit->object.up);
	}
}
