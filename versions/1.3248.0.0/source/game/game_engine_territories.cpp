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

/* ---------- prototypes */

void get_territory_color(long player_index, long territory_index, real_rgb_color *color);
void territory_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long territory_index, s_rendered_geometry const *geometry);

/* ---------- globals */

s_territories_globals *territories_globals;
c_territories_engine internal_territories_engine;
c_game_engine *territories_engine = &internal_territories_engine;

/* ---------- code */

void c_territories_engine::game_starting() const
{
	long territory_index;

	for (territory_index = 0; territory_index < k_maximum_territories_flags; territory_index++)
	{
		if (current_game_variant()->game_engine_variant.territories.territory_count == 0 || current_game_variant()->game_engine_variant.territories.territory_count > territory_index)
		{
			long const maximum_netpoints = k_maximum_territories_flags;
			long netpoint_indices[maximum_netpoints];
			long netpoint_count = find_netpoints(NULL, 0.0f, 0.0f, _netpoint_type_territories, NONE, territory_index, maximum_netpoints, netpoint_indices);

			if (netpoint_count >= 1)
			{
				real_point3d origin;
				long netpoint_index;

				territories_globals->netpoint_indices[territory_index] = netpoint_indices[0];
				scenario_netpoint_get_position_and_facing(netpoint_indices[0], &origin, NULL);
				territories_globals->territory_radii[territory_index] = 1.0f;
				territories_globals->territory_bottoms[territory_index] = 0.1f;
				territories_globals->territory_tops[territory_index] = 0.9f;

				for (netpoint_index = 1; netpoint_index < netpoint_count; netpoint_index++)
				{
					real_point3d other_point;
					real const top_margin = 0.8f;

					scenario_netpoint_get_position_and_facing(netpoint_indices[netpoint_index], &other_point, NULL);
					real distance = distance2d((real_point2d *)&origin, (real_point2d *)&other_point);
					real bottom = origin.z - other_point.z;
					real top = other_point.z - origin.z + top_margin;

					territories_globals->territory_radii[territory_index] = MAX(territories_globals->territory_radii[territory_index], distance);
					territories_globals->territory_bottoms[territory_index] = MAX(territories_globals->territory_bottoms[territory_index], bottom);
					territories_globals->territory_tops[territory_index] = MAX(territories_globals->territory_tops[territory_index], top);
				}
			}
		}
	}
}

void get_territory_color(long player_index, long territory_index, real_rgb_color *color)
{
	if (player_index == NONE || territories_globals->controller_player_indices[territory_index] == NONE || !datum_try_and_get(player_data, territories_globals->controller_player_indices[territory_index]))
	{
		*color = *global_real_rgb_grey;
	}
	else if (game_engine_has_teams())
	{
		player_datum *controller = player_get(territories_globals->controller_player_indices[territory_index]);

		game_engine_get_team_color(controller->configuration.team_index, color);
	}
	else
	{
		*color = *default_hud_color(render.user_index);
	}
}

bool c_territories_engine::allow_weapon_pickup(long player_index, long weapon_index) const
{
	bool allow_pick_up = true;

	if (TEST_BIT(_object_mask_weapon, object_get_type(weapon_index)) && weapon_get_multiplayer_type(weapon_index) == _weapon_multiplayer_type_ctf_flag)
	{
		allow_pick_up = false;
	}

	return allow_pick_up;
}

void territory_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long territory_index, s_rendered_geometry const *geometry)
{
	long const ring_point_count = 32;
	real radius = territories_globals->territory_radii[territory_index];
	real_point3d origin;
	real_point2d points[ring_point_count];
	long k;
	real perimeter;
	real_rgb_color color;

	scenario_netpoint_get_position_and_facing(territories_globals->netpoint_indices[territory_index], &origin, NULL);
	for (k = 0; k < ring_point_count / 4; k++)
	{
		real theta = k * (2.0f * _pi) / ring_point_count;
		real sin_angle = sine(theta);
		real cos_angle = cosine(theta);

		set_real_point2d(&points[k], radius * sin_angle + origin.x, radius * cos_angle + origin.y);
		set_real_point2d(&points[k + 8], radius * cos_angle + origin.x, origin.y - radius * sin_angle);
		set_real_point2d(&points[k + 16], origin.x - radius * sin_angle, origin.y - radius * cos_angle);
		set_real_point2d(&points[k + 24], origin.x - radius * cos_angle, radius * sin_angle + origin.y);
	}

	perimeter = distance2d(&points[0], &points[1]) * ring_point_count;
	get_territory_color(player_index_from_user_index(render.user_index), territory_index, &color);
	game_engine_render_ring(shader_index, part_index, level_of_detail, layer_index, pass_index, territory_index, geometry, points, ring_point_count, &origin, radius, perimeter, &color, TERRITORY_RING_HEIGHT);
}
