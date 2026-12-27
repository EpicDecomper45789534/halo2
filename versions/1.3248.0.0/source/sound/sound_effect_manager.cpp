#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/runtime_state.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "sound/game_sound.h"
#include "sound/game_sound_definitions.h"
#include "sound/looping_sound_manager.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_effect_definitions.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_identifier_generator.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_playback_controller.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_effect_manager.cpp"

enum
{
	k_maximum_sound_effects = 16
};

enum e_sound_effect_source_type
{
	_sound_effect_source_manual = 0,
	_sound_effect_source_impulse,
	_sound_effect_source_looping,
	k_number_of_sound_effect_source_types
};

/* s_sound_effect_datum.flags */
enum
{
	_sound_effect_finished_bit = 0,
	_sound_effect_stop_abnormally_bit,
	_sound_effect_use_alternate_bit,
	_sound_effect_stop_tracking_bit,
	_sound_effect_source_stopped_bit,
	k_number_of_sound_effect_flags
};

enum e_sound_effect_refresh_state
{
	_sound_effect_refresh_start = 0,
	_sound_effect_refresh_update,
	_sound_effect_refresh_stop,
	k_number_of_sound_effect_refresh_states
};

/* ---------- macros */

#define sound_effect_get(index) (DATUM_GET(g_sound_effect_data, index, s_sound_effect_datum))

/* ---------- types */

struct s_sound_effect_datum
{
	bool finished() const
	{
		return TEST_BIT(flags, _sound_effect_finished_bit);
	}

	bool stopping_abnormally() const
	{
		return TEST_BIT(flags, _sound_effect_stop_abnormally_bit);
	}

	bool source_stopped() const
	{
		return TEST_BIT(flags, _sound_effect_source_stopped_bit);
	}

	long get_identifier(long sound_effect_index) const
	{
		return source_type == _sound_effect_source_manual ?
			create_sound_identifier(sound_effect_index, _sound_identifier_output_effect) :
			source_sound_identifier;
	}

	short identifier;
	byte flip_flop;
	c_enum<e_sound_effect_source_type, char, _sound_effect_source_manual, k_number_of_sound_effect_source_types> source_type;
	word flags;
	word playback_flags;
	long playback_controller_index;
	union
	{
		long source_sound_identifier;
		real scale;
	};
	s_sound_effect_definition const *sound_effect_definition;
};

/* Kept at the end of the track data of the sound that has the effect. */
struct s_sound_effect_track_data
{
	long sound_effect_index;
	s_sound_tracker const *original_tracker;
};

/* ---------- prototypes */

bool sound_effect_track_and_update_internal(long sound_effect_index);
static void sound_effect_stop_internal(long sound_effect_index);
void sound_effect_update_components_internal(long sound_effect_index, e_sound_effect_refresh_state effect_refresh_state);
bool sound_effect_track_component_sound(long source_identifier, long unused_definition_index, void const *track_data, s_sound_source *source);
bool sound_effect_track_origin_sound(long source_identifier, long unused_definition_index, void const *track_data, s_sound_source *source);
void sound_effect_notify_origin_in_channel(long source_identifier, long definition_index, long sound_datum_index, void *update_data);
void sound_effect_notify_origin_sound(long source_identifier, void const *update_data, long sound_definition_index, long pitch_range_index, s_sound_permutation const *playing_permutation, real estimated_seconds_playing);
bool sound_effect_update_origin_sound_output_properties(long source_identifier, long definition_index, void const *update_data, s_sound_output_parameters *output_parameters);
void sound_effect_on_origin_sound_stop(long source_identifier, long sound_datum_index, e_sound_event_stop_reason reason);
void sound_effect_on_origin_sound_scripted_stop(long source_identifier, long sound_datum_index);
void sound_effect_get_source(long sound_effect_index, s_sound_source *source);
long sound_effect_new(s_sound_effect_definition const *sound_effect_definition);
static void sound_effect_delete(long sound_effect_index);
s_sound_effect_track_data *sound_effect_get_track_data(void *sound_datum_track_data);
s_sound_effect_track_data const *sound_effect_get_track_data_const(void const *sound_datum_track_data);

/* ---------- globals */

s_data_array *g_sound_effect_data;

static s_sound_tracker const g_sound_effect_origin_tracker =
{
	sound_effect_track_origin_sound,
	sound_effect_notify_origin_in_channel,
	sound_effect_notify_origin_sound,
	sound_effect_update_origin_sound_output_properties,
	sound_effect_on_origin_sound_stop,
	sound_effect_on_origin_sound_scripted_stop,
	NULL,
	NULL
};

static s_sound_tracker const g_sound_effect_component_tracker =
{
	sound_effect_track_component_sound,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL
};

static e_looping_sound_refresh_state const k_effect_to_loop_refresh_map[k_number_of_sound_effect_refresh_states] =
{
	_looping_sound_refresh_start,
	_looping_sound_refresh_loop,
	_looping_sound_refresh_stop
};

static e_looping_sound_refresh_state const k_game_loop_to_loop_refresh_map[k_number_of_game_looping_sound_states] =
{
	_looping_sound_refresh_start,
	_looping_sound_refresh_loop,
	_looping_sound_refresh_stop,
	_looping_sound_refresh_stop
};

/* ---------- public code */

void sound_effect_manager_set_scale_manual(long sound_effect_index, real scale)
{
	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	match_assert(THIS_FILE, 369, sound_effect->source_type==_sound_effect_source_manual);

	sound_effect->scale = scale;
}

void sound_effect_manager_stop_manual(long sound_effect_index)
{
	sound_effect_stop_internal(sound_effect_index);
}

void sound_effects_update(void)
{
	c_data_iterator<s_sound_effect_datum> sound_effect_iterator;

	sound_effect_iterator.begin(g_sound_effect_data);
	while (sound_effect_iterator.next())
	{
		long sound_effect_index = sound_effect_iterator.get_index();
		s_sound_effect_datum const *sound_effect = sound_effect_iterator.get_datum();

		if (sound_effect->finished())
		{
			sound_effect_delete(sound_effect_index);
		}
		else if (sound_effect_track_and_update_internal(sound_effect_index))
		{
			sound_effect_update_components_internal(sound_effect_index, _sound_effect_refresh_update);
		}
	}
}

bool sound_effect_manager_initialize(void)
{
	match_assert(THIS_FILE, 407, !g_sound_effect_data);

	g_sound_effect_data = runtime_state_data_new("sounds effects", k_maximum_sound_effects, sizeof(s_sound_effect_datum));
	if (g_sound_effect_data != NULL)
	{
		data_make_valid(g_sound_effect_data);
	}

	return g_sound_effect_data != NULL;
}

void sound_effect_manager_dispose_from_old_map(void)
{
	if (g_sound_effect_data != NULL)
	{
		match_assert(THIS_FILE, 422, g_sound_effect_data->actual_count==0);
	}
}

void sound_effect_manager_stop_all(void)
{
	c_data_iterator<s_sound_effect_datum> sound_effect_iterator;

	sound_effect_iterator.begin(g_sound_effect_data);
	while (sound_effect_iterator.next())
	{
		sound_effect_delete(sound_effect_iterator.get_index());
	}
}

/* ---------- private code */

bool sound_effect_track_and_update_internal(long sound_effect_index)
{
	bool update_components = false;
	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	match_assert(THIS_FILE, 459, !sound_effect->finished());

	switch (sound_effect->source_type)
	{
	case _sound_effect_source_impulse:
		if (!TEST_BIT(sound_effect->flags, _sound_effect_stop_tracking_bit) && !TEST_BIT(sound_effect->flags, _sound_effect_source_stopped_bit))
		{
			match_assert(THIS_FILE, 467, sound_effect->get_identifier(sound_effect_index)!=NONE);

			sound_datum *source_sound = sound_get(sound_effect->source_sound_identifier);
			s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data(source_sound->track_data);
			c_sound_datum_flags fake_sound_datum_flags;

			update_components = sound_track_and_update(sound_effect->source_sound_identifier, effect_track_data->original_tracker, &fake_sound_datum_flags);

			if (fake_sound_datum_flags.test(_sound_stop_tracking_bit))
			{
				SET_BIT(sound_effect->flags, _sound_effect_stop_tracking_bit, true);
			}
		}
		else
		{
			update_components = true;
		}
		break;

	case _sound_effect_source_looping:
		match_assert(THIS_FILE, 489, sound_effect->get_identifier(sound_effect_index)!=NONE);
		update_components = false;
		break;

	case _sound_effect_source_manual:
		update_components = !TEST_BIT(sound_effect->flags, _sound_effect_source_stopped_bit);
		break;

	default:
		match_vwarn(THIS_FILE, 498, false, NULL);
		break;
	}

	return update_components;
}

static void sound_effect_stop_internal(long sound_effect_index)
{
	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	SET_BIT(sound_effect->flags, _sound_effect_stop_tracking_bit, true);
	SET_BIT(sound_effect->flags, _sound_effect_source_stopped_bit, true);
	sound_effect_update_components_internal(sound_effect_index, _sound_effect_refresh_stop);
	SET_BIT(sound_effect->flags, _sound_effect_finished_bit, true);
}

bool sound_effect_track_component_sound(long source_identifier, long unused_definition_index, void const *track_data, s_sound_source *source)
{
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(track_data);
	s_sound_effect_datum const *sound_effect = (s_sound_effect_datum const *)datum_try_and_get(g_sound_effect_data, effect_track_data->sound_effect_index);
	bool continue_playing = sound_effect != NULL && !sound_effect->finished();

	if (continue_playing && sound_effect != NULL && !sound_effect->source_stopped())
	{
		sound_effect_get_source(effect_track_data->sound_effect_index, source);
	}

	return continue_playing;
}

bool sound_effect_track_origin_sound(long source_identifier, long unused_definition_index, void const *track_data, s_sound_source *source)
{
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(track_data);
	s_sound_effect_datum const *sound_effect = sound_effect_get(effect_track_data->sound_effect_index);

	bool continue_playing = !sound_effect->source_stopped();

	if (continue_playing)
	{
		sound_effect_get_source(effect_track_data->sound_effect_index, source);
	}

	return continue_playing;
}

void sound_effect_notify_origin_in_channel(long source_identifier, long definition_index, long sound_datum_index, void *update_data)
{
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(update_data);

	if (effect_track_data->original_tracker != NULL && effect_track_data->original_tracker->notify_channel_proc != NULL)
	{
		effect_track_data->original_tracker->notify_channel_proc(source_identifier, definition_index, sound_datum_index, update_data);
	}
}

void sound_effect_notify_origin_sound(long source_identifier, void const *update_data, long sound_definition_index, long pitch_range_index, s_sound_permutation const *playing_permutation, real estimated_seconds_playing)
{
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(update_data);

	if (effect_track_data->original_tracker != NULL && effect_track_data->original_tracker->notify_proc != NULL)
	{
		effect_track_data->original_tracker->notify_proc(source_identifier, update_data, sound_definition_index, pitch_range_index, playing_permutation, estimated_seconds_playing);
	}
}

bool sound_effect_update_origin_sound_output_properties(long source_identifier, long definition_index, void const *update_data, s_sound_output_parameters *output_parameters)
{
	bool updated = false;
	s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(update_data);

	if (effect_track_data->original_tracker != NULL && effect_track_data->original_tracker->update_output_proc != NULL)
	{
		updated = effect_track_data->original_tracker->update_output_proc(source_identifier, definition_index, update_data, output_parameters);
	}

	return updated;
}

void sound_effect_on_origin_sound_stop(long source_identifier, long sound_datum_index, e_sound_event_stop_reason reason)
{
	if (reason != _sound_stopped_all)
	{
		sound_datum const *sound = sound_get(sound_datum_index);
		s_sound_effect_track_data const *effect_track_data = sound_effect_get_track_data_const(sound->track_data);
		s_sound_effect_datum *sound_effect = sound_effect_get(effect_track_data->sound_effect_index);

		match_assert(THIS_FILE, 776, sound_effect->source_type==_sound_effect_source_impulse);
		match_assert(THIS_FILE, 777, sound_effect->get_identifier(effect_track_data->sound_effect_index)==sound_datum_index);

		if (effect_track_data->original_tracker != NULL && effect_track_data->original_tracker->on_stop_proc != NULL)
		{
			effect_track_data->original_tracker->on_stop_proc(source_identifier, sound_datum_index, reason);
		}

		SET_BIT(sound_effect->flags, _sound_effect_stop_abnormally_bit, reason != _sound_stopped_ended);

		sound_effect_stop_internal(effect_track_data->sound_effect_index);
	}
}

long sound_effect_new(s_sound_effect_definition const *sound_effect_definition)
{
	long sound_effect_index = NONE;

	match_assert(THIS_FILE, 921, sound_effect_definition);

	if (sound_effect_definition->component_sounds.count != 0)
	{
		sound_effect_index = datum_new(g_sound_effect_data);

		if (sound_effect_index != NONE)
		{
			s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

			sound_effect->sound_effect_definition = sound_effect_definition;
			sound_effect->playback_controller_index = NONE;
		}
	}

	return sound_effect_index;
}

static void sound_effect_delete(long sound_effect_index)
{
	s_sound_effect_datum *sound_effect = sound_effect_get(sound_effect_index);

	if (sound_effect->playback_controller_index != NONE)
	{
		sound_playback_controller_release_reference(sound_effect->playback_controller_index);
		sound_effect->playback_controller_index = NONE;
	}

	datum_delete(g_sound_effect_data, sound_effect_index);
}
