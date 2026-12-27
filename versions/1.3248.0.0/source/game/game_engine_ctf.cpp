#include "mcc/vista.h"

/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_ctf.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud.h"
#include "interface/new_hud_dashlights.h"
#include "interface/new_hud_waypoints.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "render/render.h"
#include "render/render_submit.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_ctf.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_weapons.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_ctf.cpp"

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

enum
{
	k_maximum_ctf_netpoints = 8
};

/* scenario_netpoint.flags */
enum
{
	_netpoint_multiple_flag_bit = 0,
	_netpoint_single_flag_bit,
	_netpoint_neutral_flag_bit
};

/* s_ctf_globals.flag_weapon_flags */
enum
{
	_ctf_engine_flag_weapon_has_been_touched_bit = 0,
	_ctf_engine_flag_bomb_planted_bit,
	_ctf_engine_flag_contested_bit,
	_ctf_engine_flag_bomb_armed_bit
};

/* s_ctf_globals.helper_flags */
enum
{
	_ctf_helper_suppress_flag_dropped_message_bit = 0
};

/* ---------- types */

struct s_rendered_geometry;

class c_ctf_engine :
	public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual bool validate_team_designator_for_new_map(long team_designator) const;
	virtual void player_activated(long player_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual bool allow_weapon_pickup(long player_index, long weapon_index) const;
	virtual void player_nearby_multiplayer_weapon(long player_index, long weapon_index) const;
	virtual void update() const;
	virtual real get_desired_player_speed(long player_index) const;
	virtual long object_get_emblem_player(long object_index) const;
	virtual void multiplayer_weapon_register(long weapon_index) const;
	virtual void multiplayer_weapon_picked_up(long weapon_index, long unit_index) const;
	virtual void multiplayer_weapon_dropped(long weapon_index, long unit_index) const;
	virtual long get_time_left_in_ticks(long time_left, bool during_update, bool allow_overtime) const;
	virtual long get_primary_team_index() const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual long player_killed_player_get_kill_message(long killing_player_index, long dead_player_index, bool friendly_fire) const;
	virtual bool static_spawn_zone_is_valid_for_player(long player_index, s_static_spawn_zone const *spawn_zone) const;
	virtual bool test_flag(long flag) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual void prepare_for_new_state(long new_state) const;
	virtual long get_player_state_index(long player_index, bool *state_is_overridable) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
	virtual long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event, wchar_t *destination, long available_characters_to_write) const;
};

/* ---------- prototypes */

bool assault(void);
static bool player_has_flag(long player_index);
void assault_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long zone_index, s_rendered_geometry const *geometry);

/* ---------- globals */

static real const k_sudden_death_seconds = 5.0f;
static real const k_assault_ring_alpha = 0.4f;

s_ctf_globals *ctf_globals;
c_ctf_engine internal_ctf_engine;
c_game_engine *ctf_engine = &internal_ctf_engine;

/* ---------- code */

long c_ctf_engine::get_type() const
{
	return assault() ? _game_engine_type_assault : _game_engine_type_ctf;
}

inline bool assault(void)
{
	return current_game_variant()->game_engine_index == _game_engine_type_assault;
}

long c_ctf_engine::player_killed_player_get_kill_message(long killing_player_index, long dead_player_index, bool friendly_fire) const
{
	long event_index = NONE;

	if (killing_player_index != NONE &&
		dead_player_index != NONE &&
		!friendly_fire &&
		game_engine_get_carried_multiplayer_weapon_index(dead_player_index, _weapon_multiplayer_type_ctf_flag) != NONE)
	{
		event_index = assault() ? _game_engine_general_event_kill_bomb_carrier : _game_engine_general_event_kill_flag_carrier;
	}

	return event_index;
}

bool c_ctf_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (player_has_flag(player_index))
	{
		if (trait == _game_trait_extra_damage)
		{
			result = current_game_variant()->game_engine_variant.ctf.flag_hit_damage == _game_variant_hit_damage_massive;
		}

		if (trait == _game_trait_damage_resistant)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_carrier_damage_resistant_bit);
		}

		if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_carrier_invisible_bit);
		}
	}
	else
	{
		result = c_game_engine::test_trait(player_index, trait);
	}

	return result;
}

static bool player_has_flag(long player_index)
{
	return game_engine_get_carried_multiplayer_weapon_index(player_index, _weapon_multiplayer_type_ctf_flag) != NONE;
}

void assault_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long zone_index, s_rendered_geometry const *geometry)
{
	long const ring_point_count = 32;
	real radius;
	real_point3d origin;
	real_point2d points[ring_point_count];
	long k;
	real perimeter;

	if (zone_index >= 0)
	{
		scenario_netpoint_get_position_and_facing(ctf_globals->return_netpoint_indices[zone_index], &origin, NULL);
		radius = ctf_globals->return_zones[zone_index].radius;
	}
	else
	{
		zone_index = -(zone_index + 1);
		scenario_netpoint_get_position_and_facing(ctf_globals->alternate_return_netpoint_indices[zone_index], &origin, NULL);
		radius = ctf_globals->alternate_return_zones[zone_index].radius;
	}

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
	game_engine_render_ring(shader_index, part_index, level_of_detail, layer_index, pass_index, zone_index, geometry, points, ring_point_count, &origin, radius, perimeter, global_real_rgb_white, k_assault_ring_alpha);
}
