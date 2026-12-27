#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game_engine_internal.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_medic.cpp"

struct s_medic_engine_state_data
{
	s_game_engine_state_data global_state;
	short team_values[k_multiplayer_team_count];
};

enum
{
	_simulation_medic_update_team_values_bit = k_simulation_game_engine_update_flag_count
};

struct s_medic_globals
{
	c_static_array<short, k_multiplayer_team_count> team_values;
};

extern s_medic_globals *medic_globals;

class c_medic_engine : public c_game_engine
{
public:
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

#pragma push_macro("memset")
#undef memset

void c_medic_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_medic_engine_state_data *medic_state_data = (s_medic_engine_state_data *)state_data;

	match_assert(THIS_FILE, 694, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 695, state_data);

	memset(medic_state_data, 0, sizeof(s_medic_engine_state_data));
	build_global_baseline(&medic_state_data->global_state);
}

#pragma pop_macro("memset")

void c_medic_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_medic_engine_state_data *medic_state_data = (s_medic_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 714, update_mask);
	match_assert(THIS_FILE, 715, *update_mask!=0);
	match_assert(THIS_FILE, 716, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 717, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		build_global_update(global_update_mask, &actual_update_mask, &medic_state_data->global_state);
	}

	if (TEST_BIT(*update_mask, _simulation_medic_update_team_values_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (medic_state_data->team_values[team_index] != medic_globals->team_values[team_index])
			{
				medic_state_data->team_values[team_index] = medic_globals->team_values[team_index];
				SET_BIT(actual_update_mask, _simulation_medic_update_team_values_bit, true);
			}
		}
	}

	*update_mask = actual_update_mask;
}

bool c_medic_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_medic_engine_state_data const *medic_state_data = (s_medic_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 754, update_mask!=0);
	match_assert(THIS_FILE, 755, state_data_size==sizeof(struct s_medic_engine_state_data));
	match_assert(THIS_FILE, 756, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = apply_global_update(global_update_mask, &medic_state_data->global_state);
		update_success = update_success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_medic_update_team_values_bit))
	{
		for (long team_index = 0; team_index < game_engine_globals->active_teams; team_index++)
		{
			if (medic_globals->team_values[team_index] != medic_state_data->team_values[team_index])
				medic_globals->team_values[team_index] = medic_state_data->team_values[team_index];
		}
	}

	return update_success;
}
