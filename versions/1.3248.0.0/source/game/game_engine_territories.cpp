#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_territories.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud.h"
#include "interface/new_hud_waypoints.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "render/render.h"
#include "render/render_submit.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_territories.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_territories.cpp"

#define TERRITORY_RING_HEIGHT 0.4f

enum
{
	k_territory_progress_maximum = 63,
	k_territory_progress_decay = 3
};

/* ---------- types */

class c_territories_engine :
	public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual bool initialize_for_new_round() const;
	virtual void player_activated(long player_index) const;
	virtual void player_changed_indices(long old_player_index, long new_player_index) const;
	virtual void player_changed_teams(long player_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual bool allow_weapon_pickup(long player_index, long weapon_index) const;
	virtual void update() const;
	virtual void multiplayer_weapon_register(long weapon_index) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual void build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const;
	virtual bool test_flag(long flag) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
	virtual long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, long available_characters_to_write) const;
};

/* ---------- globals */

s_territories_globals *territories_globals;
c_territories_engine internal_territories_engine;
c_game_engine *territories_engine = &internal_territories_engine;

/* ---------- code */

bool c_territories_engine::allow_weapon_pickup(long player_index, long weapon_index) const
{
	bool allow_pick_up = true;

	if (TEST_BIT(_object_mask_weapon, object_get_type(weapon_index)) && weapon_get_multiplayer_type(weapon_index) == _weapon_multiplayer_type_ctf_flag)
	{
		allow_pick_up = false;
	}

	return allow_pick_up;
}
