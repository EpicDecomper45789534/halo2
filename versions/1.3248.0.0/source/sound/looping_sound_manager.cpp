#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_state.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/looping_sound_manager.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_identifier_generator.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_math.h"
#include "sound/sound_playback_controller.h"
#include "tag_files/tag_files.h"
#include "toolbox/misc_helpers.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\looping_sound_manager.cpp"

enum
{
	k_maximum_looping_sounds = 128,
	k_maximum_tracks_per_looping_sound = 3,
	k_maximum_details_per_looping_sound = 12
};

enum e_looping_sound_datum_flag_bit
{
	_looping_sound_datum_play_alternate_bit = 0,
	_looping_sound_datum_play_to_completion_bit,
	_looping_sound_datum_dont_play_details_bit,
	_looping_sound_datum_ordered_permutations_finished_bit,
	k_number_of_looping_sound_datum_flags
};

enum e_looping_sound_playback_state
{
	_looping_sound_playback_start = 0,
	_looping_sound_playback_loop,
	_looping_sound_playback_stop,
	_looping_sound_playback_alt_in,
	_looping_sound_playback_alt_loop,
	_looping_sound_playback_alt_out,
	_looping_sound_playback_alt_stop,
	k_number_of_looping_sound_playback_states,

	k_alternate_playback_state_mask = FLAG(_looping_sound_playback_alt_in) | FLAG(_looping_sound_playback_alt_loop) | FLAG(_looping_sound_playback_alt_stop)
};

enum e_looping_sound_track_component_bit
{
	_track_component_cannot_transition_bit = 0,
	k_number_of_track_component_bits
};

enum
{
	k_looping_sound_refresh_create_flags = FLAG(_looping_sound_refresh_start) | FLAG(_looping_sound_refresh_loop)
};

/* ---------- macros */

#define looping_sound_get(index) (DATUM_GET(g_looping_sound_data, index, looping_sound_datum))
#define looping_sound_try_and_get(index) ((looping_sound_datum *)datum_try_and_get(g_looping_sound_data, index))

/* ---------- types */

struct loop_impulse_sound_tracking_data
{
	real_vector3d position_offset;
};

struct looping_sound_detail_datum
{
	long next_play_time;
};

struct looping_sound_track_datum
{
	long primary_sound_index;
	unsigned long deterministic_range_permutation_flags;
	unsigned long deterministic_random_seed;
	c_enum<e_looping_sound_playback_state, char, _looping_sound_playback_start, k_number_of_looping_sound_playback_states> current_playback_state;
	c_enum<e_looping_sound_playback_state, char, _looping_sound_playback_start, k_number_of_looping_sound_playback_states> queued_playback_state;
	char playing_sound_count;
	real pitch_scale;

	bool in_alternate_state() const;
	bool state_change_pending(looping_sound_track *track_definition) const;
	long get_queued_definition_index(looping_sound_track *track_definition) const;
	bool can_use_marker_transition() const;
};

/* The track_data of a sound that belongs to a track. The sounds of a track are a ring. */
struct s_looping_sound_component_track_data
{
	long playback_controller_index;
	c_enum<long, char, 0, k_maximum_tracks_per_looping_sound> track_index;
	c_flags<e_looping_sound_track_component_bit, byte, k_number_of_track_component_bits> flags;
	char controller_synch_id;
	char interpolate_on_playing_sound_count;
	unsigned long random_seed;
	unsigned long range_permutation_flags;
	long next_track_sound_index;
	long prev_track_sound_index;
};

struct looping_sound_datum
{
	short identifier;
	c_flags<e_sound_playback_bit, unsigned short, k_number_of_sound_playback_flags> playback_flags;
	long definition_index;
	long loop_identifier;
	s_sound_source source;
	c_flags<e_looping_sound_datum_flag_bit, byte, k_number_of_looping_sound_datum_flags> loop_flags;
	char component_sound_count;
	c_enum<e_looping_sound_refresh_state, char, _looping_sound_refresh_start, NUMBER_OF_LOOPING_SOUND_REFRESH_STATES> last_refresh_state;
	byte flip_flop;
	long playback_controller_index;
	c_static_array<looping_sound_detail_datum, k_maximum_details_per_looping_sound> details;
	c_static_array<looping_sound_track_datum, k_maximum_tracks_per_looping_sound> tracks;
	c_static_array<real, k_number_of_positional_speakers> override_speaker_gains;

	bool ordered_permutations_finished() const;
	bool alternate() const;
	bool wait_until_components_finish() const;
	bool can_play_details() const;
};

class c_track_sound
{
public:
	c_track_sound(long sound_index);

	s_looping_sound_component_track_data *get_track_data();
	long get_next_index() const;

private:
	long m_sound_index;
	s_looping_sound_component_track_data *m_track_data;
};

class c_track_sound_iterator
{
public:
	c_track_sound_iterator(long primary_sound_index);

	bool next();
	long get_index() const;

private:
	long m_start_sound_index;
	long m_iter_sound_index;
	long m_iteration_count;
};

/* ---------- prototypes */

void looping_sound_in_channel(long looping_sound_index, long sound_definition_index, long sound_datum_index, void *update_data);
bool looping_sound_update_output_properties(long source_identifier, long definition_index, void const *update_data, s_sound_output_parameters *output_parameters);
void looping_sound_stop(long looping_sound_identifier, long sound_datum_index, e_sound_event_stop_reason unused_stop_reason);
static void looping_sound_delete(long loop_index);
long looping_sound_find_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index);
long looping_sound_find_or_create_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index, short type, unsigned long *in_out_random_seed);
long looping_sound_new_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index, short type, unsigned long *in_out_random_seed);
bool track_loop_track_sound(long looping_sound_index, long sound_definition_index, void const *context, s_sound_source *source);
bool track_loop_detail_impulse_sound(long looping_sound_index, long definition_index, loop_impulse_sound_tracking_data const *track_data, s_sound_source *source);
bool are_detail_sounds_equivalent(loop_impulse_sound_tracking_data const *lhs_track_data, loop_impulse_sound_tracking_data const *rhs_track_data);
bool are_loop_tracks_equivalent(void const *lhs_unused, void const *rhs_unused);

/* ---------- globals */

s_data_array *g_looping_sound_data;

static real const sound_inaudible_fade_back_in_time = 0.5f;
static real const sound_pitch_range_fade_time = 0.75f;

static s_sound_tracker const g_loop_track_tracker =
{
	track_loop_track_sound,
	looping_sound_in_channel,
	NULL,
	looping_sound_update_output_properties,
	looping_sound_stop,
	NULL,
	are_loop_tracks_equivalent,
	NULL
};

static s_sound_tracker const g_loop_detail_tracker =
{
	(bool (*)(long, long, void const *, s_sound_source *))track_loop_detail_impulse_sound,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	(bool (*)(void const *, void const *))are_detail_sounds_equivalent,
	NULL
};

static e_looping_sound_playback_state const g_next_playback_state[k_number_of_looping_sound_playback_states] =
{
	_looping_sound_playback_loop,
	_looping_sound_playback_loop,
	_looping_sound_playback_stop,
	_looping_sound_playback_alt_out,
	_looping_sound_playback_alt_out,
	_looping_sound_playback_loop,
	_looping_sound_playback_alt_stop
};

static e_looping_sound_playback_state const g_next_alternate_playback_state[k_number_of_looping_sound_playback_states] =
{
	_looping_sound_playback_alt_in,
	_looping_sound_playback_alt_in,
	_looping_sound_playback_stop,
	_looping_sound_playback_alt_loop,
	_looping_sound_playback_alt_loop,
	_looping_sound_playback_alt_in,
	_looping_sound_playback_alt_stop
};

tag_reference looping_sound_track::*const g_loop_component_offsets[k_number_of_looping_sound_playback_states] =
{
	&looping_sound_track::start_sound,
	&looping_sound_track::loop_sound,
	&looping_sound_track::stop_sound,
	&looping_sound_track::alternate_transition_in_sound,
	&looping_sound_track::alternate_loop_sound,
	&looping_sound_track::alternate_transition_out_sound,
	&looping_sound_track::alternate_stop_sound
};

/* ---------- inline code */

inline long looping_sound_track_datum::get_queued_definition_index(looping_sound_track *track_definition) const
{
	match_assert(THIS_FILE, 255, track_definition);
	match_assert(THIS_FILE, 256, queued_playback_state.in_range());

	return (track_definition->*g_loop_component_offsets[queued_playback_state]).index;
}

inline c_track_sound::c_track_sound(long sound_index)
{
	m_sound_index = sound_index;

	sound_datum *sound = sound_get(m_sound_index);

	match_assert(THIS_FILE, 342, sound->tracker==&g_loop_track_tracker);

	m_track_data = (s_looping_sound_component_track_data *)sound->track_data;
}

inline long c_track_sound::get_next_index() const
{
	return m_track_data->next_track_sound_index;
}

inline c_track_sound_iterator::c_track_sound_iterator(long primary_sound_index)
{
	m_start_sound_index = primary_sound_index;
	m_iter_sound_index = primary_sound_index;
	m_iteration_count = 0;
}

inline bool c_track_sound_iterator::next()
{
	if (m_iteration_count > 0 && m_iter_sound_index != NONE)
	{
		m_iter_sound_index = c_track_sound(m_iter_sound_index).get_next_index();

		if (m_iter_sound_index == m_start_sound_index)
		{
			m_iter_sound_index = NONE;
		}
	}

	m_iteration_count++;

	return m_iter_sound_index != NONE;
}

inline long c_track_sound_iterator::get_index() const
{
	return m_iter_sound_index;
}

/* ---------- code */

bool looping_sound_initialize(void)
{
	match_assert(THIS_FILE, 409, !g_looping_sound_data);

	g_looping_sound_data = runtime_state_data_new("looping sounds", k_maximum_looping_sounds, sizeof(looping_sound_datum));

	if (g_looping_sound_data)
	{
		data_make_valid(g_looping_sound_data);
	}

	return g_looping_sound_data != NULL;
}

void looping_sound_initialize_for_new_structure_bsp(void)
{
	for (long loop_index = data_next_index(g_looping_sound_data, NONE); loop_index != NONE; loop_index = data_next_index(g_looping_sound_data, loop_index))
	{
		looping_sound_datum *loop = looping_sound_get(loop_index);

		if (loop->source.spatialization_mode == _sound_spatialization_mode_absolute)
		{
			scenario_location_from_point(&loop->source.location.game_location, &loop->source.location.position);
		}
	}
}

void looping_sound_dispose_from_old_map(void)
{
	if (g_looping_sound_data)
	{
		data_delete_all(g_looping_sound_data);
	}
}

void looping_sound_manager_reset(void)
{
	if (g_looping_sound_data)
	{
		c_data_iterator<looping_sound_datum> loop_iterator;

		loop_iterator.begin(g_looping_sound_data);

		while (loop_iterator.next())
		{
			looping_sound_delete(loop_iterator.get_index());
		}
	}
}

void looping_sound_stop(long looping_sound_identifier, long sound_datum_index, e_sound_event_stop_reason unused_stop_reason)
{
	looping_sound_datum *loop = looping_sound_try_and_get(looping_sound_identifier);
	sound_datum *sound = sound_get(sound_datum_index);
	s_looping_sound_component_track_data const *track_data = (s_looping_sound_component_track_data const *)sound->track_data;
	long loop_track_index = track_data->track_index;

	match_assert(THIS_FILE, 1007, _tmpl_IN_RANGE<long>(loop_track_index, 0, (long)NUMBEROF(loop->tracks)-1));

	long next_primary_sound_index = NONE;

	if (track_data->next_track_sound_index != sound_datum_index)
	{
		sound_datum *prev_sound = sound_get(track_data->prev_track_sound_index);

		match_assert(THIS_FILE, 1015, prev_sound->tracker==&g_loop_track_tracker);

		s_looping_sound_component_track_data *prev_track_data = (s_looping_sound_component_track_data *)prev_sound->track_data;
		sound_datum *next_sound = sound_get(track_data->next_track_sound_index);

		match_assert(THIS_FILE, 1019, next_sound->tracker==&g_loop_track_tracker);

		s_looping_sound_component_track_data *next_track_data = (s_looping_sound_component_track_data *)next_sound->track_data;

		prev_track_data->next_track_sound_index = track_data->next_track_sound_index;
		next_track_data->prev_track_sound_index = track_data->prev_track_sound_index;
		next_primary_sound_index = track_data->next_track_sound_index;
	}
	else
	{
		match_assert(THIS_FILE, 1029, track_data->prev_track_sound_index==sound_datum_index);
	}

	if (loop)
	{
		loop->component_sound_count -= 1;

		match_assert(THIS_FILE, 1036, loop->component_sound_count>=0);

		if (loop->tracks[loop_track_index].primary_sound_index == sound_datum_index)
		{
			loop->tracks[loop_track_index].primary_sound_index = next_primary_sound_index;
		}
	}

	if (track_data->playback_controller_index != NONE)
	{
		c_sound_playback_controller *controller = sound_playback_controller_try_and_get(track_data->playback_controller_index);

		if (controller && track_data->controller_synch_id == NONE)
		{
			controller->synchronized_sound_ready(NONE);
		}
	}
}

static void looping_sound_delete(long loop_index)
{
	looping_sound_datum *loop = looping_sound_get(loop_index);

	sound_playback_controller_release_reference(loop->playback_controller_index);
	datum_delete(g_looping_sound_data, loop_index);
}

long looping_sound_find_or_create_sound(long looping_sound_index, long definition_index, long override_pitch_range_index, short track_index, short type, unsigned long *in_out_random_seed)
{
	long sound_index = looping_sound_find_sound(looping_sound_index, definition_index, override_pitch_range_index, track_index);

	if (sound_index == NONE)
	{
		sound_index = looping_sound_new_sound(looping_sound_index, definition_index, override_pitch_range_index, track_index, type, in_out_random_seed);
	}

	return sound_index;
}

bool track_loop_track_sound(long looping_sound_index, long sound_definition_index, void const *context, s_sound_source *source)
{
	bool continue_tracking = false;
	looping_sound_datum *loop = looping_sound_try_and_get(looping_sound_index);

	if (loop)
	{
		c_sound_playback_controller const *controller = sound_playback_controller_get(loop->playback_controller_index);

		if (loop->playback_controller_index == NONE || controller->started_synchronized_sounds())
		{
			*source = loop->source;
			continue_tracking = true;

			if (loop->loop_identifier == create_sound_identifier(loop->definition_index, _sound_identifier_definition))
			{
				source->spatialization_mode = _sound_spatialization_mode_none;
			}
		}
	}

	return continue_tracking;
}

bool track_loop_detail_impulse_sound(long looping_sound_index, long definition_index, loop_impulse_sound_tracking_data const *track_data, s_sound_source *source)
{
	looping_sound_datum const *loop = looping_sound_try_and_get(looping_sound_index);
	bool tracked = false;

	if (loop)
	{
		if (loop->source.spatialization_mode != _sound_spatialization_mode_none)
		{
			source->location.translational_velocity = loop->source.location.translational_velocity;
			source->location.quantized_forward = loop->source.location.quantized_forward;
			source->location.game_location = loop->source.location.game_location;
			source->flags.set(_sound_source_overrides_minimum_distance_bit, loop->source.flags.test(_sound_source_overrides_minimum_distance_bit));
			source->override_minimum_distance = loop->source.override_minimum_distance;
			source->flags.set(_sound_source_overrides_maximum_distance_bit, loop->source.flags.test(_sound_source_overrides_maximum_distance_bit));
			source->override_maximum_distance = loop->source.override_maximum_distance;
			source->flags.set(_sound_source_overrides_inner_cone_angle_bit, loop->source.flags.test(_sound_source_overrides_inner_cone_angle_bit));
			source->quantized_override_inner_cone_angle = loop->source.quantized_override_inner_cone_angle;
			source->flags.set(_sound_source_overrides_outer_cone_angle_bit, loop->source.flags.test(_sound_source_overrides_outer_cone_angle_bit));
			source->quantized_override_outer_cone_angle = loop->source.quantized_override_outer_cone_angle;
			source->flags.set(_sound_source_overrides_outer_cone_gain_bit, loop->source.flags.test(_sound_source_overrides_outer_cone_gain_bit));
			source->override_outer_cone_gain_db = loop->source.override_outer_cone_gain_db;
		}
		else
		{
			source->location.quantized_forward = game_sound_quantize_normal3d(global_forward3d);
			source->location.translational_velocity = *global_zero_vector3d;
		}

		source->location.position = *(real_point3d const *)&track_data->position_offset;

		if (source->spatialization_mode == _sound_spatialization_mode_absolute)
		{
			source->location.position.x = source->location.position.x + loop->source.location.position.x;
			source->location.position.y = source->location.position.y + loop->source.location.position.y;
			source->location.position.z = source->location.position.z + loop->source.location.position.z;
		}

		tracked = true;
	}

	return tracked;
}
