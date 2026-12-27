#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "sound/sound_definitions.h"
#include "sound_dsound_pc_source.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_preferences.h"
#include "sound/sound_environment_definitions.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_dsound_pc_source.cpp"

void c_dsound_source::signal_complete()
{
	m_complete = true;
}

long c_dsound_source::get_state()
{
	return m_state;
}

void c_dsound_source::prepare_for_unpause(long start_offset)
{
	m_start_offset = MAX(start_offset, 0);
}

void c_dsound_source::pause_channel()
{
	stop();
}

void c_dsound_source::initialize_3d()
{
	m_position = *global_origin3d;
	m_current_position = *global_origin3d;
	m_obstruction = 0.0f;
	m_current_obstruction = 0.0f;
	m_occlusion = 0.0f;
	m_current_occlusion = 0.0f;
	m_occlusion_speed = 0.0f;
	m_obstruction_speed = 0.0f;
	m_3d_ready = false;
}

void c_dsound_source::verify()
{
	switch (m_state)
	{
	case _sound_source_idle:
		match_assert(THIS_FILE, 965, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 966, m_playing_chunk==NULL);
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 970, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 971, m_playing_chunk!=NULL);
		break;

	case _sound_source_full:
		match_assert(THIS_FILE, 975, m_queued_chunk!=NULL);
		match_assert(THIS_FILE, 976, m_playing_chunk!=NULL);
		break;

	default:
		match_vassert(THIS_FILE, 980, false, "bad DirectSound source state.");
		break;
	}
}

void c_dsound_source::queue_sound(s_sound_permutation_chunk const *sound)
{
	switch (m_state)
	{
	case _sound_source_idle:
		match_assert(THIS_FILE, 741, m_queued_chunk==NULL);
		match_assert(THIS_FILE, 742, m_playing_chunk==NULL);
		m_state = _sound_source_playing;
		break;

	case _sound_source_playing:
		match_assert(THIS_FILE, 749, m_playing_chunk!=NULL);
		match_assert(THIS_FILE, 750, m_queued_chunk==NULL);
		m_state = _sound_source_full;
		break;

	case _sound_source_full:
		match_vassert(THIS_FILE, 755, false, "cannot queue into a full sound source");
		break;

	default:
		match_vwarn(THIS_FILE, 759, false, "bad DirectSound source state.");
		break;
	}

	sound_cache_sound_add_reference((s_sound_permutation_chunk *)sound);

	if (!m_playing_chunk)
	{
		m_playing_chunk = (s_sound_permutation_chunk *)sound;
		m_buffer_state = _sound_source_buffer_starting;
	}
	else if (!m_queued_chunk)
	{
		m_queued_chunk = (s_sound_permutation_chunk *)sound;
	}
}

bool c_dsound_source::verify_sounds(s_sound_permutation_chunk const *playing_chunk, s_sound_permutation_chunk const *queued_chunk)
{
	return playing_chunk == m_playing_chunk && queued_chunk == m_queued_chunk;
}

void c_dsound_source::dequeue_sound(s_sound_permutation_chunk *finished_sound)
{
	match_assert(THIS_FILE, 782, m_playing_chunk==finished_sound);
	sound_cache_sound_finished(finished_sound);
	m_playing_chunk = m_queued_chunk;
	m_queued_chunk = NULL;

	if (!m_playing_chunk)
	{
		m_state = _sound_source_idle;
	}
	else
	{
		m_state = _sound_source_playing;
	}
}

void c_dsound_source::release_loaded_chunk(long n)
{
	match_assert(THIS_FILE, 988, m_loaded_chunk[n]!=NULL);

	if (m_loaded_chunk[n])
	{
		match_assert(THIS_FILE, 992, m_loaded_chunk[n]==m_playing_chunk);
		sound_cache_sound_hardware_unlock(m_loaded_chunk[n]);
		dequeue_sound(m_loaded_chunk[n]);
		m_loaded_chunk[n] = NULL;
	}
}

void c_dsound_source::dispose()
{
	if (m_sample)
	{
		AIL_release_sample_handle(m_sample);
		m_sample = NULL;
	}
}
