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

static long find_next_hill(long current_hill_index);
static void king_engine_handle_hill_messages(long old_players_in_hill, long new_players_in_hill);
static word teams_in_hill_from_players_in_hill(word players_in_hill);
static void render_dynamic_quad_initialize(void);
static void bezier_curve_interpolate(real_point3d const *control_points, real t, real_point3d *result);
void king_hill_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry);
static void get_hill_color(long player_index, real_rgb_color *color);
void king_hill_transparent_render_proc(byte *data);
static void king_engine_update_scoring(void);

/* ---------- globals */

s_king_globals *king_globals;
c_king_engine internal_king_engine;
c_game_engine *king_engine = &internal_king_engine;

static short king_hill_count;
static short king_hill_indices[k_maximum_hills];

/* ---------- code */

void c_king_engine::render(long player_index) const
{
	if (king_globals->hill.valid())
	{
		king_globals->hill.render();
	}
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

static void get_hill_color(long player_index, real_rgb_color *color)
{
	match_assert(THIS_FILE, 997, color);

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);
		bool friendlies_in_hill = false;
		bool enemies_in_hill = false;
		long player_in_hill = NONE;
		c_player_with_unit_iterator player_iterator;

		player_iterator.begin();
		while (player_iterator.next())
		{
			long player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index());

			if (TEST_BIT(king_globals->players_in_hill, player_absolute_index))
			{
				if (player_iterator.get_datum()->configuration.team_index == player->configuration.team_index)
				{
					friendlies_in_hill = true;
					player_in_hill = player_iterator.get_index();
				}
				else
				{
					enemies_in_hill = true;
					player_in_hill = player_iterator.get_index();
				}
			}
		}

		if (friendlies_in_hill && enemies_in_hill)
		{
			*color = *global_real_rgb_grey;
		}
		else if (enemies_in_hill || friendlies_in_hill)
		{
			match_assert(THIS_FILE, 1034, player_in_hill!=NONE);

			if (game_engine_has_teams())
			{
				player_datum *hill_player = player_get(player_in_hill);

				game_engine_get_team_color(hill_player->configuration.team_index, color);
			}
			else
			{
				*color = *default_hud_color(render.user_index);
			}
		}
		else
		{
			*color = *global_real_rgb_grey;
		}
	}
	else
	{
		*color = *default_hud_color(render.user_index);
	}
}

void king_hill_transparent_render_proc(byte *data)
{
	render_submit_render_transparent(data, widgets_render_build_default, king_hill_opaque_render_proc);
}

void c_king_hill::render()
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1110, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1111, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);

	render_submit_shader_and_part_to_primitive(0, match_assert_return(THIS_FILE, 1112, constants)->hill_shader.index, NONE, 640.0f, widgets_render_build_default, king_hill_opaque_render_proc, king_hill_transparent_render_proc, NONE, NONE, &m_center, NULL);
}

bool c_king_hill::valid()
{
	return m_netpoint_count >= 4 && (m_netpoint_count & 1) == 0;
}

bool c_king_hill::player_in_hill(long player_index)
{
	bool inside = false;

	if (player_index != NONE && valid())
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			real_point3d position;

			object_get_origin(player->unit_index, &position);
			if (position.z >= m_bottom && position.z <= m_top &&
				distance_squared2d((real_point2d const *)&position, (real_point2d const *)&m_center) < SQR(m_radius))
			{
				long crossing_count = 0;
				real_point2d test_position;

				test_position.x = position.x;
				test_position.y = position.y;
				for (long point_index = 0; point_index < k_maximum_hill_points; point_index++)
				{
					real ua;
					real ub;
					real_point2d *point1;
					long last_index = point_index != 0 ? point_index - 1 : k_maximum_hill_points - 1;
					real_point2d *point0 = &m_points[last_index];
					real denom;

					point1 = &m_points[point_index];
					denom = -(point1->y - point0->y) * 100.0f;

					if (fabs(denom) > 0.0001f)
					{
						ua = ((point0->y - test_position.y) * 100.0f) / denom;
						ub = ((point0->y - test_position.y) * (point1->x - point0->x) - (point0->x - test_position.x) * (point1->y - point0->y)) / denom;

						if (ua >= 0.0f && ua < 1.0f && ub >= 0.0f && ub < 1.0f)
						{
							crossing_count++;
						}
					}
				}

				inside = crossing_count & 1;
			}
		}
	}

	return inside;
}
