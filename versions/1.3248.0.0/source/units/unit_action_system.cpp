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
bool unit_action_weapon_reload_submit(long unit_index, long weapon_set_index, long magazine_index);
bool unit_action_weapon_reload_update_helper(long unit_index, long action_type);
void unit_action_weapon_reload_interrupt_helper(long unit_index, long action_type);
bool unit_action_weapon_reaction_submit_helper(long unit_index, unit_action_request const *request);
bool unit_action_throw_grenade_submit(long unit_index, unit_action_request const *request);
void unit_throw_grenade_release(long unit_index, bool premature, real_point3d const *predicted_aiming_origin, real_vector3d const *predicted_aiming_vector);
bool unit_action_throw_grenade_update(long unit_index, long action_type);
void unit_action_throw_grenade_interrupt(long unit_index, long action_type);
bool unit_action_weapon_switch_submit(long unit_index, unit_action_request const *request);
void unit_action_weapon_put_away_end(long unit_index, bool primary_weapon);
bool unit_action_weapon_drop_submit(long unit_index, unit_action_request const *request);
bool unit_action_weapon_pickup_submit(long unit_index, unit_action_request const *request);
bool unit_action_weapon_trade_submit(long unit_index, unit_action_request const *request);
bool unit_action_open_submit(long unit_index, unit_action_request const *request);
bool unit_action_vehicle_animation_submit(long unit_index, string_id animation_name);
void go_to_last_frame_of_open_animation(long unit_index);
bool unit_action_close_submit(long unit_index, unit_action_request const *request);
void go_to_last_frame_of_closing_animation(long unit_index);
bool unit_action_ai_impulse_submit(long unit_index, unit_action_request const *request);
bool unit_action_melee_ai_submit(long unit_index, unit_action_request const *request);
bool unit_action_melee_animation(long unit_index, long animation_name, bool align_facing, real_vector2d const *alignment_vector, c_animation_channel const **animation_channel);
bool unit_action_melee_player_submit(long unit_index, unit_action_request const *request);
bool unit_action_melee_player_update(long unit_index, long action_type);
void unit_action_melee_player_interrupt(long unit_index, long action_type);
void unit_action_vehicle_entry_finished(long unit_index, long action_type);
bool unit_action_vehicle_entry_update(long unit_index, long action_type);
bool unit_action_vehicle_entry_submit(long unit_index, unit_action_request const *request);
bool unit_action_enter_seat(long unit_index, long parent_unit_index, short seat_index, bool immediate, long action_type, bool *finished_reference, bool force_entry);
bool unit_action_vehicle_exit_submit(long unit_index, unit_action_request const *request);
bool unit_action_exit_seat(long unit_index);
void unit_action_exit_seat_end(long unit_index, bool exit_to_standing);
void unit_action_vehicle_exit_finished(long unit_index, long action_type);
void unit_action_vehicle_exit_internal(long unit_index, bool exit_to_standing, bool kill);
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
bool launch_emit_animation(long vehicle_index, s_unit_action_state *action_state);
bool unit_action_emit_ai_update(long unit_index, long action_type);
bool unit_action_berserk_submit(long unit_index, unit_action_request const *request);
bool unit_action_berserk_update(long unit_index, long action_type);
bool unit_action_flurry_submit(long unit_index, unit_action_request const *request);
bool unit_action_deploy_turret_submit(long unit_index, unit_action_request const *request);
bool unit_action_deploy_turret_update(long unit_index, long action_type);
void deploy_turret(long unit_index);
void unit_action_deploy_turret_finished(long unit_index, long action_type);
void unit_align_facing(long unit_index, real_vector2d const *alignment_vector);
void unit_align_facing_to_aiming(long unit_index);
bool unit_action_set_posture(long unit_index, e_unit_posture posture_index, string_id mode_name, real_point3d const *position, real_vector3d const *alignment);
bool unit_action_set_posture(long unit_index, e_unit_posture posture_index, string_id state_name, string_id mode_name, real_point3d const *position, real_vector3d const *alignment);
bool unit_action_fix_pill(long unit_index, string_id mode_name, string_id state_name);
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

bool unit_action_update(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool awake = false;

	for (long action_type = 0; action_type < k_unit_action_count; action_type++)
	{
		if (unit_action_state->executing_actions.test(action_type))
		{
			s_unit_action_definition const *action_definition = unit_action_definitions[action_type];

			match_assert(THIS_FILE, 289, action_definition);

			if (action_definition->update)
			{
				if (action_definition->update(unit_index, action_type))
				{
					awake = true;
				}
				else
				{
					unit_action_state->executing_actions.set(action_type, false);
				}
			}
		}
	}

	return awake;
}

void unit_action_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	s_unit_action_definition const *action_definition = unit_action_definitions[action_type];

	if (action_definition->finished)
	{
		action_definition->finished(unit_index, action_type);
	}

	unit_action_state->executing_actions.set(action_type, false);
}

void unit_action_interrupted(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	s_unit_action_definition const *action_definition = unit_action_definitions[action_type];

	if (action_definition->interrupt)
	{
		action_definition->interrupt(unit_index, action_type);
	}

	unit_action_state->executing_actions.set(action_type, false);
}

void unit_action_handle_deleted_object(long unit_index, long deleted_object_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	if (action_state->throw_object_index == deleted_object_index)
	{
		action_state->throw_object_index = NONE;
		action_state->throw_type_index = NONE;
	}

	if (action_state->smash_object_index == deleted_object_index)
	{
		action_state->smash_object_index = NONE;
	}
}

bool unit_action_executing(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	match_assert(THIS_FILE, 770, action_type>=0 && action_type<k_unit_action_count);

	return unit_action_state->executing_actions.test(action_type);
}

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

c_enum<e_unit_posture, short, _unit_posture_none, k_unit_posture_count> unit_action_get_current_posture(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	return unit_action_state->posture;
}

long unit_action_get_grenade_throw_state(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	return action_state->throw_state;
}

bool unit_action_weapon_reload_submit_helper(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	long weapon_set_index;
	long magazine_index;
	bool result = false;

	switch (request->type)
	{
	case _unit_action_primary_weapon_primary_reload:
	case _unit_action_primary_weapon_secondary_reload:
		weapon_set_index = _unit_weapon_set_primary;
		break;

	case _unit_action_secondary_weapon_primary_reload:
	case _unit_action_secondary_weapon_secondary_reload:
		weapon_set_index = _unit_weapon_set_secondary;
		break;

	default:
		match_unreachable(THIS_FILE, 964);
		break;
	}

	switch (request->type)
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
		match_unreachable(THIS_FILE, 980);
		break;
	}

	if (unit_action_weapon_reload_submit(unit_index, weapon_set_index, magazine_index))
	{
		unit_action_state->executing_actions.set(request->type, true);
		result = true;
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

void unit_action_throw_grenade_interrupt(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	unit_throw_grenade_release(unit_index, true, NULL, NULL);
	unit_action_state->throw_state = _throw_idle;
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

bool unit_action_weapon_trade_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	bool result = false;

	if (unit->unit.player_index == NONE)
	{
		player_datum *player = player_get(request->weapon_trade.player_index);
		long player_unit_index = player->unit_index;
		long weapon_index = unit_get_current_primary_weapon(unit_index);
		long player_weapon_index = unit_get_current_primary_weapon(player_unit_index);

		if (weapon_index != NONE)
		{
			unit_action_request local_request;

			local_request.type = _unit_action_primary_weapon_drop;
			local_request.weapon_drop.dont_ready_next_weapon = true;
			unit_action_weapon_drop_submit(unit_index, &local_request);

			result = unit_add_weapon_to_inventory(player_unit_index, weapon_index, _unit_add_weapon_swap_for_primary_weapon);

			if (result)
			{
				bool successful_trade = false;

				if (player_weapon_index != NONE)
				{
					successful_trade = unit_add_weapon_to_inventory(unit_index, player_weapon_index, _unit_add_weapon_as_primary_weapon);
				}

				if (unit->unit.actor_index != NONE)
				{
					if (successful_trade)
					{
						ai_handle_weapon_trade(unit->unit.actor_index, request->weapon_trade.player_index, weapon_index, player_weapon_index);
					}
					else
					{
						ai_handle_weapon_trade(unit->unit.actor_index, request->weapon_trade.player_index, weapon_index, NONE);
					}
				}
			}
			else if (weapon_index != NONE)
			{
				unit_add_weapon_to_inventory(unit_index, weapon_index, _unit_add_weapon_as_primary_weapon);
			}
		}
	}

	return result;
}

bool unit_action_open_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_action_vehicle_animation_submit(unit_index, _string_id_opening))
	{
		result = true;

		if (request->vehicle_open_or_close.immediate == true)
		{
			go_to_last_frame_of_open_animation(unit_index);

			unit_datum *unit = unit_get(unit_index);
			long child_object_index = unit->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				go_to_last_frame_of_open_animation(child_object_index);

				object_datum *child_object = object_get(child_object_index);

				child_object_index = child_object->object.next_object_index;
			}
		}
		else if (request->vehicle_open_or_close.startup_only == true)
		{
			unit_datum *unit = unit_get(unit_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2636, unit)->object.animation_manager);

			animation_manager->pause_state_channel(true);
		}
		else
		{
			unit_datum *unit = unit_get(unit_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2642, unit)->object.animation_manager);

			animation_manager->pause_state_channel(false);
		}
	}

	return result;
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

bool unit_action_close_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_action_vehicle_animation_submit(unit_index, _string_id_closing))
	{
		result = true;

		if (request->vehicle_open_or_close.immediate == true)
		{
			go_to_last_frame_of_closing_animation(unit_index);

			unit_datum *unit = unit_get(unit_index);
			long child_object_index = unit->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				go_to_last_frame_of_closing_animation(child_object_index);

				object_datum *child_object = object_get(child_object_index);

				child_object_index = child_object->object.next_object_index;
			}
		}
		else if (request->vehicle_open_or_close.startup_only == true)
		{
			unit_datum *unit = unit_get(unit_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2677, unit)->object.animation_manager);

			animation_manager->pause_state_channel(true);
		}
		else
		{
			unit_datum *unit = unit_get(unit_index);
			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2683, unit)->object.animation_manager);

			animation_manager->pause_state_channel(false);
		}
	}

	return result;
}

bool unit_action_ai_impulse_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	bool combat_mode_only = false;

	if (unit_action_validate_animation(unit_index, request->ai_impulse.animation, &combat_mode_only))
	{
		real interpolation_time = 0.0f;

		switch (request->ai_impulse.interpolation_type)
		{
		case _ai_impulse_interpolation_short:
			interpolation_time = 0.1f;
			break;

		case _ai_impulse_interpolation_long:
			interpolation_time = 0.2f;
			break;
		}

		if (combat_mode_only)
		{
			unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_idle, interpolation_time, 0);
		}

		if (unit_animation_start_action(unit_index, request->ai_impulse.animation, k_unit_animation_current_weapon_config, interpolation_time, NULL))
		{
			unit_datum *unit = unit_get(unit_index);
			s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 2740, unit)->unit.animation_storage);

			unit_animation->flags.set(_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit, true);

			if (request->ai_impulse.valid_alignment && unit->object.parent_object_index == NONE)
			{
				unit_align_facing(unit_index, &request->ai_impulse.alignment);
			}

			result = true;
		}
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

void unit_action_melee_player_interrupt(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	action_state->player_melee_state = _unit_action_none;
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

bool unit_action_vehicle_entry_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool immediate_entry = false;
	bool result = false;

	if (unit_action_enter_seat(unit_index, request->vehicle_enter.vehicle_index, request->vehicle_enter.seat_index, request->vehicle_enter.immediate, request->type, &immediate_entry, request->vehicle_enter.force_entry))
	{
		if (immediate_entry)
		{
			unit_action_vehicle_entry_finished(unit_index, request->type);
		}
		else
		{
			unit_action_state->executing_actions.set(_unit_action_vehicle_enter, true);
			unit_seat_try_closing(unit->object.parent_object_index, unit->unit.parent_seat_index, false, true);
		}
		result = true;
	}

	return result;
}

bool unit_action_vehicle_exit_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool result = false;

	if (!unit_action_executing(unit_index, _unit_action_vehicle_exit) &&
		!unit_action_executing(unit_index, _unit_action_vehicle_board) &&
		!unit_action_executing(unit_index, _unit_action_vehicle_ejection))
	{
		unit_action_interrupted(unit_index, _unit_action_vehicle_exit);
		unit_action_interrupted(unit_index, _unit_action_vehicle_enter);
		unit_action_interrupted(unit_index, _unit_action_vehicle_board);
		unit_action_interrupted(unit_index, _unit_action_vehicle_ejection);
		unit->unit.impulse_vehicle_from_seat_ticks = 0;

		if (unit_action_exit_seat(unit_index))
		{
			unit_action_state->executing_actions.set(_unit_action_vehicle_exit, true);
			SET_FLAG(unit_action_state->flags, _unit_action_vehicle_exit_to_standing_bit, request->vehicle_exit.exit_to_standing);
			if (unit->unit.actor_index != NONE)
			{
				actor_handle_vehicle_exit_start(unit->unit.actor_index);
			}
			result = true;
		}
	}

	return result;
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

void unit_action_vehicle_exit_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool exit_to_standing = TEST_BIT(unit_action_state->flags, _unit_action_vehicle_exit_to_standing_bit);

	unit_action_vehicle_exit_internal(unit_index, exit_to_standing, false);
}

void unit_action_vehicle_exit_internal(long unit_index, bool exit_to_standing, bool kill)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 4032, unit);
	unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 4034, unit_definition);
	render_model_definition *render_model = model_get_render_model(unit_definition->object.model.index);
	real_vector3d exit_velocity;
	real_matrix4x3 old_world_matrix;
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 4046, unit)->object.animation_manager);
	c_animation_channel const *channel = animation_manager->get_animation_channel();

	animation_manager->animation_get_root_velocity(channel->get_animation_id(), channel->get_animation_time(), channel->playback_speed(), render_model, &exit_velocity);
	matrix4x3_transform_vector(object_get_world_matrix(unit_index, &old_world_matrix), &exit_velocity, &exit_velocity);
	unit_action_exit_seat_end(unit_index, exit_to_standing);
	add_vectors3d(&unit->object.translational_velocity, &exit_velocity, &unit->object.translational_velocity);

	if (kill)
	{
		unit_kill(unit_index);
	}
}

bool unit_action_vehicle_exit_immediate_submit(long unit_index, unit_action_request const *request)
{
	unit_action_exit_seat_end(unit_index, false);

	return true;
}

bool unit_action_vehicle_exit_update(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	bool result;

	if (game_is_multiplayer() && (unit->object.parent_object_index == NONE || unit->unit.parent_seat_index == NONE))
	{
		result = false;
	}
	else
	{
		string_id mode_name;
		string_id state_name;

		unit_animation_get_seat_and_state(unit_index, &mode_name, &state_name);

		if (state_name != _string_id_exit)
		{
			unit_action_exit_seat(unit_index);
		}

		if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped) && game_ticks_to_seconds(unit->unit.impulse_vehicle_from_seat_ticks) < k_vehicle_seat_impulse_time)
		{
			biped_impulse_vehicle_seat(unit_index, _biped_seat_impulse_exit);
			unit->unit.impulse_vehicle_from_seat_ticks++;
		}

		result = true;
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

bool unit_action_vehicle_ejection_submit(long unit_index, unit_action_request const *request)
{
	bool success = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
	{
		long parent_object_index = unit->object.parent_object_index;

		if (request->vehicle_ejection.immediate)
		{
			unit_action_interrupted(unit_index, _unit_action_vehicle_ejection);
		}

		if (!unit_action_executing(unit_index, _unit_action_vehicle_ejection))
		{
			unit_action_interrupted(unit_index, _unit_action_vehicle_exit);
			unit_action_interrupted(unit_index, _unit_action_vehicle_enter);
			unit_action_interrupted(unit_index, _unit_action_vehicle_board);
			unit_action_interrupted(unit_index, _unit_action_melee_player);
			unit_action_interrupted(unit_index, _unit_action_melee_ai);
			unit_action_interrupted(unit_index, _unit_action_grenade);

			if (request->vehicle_ejection.immediate)
			{
				unit_action_finished(unit_index, _unit_action_vehicle_ejection);
				success = true;
			}
			else if (unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_ejection, 0.0f, FLAG(_allow_default_state_bit)))
			{
				SET_FLAG(unit_action_state->flags, _unit_action_vehicle_ejection_kill_bit, request->vehicle_ejection.kill);
				unit_action_state->executing_actions.set(_unit_action_vehicle_ejection, true);
				success = true;
			}
		}

		if (success)
		{
			unit_update_driver_and_gunner(parent_object_index);
		}
	}

	return success;
}

void unit_action_vehicle_ejection_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool should_kill = TEST_BIT(unit_action_state->flags, _unit_action_vehicle_ejection_kill_bit);

	if (unit->unit.player_index != NONE)
	{
		player_notify_vehicle_ejection_finished(unit->unit.player_index);
	}

	unit_action_vehicle_exit_internal(unit_index, false, should_kill);

	if (TEST_MASK(FLAG(object_get_type(unit_index)), _object_mask_biped))
	{
		biped_datum *biped = biped_get(unit_index);

		biped->biped.flags.set(_biped_ejected_from_seat_bit, true);
	}
}

bool unit_action_vehicle_ejection_update(long unit_index, long action_type)
{
	bool result = unit_animation_is_running_action(unit_index, _string_id_ejection);

	if (!result)
	{
		unit_action_vehicle_ejection_finished(unit_index, action_type);
	}

	return result;
}

void unit_action_climb_attach_finished(long unit_index, long action_type)
{
	real_matrix4x3 world_root_matrix = *object_get_node_matrix(unit_index, MODEL_ROOT_NODE_INDEX);
	real_matrix4x3 animation_matrix;

	unit_action_posture_exit_end(unit_index, _string_id_climb, _string_id_idle);

	if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, _string_id_climb, _string_id_idle, false, FLAG(_allow_weapon_change_bit) | FLAG(_allow_default_state_bit), &animation_matrix))
	{
		real_matrix4x3 inverse_animation_matrix;
		real_matrix4x3 new_matrix;

		matrix4x3_inverse(&animation_matrix, &inverse_animation_matrix);
		matrix4x3_multiply(&world_root_matrix, &inverse_animation_matrix, &new_matrix);
		biped_enter_climbing_physics(unit_index, &new_matrix.position);

		{
			unit_datum *unit = unit_get(unit_index);
			real_matrix4x3 object_matrix;
			real_matrix4x3 object_matrix_inverse;
			real_matrix4x3 relative_matrix;
			real_quaternion relative_quaternion;
			long original_node_orientation_count;
			real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 4712, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);

			object_get_world_matrix(unit_index, &object_matrix);
			matrix4x3_inverse(&object_matrix, &object_matrix_inverse);
			matrix4x3_multiply(&object_matrix_inverse, &world_root_matrix, &relative_matrix);
			matrix4x3_rotation_to_quaternion(&relative_matrix, &relative_quaternion);
			match_assert(THIS_FILE, 4720, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);
			original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = relative_matrix.position;
			original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = relative_quaternion;
		}
	}
}

bool unit_action_climb_detach_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (!unit_action_state->executing_actions.test(request->type))
	{
		if (unit_action_set_posture(unit_index, _unit_posture_climb, _string_id_detach, _string_id_climb, &request->climb_detach.point, &request->climb_detach.alignment))
		{
			unit_action_state->executing_actions.set(request->type, true);
			result = true;
		}
	}

	return result;
}

bool unit_action_set_posture_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	real_point3d point;
	real_vector3d alignment;
	unit_datum *unit = unit_get(unit_index);

	object_get_origin(unit_index, &point);
	object_get_orientation(unit_index, &alignment, NULL);

	result = unit_action_set_posture(unit_index, request->posture.posture_index, request->posture.mode_name, &point, &alignment);

	return result;
}

bool unit_action_posture_exit_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (unit_action_state->posture)
	{
		if (unit_animation_set_seat_and_state(unit_index, _string_id_current, _string_id_exit, k_unit_interpolation_time_short, 0))
		{
			result = true;
		}
		else
		{
			error(_error_category_ai, _error_silent, "AI WARNING: Failed to run exit animation for posture");
			unit_action_posture_exit_end(unit_index);
		}
	}

	return result;
}

__declspec(noinline) void unit_action_posture_exit_end(long unit_index)
{
	unit_action_posture_exit_end(unit_index, _string_id_combat, _string_id_idle);
}

__declspec(noinline) void unit_action_posture_exit_end(long unit_index, string_id mode_name, string_id state_name)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	if (unit->object.object_identifier.get_type() == _object_type_biped)
	{
		real_point3d world_root_position;
		real_matrix4x3 root_node_matrix;
		real_matrix4x3 *node_matrix = object_get_node_matrix(unit_index, MODEL_ROOT_NODE_INDEX);
		world_root_position = node_matrix->position;
		root_node_matrix = *node_matrix;

		{
			real_matrix4x3 pose_matrix;

			if (unit_animation_build_root_matrix_by_seat_and_state(unit_index, mode_name, state_name, false, FLAG(_allow_weapon_change_bit) | FLAG(_allow_default_state_bit), &pose_matrix))
			{
				real_matrix4x3 inverse_pose_matrix;
				real_matrix4x3 world_pill_matrix;
				real_vector3d forward;

				matrix4x3_inverse(&pose_matrix, &inverse_pose_matrix);
				matrix4x3_multiply(&root_node_matrix, &inverse_pose_matrix, &world_pill_matrix);
				forward = world_pill_matrix.forward;
				forward.k = 0.0f;
				if (normalize3d(&forward) > 0.0f)
				{
					object_set_position(unit_index, NULL, &forward, global_up3d, NULL);
				}
			}
		}

		biped_enter_default_physics(unit_index);
		unit_animation_set_seat_and_state(unit_index, mode_name, state_name, 0.0f, FLAG(_allow_default_state_bit));

		{
			real_matrix4x3 object_matrix;
			real_matrix4x3 object_matrix_inverse;
			real_matrix4x3 relative_matrix;
			real_quaternion relative_quaternion;
			long original_node_orientation_count;
			real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 5078, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);

			object_get_world_matrix(unit_index, &object_matrix);
			matrix4x3_inverse(&object_matrix, &object_matrix_inverse);
			matrix4x3_multiply(&object_matrix_inverse, &root_node_matrix, &relative_matrix);
			matrix4x3_rotation_to_quaternion(&relative_matrix, &relative_quaternion);
			match_assert(THIS_FILE, 5078, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);
			original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = relative_matrix.position;
			original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = relative_quaternion;
		}
		object_compute_node_matrices(unit_index);
	}
	else
	{
		if (!unit->object.physics_flags.test(_object_connected_to_physics_bit))
		{
			object_reconnect_to_physics(unit_index);
		}
		unit_action_fix_pill(unit_index, _string_id_combat, _string_id_idle);
	}

	unit_action_state->posture = _unit_posture_none;
}

bool unit_action_flight_posture_exit_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_action_posture_exit_submit(unit_index, request))
	{
		unit_datum *unit = unit_get(unit_index);

		unit_action_state_get(unit_index, unit)->executing_actions.set(_unit_action_flight_posture_exit, true);
		result = true;
	}

	return result;
}

void unit_action_land_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index, _string_id_combat, _string_id_idle);

	if (object_get_type(unit_index) == _object_type_biped)
	{
		biped_enter_ground_physics(unit_index);
	}
}

bool unit_action_perch_jump_submit(long unit_index, unit_action_request const *request)
{
	bool result = false;

	if (unit_action_posture_exit_submit(unit_index, request))
	{
		unit_datum *unit = unit_get(unit_index);
		s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

		unit_action_state->executing_actions.set(_unit_action_perch_jump, true);
		unit_action_state->perch_jump_target_point = request->perch_jump.target_point;
		result = true;
	}

	return result;
}

void unit_action_perch_jump_finished(long unit_index, long action_type)
{
	unit_action_posture_exit_end(unit_index, _string_id_combat, _string_id_idle);

	real_vector3d aim_vector;
	real_point3d origin;
	real result_velocity;
	real minimum_velocity;
	bool success = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	object_get_origin(unit_index, &origin);
	success = projectile_aim_ballistic(1.0f, 1.0f, &origin, &unit_action_state->perch_jump_target_point, &minimum_velocity, NULL, NULL, false, &aim_vector, &result_velocity, NULL, NULL, NULL, NULL);
	minimum_velocity += 0.01f;
	success = projectile_aim_ballistic(minimum_velocity, 1.0f, &origin, &unit_action_state->perch_jump_target_point, NULL, NULL, NULL, false, &aim_vector, &result_velocity, NULL, NULL, NULL, NULL);

	if (success)
	{
		scale_vector3d(&aim_vector, result_velocity, &aim_vector);
		object_set_velocities(unit_index, &aim_vector, NULL);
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

bool unit_action_emit_ai_submit(long vehicle_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(vehicle_index);
	s_unit_action_state *action_state = unit_action_state_get(vehicle_index, unit);
	string_id seat_name;
	string_id state_name;
	bool result = false;

	match_assert(THIS_FILE, 5946, request->emit_ai.squad_index!=NONE);

	action_state->emit_ai_squad_index = request->emit_ai.squad_index;
	action_state->emit_ai_starting_location_index = request->emit_ai.starting_location_index;
	action_state->emit_ai_ticks = NONE;

	unit_animation_get_seat_and_state(vehicle_index, &seat_name, &state_name);

	if (state_name == _string_id_closing)
	{
		result = unit_action_vehicle_animation_submit(vehicle_index, _string_id_opening);
	}
	else
	{
		result = launch_emit_animation(vehicle_index, action_state);
	}

	if (result)
	{
		action_state->executing_actions.set(_unit_action_emit_ai, true);
	}

	return result;
}

bool unit_action_berserk_submit(long unit_index, unit_action_request const *request)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);
	bool success = false;

	unit_action_state->berserk_ticks = 0;

	if (unit_animation_set_seat_and_state(unit_index, _string_id_berserk, _string_id_berserk, k_unit_interpolation_time_medium, 0))
	{
		success = true;
	}
	else if (unit_animation_set_seat_and_state(unit_index, _string_id_combat, _string_id_berserk, k_unit_interpolation_time_medium, 0))
	{
		success = true;
	}

	if (success)
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 6057, unit)->object.animation_manager);
		c_animation_channel const *animation_channel = animation_manager->get_animation_channel();
		real primary_key_time;

		match_assert(THIS_FILE, 6061, animation_channel);

		primary_key_time = animation_channel->get_primary_key_time();

		if (primary_key_time >= 0.0f)
		{
			unit_action_state->berserk_ticks = game_seconds_to_ticks_round(primary_key_time);
		}
		else
		{
			real animation_duration = animation_channel->get_animation_duration();

			unit_action_state->berserk_ticks = game_seconds_to_ticks_round(animation_duration / 3.0f);
		}
	}

	unit_action_state->executing_actions.set(_unit_action_berserk, true);

	return true;
}

/* empty in the tools */

void unit_action_deploy_turret_finished(long unit_index, long action_type)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *action_state = unit_action_state_get(unit_index, unit);

	if (!action_state->turret_deployed)
	{
		deploy_turret(unit_index);
	}
}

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

__declspec(noinline) void unit_align_facing_to_aiming(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	real_vector2d aiming_alignment = *(real_vector2d *)&unit->unit.aiming_vector;

	if (normalize2d(&aiming_alignment) > 0.0f)
	{
		unit_align_facing(unit_index, &aiming_alignment);
	}
}

bool unit_action_set_posture(long unit_index, e_unit_posture posture_index, string_id mode_name, real_point3d const *position, real_vector3d const *alignment)
{
	return unit_action_set_posture(unit_index, posture_index, _string_id_enter, mode_name, position, alignment);
}

bool unit_action_set_posture(long unit_index, e_unit_posture posture_index, string_id state_name, string_id mode_name, real_point3d const *position, real_vector3d const *alignment)
{
	bool result = false;
	unit_datum *unit = unit_get(unit_index);
	s_unit_action_state *unit_action_state = unit_action_state_get(unit_index, unit);

	match_assert(THIS_FILE, 6448, posture_index>_unit_posture_none && posture_index<k_unit_posture_count);

	result = unit_animation_set_seat_and_state(unit_index, mode_name, state_name, k_unit_interpolation_time_short, 0);

	if (!result)
	{
		result = unit_animation_set_seat_and_state(unit_index, mode_name, _string_id_idle, k_unit_interpolation_time_short, 0);
	}

	if (result)
	{
		object_stop_having_parent(unit_index);

		if (unit->object.object_identifier.get_type() != _object_type_biped)
		{
			if (unit->object.physics_flags.test(_object_connected_to_physics_bit))
			{
				object_disconnect_from_physics(unit_index);
				object_set_velocities(unit_index, global_zero_vector3d, global_zero_vector3d);
			}

			object_set_position(unit_index, position, alignment, global_up3d, NULL);
		}
		else
		{
			real_matrix4x3 object_matrix;
			real_vector3d alignment2d = *alignment;

			alignment2d.k = 0.0f;
			object_get_world_matrix(unit_index, &object_matrix);
			biped_enter_posture_physics(unit_index, position);

			if (normalize3d(&alignment2d) > 0.0f)
			{
				object_set_position(unit_index, NULL, &alignment2d, global_up3d, NULL);
			}

			{
				long original_node_orientation_count;
				real_point3d new_position;
				real_quaternion new_orientation;
				real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(unit_index, unit, &match_assert_return(THIS_FILE, 6513, unit)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);
				real_matrix4x3 new_object_matrix;
				real_quaternion object_orientation;
				real_quaternion new_object_orientation_inverse;

				match_assert(THIS_FILE, 6502, MODEL_ROOT_NODE_INDEX<original_node_orientation_count);

				matrix4x3_from_point_and_vectors(&new_object_matrix, position, alignment, global_up3d);
				matrix4x3_transform_point(&object_matrix, &original_node_orientations[MODEL_ROOT_NODE_INDEX].translation, &new_position);
				matrix4x3_inverse_transform_point(&new_object_matrix, &new_position, &new_position);
				matrix4x3_rotation_to_quaternion(&object_matrix, &object_orientation);
				matrix4x3_rotation_to_quaternion(&new_object_matrix, &new_object_orientation_inverse);
				quaternion_inverse(&new_object_orientation_inverse);
				quaternions_multiply(&object_orientation, &original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation, &new_orientation);
				quaternions_multiply(&new_object_orientation_inverse, &new_orientation, &new_orientation);
				original_node_orientations[MODEL_ROOT_NODE_INDEX].translation = new_position;
				original_node_orientations[MODEL_ROOT_NODE_INDEX].rotation = new_orientation;
			}
		}

		unit_action_state->posture = posture_index;
	}

	return result;
}

bool unit_weapon_in_overheated_loop(long unit_index, long weapon_slot)
{
	bool overheated = false;
	long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_set.weapon_indices[weapon_slot]);

	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		overheated = weapon->weapon.flags.test(_weapon_overheated_bit) && !weapon->weapon.flags.test(_weapon_overheated_exit_bit);
	}

	return overheated;
}
