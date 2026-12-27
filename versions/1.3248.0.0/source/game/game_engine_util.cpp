#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "achievements/achievement_manager.h"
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
#include "rasterizer/dx9/rasterizer_dx9_submit.h"

#include <malloc.h>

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

/* ---------- prototypes */

extern "C" unsigned long __stdcall XUserGetXUID(unsigned long user_index, unsigned __int64 *xuid);

long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, long available_characters_to_write);

/* ---------- code */

bool game_engine_variant_is_valid(s_game_variant const *variant)
{
	s_game_variant test_variant = *variant;

	return game_engine_variant_validate(&test_variant);
}

bool game_engine_variant_validate(s_game_variant *variant);

void build_multiplayer_string(wchar_t const *raw_string, s_game_engine_event_data const *event_data, long buffer_size, wchar_t *buffer)
{
	wchar_t const *source_ptr = raw_string;
	wchar_t *dest_ptr = buffer;
	bool done = false;
	long available_characters_to_write = buffer_size;

	while (!done)
	{
		wchar_t const *token_start = ustrchr(source_ptr, L'#');

		if (token_start == NULL)
		{
			ustrnzcpy(dest_ptr, source_ptr, available_characters_to_write);
			dest_ptr += available_characters_to_write - 1;
			done = true;
		}
		else
		{
			long characters_before_token = token_start - source_ptr;
			long characters_writable_before_token;
			wchar_t const *token_end = token_start + 1;
			long token_length;
			long translated_token_length;

			for (;;)
			{
				if (*token_end >= L'a' && *token_end <= L'z')
				{
				}
				else if (*token_end == L'_')
				{
				}
				else
				{
					break;
				}
				token_end++;
			}

			token_length = token_end - token_start;

			characters_writable_before_token = MIN(characters_before_token, available_characters_to_write - 1);
			ustrnzcpy(dest_ptr, source_ptr, characters_writable_before_token + 1);
			dest_ptr += characters_writable_before_token;
			available_characters_to_write -= characters_writable_before_token;

			translated_token_length = parse_multiplayer_string_token(token_start, token_length, event_data, dest_ptr, available_characters_to_write);
			dest_ptr += translated_token_length;
			available_characters_to_write -= translated_token_length;

			/* an original bug: this tests the pointer, not the character; when the string ends in a token
			   without a translation, the loop goes on behind the terminator */
			if (token_end == NULL)
			{
				done = true;
			}
			else
			{
				source_ptr = token_end;
				if (translated_token_length == 0)
				{
					source_ptr++;
				}
			}
		}
	}

	match_assert(THIS_FILE, 1069, (long)(dest_ptr - buffer)<buffer_size);
}

/* the name is ours */

/* the name is ours */
