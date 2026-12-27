#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_juggernaut.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud_waypoints.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_juggernaut.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_juggernaut.cpp"

/* ---------- types */

class c_juggernaut_engine :
	public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void player_added(long player_index) const;
	virtual void player_activated(long player_index) const;
	virtual void player_left(long player_index) const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual void update() const;
	virtual real get_desired_player_speed(long player_index) const;
	virtual bool team_is_enemy(short our_team, short other_team) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual bool test_flag(long flag) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual long get_player_state_index(long player_index, bool *state_is_overridable) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

/* ---------- prototypes */

void player_set_juggernaut_status(long player_index, bool juggernaut);
void compute_juggernaut_team_bitvector(void);

/* ---------- globals */

s_juggernaut_globals *juggernaut_globals;
c_juggernaut_engine internal_juggernaut_engine;
c_game_engine *juggernaut_engine = &internal_juggernaut_engine;

/* ---------- public code */

void c_juggernaut_engine::player_activated(long player_index) const
{
	if (!game_is_predicted())
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(_game_engine_event_type_juggernaut, _game_engine_juggernaut_event_game_start, &event_data);
		event_data.audience_player_index = player_index;
		game_engine_send_event(&event_data);
	}
}

real c_juggernaut_engine::get_desired_player_speed(long player_index) const
{
	real speed = 1.0f;

	if (player_is_juggernaut(player_index))
	{
		switch (current_game_variant()->game_engine_variant.juggernaut.juggernaut_movement_speed)
		{
		case _juggernaut_movement_speed_slow:
			speed = 0.75f;
			break;
		case _juggernaut_movement_speed_normal:
			speed = 1.0f;
			break;
		case _juggernaut_movement_speed_fast:
			speed = 1.5f;
			break;
		}
	}

	return speed;
}

bool c_juggernaut_engine::team_is_enemy(short our_team, short other_team) const
{
	bool enemy;

	if (our_team == other_team)
	{
		enemy = false;
	}
	else if (juggernaut_globals->juggernaut_team_flags == 0)
	{
		enemy = true;
	}
	else
	{
		enemy = TEST_BIT(juggernaut_globals->juggernaut_team_flags, our_team) | TEST_BIT(juggernaut_globals->juggernaut_team_flags, other_team);
	}

	return enemy;
}

bool c_juggernaut_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (player_is_juggernaut(player_index))
	{
		if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_active_camo_bit);
		}
		if (trait == _game_trait_extra_damage)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_extra_damage_bit);
		}
		if (trait == _game_trait_damage_resistant)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.juggernaut.flags, _juggernaut_variant_damage_resistant_bit);
		}
	}
	else
	{
		result = c_game_engine::test_trait(player_index, trait);
	}

	return result;
}

long c_juggernaut_engine::get_player_state_index(long player_index, bool *state_is_overridable) const
{
	long state_index = NONE;

	*state_is_overridable = true;
	if (player_is_juggernaut(player_index))
	{
		state_index = _game_engine_status_you_are_juggernaut;
	}

	return state_index;
}

bool player_is_juggernaut(long player_index)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	bool juggernaut = TEST_BIT(juggernaut_globals->juggernaut_player_flags, player_absolute_index);

	return juggernaut;
}

/* ---------- private code */

void player_set_juggernaut_status(long player_index, bool juggernaut)
{
	long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	match_assert(THIS_FILE, 696, !game_is_predicted());

	if (juggernaut)
	{
		s_game_engine_event_data event_data;

		console_printf("player %d became a juggernaut\n", player_index & 0xff);
		game_engine_initialize_event(_game_engine_event_type_juggernaut, _game_engine_juggernaut_event_new_juggernaut, &event_data);
		event_data.cause_player_index = player_index;
		game_engine_send_event(&event_data);
	}
	else
	{
		console_printf("player %d is no longer a juggernaut\n", player_index & 0xff);
	}

	SET_BIT(juggernaut_globals->juggernaut_player_flags, player_absolute_index, juggernaut);
	simulation_action_game_engine_globals_update(FLAG(_simulation_juggernaut_update_juggernaut_bit));
	compute_juggernaut_team_bitvector();
}
