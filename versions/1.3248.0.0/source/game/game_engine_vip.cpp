#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game_engine_internal.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_vip.cpp"

struct s_vip_engine_state_data
{
	s_game_engine_state_data global_state;
	short team_values[k_multiplayer_team_count];
};

enum
{
	_simulation_vip_update_team_values_bit = k_simulation_game_engine_update_flag_count
};

struct s_vip_globals
{
	c_static_array<short, k_multiplayer_team_count> team_values;
};

extern s_vip_globals *vip_globals;

class c_vip_engine : public c_game_engine
{
public:
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

#pragma push_macro("memset")
#undef memset

void c_vip_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_vip_engine_state_data *vip_state_data = (s_vip_engine_state_data *)state_data;

	match_assert(THIS_FILE, 619, state_data_size==sizeof(struct s_vip_engine_state_data));
	match_assert(THIS_FILE, 620, state_data);

	memset(vip_state_data, 0, sizeof(s_vip_engine_state_data));
	build_global_baseline(&vip_state_data->global_state);
}

#pragma pop_macro("memset")

void c_vip_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_vip_engine_state_data *vip_state_data = (s_vip_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 639, update_mask);
	match_assert(THIS_FILE, 640, *update_mask!=0);
	match_assert(THIS_FILE, 641, state_data_size==sizeof(struct s_vip_engine_state_data));
	match_assert(THIS_FILE, 642, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		build_global_update(global_update_mask, &actual_update_mask, &vip_state_data->global_state);
	}

	if (TEST_BIT(*update_mask, _simulation_vip_update_team_values_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (vip_state_data->team_values[team_index] != vip_globals->team_values[team_index])
			{
				vip_state_data->team_values[team_index] = vip_globals->team_values[team_index];
				SET_BIT(actual_update_mask, _simulation_vip_update_team_values_bit, true);
			}
		}
	}

	*update_mask = actual_update_mask;
}

bool c_vip_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_vip_engine_state_data const *vip_state_data = (s_vip_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 679, update_mask!=0);
	match_assert(THIS_FILE, 680, state_data_size==sizeof(struct s_vip_engine_state_data));
	match_assert(THIS_FILE, 681, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = apply_global_update(global_update_mask, &vip_state_data->global_state);
		update_success = update_success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_vip_update_team_values_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (vip_globals->team_values[team_index] != vip_state_data->team_values[team_index])
				vip_globals->team_values[team_index] = vip_state_data->team_values[team_index];
		}
	}

	return update_success;
}
