#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cutscene/cinematics.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_grief.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_training.h"
#include "game/player_training_definitions.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/motion_sensor.h"
#include "interface/new_hud.h"
#include "interface/new_hud_draw.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/online/voice_xbox.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"
#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\player_training.cpp"

#define HUD_SCREEN_SCALE new_hud_screen_scale

enum
{
	_player_training_flashlight = 0,
	_player_training_crouch,
	_player_training_look_stick_long,
	_player_training_vehicle_driving_long,
	_player_training_exit_stationary_vehicle_passenger,
	_player_training_activate_device_hold,
	_player_training_enter_vehicle_hold,
	_player_training_weapon_swap_hold,
	_player_training_dual_wield_hold,
	_player_training_fire_both_weapons,
	_player_training_vehicle_look_stick,
	_player_training_vehicle_move_stick,
	_player_training_look_stick,
	_player_training_move_stick,
	_player_training_unzoom,
	_player_training_primary_trigger,
	_player_training_zoom,
	_player_training_grenades,
	_player_training_melee_attack,
	_player_training_rear_melee,
	_player_training_board_vehicle,
	_player_training_shields_recharging_take_cover,
	_player_training_low_shields_take_cover,
	_player_training_reload_when_safe,
	_player_training_warthog_slide,
	_player_training_ghost_guns,
	_player_training_banshee_boost,
	_player_training_banshee_bomb,
	_player_training_ghost_boost,
	_player_training_banshee_trick,
	_player_training_team_chat,
	_player_training_stealth,
	k_player_training_count
};

enum
{
	_player_training_state_idle = 0,
	_player_training_state_triggered_predisplay,
	_player_training_state_triggered_display,
	_player_training_state_untriggered_display,
	_player_training_state_postdisplay,
	_player_training_state_complete,
	k_player_training_state_count
};

enum
{
	_scripted_training_flashlight_bit = 0,
	_scripted_training_crouch_bit,
	_scripted_training_stealth_bit,
	k_scripted_training_count
};

enum
{
	_player_training_not_in_multiplayer_bit = 0,
	k_player_training_flag_count
};

enum
{
	_player_training_vehicle_type_none = 0,
	_player_training_vehicle_type_warthog,
	_player_training_vehicle_type_warthog_turret,
	_player_training_vehicle_type_ghost,
	_player_training_vehicle_type_banshee,
	_player_training_vehicle_type_tank,
	_player_training_vehicle_type_wraith,
	k_player_training_vehicle_type_count
};

enum
{
	k_maximum_training_completion_count = 3,
	k_hold_fails_before_training = 3
};

enum e_training_data_save
{
	_training_data_save_to_profile_only = 0,
	_training_data_save_to_profile_and_disk
};

/* ---------- types */

class c_hold_watcher
{
public:
	void check_action(long user_index, player_action const *action);

	word m_current_interaction_type;
	long m_current_interaction_object_index;
	word m_primary_hold_fails;
	word m_secondary_hold_fails;
	word m_current_interaction_flags;
};

class c_recent_actions
{
public:
	void submit_action(long action_index, bool result);
	bool did_player_recently_perform_action(long action_index, long max_time_ago);

private:
	static long const k_recent_action_count = 4;

	struct s_recent_action
	{
		long time;
		word action;
		word result;
	};

	long action_replace_index(void);

	s_recent_action m_recent_actions[k_recent_action_count];
};

struct s_player_training_state
{
	word state;
	short timer;
};

struct s_player_training_user
{
	s_player_training_state training_state[k_player_training_count];
	long current_active_training_index;
	long current_active_training_display_time;
	player_action current_action;
	player_action previous_action;
	c_hold_watcher hold_watcher;
	c_recent_actions recent_actions;
	s_player_training_profile_data user_profile_data;
	long profile_index;
	byte scripted_training;
	byte recently_touched_device_timer;
	byte recently_switched_weapons_timer;
	byte recently_switched_weapons_count;
	byte recent_grenade_kill_timer;
	byte recent_melee_kill_timer;
	byte recent_weapon_kill_timer;
	byte recent_grenade_pickup_timer;
	byte unknown19C;
	bool training_is_dirty_and_should_be_saved_to_disk_on_map_dispose;
	union
	{
		struct
		{
			bool initialized;
			real initial_yaw;
			real initial_pitch;
			bool enough_right;
			bool enough_left;
		} look_stick;
		struct
		{
			bool initialized;
			real_point3d initial_origin;
		} move_stick;
		struct
		{
			bool initialized;
			long zoom_ticks;
		} zoom;
	} runtime_data;
};

struct s_player_training_globals
{
	s_player_training_user users[k_number_of_users];
	string_id scripted_training_string;
	bool show_scripted_training_string;
	bool player_training_enabled;
};

/* ---------- prototypes */

void player_training_profile_data_set_completion_count(s_player_training_profile_data *data, long training_index, long value);
long player_training_profile_data_get_completion_count(s_player_training_profile_data const *data, long training_index);

static bool training_is_completed(long user_index, long training_index);
bool training_is_triggerable(long user_index, long training_index);
bool training_is_satisfied(long user_index, long training_index);
static bool training_can_be_satisfied_when_not_triggered(long user_index, long training_index);
s_player_training_entry_data *get_player_training_entry_data(long training_index);
bool increment_training_completion(long training_index, s_player_training_user *user_data, s_player_training_entry_data const *training_data, s_player_training_state *training_state);
char *player_training_get_debug_string(long training_index);
bool unit_in_driving_seat(long unit_index, long desired_vehicle_type, bool any_valid_vehicle_type);

/* ---------- globals */

s_player_training_globals *player_training_globals;
bool player_training_debug;
bool player_training_disable = true;

long const c_recent_actions::k_recent_action_count;

/* ---------- code */

long player_training_profile_data_get_completion_count(s_player_training_profile_data const *data, long training_index)
{
	match_assert(THIS_FILE, 347, data);
	match_assert(THIS_FILE, 348, training_index>=0 && training_index<k_player_training_count);

	long result = 0;
	bool low_bit = TEST_BIT(data->training_blob_bitvector_low, training_index);
	bool high_bit = TEST_BIT(data->training_blob_bitvector_high, training_index);

	result = (low_bit ? 1 : 0) + (high_bit ? 2 : 0);
	return result;
}

void player_training_initialize(void)
{
	player_training_globals = (s_player_training_globals *)game_state_malloc("player training globals", "globals", sizeof(s_player_training_globals));
}

void player_training_examine_action(long player_index, player_action const *action)
{
	player_datum *player = player_get(player_index);
	long user_index = player->user_index;

	if (user_index != NONE)
	{
		player_training_globals->users[user_index].previous_action = player_training_globals->users[user_index].current_action;
		player_training_globals->users[user_index].current_action = *action;

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);

			if (unit->unit.parent_seat_index == NONE
				&& action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] != NONE
				&& action->desired_weapon_set.weapon_indices[_unit_weapon_set_primary] != unit->unit.desired_weapon_set.weapon_indices[_unit_weapon_set_primary])
			{
				player_training_globals->users[user_index].recently_switched_weapons_count++;
				player_training_globals->users[user_index].recently_switched_weapons_timer = 2 * game_tick_rate();
			}
		}

		player_training_globals->users[user_index].hold_watcher.check_action(user_index, action);
	}
}

void player_training_update_player(long player_index)
{
	player_datum *player = player_get(player_index);
	long user_index = player->user_index;
	bool playing_campaign_on_hard_or_impossible = game_is_campaign()
		&& (game_difficulty_level_get() == _campaign_difficulty_level_impossible || game_difficulty_level_get() == _campaign_difficulty_level_hard);

	if (user_index != NONE && (!player_training_disable || player_training_globals->player_training_enabled) && !playing_campaign_on_hard_or_impossible)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];
		long training_index;
		long new_training_index = user_data->current_active_training_index;

		if (user_data->recently_touched_device_timer > 0)
		{
			user_data->recently_touched_device_timer--;
		}

		if (user_data->recently_switched_weapons_timer > 0)
		{
			user_data->recently_switched_weapons_timer--;

			if (user_data->recently_switched_weapons_timer == 0)
			{
				user_data->recently_switched_weapons_count = 0;
			}
		}

		if (user_data->recent_grenade_kill_timer > 0)
		{
			user_data->recent_grenade_kill_timer--;
		}

		if (user_data->recent_melee_kill_timer > 0)
		{
			user_data->recent_melee_kill_timer--;
		}

		if (user_data->recent_weapon_kill_timer > 0)
		{
			user_data->recent_weapon_kill_timer--;
		}

		if (user_data->recent_grenade_pickup_timer > 0)
		{
			user_data->recent_grenade_pickup_timer--;
		}

		for (training_index = 0; training_index < k_player_training_count; training_index++)
		{
			s_player_training_state *training_state = &user_data->training_state[training_index];

			switch (training_state->state)
			{
			case _player_training_state_idle:
				if ((new_training_index == NONE || new_training_index > training_index || training_index == _player_training_stealth)
					&& training_is_triggerable(user_index, training_index))
				{
					new_training_index = training_index;
				}
				break;

			case _player_training_state_triggered_predisplay:
				break;

			case _player_training_state_triggered_display:
				break;

			case _player_training_state_untriggered_display:
				break;

			case _player_training_state_postdisplay:
				training_state->timer--;

				if (training_state->timer <= 0)
				{
					training_state->timer = 0;
					training_state->state = _player_training_state_idle;
				}
				break;
			}
		}

		if (new_training_index != NONE)
		{
			s_player_training_entry_data *training_data = get_player_training_entry_data(new_training_index);
			s_player_training_state *training_state = &user_data->training_state[new_training_index];

			if (new_training_index != user_data->current_active_training_index)
			{
				if (user_data->current_active_training_index != NONE)
				{
					s_player_training_state *old_training_state = &user_data->training_state[user_data->current_active_training_index];

					old_training_state->timer = 0;
					old_training_state->state = _player_training_state_idle;
				}

				user_data->current_active_training_index = new_training_index;
				user_data->current_active_training_display_time = 0;
			}

			switch (training_state->state)
			{
			case _player_training_state_idle:
				training_state->state = _player_training_state_triggered_predisplay;
				training_state->timer = training_data ? game_seconds_to_ticks_round(training_data->display_delay) : 0;
				break;

			case _player_training_state_triggered_predisplay:
				if (training_is_satisfied(user_index, new_training_index))
				{
					increment_training_completion(new_training_index, user_data, training_data, training_state);
					user_data->current_active_training_index = NONE;
				}
				else if (training_is_triggerable(user_index, new_training_index))
				{
					training_state->timer--;

					if (training_state->timer <= 0)
					{
						training_state->state = _player_training_state_triggered_display;
						training_state->timer = 0;
					}
				}
				else
				{
					training_state->state = _player_training_state_idle;
					training_state->timer = 0;
					user_data->current_active_training_index = NONE;
				}
				break;

			case _player_training_state_triggered_display:
				user_data->current_active_training_display_time++;

				if (training_is_satisfied(user_index, new_training_index))
				{
					increment_training_completion(new_training_index, user_data, training_data, training_state);
					user_data->current_active_training_index = NONE;
					user_data->current_active_training_display_time = 0;
				}
				else if (!training_is_triggerable(user_index, new_training_index))
				{
					training_state->state = _player_training_state_untriggered_display;
					training_state->timer = training_data ? game_seconds_integer_to_ticks(training_data->dissapear_delay) : 0;
				}
				break;

			case _player_training_state_untriggered_display:
				user_data->current_active_training_display_time++;

				if (training_is_satisfied(user_index, new_training_index))
				{
					increment_training_completion(new_training_index, user_data, training_data, training_state);
					user_data->current_active_training_index = NONE;
					user_data->current_active_training_display_time = 0;
				}
				else if (training_is_triggerable(user_index, new_training_index))
				{
					training_state->state = _player_training_state_triggered_display;
					training_state->timer = 0;
				}
				else
				{
					training_state->timer--;

					if (training_state->timer <= 0)
					{
						training_state->timer = 0;
						training_state->state = _player_training_state_idle;
						user_data->current_active_training_index = NONE;
						user_data->current_active_training_display_time = 0;
					}
				}
				break;

			case _player_training_state_postdisplay:
				training_state->timer--;

				if (training_state->timer <= 0)
				{
					training_state->timer = 0;
					training_state->state = _player_training_state_idle;
				}
				break;
			}
		}

		for (training_index = 0; training_index < k_player_training_count; training_index++)
		{
			if (training_index != user_data->current_active_training_index
				&& !training_is_completed(user_index, training_index)
				&& training_can_be_satisfied_when_not_triggered(user_index, training_index)
				&& training_is_satisfied(user_index, training_index))
			{
				s_player_training_entry_data *training_data = get_player_training_entry_data(training_index);
				s_player_training_state *training_state = &user_data->training_state[training_index];

				increment_training_completion(training_index, user_data, training_data, training_state);
			}
		}
	}
}

void player_training_unit_submitted_action(long player_index, long unit_index, long action_index, bool action_result)
{
	player_datum *player = player_get(player_index);

	if (player->user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[player->user_index];

		user_data->recent_actions.submit_action(action_index, action_result);
	}
}

inline void c_recent_actions::submit_action(long action_index, bool result)
{
	long target_index = action_replace_index();

	m_recent_actions[target_index].time = game_time_get();
	m_recent_actions[target_index].action = action_index;
	m_recent_actions[target_index].result = result;
}

inline long c_recent_actions::action_replace_index(void)
{
	long replace_index = 0;
	long replace_time = m_recent_actions[0].time;

	for (long other_index = 1; other_index < k_recent_action_count; other_index++)
	{
		if (m_recent_actions[other_index].time < replace_time)
		{
			replace_index = other_index;
			replace_time = m_recent_actions[other_index].time;
		}
	}

	return replace_index;
}

void player_training_activate_flashlight(void)
{
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			long training_user_index = player_get(player_index)->user_index;

			if (training_user_index != NONE)
			{
				s_player_training_user *user_data = &player_training_globals->users[training_user_index];

				SET_BIT(user_data->scripted_training, _scripted_training_flashlight_bit, true);
			}
		}
	}
}

void player_training_activate_crouch(void)
{
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			long training_user_index = player_get(player_index)->user_index;

			if (training_user_index != NONE)
			{
				s_player_training_user *user_data = &player_training_globals->users[training_user_index];

				SET_BIT(user_data->scripted_training, _scripted_training_crouch_bit, true);
			}
		}
	}
}

void player_training_activate_stealth(void)
{
	for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
	{
		long player_index = player_index_from_user_index(user_index);

		if (player_index != NONE)
		{
			long training_user_index = player_get(player_index)->user_index;

			if (training_user_index != NONE)
			{
				s_player_training_user *user_data = &player_training_globals->users[training_user_index];

				SET_BIT(user_data->scripted_training, _scripted_training_stealth_bit, true);
			}
		}
	}
}

static bool training_is_completed(long user_index, long training_index)
{
	bool complete = false;

	match_assert(THIS_FILE, 1122, user_index!=NONE);

	if (user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];

		complete = player_training_profile_data_get_completion_count(&user_data->user_profile_data, training_index) == k_maximum_training_completion_count;
	}

	return complete;
}

inline bool c_recent_actions::did_player_recently_perform_action(long action_index, long max_time_ago)
{
	long stored_index;
	long current_time = game_time_get();
	bool result = false;

	for (stored_index = 0; stored_index < k_recent_action_count; stored_index++)
	{
		if (m_recent_actions[stored_index].action == action_index && current_time - m_recent_actions[stored_index].time < max_time_ago)
		{
			result = true;
			break;
		}
	}

	return result;
}

static bool training_can_be_satisfied_when_not_triggered(long user_index, long training_index)
{
	bool can_be_satisfied_when_not_triggered = false;

	switch (training_index)
	{
	case _player_training_primary_trigger:
	case _player_training_grenades:
	case _player_training_melee_attack:
	case _player_training_reload_when_safe:
	case _player_training_team_chat:
		can_be_satisfied_when_not_triggered = true;
		break;
	}

	return can_be_satisfied_when_not_triggered;
}

void c_hold_watcher::check_action(long user_index, player_action const *action)
{
	if (action->action_context.interaction.type != m_current_interaction_type
		|| action->action_context.interaction.object_index != m_current_interaction_object_index)
	{
		m_current_interaction_type = action->action_context.interaction.type;
		m_current_interaction_object_index = action->action_context.interaction.object_index;
		m_current_interaction_flags = action->action_context.interaction.pick_up_flags;
		m_primary_hold_fails = 0;
		m_secondary_hold_fails = 0;
	}

	if (m_current_interaction_type == _player_interaction_pick_up_weapon
		|| m_current_interaction_type == _player_interaction_touch_device
		|| m_current_interaction_type == _player_interaction_evict_from_vehicle
		|| m_current_interaction_type == _player_interaction_enter_vehicle
		|| m_current_interaction_type == _player_interaction_board_vehicle)
	{
		if (TEST_BIT(action->action_flags, _player_action_primary_release_bit))
		{
			m_primary_hold_fails++;
		}
	}
}

s_player_training_entry_data *get_player_training_entry_data(long training_index)
{
	s_player_training_entry_data *result = NULL;

	if (hud_globals && training_index >= 0 && training_index < hud_globals->player_training_data.count)
	{
		result = TAG_BLOCK_GET_ELEMENT(&hud_globals->player_training_data, training_index, s_player_training_entry_data);
	}

	return result;
}

/* the name is a guess; in the game user_interface_text.cpp calls it for the icons of the buttons */

bool increment_training_completion(long training_index, s_player_training_user *user_data, s_player_training_entry_data const *training_data, s_player_training_state *training_state)
{
	long current_completion_count = player_training_profile_data_get_completion_count(&user_data->user_profile_data, training_index);
	bool completion_reached = false;

	if (training_index == _player_training_shields_recharging_take_cover)
	{
		s_player_training_entry_data *low_shields_training_data = get_player_training_entry_data(_player_training_low_shields_take_cover);
		s_player_training_state *low_shields_training_state = &user_data->training_state[_player_training_low_shields_take_cover];

		increment_training_completion(_player_training_low_shields_take_cover, user_data, low_shields_training_data, low_shields_training_state);
	}

	if (!training_data)
	{
		console_printf("increment training completion: training %d has no data", training_index);
		training_state->state = _player_training_state_postdisplay;
		training_state->timer = game_seconds_integer_to_ticks(5);
	}
	else if (training_data->display_count == 0 || training_data->display_count > k_maximum_training_completion_count)
	{
		console_printf("increment training completion: training %d is infinite", training_index);
		training_state->state = _player_training_state_postdisplay;
		training_state->timer = game_seconds_integer_to_ticks(training_data->redisplay_delay);
	}
	else if (current_completion_count + 1 >= training_data->display_count)
	{
		completion_reached = true;
		training_state->state = _player_training_state_complete;
		training_state->timer = 0;
		player_training_profile_data_set_completion_count(&user_data->user_profile_data, training_index, k_maximum_training_completion_count);
		console_printf("increment training completion: training %d is now finished (%d times)", training_index, current_completion_count + 1);
	}
	else
	{
		training_state->state = _player_training_state_postdisplay;
		training_state->timer = game_seconds_integer_to_ticks(training_data->redisplay_delay);
		player_training_profile_data_set_completion_count(&user_data->user_profile_data, training_index, current_completion_count + 1);
		console_printf("increment training completion: training %d completed %d times", training_index, current_completion_count + 1);
	}

	return completion_reached;
}

char *player_training_get_debug_string(long training_index)
{
	char *event_names[k_player_training_count] =
	{
		"flashlight",
		"crouch",
		"look_stick_long",
		"vehicle driving long",
		"exit stationary vehicle passenger",
		"activate_device_hold",
		"enter_vehicle_hold",
		"weapon_swap_hold",
		"dual_wield_hold",
		"fire_both_weapons",
		"vehicle_look_stick",
		"vehicle_move_stick",
		"look_stick",
		"move_stick",
		"unzoom",
		"primary_trigger",
		"zoom",
		"grenades",
		"melee attack",
		"rear_melee",
		"board_vehicle",
		"recharging_take_cover",
		"low_shields_take_cover",
		"reload_when_safe",
		"warthog_slide",
		"ghost_guns",
		"banshee_boost",
		"banshee_bomb",
		"ghost_boost",
		"banshee_trick",
		"team chat",
		"stealth"
	};

	match_assert(THIS_FILE, 2338, training_index>=0 && training_index<k_player_training_count);

	return event_names[training_index];
}

bool unit_in_driving_seat(long unit_index, long desired_vehicle_type, bool any_valid_vehicle_type)
{
	unit_datum *unit = unit_get(unit_index);
	bool in_driving_seat = false;

	if (unit->object.parent_object_index != NONE
		&& unit->unit.parent_seat_index != NONE
		&& TEST_BIT(_object_mask_vehicle, object_get_type(unit->object.parent_object_index)))
	{
		vehicle_datum *vehicle = vehicle_get(unit->object.parent_object_index);
		::vehicle_definition *vehicle_def = vehicle_definition_get(vehicle->definition_index);
		match_assert(THIS_FILE, 2360, vehicle_def);

		unit_seat *vehicle_seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2361, vehicle_def)->unit.seats, unit->unit.parent_seat_index, unit_seat);

		if (vehicle_seat->flags.test(_unit_seat_driver_bit)
			&& (vehicle_def->vehicle.training_type == desired_vehicle_type
				|| any_valid_vehicle_type && vehicle_def->vehicle.training_type != _player_training_vehicle_type_none))
		{
			in_driving_seat = true;
		}
	}

	return in_driving_seat;
}

void player_training_device_touched(long device_index, long player_index)
{
	long user_index = player_get(player_index)->user_index;

	if (user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];

		user_data->recently_touched_device_timer = game_tick_rate();
	}
}

void player_training_notify_kill(long killing_player_index, long dead_object_index, byte damage_reporting_info)
{
	player_datum *player = player_get(killing_player_index);
	long user_index = player->user_index;
	object_datum *dead_object = object_get(dead_object_index);

	if (user_index != NONE && TEST_BIT(_object_mask_unit, dead_object->object.object_identifier.get_type()))
	{
		unit_datum *dead_unit = (unit_datum *)dead_object;

		if (game_team_is_enemy(player->configuration.team_index, dead_unit->unit.team_index))
		{
			s_player_training_user *user_data = &player_training_globals->users[user_index];
			byte damage_reporting_type = damage_reporting_info_get_type(damage_reporting_info);

			if (damage_reporting_type == _damage_reporting_type_frag_grenade || damage_reporting_type == _damage_reporting_type_plasma_grenade)
			{
				user_data->recent_grenade_kill_timer = game_tick_rate();
			}
			else if (damage_reporting_type == _damage_reporting_type_melee)
			{
				user_data->recent_melee_kill_timer = game_tick_rate();
			}
			else if (damage_reporting_type >= _damage_reporting_type_magnum_pistol && damage_reporting_type <= _damage_reporting_type_brute_plasma_rifle
				|| damage_reporting_type >= _damage_reporting_type_sentinel_beam && damage_reporting_type <= _damage_reporting_type_sentinel_rpg)
			{
				user_data->recent_weapon_kill_timer = game_tick_rate();
			}
		}
	}
}

void player_training_notify_grenade_pickup(long player_index)
{
	long user_index = player_get(player_index)->user_index;

	if (user_index != NONE)
	{
		s_player_training_user *user_data = &player_training_globals->users[user_index];

		user_data->recent_grenade_pickup_timer = game_tick_rate();
	}
}
