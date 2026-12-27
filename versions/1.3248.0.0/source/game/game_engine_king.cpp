#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_king.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/random_math.h"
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
#include "simulation/game_interface/simulation_game_engine_king.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_king.cpp"

/* ---------- types */

struct s_rendered_geometry;

class c_king_engine :
	public c_game_engine
{
public:
	virtual bool initialize_for_new_map() const;
	virtual bool initialize_for_new_round() const;
	virtual void player_activated(long player_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual void update() const;
	virtual void score_header_string(c_static_wchar_string<512> *text) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual void build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
};

/* ---------- prototypes */

void king_hill_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
void get_hill_color(long player_index, real_rgb_color *color);

/* ---------- globals */

s_king_globals *king_globals;
c_king_engine internal_king_engine;
c_game_engine *king_engine = &internal_king_engine;

static short king_hill_count;
static short king_hill_indices[k_maximum_hills];

/* ---------- code */

void c_king_engine::player_activated(long player_index) const
{
	s_game_engine_event_data event_data;

	game_engine_initialize_event(_game_engine_event_type_king, _game_engine_king_event_game_start, &event_data);
	event_data.audience_player_index = player_index;
	game_engine_send_event(&event_data);
}

void c_king_engine::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const
{
	king_globals->hill.build_starting_location_influencers(player_index, influencers);
}

void king_hill_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	c_king_hill *hill = &king_globals->hill;

	if (hill->valid())
	{
		real_rgb_color color;

		get_hill_color(player_index_from_user_index(render.user_index), &color);
		game_engine_render_ring(shader_index, part_index, level_of_detail, layer_index, pass_index, user_data, geometry, &hill->m_points[0], k_maximum_hill_points, &hill->m_center, hill->m_radius, hill->m_perimeter, &color, 0.8f);
	}
}

bool c_king_hill::valid()
{
	return m_netpoint_count >= 4 && (m_netpoint_count & 1) == 0;
}

void c_king_hill::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers)
{
	if (valid())
	{
		build_dynamic_spawn_zone(&m_center, _dynamic_spawn_zone_hill_exclusion, influencers);
		build_dynamic_spawn_zone(&m_center, _dynamic_spawn_zone_hill_inclusion, influencers);
	}
}
