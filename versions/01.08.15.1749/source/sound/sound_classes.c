/* ---------- headers */

#include "cseries/cseries.h"
#include "saved_games/game_state.h"
#include "sound/sound_classes.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\sound\\sound_classes.c"

/* ---------- types */

struct sound_class_datum
{
	real desired_gain;
	real gain;
	short ticks;
};

/* ---------- prototypes */

static struct sound_class_datum *sound_class_datum_get(short index);

/* ---------- globals */

struct sound_class_definition sound_classes[NUMBER_OF_SOUND_CLASSES] =
{
	{ 6, 4, 100, FALSE, 4, _sound_cache_miss_mode_discard, 0.5f, 0.0f, 1.4f, 8.0f, 1.0f, 1.0f },
	{ 4, 1, 200, FALSE, 5, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 8.0f, 120.0f, 1.0f, 1.0f },
	{ 0 },
	{ 0 },
	{ 4, 1, 0, FALSE, 4, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 4.0f, 70.0f, 1.0f, 1.0f },
	{ 4, 1, 500, FALSE, 4, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 1.0f, 9.0f, 1.0f, 1.0f },
	{ 4, 1, 500, FALSE, 4, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 1.0f, 9.0f, 1.0f, 1.0f },
	{ 4, 1, 60, FALSE, 4, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 1.0f, 9.0f, 1.0f, 1.0f },
	{ 4, 1, 500, FALSE, 4, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 1.0f, 9.0f, 1.0f, 1.0f },
	{ 4, 1, 500, FALSE, 4, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 1.0f, 9.0f, 1.0f, 1.0f },
	{ 4, 1, 500, FALSE, 4, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 1.0f, 9.0f, 1.0f, 1.0f },
	{ 0 },
	{ 0 },
	{ 4, 1, 100, FALSE, 3, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 0.5f, 3.0f, 0.0f, 1.0f },
	{ 4, 1, 100, FALSE, 3, _sound_cache_miss_mode_discard, 0.5f, 0.0f, 0.5f, 3.0f, 0.0f, 1.0f },
	{ 4, 1, 1000, FALSE, 3, _sound_cache_miss_mode_discard, 0.5f, 0.0f, 0.5f, 3.0f, 0.0f, 1.0f },
	{ 0 },
	{ 0 },
	{ 4, 1, 200, FALSE, 3, _sound_cache_miss_mode_discard, 0.5f, 0.0f, 0.9f, 10.0f, 1.0f, 1.0f },
	{ 4, 1, 100, TRUE, 3, _sound_cache_miss_mode_postpone, 0.8f, 0.0f, 3.0f, 20.0f, 0.0f, 1.0f },
	{ 0 },
	{ 0 },
	{ 4, 2, 400, FALSE, 3, _sound_cache_miss_mode_discard, 0.5f, 0.0f, 1.4f, 8.0f, 1.0f, 1.0f },
	{ 4, 2, 100, FALSE, 3, _sound_cache_miss_mode_postpone, 0.9f, 0.0f, 1.4f, 8.0f, 1.0f, 1.0f },
	{ 0 },
	{ 0 },
	{ 4, 1, 100, FALSE, 2, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 0.9f, 5.0f, 1.0f, 1.0f },
	{ 4, 1, 100, FALSE, 2, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 0.9f, 5.0f, 1.0f, 1.0f },
	{ 4, 1, 100, FALSE, 1, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 0.9f, 5.0f, 1.0f, 1.0f },
	{ 4, 1, 100, FALSE, 1, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 0.9f, 5.0f, 1.0f, 1.0f },
	{ 4, 1, 100, FALSE, 1, _sound_cache_miss_mode_postpone, 0.5f, 0.0f, 0.5f, 3.0f, 1.0f, 1.0f },
	{ 0 },
	{ 4, 4, 100, FALSE, 2, _sound_cache_miss_mode_postpone, 1.0f, 0.0f, 0.9f, 5.0f, 0.0f, 1.0f },
	{ 4, 1, 100, FALSE, 1, _sound_cache_miss_mode_postpone, 1.0f, 0.0f, 0.9f, 5.0f, 0.0f, 1.0f },
	{ 4, 1, 100, FALSE, 1, _sound_cache_miss_mode_postpone, 1.0f, 0.0f, 0.9f, 5.0f, 0.0f, 1.0f },
	{ 4, 1, 100, FALSE, 1, _sound_cache_miss_mode_postpone, 1.0f, 0.0f, 0.5f, 3.0f, 0.0f, 1.0f },
	{ 0 },
	{ 0 },
	{ 0 },
	{ 4, 1, 100, FALSE, 4, _sound_cache_miss_mode_postpone, 1.0f, 0.0f, 0.5f, 3.0f, 1.0f, 1.0f },
	{ 0 },
	{ 0 },
	{ 0 },
	{ 0 },
	{ 4, 4, 100, TRUE, 6, _sound_cache_miss_mode_postpone, 0.8f, 0.0f, 3.0f, 20.0f, 0.0f, 1.0f },
	{ 4, 4, 100, FALSE, 3, _sound_cache_miss_mode_postpone, 0.8f, 0.0f, 2.0f, 5.0f, 0.0f, 1.0f },
	{ 4, 4, 100, TRUE, 5, _sound_cache_miss_mode_postpone, 0.8f, 0.0f, 3.0f, 20.0f, 0.0f, 1.0f },
	{ 4, 4, 100, TRUE, 6, _sound_cache_miss_mode_postpone, 0.8f, 0.0f, 3.0f, 20.0f, 0.0f, 1.0f },
	{ 0 },
	{ 0 },
	{ 4, 1, 100, FALSE, 5, _sound_cache_miss_mode_postpone, 1.0f, 0.0f, 3.0f, 20.0f, 1.0f, 1.0f }
};

char const *sound_class_names[NUMBER_OF_SOUND_CLASSES] =
{
	"projectile_impact",
	"projectile_detonation",
	"",
	"",
	"weapon_fire",
	"weapon_ready",
	"weapon_reload",
	"weapon_empty",
	"weapon_charge",
	"weapon_overheat",
	"weapon_idle",
	"",
	"",
	"object_impacts",
	"particle_impacts",
	"slow_particle_impacts",
	"",
	"",
	"unit_footsteps",
	"unit_dialog",
	"",
	"",
	"vehicle_collision",
	"vehicle_engine",
	"",
	"",
	"device_door",
	"device_force_field",
	"device_machinery",
	"device_nature",
	"device_computers",
	"",
	"music",
	"ambient_nature",
	"ambient_machinery",
	"ambient_computers",
	"",
	"",
	"",
	"first_person_damage",
	"",
	"",
	"",
	"",
	"scripted_dialog_player",
	"scripted_effect",
	"scripted_dialog_other",
	"scripted_dialog_force_unspatialized",
	"",
	"",
	"game_event"
};

struct sound_class_datum *sound_class_data;

/* ---------- public code */

void sound_classes_initialize(void)
{
	sound_class_data = game_state_malloc("sound classes", NULL, NUMBER_OF_SOUND_CLASSES * sizeof(struct sound_class_datum));
}

void sound_classes_initialize_for_new_map(void)
{
	short class_index;

	for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		struct sound_class_datum *datum = sound_class_datum_get(class_index);

		datum->desired_gain = datum->gain = 1.0f;
		datum->ticks = 0;
	}
}

void sound_classes_dispose_from_old_map(void)
{
}

void sound_classes_dispose(void)
{
	sound_class_data = NULL;
}

void sound_classes_update(long ticks_elapsed)
{
	if (ticks_elapsed > 0)
	{
		short class_index;

		for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
		{
			struct sound_class_datum *datum = sound_class_datum_get(class_index);

			if (datum->ticks > ticks_elapsed)
			{
				datum->gain += (datum->desired_gain - datum->gain) * ((real)ticks_elapsed / datum->ticks);
				datum->ticks -= ticks_elapsed;
			}
			else
			{
				datum->gain = datum->desired_gain;
				datum->ticks = 0;
			}
		}
	}
}

real sound_class_get_gain(short class_index)
{
	return sound_class_datum_get(class_index)->gain;
}

void sound_class_set_gain(char const *substring, real gain, short ticks)
{
	short class_index;

	for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			struct sound_class_datum *datum = sound_class_datum_get(class_index);

			datum->desired_gain = PIN(gain, 0.0f, 1.0f);
			datum->ticks = FLOOR(ticks, 0);
		}
	}
}

void debug_sound_classes_enable(char const *substring, boolean enabled)
{
	short class_index;

	for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_get(class_index)->disabled = !enabled;
		}
	}
}

void debug_sound_classes_set_distances(char const *substring, real minimum_distance, real maximum_distance)
{
	short class_index;

	for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_get(class_index)->minimum_distance = minimum_distance;
			sound_class_get(class_index)->maximum_distance = maximum_distance;
		}
	}
}

void debug_sound_classes_set_wet(char const *substring, real wet)
{
	short class_index;

	for (class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_get(class_index)->reverb_damping_factor = PIN(1.0f - wet, 0.0f, 1.0f);
		}
	}
}

/* ---------- private code */

static struct sound_class_datum *sound_class_datum_get(short index)
{
	match_assert(THIS_FILE, 288, index>=0 && index<NUMBER_OF_SOUND_CLASSES);
	match_assert(THIS_FILE, 289, sound_class_data);

	return &sound_class_data[index];
}
