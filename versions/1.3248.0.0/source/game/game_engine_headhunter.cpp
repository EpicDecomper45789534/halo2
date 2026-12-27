#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "items/items.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_engine_headhunter.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_headhunter.cpp"

extern s_headhunter_globals *headhunter_globals;

class c_headhunter_engine : public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual void player_changed_indices(long player_old_index, long player_new_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void player_update(long player_index) const;
	virtual void update() const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual bool test_flag(long flag) const;
	virtual bool should_purge_multiplayer_item(long item_index) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

/* ---------- prototypes */

static void headhunter_drop_head(long player_index);

/* ---------- code */

bool c_headhunter_engine::should_purge_multiplayer_item(long item_index) const
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 311, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 312, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);
	item_datum *item = item_get(item_index);

	return item->item.last_relevant_time < game_time_get() - game_seconds_to_ticks_round(constants->head_lifetime);
}

void c_headhunter_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	player_datum *dead_player = player_get(dead_player_index);

	dead_player->multiplayer.consecutive_heads = 0;
	if (!TEST_BIT(dead_player->flags, _player_left_game_bit))
	{
		headhunter_drop_head(dead_player_index);

		if (friendly_fire)
		{
			if (killing_player_index == dead_player_index)
			{
				game_engine_adjust_player_score(killing_player_index, -1);
			}
			else
			{
				game_engine_adjust_player_score(killing_player_index, -2);
			}
		}
	}
}

static void headhunter_drop_head(long player_index)
{
	player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 379, !game_is_predicted());

	if (player->unit_index != NONE)
	{
		real_point3d position;
		long head_definition_index;

		object_get_origin(player->unit_index, &position);
		head_definition_index = game_engine_get_game_object_definition_index(_game_engine_game_object_ball);

		if (head_definition_index == NONE)
		{
			error(_error_silent, "### failed to find the head object");
		}
		else
		{
			object_placement_data data;
			long head_index;

			object_placement_data_new(&data, head_definition_index, player->unit_index, NULL);
			head_index = object_new(&data);
			item_mark_relevance(head_index);

			if (head_index != NONE)
			{
				object_datum *head = object_get(head_index);

				head->object.head_team_index = player->configuration.team_index;
				unit_toss_item(player->unit_index, head_index, _string_id_empty_string, 2.0f);
				simulation_action_object_create(head_index);
			}
			else
			{
				error(_error_silent, "### failed to get a head in life!!");
			}
		}
	}

	player->multiplayer.consecutive_heads = 0;
}

#pragma push_macro("memset")
#undef memset

void c_headhunter_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_headhunter_engine_state_data *headhunter_state_data = (s_headhunter_engine_state_data *)state_data;

	match_assert(THIS_FILE, 432, state_data_size==sizeof(struct s_headhunter_engine_state_data));
	match_assert(THIS_FILE, 433, state_data);

	memset(headhunter_state_data, 0, sizeof(s_headhunter_engine_state_data));
	build_global_baseline(&headhunter_state_data->global_state);
}

#pragma pop_macro("memset")

void c_headhunter_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_headhunter_engine_state_data *headhunter_state_data = (s_headhunter_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;

	match_assert(THIS_FILE, 454, update_mask);
	match_assert(THIS_FILE, 455, *update_mask!=0);
	match_assert(THIS_FILE, 456, state_data_size==sizeof(struct s_headhunter_engine_state_data));
	match_assert(THIS_FILE, 457, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);

	if (global_update_mask != 0)
	{
		build_global_update(global_update_mask, &actual_update_mask, &headhunter_state_data->global_state);
	}

	*update_mask = actual_update_mask;
}

bool c_headhunter_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_headhunter_engine_state_data const *headhunter_state_data = (s_headhunter_engine_state_data const *)state_data;
	bool update_success = true;

	match_assert(THIS_FILE, 482, update_mask!=0);
	match_assert(THIS_FILE, 483, state_data_size==sizeof(struct s_headhunter_engine_state_data));
	match_assert(THIS_FILE, 484, state_data);

	unsigned long global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count);
	bool global_success;

	if (global_update_mask != 0)
	{
		global_success = apply_global_update(global_update_mask, &headhunter_state_data->global_state);
		update_success = update_success && global_success;
	}

	return update_success;
}

long c_headhunter_engine::get_type() const
{
	return _game_engine_type_headhunter;
}

#pragma push_macro("memset")
#undef memset

bool c_headhunter_engine::initialize_for_new_map() const
{
	headhunter_globals = &game_engine_globals->headhunter_globals;
	memset(headhunter_globals, 0, sizeof(s_headhunter_globals));

	return true;
}

#pragma pop_macro("memset")

void c_headhunter_engine::player_changed_indices(long player_old_index, long player_new_index) const
{
}

void c_headhunter_engine::game_starting() const
{
}

void c_headhunter_engine::render(long player_index) const
{
}

void c_headhunter_engine::player_update(long player_index) const
{
}

void c_headhunter_engine::update() const
{
}

bool c_headhunter_engine::test_flag(long flag) const
{
	bool flag_value = false;

	switch (flag)
	{
	case _game_engine_show_kills_with_score_bit:
		flag_value = true;
		break;
	}

	return flag_value;
}

long c_headhunter_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_headhunter_engine_globals;
}

void c_headhunter_engine::promote_to_simulation_authority() const
{
}
