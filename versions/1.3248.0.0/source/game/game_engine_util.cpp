#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#ifndef TAG_BUILD
#include "achievements/achievement_manager.h"
#endif
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_engine_oddball.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_statborg.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud_messaging.h"
#include "interface/new_hud.h"
#include "interface/user_interface_text.h"
#include "items/item_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/collision_features.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "render/render.h"
#include "render/render_primitive.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include "cseries/system_headers.h"
#ifndef TAG_BUILD
#include "rasterizer/dx9/rasterizer_dx9_submit.h"

#include <malloc.h>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_util.cpp"

enum
{
	k_teleporter_blocked_message_delay_seconds = 4
};

enum
{
	_collision_test_for_teleporters_flags =
		FLAG(_collision_test_objects_bit) |
		FLAG(_collision_test_objects_bipeds_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		FLAG(_collision_test_ignore_dead_bipeds_bit) |
		FLAG(_collision_test_ignore_passthrough_bipeds_bit)
};

enum e_game_engine_event_audience
{
	_game_engine_event_audience_cause_player = 0,
	_game_engine_event_audience_cause_team,
	_game_engine_event_audience_effect_player,
	_game_engine_event_audience_effect_team,
	_game_engine_event_audience_all,
	k_number_of_game_engine_event_audiences
};

enum e_game_engine_event_input
{
	_game_engine_event_input_none = 0,
	_game_engine_event_input_cause_player,
	_game_engine_event_input_cause_team,
	_game_engine_event_input_effect_player,
	_game_engine_event_input_effect_team,
	k_number_of_game_engine_event_inputs
};

enum
{
	_multiplayer_event_response_quantity_message_bit = 0
};

enum
{
	_multiplayer_event_sound_announcer_bit = 0
};

enum
{
	_starting_equipment_no_grenades_bit = 0,
	_starting_equipment_plasma_grenades_only_bit
};

enum
{
	_ring_vertex_color_register = 11
};

static real k_ring_fade_distance_scale = 1.5f;

/* ---------- types */

struct s_multiplayer_event_sound_response_definition
{
	word flags;
	word pad;
	tag_reference sounds[k_language_count];
	real probability;
};

struct s_multiplayer_event_response_definition
{
	word flags;
	short event_type;
	short event;
	short audience;
	byte unknown8[0x4];
	string_id display_string;
	short required_input;
	short excluded_input;
	string_id primary_string;
	long primary_string_duration_in_seconds;
	string_id display_string_plural_string;
	byte unknown20[0x1C];
	real announcer_sound_delay_in_seconds;
	s_multiplayer_event_sound_response_definition default_sound;
	byte unknown90[0x10];
	tag_block sound_permutations;                 /* s_multiplayer_event_sound_response_definition */
};

#ifndef TAG_BUILD
/* what the vertex declaration of transformed screen geometry reads; the names are ours */
struct s_ring_vertex
{
	real_vector4d position;
	real_point2d texcoord;
	pixel32 color;
};

/* the name is ours */
struct s_achievement_event_multiplayer_level_complete :
	public s_achievement_event
{
	s_achievement_event_multiplayer_level_complete(e_map_id new_map_id, s_game_variant const &new_game_variant)
	{
		type = _achievement_event_multiplayer_level_complete;
		map_id = new_map_id;
		game_variant = new_game_variant;
	}

	e_map_id map_id;
	s_game_variant game_variant;
};
#endif

/* ---------- prototypes */

#ifndef TAG_BUILD
extern "C" unsigned long __stdcall XUserGetXUID(unsigned long user_index, unsigned __int64 *xuid);

#endif

/* ---------- code */

bool game_engine_variant_is_valid(s_game_variant const *variant)
{
	s_game_variant test_variant = *variant;

	return game_engine_variant_validate(&test_variant);
}

bool game_engine_variant_validate(s_game_variant *variant);

#ifndef TAG_BUILD
/* the name is ours */
#endif

#ifndef TAG_BUILD
/* the name is ours */
#endif

bool game_engine_point_within_disc(real_point3d const *point, real_point3d const *center, real radius, real lower_height, real upper_height)
{
	bool within_disc = false;

	if (distance_squared2d((real_point2d const *)center, (real_point2d const *)point) < radius * radius &&
		point->z - center->z < upper_height &&
		center->z - point->z < lower_height)
	{
		within_disc = true;
	}

	return within_disc;
}
