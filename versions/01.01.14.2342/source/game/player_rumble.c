/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "input/input.h"
#include "interface/player_ui.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\player_rumble.c"

enum
{
	MAXIMUM_RUMBLE_IMPULSES = 8,
	NUMBER_OF_RUMBLE_FREQUENCIES = 2
};

enum
{
	_rumble_frequency_low = 0,
	_rumble_frequency_high
};

/* ---------- types */

struct rumble_data
{
	word left_frequency;
	word right_frequency;
};

struct player_rumble_datum
{
	struct vibrate_definition impulse[MAXIMUM_RUMBLE_IMPULSES];
	real time_elapsed[MAXIMUM_RUMBLE_IMPULSES];
	real left_frequency_continuous;
	real right_frequency_continuous;
};

struct scripted_rumble_datum
{
	real left_frequency;
	real right_frequency;
	real scale;
};

struct rumble_global_data
{
	struct player_rumble_datum player_rumble_data[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	struct scripted_rumble_datum scripted_rumble;
};

/* ---------- prototypes */

static struct rumble_data rumble_calculate(struct player_rumble_datum *datum);

/* ---------- globals */

static struct rumble_global_data *rumble_globals;

/* ---------- code */

void rumble_initialize(void)
{
	rumble_globals = (struct rumble_global_data *)game_state_malloc("rumble", NULL, sizeof(struct rumble_global_data));
}

void rumble_dispose(void)
{
}

void rumble_initialize_for_new_map(void)
{
	csmemset(rumble_globals, 0, sizeof(struct rumble_global_data));
}

void rumble_player_set_scripted_values(real left, real right)
{
	rumble_globals->scripted_rumble.left_frequency = left;
	rumble_globals->scripted_rumble.right_frequency = right;
}

void rumble_player_set_scale(real scale)
{
	rumble_globals->scripted_rumble.scale = scale;
}

void rumble_player_impulse(short local_player_index, struct vibrate_definition const *rumble_definition, real scale, real time_scale)
{
	struct player_rumble_datum *rumble_datum = &rumble_globals->player_rumble_data[local_player_index];
	struct vibrate_definition *replaced_impulse = &rumble_datum->impulse[0];
	real largest_timestamp = rumble_datum->time_elapsed[0];
	long impulse_index;

	match_assert(THIS_FILE, 164, rumble_definition);

	for (impulse_index = 1; impulse_index < MAXIMUM_RUMBLE_IMPULSES; impulse_index++)
	{
		if (largest_timestamp < rumble_datum->time_elapsed[impulse_index])
		{
			replaced_impulse = &rumble_datum->impulse[impulse_index];
			largest_timestamp = rumble_datum->time_elapsed[impulse_index];
		}
	}

	*replaced_impulse = *rumble_definition;

	{
		real frequency_scale = (1.0f - rumble_definition->zero_scale_factor) * scale + rumble_definition->zero_scale_factor;

		replaced_impulse->vibrate_frequencies[_rumble_frequency_low].frequency *= frequency_scale;
		replaced_impulse->vibrate_frequencies[_rumble_frequency_high].frequency *= frequency_scale;
		replaced_impulse->vibrate_frequencies[_rumble_frequency_low].duration *= time_scale;
		replaced_impulse->vibrate_frequencies[_rumble_frequency_high].duration *= time_scale;
	}

	rumble_datum->time_elapsed[replaced_impulse - rumble_datum->impulse] = 0.0f;
}

void rumble_player_clear(short local_player_index)
{
	struct player_rumble_datum *rumble_datum = &rumble_globals->player_rumble_data[local_player_index];

	csmemset(rumble_datum, 0, sizeof(struct player_rumble_datum));
}

void rumble_clear_all_now(void)
{
	long gamepad_index;

	csmemset(rumble_globals, 0, sizeof(struct rumble_global_data));

	for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
	{
		if (input_has_gamepad((short)gamepad_index))
		{
			input_set_gamepad_rumbler_state((short)gamepad_index, 0, 0);
		}
	}
}

void rumble_player_continuous(short local_player_index, real low_frequency_strength, real high_frequency_strength)
{
	struct player_rumble_datum *rumble_datum = &rumble_globals->player_rumble_data[local_player_index];

	rumble_datum->left_frequency_continuous = low_frequency_strength;
	rumble_datum->right_frequency_continuous = high_frequency_strength;
}

void rumble_dispose_from_old_map(void)
{
	short gamepad_index;

	for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
	{
		input_set_gamepad_rumbler_state(gamepad_index, 0, 0);
	}

	rumble_clear_all_now();
}

static struct rumble_data rumble_calculate(struct player_rumble_datum *datum)
{
	struct rumble_data result;
	real magnitudes[NUMBER_OF_RUMBLE_FREQUENCIES];
	short impulse_index;

	magnitudes[_rumble_frequency_low] = datum->left_frequency_continuous;
	magnitudes[_rumble_frequency_high] = datum->right_frequency_continuous;

	for (impulse_index = 0; impulse_index < MAXIMUM_RUMBLE_IMPULSES; impulse_index++)
	{
		real time_elapsed = datum->time_elapsed[impulse_index];
		long frequency_index;

		for (frequency_index = 0; frequency_index < NUMBER_OF_RUMBLE_FREQUENCIES; frequency_index++)
		{
			struct vibrate_frequency_definition *frequency = &datum->impulse[impulse_index].vibrate_frequencies[frequency_index];

			if (frequency->duration > time_elapsed)
			{
				magnitudes[frequency_index] += frequency->frequency * transition_function_evaluate(frequency->fade_function, PIN(1.0f - time_elapsed / frequency->duration, 0.0f, 1.0f));
			}
		}
	}

	if (rumble_globals->scripted_rumble.scale != 0.0f)
	{
		magnitudes[_rumble_frequency_low] += rumble_globals->scripted_rumble.left_frequency * rumble_globals->scripted_rumble.scale;
		magnitudes[_rumble_frequency_high] += rumble_globals->scripted_rumble.right_frequency * rumble_globals->scripted_rumble.scale;
	}

	result.left_frequency = (word)fast_ftol(PIN(magnitudes[_rumble_frequency_low] * UNSIGNED_SHORT_MAX, 0.0f, UNSIGNED_SHORT_MAX));
	result.right_frequency = (word)fast_ftol(PIN(magnitudes[_rumble_frequency_high] * UNSIGNED_SHORT_MAX, 0.0f, UNSIGNED_SHORT_MAX));

	return result;
}

void rumble_update(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct player_rumble_datum *rumble_datum = &rumble_globals->player_rumble_data[local_player_index];
		struct rumble_data rumble = rumble_calculate(rumble_datum);
		long player_index;
		long impulse_index;

		for (impulse_index = 0; impulse_index < MAXIMUM_RUMBLE_IMPULSES; impulse_index++)
		{
			rumble_datum->time_elapsed[impulse_index] += SECONDS_PER_TICK;
		}

		player_index = local_player_get_player_index(local_player_index);
		if (player_index != NONE)
		{
			long gamepad_index = player_get(player_index)->local_player_index;

			if (gamepad_index != NONE)
			{
				if (!player_ui_rumble_disabled(player_ui_get_single_player_local_player_from_controller((short)gamepad_index)))
				{
					input_set_gamepad_rumbler_state((short)gamepad_index, rumble.left_frequency, rumble.right_frequency);
				}
				else
				{
					input_set_gamepad_rumbler_state((short)gamepad_index, 0, 0);
				}
			}
		}
		else
		{
			input_set_gamepad_rumbler_state(local_player_index, 0, 0);
		}
	}
}
