#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game_options.h"
#include "main/main_game.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "saved_games/game_variant.h"
#include "networking/network_event.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "cseries/async.h"
#include "cseries/threads.h"
#include "effects/effect_definitions.h"
#include "items/weapon_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "shell/shell.h"
#include "sound/sound_definitions.h"
#include "sound/sound_classes.h"
#include "cseries/debug_memory.h"
#include "tag_files/tag_group_tags.h"
#include "shell/halo_guid.h"
#include <stdio.h>
#include <windows.h>
#include "math/random_math.h"
#include "scenario/scenario.h"
#include "achievements/achievement_manager.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main_game.cpp"

enum
{
	k_maximum_cooperative_players = 2
};

void main_menu_launch_internal(e_main_menu_entry_point entry_point);

// The MCC launch settings are embedded at +0x1B28. Only fields used
// by the checked launch accessors have been identified.
struct s_main_game_launch_state
{
	byte unknown0[0x212];
	bool map_change_pending;
	byte unknown213[0x220 - 0x213];
	game_options pending_game_options;
	byte unknown1A20[0x100];
	long launch_player_count;
	byte unknown1B24[4];
	game_options launch_game_options;
};

static_assert(offsetof(s_main_game_launch_state, pending_game_options) == 0x220, "pending game options");
static_assert(offsetof(s_main_game_launch_state, launch_player_count) == 0x1b20, "launch player count");
static_assert(offsetof(s_main_game_launch_state, launch_game_options) == 0x1b28, "launch options");

inline s_main_game_launch_state &main_game_launch_state()
{
	return *reinterpret_cast<s_main_game_launch_state *>(&main_game_globals);
}

bool main_game_reset_in_progress(void)
{
	return main_game_globals.map_reset_in_progress;
}

bool main_game_change_in_progress(void)
{
	return main_game_launch_state().map_change_pending;
}

bool main_game_loaded_pregame(void)
{
	return main_game_globals.game_loaded_status == _game_loaded_status_pregame;
}

bool main_game_loaded_map(void)
{
	return main_game_globals.game_loaded_status == _game_loaded_status_map_loaded;
}

wchar_t const *main_game_loaded_map_name(void)
{
	match_assert(THIS_FILE, 1612, main_game_loaded_map());

	return main_game_globals.game_loaded_scenario_path;
}

void main_game_internal_pregame_unload(void)
{
	match_assert(THIS_FILE, 2297, main_game_globals.game_loaded_status==_game_loaded_status_pregame);

	texture_cache_close_pregame();
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

void main_game_launch_set_difficulty(long difficulty)
{
	match_assert(THIS_FILE, 2595, difficulty>=0 && difficulty<k_campaign_difficulty_levels_count);

	main_game_launch_state().launch_game_options.game_mode = _game_mode_campaign;
	main_game_launch_state().launch_game_options.campaign_difficulty = (short)difficulty;
}

void main_game_launch_set_coop_player_count(long coop_player_count)
{
	if (coop_player_count >= 1 && coop_player_count <= k_maximum_cooperative_players)
	{
		main_game_launch_state().launch_game_options.game_mode = _game_mode_campaign;
		main_game_launch_state().launch_game_options.campaign_is_cooperative = coop_player_count > 1;
		main_game_launch_state().launch_player_count = coop_player_count;
	}
	else
	{
		error(_error_silent, "main_game_launch_set_coop_player_count: invalid player count %d (must be from 1-%d)", coop_player_count, k_maximum_cooperative_players);
	}
}

void main_game_launch_set_multiplayer_splitscreen_count(long splitscreen_count)
{
	if (splitscreen_count >= 1 && splitscreen_count <= MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
	{
		main_game_launch_state().launch_game_options.game_mode = _game_mode_multiplayer;
		main_game_launch_state().launch_player_count = splitscreen_count;

		if (main_game_launch_state().launch_game_options.game_variant.game_engine_index == _game_engine_type_none)
		{
			build_default_game_variant(&main_game_launch_state().launch_game_options.game_variant, _game_variant_type_slayer);
			main_game_launch_state().launch_game_options.game_variant.round_time_limit = 0;
		}
	}
	else
	{
		error(_error_silent, "main_game_launch_set_multiplayer_splitscreen_count: invalid player count %d (must be from 1-%d)", splitscreen_count, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	}
}

void main_game_launch_set_initial_structure_bsp_index(long structure_bsp_index)
{
	main_game_launch_state().launch_game_options.initial_bsp_index = (short)structure_bsp_index;
}

void main_game_launch_set_tick_rate(long tick_rate)
{
	main_game_launch_state().launch_game_options.game_tick_rate = (short)tick_rate;
}

void main_menu_launch_from_startup(void)
{
	main_menu_launch_internal(_main_menu_entry_point_startup);
}

void main_menu_launch_postgame(void)
{
	main_menu_launch_internal(_main_menu_entry_point_postgame);
}

void main_menu_launch_end_game(void)
{
	main_menu_launch_internal(_main_menu_entry_point_end_game);
}

void main_menu_launch_coop_lobby(void)
{
	main_menu_launch_internal(_main_menu_entry_point_coop_lobby);
}

void loading_screen_fade_to_white(void)
{
	main_game_globals.loading_screen_fade_to_white = true;
}

void main_game_change_abort(void)
{
	NETWORK_EVENT(_network_event_level_message, ("h2a2: main_game_change_abort"));
	main_game_launch_state().map_change_pending = false;
}

bool main_game_internal_pregame_load(void)
{
	match_assert(THIS_FILE, 2280, main_game_globals.game_loaded_status==_game_loaded_status_none);

	bool success = true;
	success = success && texture_cache_open_pregame();
	main_game_globals.game_loaded_status = _game_loaded_status_pregame;
	return success;
}

void network_memory_shared_dispose(void);
void user_interface_memory_dispose(void);
void saved_game_files_memory_dispose(void);
void network_webstats_memory_dispose(void);
void platform_sound_codec_dispose(void);
void geometry_cache_memory_dispose(void);

void main_game_dispose_map_memory(void)
{
	network_memory_shared_dispose();
	user_interface_memory_dispose();
	saved_game_files_memory_dispose();
	network_webstats_memory_dispose();
	platform_sound_codec_dispose();
	geometry_cache_memory_dispose();
}

extern "C" int fprintf_s(FILE *file, char const *format, ...);
extern "C" __declspec(dllimport) unsigned __int64 GetTickCount64(void);

extern bool g_map_profile_disabled;
extern bool g_map_profile_open_failed;
extern FILE *g_map_profile_file;
extern unsigned __int64 g_map_profile_start_time;

char const *build_report_path(c_static_string<256> &path, char const *name, bool report_directory);

void map_profile_end_map_loading(bool success)
{
	if (!g_map_profile_disabled || g_map_profile_file)
	{
		if (g_map_profile_file)
		{
			if (!success)
			{
				fprintf_s(g_map_profile_file, "MAP_LOAD_SUCCESS=FALSE\n");
			}
			fclose(g_map_profile_file);
			g_map_profile_file = NULL;
		}
		g_map_profile_open_failed = false;
	}
}

void map_profile_start_map_loading(void)
{
	if (!g_map_profile_disabled)
	{
		if (g_map_profile_file)
		{
			error(_error_silent, "map_profile: failed to call map_profile_end_map_loading before map_profile_start_map_loading");
			map_profile_end_map_loading(true);
		}
		g_map_profile_start_time = GetTickCount64();
	}
}

void map_profile_mark(char const *description)
{
	if (!g_map_profile_disabled && description && *description)
	{
		if (!g_map_profile_file && !g_map_profile_open_failed)
		{
			c_static_string<256> path;
			build_report_path(path, "map_profile.txt", true);
			int result = fopen_s(&g_map_profile_file, path.get_string(), "w");
			if (result)
			{
				g_map_profile_open_failed = true;
				error(_error_log, "map_profile: failed to open %s 0x%08X for marker %s", path.get_string(), result, description);
			}
		}
		if (g_map_profile_file)
		{
			real seconds = (GetTickCount64() - g_map_profile_start_time) / 1000.0f;
			fprintf_s(g_map_profile_file, "%8.3f: %s\n", seconds, description);
		}
	}
}


// Objects constructed when making an MCC game_options on the stack.
// The 0x220 metadata block is followed by a 0x408 block initialized separately.
#undef memset
struct s_main_game_variant_metadata
{
	byte data[0x220];
	s_main_game_variant_metadata()
	{
		memset(data, 0, sizeof(data));
	}
};

struct s_main_game_launch_data
{
	byte data[0x408];
	s_main_game_launch_data();
};

struct s_main_game_player_options
{
	byte data[0xD4];
	s_main_game_player_options();
};

s_main_game_player_options::s_main_game_player_options()
{
}

struct s_main_game_options
{
	long game_mode;
	byte unknown04[0x7C];
	s_halo_guid mcc_campaign_id;
	s_halo_guid mcc_map_id;
	byte unknownA0[8];
	wchar_t scenario_path[260];
	byte unknown2B0[0x3F8 - 0x2B0];
	s_main_game_variant_metadata metadata;
	s_main_game_launch_data launch_data;
	e_main_menu_entry_point main_menu_entry_point;
	byte unknownA24[0x98];
	s_main_game_player_options players[16];
	byte unknown17FC[4];

	s_main_game_options();
	game_options *get()
	{
		return reinterpret_cast<game_options *>(this);
	}
};

static_assert(sizeof(s_main_game_options) == sizeof(game_options), "s_main_game_options");
static_assert(offsetof(s_main_game_options, main_menu_entry_point) == 0xA20, "main_menu_entry_point");
static_assert(offsetof(s_main_game_options, players) == 0xABC, "players");

s_main_game_options::s_main_game_options()
{
}

void main_game_launch_menu(void)
{
	s_main_game_options options;
	game_options_new(options.get());
	options.game_mode = _game_mode_ui_shell;
	csstrnzcpy(options.scenario_path, L"scenarios\\ui\\mainmenu\\mainmenu", NUMBEROF(options.scenario_path));
	options.main_menu_entry_point = _main_menu_entry_point_default;
	game_options_setup_default_players(1, options.get());
	main_game_change_immediate(options.get());
}

extern bool (*g_main_menu_launch_callback)(void);

void main_menu_launch_internal(e_main_menu_entry_point entry_point)
{
	if (g_main_menu_launch_callback && g_main_menu_launch_callback())
	{
		return;
	}
	if (game_in_progress() && game_is_ui_shell())
	{
		user_interface_enter_game_shell(entry_point);
	}
	else
	{
		s_main_game_options options;
		game_options_new(options.get());
		options.game_mode = _game_mode_ui_shell;
		csstrnzcpy(options.scenario_path, L"scenarios\\ui\\mainmenu\\mainmenu", NUMBEROF(options.scenario_path));
		options.main_menu_entry_point = entry_point;
		game_options_setup_default_players(1, options.get());
		main_game_change(options.get());
	}
}

bool main_game_start(game_options const *options)
{
	bool success = false;

	map_profile_mark("entering main_game_start()");
	game_initialize_for_new_map(options);
	game_create_objects();
	game_create_players();
	achievement_manager::get()->handle_main_game_start(options);

	if (scenario_switch_initial_structure_bsp(options->initial_bsp_index))
	{
		game_start();
		game_create_ai();
		success = true;
	}
	else
	{
		game_dispose_from_old_map();
	}

	map_profile_mark("leaving main_game_start()");
	return success;
}

game_options *shell_get_game_options(void);
long wide_to_ascii(wchar_t const *string, long length, char *out, long out_size);

void main_game_launch_generate_random_seed(void)
{
	main_game_launch_state().launch_game_options.random_seed = generate_random_seed();
}

bool main_game_pending_multiplayer(void)
{
	if (!main_game_change_in_progress())
	{
		return false;
	}
	return main_game_launch_state().pending_game_options.game_mode == _game_mode_multiplayer;
}

bool main_game_pending_ui_shell(void)
{
	if (!main_game_change_in_progress())
	{
		return false;
	}
	return main_game_launch_state().pending_game_options.game_mode == _game_mode_ui_shell;
}

bool main_game_pending_scenario_path(char *path, long size)
{
	return main_game_change_in_progress() && wide_to_ascii(main_game_launch_state().pending_game_options.scenario_path, NONE, path, size);
}

wchar_t const *main_game_get_scenario_path(void)
{
	if (main_game_change_in_progress())
	{
		return main_game_launch_state().pending_game_options.scenario_path;
	}
	if (shell_get_game_options())
	{
		return shell_get_game_options()->scenario_path;
	}
	return NULL;
}

void h2a2_debug_log(char const *category, char const *message, bool verbose)
{
	e_network_event_level level = verbose ? _network_event_level_verbose : _network_event_level_message;
	if (category && *category)
	{
		NETWORK_EVENT(level, ("h2a2:debug_log:%s: %s", category, message));
	}
	else
	{
		NETWORK_EVENT(level, ("h2a2:debug_log: %s", message));
	}
}

long game_get_return_to_menu_reason(void);
void shell_set_restart_override(long reason, void *context);
long shell_get_restart_override(void);
bool user_interface_squad_is_leader(void);
unsigned long system_milliseconds(void);
extern bool g_main_game_exit_requested;
extern bool g_main_game_delay_exit;
extern unsigned long g_main_game_exit_time;

bool h2a2_exit_requested(void)
{
	long reason = game_get_return_to_menu_reason();
	if (reason == 11)
	{
		shell_set_restart_override(game_is_server() ? 2 : 1, NULL);
	}
	else if (reason == 12)
	{
		shell_set_restart_override(7, NULL);
	}
	NETWORK_EVENT(_network_event_level_message, ("h2a2: ******************h2a2_exit_requested %d %d*************************", reason, shell_get_restart_override()));
	g_main_game_exit_requested = true;
	if (!g_main_game_delay_exit)
	{
		if (g_main_game_exit_time)
		{
			g_main_game_exit_time = 0;
		}
	}
	else if (!g_main_game_exit_time && game_is_campaign() && game_is_cooperative() && user_interface_squad_is_leader())
	{
		g_main_game_exit_time = system_milliseconds();
		g_main_game_delay_exit = false;
	}
	return true;
}

long async_work_list_get_count();
struct s_remastered_sound_reference;
s_remastered_sound_reference *sound_definition_try_and_get_remastered_sound_reference(sound_definition const *sound);

extern bool g_main_game_use_remastered_sound;
extern tag_iterator main_game_preload_weapon_iterator;
extern long main_game_preload_weapon_index;

long main_game_preload_sound_definition(long sound_definition_index)
{
	long count = 0;
	sound_definition *sound = sound_definition_get(sound_definition_index);
	if (g_main_game_use_remastered_sound)
	{
		tag_reference const *reference = (tag_reference const *)sound_definition_try_and_get_remastered_sound_reference(sound);
		if (reference && reference->index != NONE)
		{
			sound_definition_index = reference->index;
		}
		else if (sound->flags & FLAG(10))
		{
			return 0;
		}
	}
	else if (sound->flags & FLAG(11))
	{
		return 0;
	}

	if (sound_definition_index == NONE)
	{
		return 0;
	}

	sound = sound_definition_get(sound_definition_index);
	for (long pitch_range_index = 0, pitch_range_count = sound_definition_get_pitch_range_count(sound); pitch_range_index < pitch_range_count; pitch_range_index++)
	{
		s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, pitch_range_index);
		for (long permutation_index = 0, permutation_count = sound_pitch_range_get_permutation_count(pitch_range); permutation_index < permutation_count; permutation_index++)
		{
			sound_cache_sound_predict(sound_definition_index, sound_permutation_get_chunk(sound_pitch_range_get_permutation(pitch_range, permutation_index), 0));
			count++;
		}
	}

	return count;
}

long main_game_preload_predicted_resources(tag_block const *predicted_resources, long tag_index)
{
	match_assert(THIS_FILE, 1707, predicted_resources);

	long count = 0;
	if (tag_index != NONE)
	{
		unsigned long group_tag = tag_get_group_tag(tag_index);
		if (group_tag == SOUND_DEFINITION_TAG)
		{
			count = main_game_preload_sound_definition(tag_index);
		}
		else if (group_tag == DAMAGE_EFFECT_DEFINITION_TAG)
		{
			s_damage_effect_definition *damage_effect = damage_effect_definition_get(tag_index);
			match_assert(THIS_FILE, 1723, damage_effect);
			if (damage_effect->sound.index != NONE)
			{
				count = main_game_preload_sound_definition(damage_effect->sound.index);
			}
		}
		else if (group_tag == EFFECT_DEFINITION_TAG)
		{
			effect_definition *effect = effect_definition_get(tag_index);
			match_assert(THIS_FILE, 1735, effect);
			for (short event_index = 0; event_index < effect->events.count; event_index++)
			{
				effect_event_definition *event = TAG_BLOCK_GET_ELEMENT(&effect->events, event_index, effect_event_definition);
				for (short part_index = 0; part_index < event->parts.count; part_index++)
				{
					effect_part_definition *part = TAG_BLOCK_GET_ELEMENT(&event->parts, part_index, effect_part_definition);
					if (part->reference.group_tag == SOUND_DEFINITION_TAG)
					{
						count += main_game_preload_sound_definition(part->reference.index);
					}
				}
			}
		}
		else
		{
			match_unreachable(THIS_FILE, 1756);
		}
	}
	return count;
}

long main_game_preload_weapon(long weapon_definition_index)
{
	long count = 0;
	struct weapon_definition *weapon_definition = weapon_definition_get(weapon_definition_index);

	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.ready_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.overheated_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.detonation_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.weapon_power_on_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.weapon_power_off_effect.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.pickup_sound.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.zoom_in_sound.index);
	count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, weapon_definition->weapon.zoom_out_sound.index);

	for (short barrel_index = 0; barrel_index < weapon_definition->weapon.barrels.count; barrel_index++)
	{
		weapon_barrel_definition *barrel_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.barrels, barrel_index, weapon_barrel_definition);

		count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, barrel_definition->damage_effect.index);

		for (short effect_index = 0; effect_index < barrel_definition->firing_effects.count; effect_index++)
		{
			barrel_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&barrel_definition->firing_effects, effect_index, barrel_firing_effect);

			count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, firing_effect->effects[0].index);
			count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, firing_effect->effects[1].index);
			count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, firing_effect->effects[2].index);
		}
	}

	for (short trigger_index = 0; trigger_index < weapon_definition->weapon.triggers.count; trigger_index++)
	{
		weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.triggers, trigger_index, weapon_trigger_definition);

		count += main_game_preload_predicted_resources(&weapon_definition->weapon.predicted_resources, trigger_definition->charging.charging_effect.index);
	}

	return count;
}

bool main_game_preload_sound(long index, bool *error)
{
	bool result = false;

	*error = false;

	if (is_dedicated_server())
	{
		return false;
	}

	if (index == 0)
	{
		memset(&main_game_preload_weapon_iterator, 0, sizeof(main_game_preload_weapon_iterator));
		tag_iterator_new(&main_game_preload_weapon_iterator, WEAPON_DEFINITION_TAG);
		main_game_preload_weapon_index = tag_iterator_next(&main_game_preload_weapon_iterator);

		while (async_work_list_get_count() < 128 && main_game_preload_weapon_index != NONE)
		{
			main_game_preload_weapon(main_game_preload_weapon_index);
			main_game_preload_weapon_index = tag_iterator_next(&main_game_preload_weapon_iterator);
		}

		return true;
	}

	while (async_work_list_get_count() > 64 && async_category_in_queue(_async_category_cache_file_sound))
	{
		sleep(10);
	}

	if (main_game_preload_weapon_index != NONE)
	{
		while (async_work_list_get_count() < 64 && main_game_preload_weapon_index != NONE)
		{
			main_game_preload_weapon(main_game_preload_weapon_index);
			main_game_preload_weapon_index = tag_iterator_next(&main_game_preload_weapon_iterator);
		}
	}

	result = async_work_list_get_count() > 0 && async_category_in_queue(_async_category_cache_file_sound);

	return main_game_preload_weapon_index != NONE || result;
}

sound_class_definition const *sound_class_get(sound_definition const *sound);
e_language get_active_language();
long sound_cache_file_get_extra_info_count();
static inline long sound_definition_get_extra_info_count()
{
	return sound_cache_file_get_extra_info_count();
}

struct s_main_game_sound_extra_info
{
	tag_block encoded_dialogue_section;
	geometry_block_info block_info[9];
};
static_assert(sizeof(s_main_game_sound_extra_info) == 0x14C, "sound extra info");

struct s_preload_sound_extra_info
{
	long sound_index;
	long geometry_block_offset;
};

extern long number_of_extra_info;
extern long next_extra_info_index;
extern s_preload_sound_extra_info *extra_info_array;

static int main_game_compare_extra_info(void const *a, void const *b)
{
	return ((s_preload_sound_extra_info const *)a)->geometry_block_offset - ((s_preload_sound_extra_info const *)b)->geometry_block_offset;
}


// The original protects the local tag iterator with a stack cookie.
#pragma strict_gs_check(push, on)
bool main_game_preload_sound_extra_info(long index, bool *error)
{
	*error = false;
	if (is_dedicated_server())
	{
		return false;
	}

	if (index == 0)
	{
		tag_iterator iterator;
		number_of_extra_info = 0;
		tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);
		for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
		{
			sound_definition *definition = sound_definition_get(tag_index);
			match_assert(THIS_FILE, 1905, definition);
			if (sound_class_get(definition)->is_speech())
			{
				number_of_extra_info++;
			}
		}

		match_assert(THIS_FILE, 1912, number_of_extra_info <= sound_definition_get_extra_info_count());
		if (number_of_extra_info)
		{
			extra_info_array = (s_preload_sound_extra_info *)match_malloc(THIS_FILE, 1916, sizeof(s_preload_sound_extra_info) * number_of_extra_info);
			tag_iterator_new(&iterator, SOUND_DEFINITION_TAG);
			long data_index_in_array = 0;
			for (long tag_index = tag_iterator_next(&iterator); tag_index != NONE; tag_index = tag_iterator_next(&iterator))
			{
				sound_definition *definition = sound_definition_get(tag_index);
				match_assert(THIS_FILE, 1928, definition);
				if (sound_class_get(definition)->is_speech())
				{
					s_main_game_sound_extra_info *extra_info = (s_main_game_sound_extra_info *)sound_definition_try_and_get_extra_info(definition);
					match_assert(THIS_FILE, 1931, extra_info);
					s_preload_sound_extra_info entry;
					entry.sound_index = tag_index;
					entry.geometry_block_offset = extra_info->block_info[get_active_language()].geometry_block_offset;
					extra_info_array[data_index_in_array++] = entry;
				}
			}
			match_assert(THIS_FILE, 1941, data_index_in_array == number_of_extra_info);
			qsort(extra_info_array, number_of_extra_info, sizeof(s_preload_sound_extra_info), main_game_compare_extra_info);
		}
		next_extra_info_index = 0;
	}

	while (next_extra_info_index < number_of_extra_info && async_work_list_get_count() < 128)
	{
		sound_definition *definition = sound_definition_get(extra_info_array[next_extra_info_index].sound_index);
		s_main_game_sound_extra_info *extra_info = (s_main_game_sound_extra_info *)sound_definition_try_and_get_extra_info(definition);
		geometry_cache_block_precache(&extra_info->block_info[get_active_language()], true);
		next_extra_info_index++;
	}

	while (async_work_list_get_count() > 64 && async_category_in_queue(_async_category_cache_file_geometry))
	{
		sleep(2);
	}

	bool result = async_work_list_get_count() > 0 && async_category_in_queue(_async_category_cache_file_geometry);
	if (extra_info_array && (!result || next_extra_info_index >= number_of_extra_info))
	{
		match_free(THIS_FILE, 1972, extra_info_array);
		extra_info_array = NULL;
	}

	return result;
}
#pragma strict_gs_check(pop)
