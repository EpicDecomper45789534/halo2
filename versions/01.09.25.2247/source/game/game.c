/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "bink/bink_playback.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "cache/cache_files_windows.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "cutscene/cinematics.h"
#include "cutscene/recorded_animations.h"
#include "editor/editor_stubs.h"
#include "effects/contrails.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "effects/particle_systems.h"
#include "effects/particles.h"
#include "effects/player_effects.h"
#include "effects/weather_particle_systems.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_queues_new.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input_abstraction.h"
#include "interface/event_manager.h"
#include "interface/first_person_weapons.h"
#include "interface/hud.h"
#include "interface/interface.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "main/console.h"
#include "main/main.h"
#include "networking/telnet_console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_messages.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/point_physics.h"
#include "rasterizer/rasterizer_main.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_classes.h"
#include "sound/sound_manager.h"
#include "structures/structures.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\game.c"

/* ---------- macros */

#ifndef DEBUG
#define profile_tick_start()
#define profile_tick_end()
#define telnet_console_initialize()
#define telnet_console_dispose()
#endif

/* ---------- types */

struct game_state_globals
{
	boolean map_loaded;
	boolean active;
	boolean players_are_double_speed;
	boolean map_load_in_progress;
	real loading_progress;
	struct game_options options;
};

/* ---------- globals */

char const *global_game_difficulty_level_names[NUMBER_OF_GAME_DIFFICULTY_LEVELS] =
{
	"easy",
	"normal",
	"hard",
	"impossible"
};

struct game_variant game_variant_global;

static struct game_state_globals *game_globals;

/* ---------- code */

void game_initialize(void)
{
	game_globals = (struct game_state_globals *)game_state_malloc("game globals", NULL, sizeof(struct game_state_globals));
	csmemset(game_globals, 0, sizeof(struct game_state_globals));
	csmemset(&game_variant_global, 0, sizeof(game_variant_global));
	real_math_reset_precision();
	game_time_initialize();
	game_engine_initialize(&game_variant_global);
	game_allegiance_initialize();
	interface_initialize();
	scenario_initialize();
	director_initialize();
	observer_initialize();
	render_initialize();
	objects_initialize();
	structures_initialize();
	breakable_surfaces_initialize();
	decals_initialize();
	collision_log_initialize();
	players_initialize();
	contrails_initialize();
	particles_initialize();
	effects_initialize();
	weather_particle_systems_initialize();
	particle_systems_initialize();
	sound_classes_initialize();
	game_sound_initialize();
	rumble_initialize();
	player_effect_initialize();
	ai_initialize();
	editor_initialize();
	ui_widgets_initialize();
	hs_initialize();
	recorded_animations_initialize();
	cheats_initialize();
	transport_initialize();
	telnet_console_initialize();
	initialize_network_game_packets();
	cinematic_initialize();
	saved_game_files_initialize();
	event_manager_initialize();
	input_abstraction_initialize();
	player_ui_initialize();
	bink_playback_initialize();
	progress_bar_initialize();
}

void game_dispose(void)
{
	recorded_animations_dispose();
	cinematic_dispose();
	hs_dispose();
	cheats_dispose();
	ui_widgets_dispose();
	editor_dispose();
	ai_dispose();
	player_effect_dispose();
	rumble_dispose();
	game_sound_dispose();
	sound_classes_dispose();
	game_engine_dispose();
	particle_systems_dispose();
	weather_particle_systems_dispose();
	effects_dispose();
	particles_dispose();
	contrails_dispose();
	players_dispose();
	decals_dispose();
	breakable_surfaces_dispose();
	structures_dispose();
	render_dispose();
	objects_dispose();
	director_dispose();
	interface_dispose();
	game_allegiance_dispose();
	game_time_dispose();
	saved_game_files_dispose();
	event_manager_dispose();
	input_abstraction_dispose();
	player_ui_dispose();
	game_state_dispose();
	telnet_console_dispose();
	transport_dispose();
	bink_playback_dispose();
	progress_bar_dispose();
}

void game_precache_new_map(char const *map_name, boolean precache)
{
	if (!cache_files_precache_map_loaded(map_name))
	{
		if (cache_files_precache_in_progress() && !cache_files_precache_is_copying_map(map_name))
		{
			if (precache)
			{
				cache_files_precache_map_end();
			}
			else
			{
				cache_files_precache_map_queue_end();
				main_queue_map_name(map_name);
			}
		}

		if (!cache_files_precache_in_progress())
		{
			if (!cache_files_precache_map_begin(map_name, precache))
			{
				error(_error_silent, "shouldn't be here... map '%s' doesn't exist", map_name);
				match_vassert(THIS_FILE, 249, !precache, "read the last error message for which map failed to load");
			}
		}

		cache_files_precache_set_priority(precache);

		if (precache)
		{
			long status;

			game_globals->map_load_in_progress = TRUE;
			game_globals->loading_progress = 0.0f;
			match_assert(THIS_FILE, 261, cache_files_precache_in_progress() && cache_files_precache_is_copying_map(map_name));
			ui_widget_load_progress_widget();
			progress_bar_begin(global_scenario_index != NONE);

			do
			{
				status = cache_files_precache_map_status(&game_globals->loading_progress);
				main_pregame_render();
				main_rasterizer_throttle();
				main_present_frame();
			}
			while (status == 0);

			progress_bar_end();
			ui_widgets_close_all();

			if (status == 2)
			{
				display_error_damaged_media();
			}

			cache_files_precache_map_end();

			match_assert(THIS_FILE, 282, cache_files_precache_map_loaded(map_name));
			game_globals->map_load_in_progress = FALSE;
			game_globals->loading_progress = 1.0f;
		}
	}

	if (precache)
	{
		match_assert(THIS_FILE, 291, cache_files_precache_map_loaded(map_name));
		main_save_current_solo_map(map_name);
		main_queue_map_name(NULL);

		if (cache_files_precache_in_progress())
		{
			cache_files_precache_map_end();
		}
	}
}

boolean game_map_loading_in_progress(real *progress)
{
	if (progress)
	{
		*progress = game_globals->loading_progress;
	}

	return game_globals->map_load_in_progress;
}

boolean game_load(struct game_options const *options)
{
	match_assert(THIS_FILE, 396, !game_globals->active);
	match_assert(THIS_FILE, 397, !game_globals->map_loaded);
	match_assert(THIS_FILE, 398, game_options_verify(options));

	random_seed_debug_log(TRUE);
	csmemcpy(&game_globals->options, options, sizeof(struct game_options));

	if (scenario_load(options->map_name))
	{
		game_globals->map_loaded = TRUE;
	}

	return game_globals->map_loaded;
}

void game_unload(void)
{
	if (cache_files_precache_in_progress())
	{
		long status;

		game_globals->map_load_in_progress = TRUE;
		ui_widget_load_progress_widget();

		do
		{
			status = cache_files_precache_map_status(&game_globals->loading_progress);
			main_pregame_render();
			main_rasterizer_throttle();
			main_present_frame();
		}
		while (status == 0);

		ui_widgets_close_all();

		if (status == 2)
		{
			display_error_damaged_media();
		}

		cache_files_precache_map_end();
	}

	if (game_globals->map_loaded)
	{
		scenario_unload();
		random_seed_debug_log(FALSE);
		game_globals->map_loaded = FALSE;
	}
}

void game_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 459, game_globals->map_loaded);
	match_assert(THIS_FILE, 460, !game_globals->active);

	set_random_seed(game_globals->options.random_seed);
	game_engine_dispose();
	game_engine_initialize(&game_variant_global);
	real_math_reset_precision();
	rasterizer_initialize_for_new_map();
	game_state_initialize_for_new_map();
	game_time_initialize_for_new_map();
	interface_initialize_for_new_map();
	game_allegiance_initialize_for_new_map();
	players_initialize_for_new_map();
	scenario_initialize_for_new_map();
	objects_initialize_for_new_map();
	render_initialize_for_new_map();
	structures_initialize_for_new_map();
	breakable_surfaces_initialize_for_new_map();
	decals_initialize_for_new_map();
	director_initialize_for_new_map();
	observer_initialize_for_new_map();
	contrails_initialize_for_new_map();
	particles_initialize_for_new_map();
	effects_initialize_for_new_map();
	particle_systems_initialize_for_new_map();
	sound_initialize_for_new_map();
	sound_classes_initialize_for_new_map();
	game_sound_initialize_for_new_map();
	weather_particle_systems_initialize_for_new_map();
	point_physics_initialize_for_new_map();
	game_engine_initialize_for_new_map();
	game_statistics_start();
	update_server_new();
	player_control_initialize_for_new_map();
	rumble_initialize_for_new_map();
	player_effect_initialize_for_new_map();
	ai_initialize_for_new_map();
	console_initialize_for_new_map();
	editor_initialize_for_new_map();
	cinematic_initialize_for_new_map();
	hs_initialize_for_new_map();
	recorded_animations_initialize_for_new_map();
	cheats_initialize_for_new_map();

	game_globals->active = TRUE;
	objects_place();

	if (!game_in_editor())
	{
		ai_place();
	}

	ui_widgets_safe_to_load(TRUE);
}

void game_dispose_from_old_map(void)
{
	rasterizer_dispose_from_old_map();
	game_state_dispose_from_old_map();
	cheats_dispose_from_old_map();
	recorded_animations_dispose_from_old_map();
	hs_dispose_from_old_map();
	cinematic_dispose_from_old_map();
	editor_dispose_from_old_map();
	ai_dispose_from_old_map();
	player_effect_dispose_from_old_map();
	rumble_dispose_from_old_map();
	point_physics_dispose_from_old_map();
	particle_systems_dispose_from_old_map();
	weather_particle_systems_dispose_from_old_map();
	decals_dispose_from_old_map();
	breakable_surfaces_dispose_from_old_map();
	structures_dispose_from_old_map();
	render_dispose_from_old_map();
	objects_dispose_from_old_map();
	director_dispose_from_old_map();
	observer_dispose_from_old_map();
	interface_dispose_from_old_map();
	players_dispose_from_old_map();
	contrails_dispose_from_old_map();
	particles_dispose_from_old_map();
	effects_dispose_from_old_map();
	game_sound_dispose_from_old_map();
	sound_classes_dispose_from_old_map();
	sound_dispose_from_old_map();
	game_allegiance_dispose_from_old_map();
	update_server_delete();
	game_engine_dispose_from_old_map();
	scenario_dispose_from_old_map();
	game_time_dispose_from_old_map();
	ui_widgets_close_all();
	ui_widgets_safe_to_load(FALSE);
	game_globals->active = FALSE;
}

void game_frame(real dt)
{
	real seconds_elapsed = game_globals->players_are_double_speed ? dt * 0.5f : dt;

	match_assert(THIS_FILE, 579, game_globals->active);

	collision_log_begin_period(1);
	particles_update(seconds_elapsed);
	contrails_update(seconds_elapsed);
	particle_systems_update(seconds_elapsed);
	widgets_update(seconds_elapsed);
	game_sound_update(seconds_elapsed);
	scenario_frame_update(seconds_elapsed);
	rasterizer_frame_update(seconds_elapsed);
	numeric_countdown_timer_update();
	collision_log_end_period();
}

void remove_quitting_players_from_game(void)
{
	if (game_engine_running())
	{
		long time = game_time_get();
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);

		while (player = (struct player_datum *)data_iterator_next(&iterator))
		{
			if (player->quit_out_of_game_time != NONE && !player->quit_out_of_game)
			{
				if (time == player->quit_out_of_game_time)
				{
					player->quit_out_of_game = TRUE;
					if (player->unit_index != NONE)
					{
						unit_get(player->unit_index);
						unit_kill_no_statistics(player->unit_index);
					}
				}
				else if (time > player->quit_out_of_game_time)
				{
					error(_error_silent, "player %x failed to quit, wanted %d is %d", iterator.index, player->quit_out_of_game_time, time);
				}
			}
		}
	}
}

void game_tick(void)
{
	profile_tick_start();
	collision_log_begin_period(0);
	real_math_reset_precision();

	{
		profile_function_enter(game_tick);

		match_assert(THIS_FILE, 647, game_globals->active);

		remove_quitting_players_from_game();
		game_allegiance_update();
		units_update();
		ai_update();
		players_update_before_game();
		effects_update(game_globals->players_are_double_speed ? SECONDS_PER_TICK * 0.5f : SECONDS_PER_TICK);
		lock_global_random_seed();
		rumble_update();
		first_person_weapons_update();
		unlock_global_random_seed();
		game_engine_update();
		editor_update();
		hs_update();
		recorded_animations_update();
		objects_update();
		players_update_after_game();
		hud_update();
		player_effect_update();

		profile_function_exit(game_tick);
	}

	collision_log_end_period();
	profile_tick_end();
}

void game_options_new(struct game_options *options)
{
	csmemset(options, 0, sizeof(struct game_options));
	options->code_version = 0;
	options->difficulty = _game_difficulty_level_normal;
	options->random_seed = 0xdeadbeef;
}

boolean game_options_verify(struct game_options const *options)
{
	if (options->difficulty >= 0 && options->difficulty < NUMBER_OF_GAME_DIFFICULTY_LEVELS)
	{
		return TRUE;
	}

	return FALSE;
}

void game_initial_pulse(void)
{
	struct data_iterator iterator;

	data_iterator_new(&iterator, player_data);

	while (data_iterator_next(&iterator))
	{
		game_engine_player_added(iterator.index);
	}

	game_engine_game_starting();
}

void game_set_players_are_double_speed(boolean players_are_double_speed)
{
	game_globals->players_are_double_speed = players_are_double_speed;
}

boolean game_players_are_double_speed(void)
{
	return game_globals->players_are_double_speed;
}

void game_difficulty_level_set(short difficulty)
{
	game_globals->options.difficulty = difficulty;
}

short game_difficulty_level_get(void)
{
	return game_globals->options.difficulty;
}

short game_difficulty_level_get_ignore_easy(void)
{
	return MAX(game_globals->options.difficulty, _game_difficulty_level_normal);
}

void game_set_game_variant(struct game_variant const *variant)
{
	if (!variant)
	{
		csmemset(&game_variant_global, 0, sizeof(game_variant_global));
	}
	else
	{
		game_variant_global = *variant;
	}
}

void game_set_game_engine_index(long game_engine_index)
{
	match_assert(THIS_FILE, 779, !"this is broken and should get updated for the variants, ask michael");
}

boolean game_all_quiet(void)
{
	if (dangerous_projectiles_near_player() ||
		dangerous_items_near_player() ||
		dangerous_effects_near_player() ||
		any_unit_is_dangerous() ||
		ai_enemies_can_see_player())
	{
		return FALSE;
	}

	return TRUE;
}

boolean game_safe_to_save(void)
{
	boolean safe = TRUE;

	if (ai_enemies_can_see_player())
	{
		if (debug_game_save)
		{
			console_warning("not safe to save: ai_enemies_can_see_player");
		}
		safe = FALSE;
	}
	else if (dangerous_projectiles_near_player())
	{
		if (debug_game_save)
		{
			console_warning("not safe to save: dangerous_projectiles_near_player");
		}
		safe = FALSE;
	}
	else if (dangerous_items_near_player())
	{
		if (debug_game_save)
		{
			console_warning("not safe to save: dangerous_items_near_player");
		}
		safe = FALSE;
	}
	else if (dangerous_effects_near_player())
	{
		if (debug_game_save)
		{
			console_warning("not safe to save: dangerous_effects_near_player");
		}
		safe = FALSE;
	}
	else if (any_unit_is_dangerous())
	{
		if (debug_game_save)
		{
			console_warning("not safe to save: any_unit_is_dangerous");
		}
		safe = FALSE;
	}
	else if (any_player_is_in_the_air())
	{
		if (debug_game_save)
		{
			console_warning("not safe to save: any_player_is_in_the_air");
		}
		safe = FALSE;
	}
	else if (any_player_is_dead())
	{
		if (debug_game_save)
		{
			console_warning("not safe to save: any_player_is_dead");
		}
		safe = FALSE;
	}
	else if (vehicle_moving_near_any_player())
	{
		if (debug_game_save)
		{
			console_warning("not safe to save: vehicle_moving_near_any_player");
		}
		safe = FALSE;
	}

	return safe;
}

boolean game_safe_to_speak(void)
{
	if (dangerous_projectiles_near_player() || any_player_is_dead())
	{
		return FALSE;
	}

	return TRUE;
}

boolean game_is_cooperative(void)
{
	return player_spawn_count > 1;
}

void game_set_game_variant_from_name(char const *name)
{
	struct game_variant variant = game_engine_get_variant_by_name(name);
	struct game_variant new_variant = variant;

	game_set_game_variant(&new_variant);
}
