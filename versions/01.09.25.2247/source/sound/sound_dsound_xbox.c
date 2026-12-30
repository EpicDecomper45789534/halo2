/*
SOUND_DSOUND_XBOX.C
*/

/* ---------- headers */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "cache/physical_memory_map.h"
#include "cache/xbox_sound_cache.h"
#include "render/render_debug.h"
#include "text/draw_string.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/platform_sound.h"
#include "sound/sound_preferences.h"
#include "sound/sound_dsound.h"
#include "sound/sound_dsound_xbox.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\sound\\sound_dsound_xbox.c"

enum
{
	_sound_channel_idle = 0,
	_sound_channel_playing,
	_sound_channel_playing_and_queued
};

enum
{
	MAXIMUM_PACKETS_PER_CHANNEL = 4,
	SOUND_PACKET_SIZE = 0x2000,
	COMPRESSED_SOUND_PACKET_SIZE = 0x900,
	SOUND_CACHE_SIZE = 0x400000,
	DSOUND_EFFECTS_IMAGE_SIZE = 0x3a5c,
	SILENCE_BUFFER_SIZE = 32,
	XBOX_ADPCM_BLOCK_SIZE = 36,
	INTERRUPT_ERROR_BUFFER_SIZE = 256
};

/* DirectSound's y axis points up */
#define DIRECTSOUND_AXIS(coordinate) (TRUE ? (coordinate) : 0.f)

/* ---------- types */

struct dsound_virtual_channel
{
	short channel_index;
	short type_index;
};

struct dsound_channel
{
	short state;
	short virtual_channel_index;
	boolean spatialized;
	boolean underwater;
	boolean stopping;
	short packet_count;
	struct sound_location location;
	short type_flags;
	real gain;
	real pitch;
	real obstruction;
	real occlusion;
	real minimum_distance;
	real maximum_distance;
	real outer_cone_gain;
	real inner_cone_angle;
	real outer_cone_angle;
	real reverb_damping_factor;
	long sample_position;
	struct sound_permutation *playing_permutation;
	struct sound_permutation *queued_permutation;
	IDirectSoundStream *stream;
};

/* ---------- prototypes */

void WINAPI DirectSoundStopStream(IDirectSoundStream *stream);
DWORD WINAPI DirectSoundGetStreamVoiceStatus(IDirectSoundStream *stream);

static boolean dsound_initialize(struct sound_preferences *preferences);
static void dsound_dispose(void);
static void dsound_set_listener_properties(struct platform_sound_listener_properties const *properties);
static void dsound_begin_scene(void);
static void dsound_end_scene(void);
static void dsound_virtual_queue(short virtual_channel_index, struct sound_permutation *sound);
static void dsound_virtual_update(short virtual_channel_index);
static void dsound_virtual_stop(short virtual_channel_index);
static short dsound_virtual_get_state(short virtual_channel_index);
static void dsound_pause(boolean paused);
static void dsound_flush(void);
static void dsound_virtual_set_location(short virtual_channel_index, boolean spatialize, struct sound_location const *location, real obstruction, real occlusion, boolean underwater);
static void dsound_virtual_set_properties(short virtual_channel_index, struct platform_sound_channel_properties const *properties, boolean update);

static void dsound_channel_fill(short channel_index);
static void dsound_channel_set_location(short channel_index, boolean spatialize, struct sound_location const *location, real obstruction, real occlusion, boolean underwater);
static void dsound_channel_set_properties(short channel_index, struct platform_sound_channel_properties const *properties, boolean update);
static void WINAPI dsound_channel_callback(void *stream_context, void *packet_context, DWORD status);

/* ---------- globals */

struct platform_sound_manager_definition platform_sound_dsound =
{
	0,
	dsound_initialize,
	dsound_dispose,
	dsound_set_listener_properties,
	dsound_begin_scene,
	dsound_end_scene,
	dsound_virtual_queue,
	dsound_virtual_update,
	dsound_virtual_stop,
	dsound_virtual_get_state,
	dsound_pause,
	dsound_flush,
	dsound_virtual_set_location,
	dsound_virtual_set_properties
};

static real dsound_underwater_gain = 0.25f;

extern byte dsound_effects_image[];

static struct
{
	boolean initialized;
	short virtual_channel_count;
	struct dsound_virtual_channel virtual_channels[MAXIMUM_SOUND_CHANNELS];
	short actual_channel_count;
	struct dsound_channel channels[MAXIMUM_SOUND_CHANNELS];
	short first_channel_index_by_type[NUMBER_OF_SOUND_CHANNEL_TYPES];
	struct platform_sound_listener_properties listener;
	struct sound_environment environment;
	DSCAPS caps;
	IDirectSound *dsound;
	IDirectSoundBuffer *silent_buffer;
	byte silence[SILENCE_BUFFER_SIZE];
	boolean paused;
	real pause_gain;
} dsound_globals;

static char interrupt_error_buffer[INTERRUPT_ERROR_BUFFER_SIZE];
static long interrupt_result;

/* ---------- code */

#ifdef DEBUG

static struct dsound_channel *channel_get(
	short index)
{
	match_assert(THIS_FILE, 105, index>=0 && index<dsound_globals.actual_channel_count);
	match_assert(THIS_FILE, 106, index<MAXIMUM_SOUND_CHANNELS);

	return &dsound_globals.channels[index];
}

static struct dsound_virtual_channel *virtual_channel_get(
	short index)
{
	match_assert(THIS_FILE, 114, index>=0 && index<dsound_globals.virtual_channel_count);
	match_assert(THIS_FILE, 115, index<MAXIMUM_SOUND_CHANNELS);

	return &dsound_globals.virtual_channels[index];
}

#else

#define channel_get(index) (&dsound_globals.channels[index])
#define virtual_channel_get(index) (&dsound_globals.virtual_channels[index])

#endif

static void interrupt_time_error(
	long const *result,
	char const *message)
{
	if (result)
	{
		interrupt_result = *result;
	}

	if (csstrlen(interrupt_error_buffer) + csstrlen(message)<INTERRUPT_ERROR_BUFFER_SIZE)
	{
		sprintf(interrupt_error_buffer + csstrlen(interrupt_error_buffer), message);
	}

	return;
}

static boolean dsound_initialize_virtual_channel(
	short virtual_channel_index,
	short type_index)
{
	struct dsound_virtual_channel *vchannel = virtual_channel_get(virtual_channel_index);

	match_assert(THIS_FILE, 422, type_index>=0 && type_index<NUMBER_OF_SOUND_CHANNEL_TYPES);

	vchannel->type_index = type_index;
	vchannel->channel_index = NONE;

	return TRUE;
}

static void dsound_dispose(
	void)
{
	long channel_index;

	for (channel_index = 0; channel_index<dsound_globals.actual_channel_count; ++channel_index)
	{
		struct dsound_channel *channel = channel_get(channel_index);

		if (channel->stream)
		{
			IDirectSoundStream_Release(channel->stream);
		}
	}

	if (dsound_globals.silent_buffer)
	{
		IDirectSoundBuffer_Release(dsound_globals.silent_buffer);
	}

	dsound_globals.actual_channel_count = 0;
	dsound_globals.virtual_channel_count = 0;

	if (dsound_globals.dsound)
	{
		IDirectSound_Release(dsound_globals.dsound);
		dsound_globals.dsound = NULL;
	}

	dsound_globals.initialized = FALSE;

	return;
}

struct IDirectSound *dsound_get(
	void)
{
	return dsound_globals.initialized ? dsound_globals.dsound : NULL;
}

static void dsound_channel_set_I3DL2_properties(
	short channel_index)
{
	struct dsound_channel *channel = channel_get(channel_index);
	DSI3DL2BUFFER properties;

	csmemset(&properties, 0, sizeof(properties));
	properties.lDirect = 0;
	properties.lDirectHF = 0;
	properties.flRoomRolloffFactor = 0.f;
	properties.Obstruction.flLFRatio = 0.f;
	properties.Occlusion.flLFRatio = 0.2f;

	if (channel->spatialized)
	{
		real room_gain = 1.f - channel->reverb_damping_factor;

		if (channel->underwater)
		{
			properties.lDirectHF = dsound_volume_from_gain(dsound_underwater_gain, 0);
			properties.lDirect = dsound_volume_from_gain(dsound_underwater_gain, 0);
		}
		else
		{
			room_gain *= 0.5f;
		}

		properties.lRoomHF = properties.lRoom = dsound_volume_from_gain(room_gain, 0);
		properties.Obstruction.lHFLevel = dsound_occlusion_from_occlusion(channel->occlusion);
		properties.Occlusion.lHFLevel = dsound_obstruction_from_obstruction(channel->obstruction);
	}
	else
	{
		properties.lRoomHF = properties.lRoom = DSBVOLUME_MIN;
		properties.Obstruction.lHFLevel = 0;
		properties.Occlusion.lHFLevel = 0;
	}

	IDirectSoundStream_SetI3DL2Source(channel->stream, &properties, DS3D_DEFERRED);

	return;
}

static void dsound_channel_stop(
	short channel_index)
{
	struct dsound_channel *channel = channel_get(channel_index);

	if (channel->state!=_sound_channel_idle)
	{
		DirectSoundStopStream(channel->stream);
		channel->stopping = TRUE;
		channel->state = _sound_channel_idle;
	}

	channel->playing_permutation = NULL;
	channel->queued_permutation = NULL;

	return;
}

static boolean dsound_channel_stopped(
	short channel_index)
{
	struct dsound_channel *channel = channel_get(channel_index);
	boolean stopped;

	match_assert(THIS_FILE, 1208, channel->stopping);

	stopped = !DirectSoundGetStreamVoiceStatus(channel->stream);
	if (stopped)
	{
		IDirectSoundStream_Flush(channel->stream);
		channel->stopping = FALSE;
	}

	return stopped;
}

static short dsound_channel_get_state(
	short channel_index)
{
	return channel_get(channel_index)->state;
}

static boolean dsound_channel_queue_packet(
	short channel_index)
{
	struct dsound_channel *channel = channel_get(channel_index);
	boolean result = FALSE;

	if (channel->playing_permutation)
	{
		if (channel->playing_permutation->cache_base_address)
		{
			if ((byte *)channel->playing_permutation->cache_base_address>=(byte *)physical_memory_get_sound_cache_base_address() &&
				(byte *)channel->playing_permutation->cache_base_address + channel->playing_permutation->samples.size<=(byte *)physical_memory_get_sound_cache_base_address() + SOUND_CACHE_SIZE)
			{
				XMEDIAPACKET packet;
				struct sound_permutation *permutation = channel->playing_permutation;
				long remaining_size = permutation->samples.size - channel->sample_position;

				++channel->packet_count;

				packet.pvBuffer = (byte *)permutation->cache_base_address + channel->sample_position;
				packet.pdwCompletedSize = NULL;
				packet.pdwStatus = NULL;
				packet.prtTimestamp = NULL;
				packet.pContext = permutation;

				if (remaining_size<=(TEST_FLAG(channel->type_flags, _sound_channel_compressed_bit) ? COMPRESSED_SOUND_PACKET_SIZE : SOUND_PACKET_SIZE)*(TEST_FLAG(channel->type_flags, _sound_channel_44k_bit) ? 2.f : 1.f)*(TEST_FLAG(channel->type_flags, _sound_channel_stereo_bit) ? 2.f : 1.f))
				{
					if (channel->sample_position)
					{
						packet.dwMaxSize = remaining_size;
						channel->playing_permutation = channel->queued_permutation;
						channel->queued_permutation = NULL;
						channel->sample_position = 0;
						if (channel->state==_sound_channel_playing_and_queued)
						{
							channel->state = _sound_channel_playing;
						}
					}
					else
					{
						long block_size = (TEST_FLAG(channel->type_flags, _sound_channel_stereo_bit) ? 2 : 1)*XBOX_ADPCM_BLOCK_SIZE;
						long half_block_count = remaining_size/block_size/2;

						channel->sample_position = MAX(half_block_count, 1)*block_size;
						packet.dwMaxSize = channel->sample_position;
					}
				}
				else
				{
					long size = (long)((TEST_FLAG(channel->type_flags, _sound_channel_compressed_bit) ? COMPRESSED_SOUND_PACKET_SIZE : SOUND_PACKET_SIZE)*(TEST_FLAG(channel->type_flags, _sound_channel_44k_bit) ? 2.f : 1.f)*(TEST_FLAG(channel->type_flags, _sound_channel_stereo_bit) ? 2.f : 1.f));

					channel->sample_position += size;
					packet.dwMaxSize = size;
				}

				if (packet.dwMaxSize)
				{
					long hr = IDirectSoundStream_Process(channel->stream, &packet, NULL);

					if (SUCCEEDED(hr))
					{
						sound_cache_sound_hardware_lock(permutation);
						result = TRUE;
					}
					else
					{
						interrupt_time_error(&hr, "couldn't queue sound packet.");
					}
				}
			}
			else
			{
				sprintf(temporary, "trying to queue sound %s but it's outside the valid range. (%ld)", channel->playing_permutation->name, channel->playing_permutation->cache_base_address);
				interrupt_time_error(NULL, temporary);
			}
		}
		else
		{
			interrupt_time_error(NULL, "trying to queue sound but samples is null.");
		}
	}
	else
	{
		interrupt_time_error(NULL, "trying to queue sound but sound is null.");
	}

	return result;
}

static void dsound_error(
	long result,
	char const *format,
	...)
{
	char buffer[4096];
	char const *name = "<unknown error>";
	va_list arglist;

	va_start(arglist, format);
	vsprintf(buffer, format, arglist);
	va_end(arglist);

	switch (result)
	{
		case DSERR_NOAGGREGATION: name = "DSERR_NOAGGREGATION"; break;
		case DSERR_GENERIC: name = "DSERR_GENERIC"; break;
		case DSERR_UNSUPPORTED: name = "DSERR_UNSUPPORTED"; break;
		case DSERR_OUTOFMEMORY: name = "DSERR_OUTOFMEMORY"; break;
		case DSERR_NODRIVER: name = "DSERR_NODRIVER"; break;
		case DSERR_INVALIDCALL: name = "DSERR_INVALIDCALL"; break;
		case DSERR_CONTROLUNAVAIL: name = "DSERR_CONTROLUNAVAIL"; break;
	}

	error(2, "DirectSound:  '%s' (%s#%d)", buffer, name);

	return;
}

static void dsound_virtual_remap(
	short virtual_channel_index)
{
	struct dsound_virtual_channel *vchannel = virtual_channel_get(virtual_channel_index);
	short channel_index;

	match_assert(THIS_FILE, 1416, vchannel->channel_index==NONE);
	match_assert(THIS_FILE, 1417, vchannel->type_index>=0 && vchannel->type_index<NUMBER_OF_SOUND_CHANNEL_TYPES);

	for (channel_index = dsound_globals.first_channel_index_by_type[vchannel->type_index];
		vchannel->channel_index==NONE && channel_index<dsound_globals.actual_channel_count;
		++channel_index)
	{
		struct dsound_channel *channel = channel_get(channel_index);

		if (channel->type_flags!=sound_channel_type_flags[vchannel->type_index])
		{
			break;
		}

		if (channel->virtual_channel_index==NONE &&
			(!channel->stopping || dsound_channel_stopped(channel_index)))
		{
			vchannel->channel_index = channel_index;
		}
	}

	if (vchannel->channel_index!=NONE)
	{
		channel_get(vchannel->channel_index)->virtual_channel_index = virtual_channel_index;
	}
	else
	{
		error(2, "WARNING: ran out of actual sound channels of type %d", vchannel->type_index);
	}

	return;
}

static short dsound_virtual_touch(
	short virtual_channel_index)
{
	struct dsound_virtual_channel *vchannel = virtual_channel_get(virtual_channel_index);

	if (vchannel->channel_index==NONE)
	{
		dsound_virtual_remap(virtual_channel_index);
	}

	match_assert(THIS_FILE, 1464, vchannel->channel_index==NONE || channel_get(vchannel->channel_index)->type_flags==sound_channel_type_flags[vchannel->type_index]);
	match_assert(THIS_FILE, 1465, vchannel->channel_index==NONE || channel_get(vchannel->channel_index)->virtual_channel_index==virtual_channel_index);

	return vchannel->channel_index;
}

static void dsound_virtual_update(
	short virtual_channel_index)
{
	return;
}

static void dsound_virtual_stop(
	short virtual_channel_index)
{
	struct dsound_virtual_channel *vchannel = virtual_channel_get(virtual_channel_index);

	if (vchannel->channel_index!=NONE)
	{
		match_assert(THIS_FILE, 1501, channel_get(vchannel->channel_index)->virtual_channel_index==virtual_channel_index);

		dsound_channel_stop(vchannel->channel_index);
		channel_get(vchannel->channel_index)->virtual_channel_index = NONE;
		vchannel->channel_index = NONE;
	}

	return;
}

static short dsound_virtual_get_state(
	short virtual_channel_index)
{
	short state = _sound_channel_idle;
	struct dsound_virtual_channel *vchannel = virtual_channel_get(virtual_channel_index);

	if (vchannel->channel_index!=NONE)
	{
		match_assert(THIS_FILE, 1523, channel_get(vchannel->channel_index)->virtual_channel_index==virtual_channel_index);

		state = dsound_channel_get_state(vchannel->channel_index);
	}

	return state;
}

static boolean dsound_fix_rear_speakers(
	void)
{
	boolean result = FALSE;
	WAVEFORMATEX format;
	DSBUFFERDESC description;
	long hr;

	format.wFormatTag = WAVE_FORMAT_PCM;
	format.wBitsPerSample = 16;
	format.nChannels = 1;
	format.nBlockAlign = 2;
	format.nSamplesPerSec = 22050;
	format.nAvgBytesPerSec = 44100;

	csmemset(&description, 0, sizeof(description));
	description.dwSize = sizeof(description);
	description.dwFlags = 0;
	description.dwBufferBytes = SILENCE_BUFFER_SIZE;
	description.lpwfxFormat = &format;
	description.dwMixBinMask = DSMIXBIN_XTLK_BACK_LEFT | DSMIXBIN_XTLK_BACK_RIGHT | DSMIXBIN_I3DL2 | DSMIXBIN_FXSEND_0 | DSMIXBIN_FXSEND_1;

	hr = IDirectSound_CreateSoundBuffer(dsound_globals.dsound, &description, &dsound_globals.silent_buffer, NULL);
	if (SUCCEEDED(hr))
	{
		csmemset(dsound_globals.silence, 0, SILENCE_BUFFER_SIZE);
		IDirectSoundBuffer_SetBufferData(dsound_globals.silent_buffer, dsound_globals.silence, SILENCE_BUFFER_SIZE);

		hr = IDirectSoundBuffer_Play(dsound_globals.silent_buffer, 0, 0, DSBPLAY_LOOPING);
		if (SUCCEEDED(hr))
		{
			result = TRUE;
		}
		else
		{
			dsound_error(hr, "failed to start the inanity channel.");
		}
	}
	else
	{
		dsound_error(hr, "failed to create the inanity channel.");
	}

	return result;
}

static void dsound_begin_scene(
	void)
{
	DirectSoundDoWork();

	if (csstrlen(interrupt_error_buffer))
	{
		dsound_error(interrupt_result, interrupt_error_buffer);
	}

	interrupt_error_buffer[0] = '\0';
	interrupt_result = 0;

	return;
}

static void dsound_end_scene(
	void)
{
	long hr = IDirectSound_CommitDeferredSettings(dsound_globals.dsound);

	if (FAILED(hr))
	{
		dsound_error(hr, "couldn't commit deferred settings.");
	}

	if (dsound_globals.paused ? dsound_globals.pause_gain!=0.f : dsound_globals.pause_gain!=1.f)
	{
		match_assert(THIS_FILE, 634, dsound_globals.pause_gain>=0 && dsound_globals.pause_gain<=1.f);

		if (dsound_globals.paused)
		{
			dsound_globals.pause_gain = MAX(0.0, dsound_globals.pause_gain - 0.15);
		}
		else
		{
			dsound_globals.pause_gain = MIN(1.0, dsound_globals.pause_gain + 0.15);
		}

		match_assert(THIS_FILE, 645, dsound_globals.pause_gain>=0 && dsound_globals.pause_gain<=1.f);

		if (dsound_globals.paused)
		{
			short channel_index;

			for (channel_index = 0; channel_index<dsound_globals.actual_channel_count; ++channel_index)
			{
				struct dsound_channel *channel = channel_get(channel_index);

				if (channel->state!=_sound_channel_idle)
				{
					IDirectSoundStream_SetVolume(channel->stream, dsound_volume_from_gain(dsound_globals.pause_gain*channel->gain, 0));
				}
			}
		}
	}

	if (debug_sound_channels)
	{
		short tab_stops[3] = { 280 };
		char buffer[8192];
		short channel_index;

		draw_string_set_tab_stops(tab_stops, 1);
		buffer[0] = '\0';

		for (channel_index = 0; channel_index<dsound_globals.actual_channel_count; ++channel_index)
		{
			struct dsound_channel *channel = channel_get(channel_index);

			if (channel_index<16 || channel_index>48)
			{
				if (channel->state!=_sound_channel_idle)
				{
					sprintf(buffer + csstrlen(buffer), "%d %1.2f %1.2f %s(%s)",
						channel->packet_count,
						channel->gain,
						channel->pitch,
						channel->playing_permutation ? channel->playing_permutation->name : "",
						channel->queued_permutation ? channel->queued_permutation->name : "");
				}

				sprintf(buffer + csstrlen(buffer), "|t");

				if (channel_index&1)
				{
					sprintf(buffer + csstrlen(buffer), "|n");
				}
			}
		}

		render_debug_string(FALSE, buffer);
	}

	return;
}

static void dsound_flush(
	void)
{
	short channel_index;

	for (channel_index = 0; channel_index<dsound_globals.actual_channel_count; ++channel_index)
	{
		struct dsound_channel *channel = channel_get(channel_index);

		match_assert(THIS_FILE, 706, channel->stopping || channel->state==_sound_channel_idle);

		if (channel->stopping)
		{
			while (!dsound_channel_stopped(channel_index))
			{
			}
		}

		if (channel->packet_count)
		{
			error(2, "DirectSound: you're screwed if you try to save and quit -- the devil.");
			channel->packet_count = 0;
		}
	}

	return;
}

static void dsound_set_listener_properties(
	struct platform_sound_listener_properties const *properties)
{
	long hr;

	if (!(fabs(properties->position.x - dsound_globals.listener.position.x)<0.05f &&
		fabs(properties->position.y - dsound_globals.listener.position.y)<0.05f &&
		fabs(properties->position.z - dsound_globals.listener.position.z)<0.05f &&
		dsound_globals.initialized))
	{
		hr = IDirectSound_SetPosition(dsound_globals.dsound, properties->position.x, DIRECTSOUND_AXIS(properties->position.z), DIRECTSOUND_AXIS(properties->position.y), DS3D_DEFERRED);
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set listener position.");
		}
		dsound_globals.listener.position = properties->position;
	}

	if (!(fabs(properties->forward.i - dsound_globals.listener.forward.i)<0.05f &&
		fabs(properties->forward.j - dsound_globals.listener.forward.j)<0.05f &&
		fabs(properties->forward.k - dsound_globals.listener.forward.k)<0.05f &&
		fabs(properties->up.i - dsound_globals.listener.up.i)<0.05f &&
		fabs(properties->up.j - dsound_globals.listener.up.j)<0.05f &&
		fabs(properties->up.k - dsound_globals.listener.up.k)<0.05f &&
		dsound_globals.initialized))
	{
		hr = IDirectSound_SetOrientation(dsound_globals.dsound, properties->forward.i, DIRECTSOUND_AXIS(properties->forward.k), DIRECTSOUND_AXIS(properties->forward.j),
			properties->up.i, DIRECTSOUND_AXIS(properties->up.k), DIRECTSOUND_AXIS(properties->up.j), DS3D_DEFERRED);
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set listener orientation.");
		}
		dsound_globals.listener.forward = properties->forward;
		dsound_globals.listener.up = properties->up;
	}

	if (!(fabs(properties->translational_velocity.i - dsound_globals.listener.translational_velocity.i)<0.01f &&
		fabs(properties->translational_velocity.j - dsound_globals.listener.translational_velocity.j)<0.01f &&
		fabs(properties->translational_velocity.k - dsound_globals.listener.translational_velocity.k)<0.01f &&
		dsound_globals.initialized))
	{
		hr = IDirectSound_SetVelocity(dsound_globals.dsound, properties->translational_velocity.i, DIRECTSOUND_AXIS(properties->translational_velocity.k), DIRECTSOUND_AXIS(properties->translational_velocity.j), DS3D_DEFERRED);
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set listener velocity.");
		}
		dsound_globals.listener.translational_velocity = properties->translational_velocity;
	}

	if (csmemcmp(properties->environment, &dsound_globals.environment, sizeof(struct sound_environment)) ||
		!dsound_globals.initialized)
	{
		struct sound_environment const *environment = properties->environment;
		DSI3DL2LISTENER i3dl2;

		dsound_globals.environment = *environment;

		i3dl2.lRoom = dsound_volume_from_gain(environment->room_intensity, 0);
		i3dl2.lRoomHF = dsound_volume_from_gain(environment->room_intensity_hf, 0);
		i3dl2.flRoomRolloffFactor = environment->room_rolloff_factor;
		i3dl2.flDecayTime = environment->decay_time;
		i3dl2.flDecayHFRatio = environment->decay_hf_ratio;
		i3dl2.lReflections = dsound_volume_from_gain(environment->reflections_intensity, 1000);
		i3dl2.flReflectionsDelay = environment->reflections_delay;
		i3dl2.lReverb = dsound_volume_from_gain(environment->reverb_intensity, 2000);
		i3dl2.flReverbDelay = environment->reverb_delay;
		i3dl2.flDiffusion = environment->diffusion*100.f;
		i3dl2.flDensity = environment->density*100.f;
		i3dl2.flHFReference = environment->hf_reference;

		IDirectSound_SetI3DL2Listener(dsound_globals.dsound, &i3dl2, DS3D_DEFERRED);
	}

	return;
}

static void dsound_channel_set_properties(
	short channel_index,
	struct platform_sound_channel_properties const *properties,
	boolean update)
{
	struct dsound_channel *channel = channel_get(channel_index);
	real gain = dsound_globals.pause_gain*properties->gain;
	long hr;

	match_assert(THIS_FILE, 980, properties->gain>=0.f && properties->gain<=1.f);
	match_assert(THIS_FILE, 981, dsound_globals.pause_gain>=0 && dsound_globals.pause_gain<=1.f);
	match_assert(THIS_FILE, 982, channel->stream);

	if (!(fabs(gain - channel->gain)<0.001f &&
		dsound_globals.initialized))
	{
		hr = IDirectSoundStream_SetVolume(channel->stream, dsound_volume_from_gain(gain, 0));
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set channel volume.");
		}
		channel->gain = gain;
	}

	if (!update)
	{
		if (!(fabs(properties->pitch - channel->pitch)<0.001f &&
			dsound_globals.initialized))
		{
			long samples_per_second = sound_samples_per_second(TEST_FLAG(channel->type_flags, _sound_channel_44k_bit));

			hr = IDirectSoundStream_SetFrequency(channel->stream, dsound_frequency_from_pitch(samples_per_second, properties->pitch));
			if (FAILED(hr))
			{
				dsound_error(hr, "couldn't set channel pitch.");
			}
			channel->pitch = properties->pitch;
		}

		if (TEST_FLAG(channel->type_flags, _sound_channel_3d_bit))
		{
			if (!(fabs(properties->maximum_distance - channel->maximum_distance)<0.05f &&
				dsound_globals.initialized))
			{
				hr = IDirectSoundStream_SetMaxDistance(channel->stream, properties->maximum_distance, DS3D_DEFERRED);
				if (FAILED(hr))
				{
					dsound_error(hr, "couldn't set channel max distance.");
				}
				channel->maximum_distance = properties->maximum_distance;
			}

			if (!(fabs(properties->minimum_distance - channel->minimum_distance)<0.05f &&
				dsound_globals.initialized))
			{
				hr = IDirectSoundStream_SetMinDistance(channel->stream, properties->minimum_distance, DS3D_DEFERRED);
				if (FAILED(hr))
				{
					dsound_error(hr, "couldn't set channel min distance.");
				}
				channel->minimum_distance = properties->minimum_distance;
			}

			if (!(fabs(properties->inner_cone_angle - channel->inner_cone_angle)<0.034906585f &&
				fabs(properties->outer_cone_angle - channel->outer_cone_angle)<0.034906585f &&
				dsound_globals.initialized))
			{
				hr = IDirectSoundStream_SetConeAngles(channel->stream, dsound_angle_from_angle(properties->inner_cone_angle),
					dsound_angle_from_angle(properties->outer_cone_angle), DS3D_IMMEDIATE);
				if (FAILED(hr))
				{
					dsound_error(hr, "couldn't set channel cone angles.");
				}
				channel->inner_cone_angle = properties->inner_cone_angle;
				channel->outer_cone_angle = properties->outer_cone_angle;
			}

			if (!(fabs(properties->outer_cone_gain - channel->outer_cone_gain)<0.001f &&
				dsound_globals.initialized))
			{
				hr = IDirectSoundStream_SetConeOutsideVolume(channel->stream, dsound_volume_from_gain(properties->outer_cone_gain, 0), DS3D_DEFERRED);
				if (FAILED(hr))
				{
					dsound_error(hr, "couldn't set channel cone volume.");
				}
				channel->outer_cone_gain = properties->outer_cone_gain;
			}

			if (!(fabs(properties->reverb_damping_factor - channel->reverb_damping_factor)<0.001f &&
				dsound_globals.initialized))
			{
				channel->reverb_damping_factor = properties->reverb_damping_factor;
				dsound_channel_set_I3DL2_properties(channel_index);
			}
		}
	}

	return;
}

static void dsound_channel_fill(
	short channel_index)
{
	struct dsound_channel *channel = channel_get(channel_index);

	while (channel->packet_count<MAXIMUM_PACKETS_PER_CHANNEL && channel->playing_permutation)
	{
		DWORD status;
		long hr = IDirectSoundStream_GetStatus(channel->stream, &status);

		if (FAILED(hr))
		{
			interrupt_time_error(&hr, "couldn't get channel status.");
			break;
		}

		if (!(status&XMO_STATUSF_ACCEPT_INPUT_DATA) || !dsound_channel_queue_packet(channel_index))
		{
			break;
		}
	}

	return;
}

static void WINAPI dsound_channel_callback(
	void *stream_context,
	void *packet_context,
	DWORD status)
{
	short channel_index = (short)(long)stream_context;

	if (channel_index>=0 && channel_index<dsound_globals.actual_channel_count)
	{
		struct dsound_channel *channel = channel_get(channel_index);

		if (status==XMEDIAPACKET_STATUS_SUCCESS || status==XMEDIAPACKET_STATUS_FLUSHED)
		{
			sound_cache_sound_hardware_unlock((struct sound_permutation *)packet_context);
			--channel->packet_count;

			if (!dsound_globals.paused)
			{
				if (!channel->packet_count)
				{
					channel->state = _sound_channel_idle;
				}
				else if (status!=XMEDIAPACKET_STATUS_FLUSHED)
				{
					dsound_channel_fill(channel_index);
				}
			}
		}
		else if (status==XMEDIAPACKET_STATUS_FAILURE)
		{
			interrupt_time_error(NULL, "status is failure.");
		}
		else if (status==XMEDIAPACKET_STATUS_PENDING)
		{
			interrupt_time_error(NULL, "status is pending.");
		}
		else
		{
			interrupt_time_error(NULL, "status is undefined.");
		}
	}
	else
	{
		interrupt_time_error(NULL, "trying to queue sound to invalid channel.");
	}

	return;
}

static void dsound_virtual_set_properties(
	short virtual_channel_index,
	struct platform_sound_channel_properties const *properties,
	boolean update)
{
	short channel_index = dsound_virtual_touch(virtual_channel_index);

	if (channel_index!=NONE)
	{
		dsound_channel_set_properties(channel_index, properties, update);
	}

	return;
}

static void dsound_pause(
	boolean paused)
{
	short channel_index;

	match_assert(THIS_FILE, 728, paused!=dsound_globals.paused);

	if (paused)
	{
		for (channel_index = 0; channel_index<dsound_globals.actual_channel_count; ++channel_index)
		{
			struct dsound_channel *channel = channel_get(channel_index);

			if (channel->stopping)
			{
				while (!dsound_channel_stopped(channel_index))
				{
				}
			}
		}
	}
	else
	{
		for (channel_index = 0; channel_index<dsound_globals.actual_channel_count; ++channel_index)
		{
			struct dsound_channel *channel = channel_get(channel_index);

			if (channel->state!=_sound_channel_idle)
			{
				IDirectSoundStream_Flush(channel->stream);

				channel->sample_position = (long)(channel->sample_position -
					(TEST_FLAG(channel->type_flags, _sound_channel_compressed_bit) ? COMPRESSED_SOUND_PACKET_SIZE : SOUND_PACKET_SIZE)*(TEST_FLAG(channel->type_flags, _sound_channel_44k_bit) ? 2.f : 1.f)*(TEST_FLAG(channel->type_flags, _sound_channel_stereo_bit) ? 2.f : 1.f)*4.f);
				channel->sample_position = MAX(0, channel->sample_position);
				channel->gain = 0.f;
			}
		}

		DirectSoundDoWork();

		for (channel_index = 0; channel_index<dsound_globals.actual_channel_count; ++channel_index)
		{
			struct dsound_channel *channel = channel_get(channel_index);

			if (channel->packet_count)
			{
				error(2, "DirectSound: you're screwed if you try to save and quit -- the devil.");
				channel->packet_count = 0;
			}

			if (channel->state!=_sound_channel_idle)
			{
				dsound_channel_fill(channel_index);
			}
		}
	}

	dsound_globals.paused = paused;

	return;
}

static void dsound_channel_set_location(
	short channel_index,
	boolean spatialize,
	struct sound_location const *location,
	real obstruction,
	real occlusion,
	boolean underwater)
{
	struct dsound_channel *channel = channel_get(channel_index);
	boolean changed = FALSE;
	long hr;

	match_assert(THIS_FILE, 906, TEST_FLAG(channel->type_flags, _sound_channel_3d_bit));
	match_assert(THIS_FILE, 907, channel->stream);

	if (channel->spatialized!=spatialize || !dsound_globals.initialized)
	{
		hr = IDirectSoundStream_SetMode(channel->stream, spatialize ? DS3DMODE_NORMAL : DS3DMODE_DISABLE, DS3D_DEFERRED);
		channel->spatialized = spatialize;
		changed = TRUE;
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set channel spatialization.");
		}
	}

	if (!(fabs(location->position.x - channel->location.position.x)<0.05f &&
		fabs(location->position.y - channel->location.position.y)<0.05f &&
		fabs(location->position.z - channel->location.position.z)<0.05f &&
		dsound_globals.initialized))
	{
		hr = IDirectSoundStream_SetPosition(channel->stream, location->position.x, DIRECTSOUND_AXIS(location->position.z), DIRECTSOUND_AXIS(location->position.y), DS3D_DEFERRED);
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set channel position.");
		}
		channel->location.position = location->position;
	}

	if (!(fabs(location->forward.i - channel->location.forward.i)<0.05f &&
		fabs(location->forward.j - channel->location.forward.j)<0.05f &&
		fabs(location->forward.k - channel->location.forward.k)<0.05f &&
		dsound_globals.initialized))
	{
		match_assert(THIS_FILE, 933, valid_real_normal3d(&location->forward));

		hr = IDirectSoundStream_SetConeOrientation(channel->stream, location->forward.i, DIRECTSOUND_AXIS(location->forward.k), DIRECTSOUND_AXIS(location->forward.j), DS3D_DEFERRED);
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set channel orientation.");
		}
		channel->location.forward = location->forward;
	}

	if (!(fabs(location->translational_velocity.i - channel->location.translational_velocity.i)<0.01f &&
		fabs(location->translational_velocity.j - channel->location.translational_velocity.j)<0.01f &&
		fabs(location->translational_velocity.k - channel->location.translational_velocity.k)<0.01f &&
		dsound_globals.initialized))
	{
		hr = IDirectSoundStream_SetVelocity(channel->stream, location->translational_velocity.i, DIRECTSOUND_AXIS(location->translational_velocity.k), DIRECTSOUND_AXIS(location->translational_velocity.j), DS3D_DEFERRED);
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set channel velocity.");
		}
		channel->location.translational_velocity = location->translational_velocity;
	}

	if (!(fabs(obstruction - channel->obstruction)<0.001f &&
		fabs(channel->occlusion - occlusion)<0.001f &&
		channel->underwater==underwater &&
		!changed &&
		dsound_globals.initialized))
	{
		channel->obstruction = obstruction;
		channel->occlusion = occlusion;
		channel->underwater = underwater;
		dsound_channel_set_I3DL2_properties(channel_index);
	}

	return;
}

static void dsound_channel_queue_sound(
	short channel_index,
	struct sound_permutation *sound)
{
	struct dsound_channel *channel = channel_get(channel_index);

	match_assert(THIS_FILE, 1111, !dsound_globals.paused);
	match_assert(THIS_FILE, 1112, sound);

	switch (channel->state)
	{
		case _sound_channel_idle:
		{
			long hr;

			channel->state = _sound_channel_playing;
			channel->playing_permutation = sound;
			channel->sample_position = 0;
			channel->packet_count = 0;

			hr = IDirectSound_CommitDeferredSettings(dsound_globals.dsound);
			if (FAILED(hr))
			{
				dsound_error(hr, "couldn't commit deferred settings.");
			}

			dsound_channel_fill(channel_index);
			break;
		}
		case _sound_channel_playing:
			channel->state = _sound_channel_playing_and_queued;
			channel->queued_permutation = sound;
			break;
		case _sound_channel_playing_and_queued:
			channel->queued_permutation = sound;
			break;
		default:
			match_vassert(THIS_FILE, 1144, FALSE, "bad DirectSound channel state.");
	}

	return;
}

static void dsound_virtual_queue(
	short virtual_channel_index,
	struct sound_permutation *sound)
{
	short channel_index = dsound_virtual_touch(virtual_channel_index);

	if (channel_index!=NONE)
	{
		dsound_channel_queue_sound(channel_index, sound);
	}

	return;
}

static void dsound_virtual_set_location(
	short virtual_channel_index,
	boolean spatialize,
	struct sound_location const *location,
	real obstruction,
	real occlusion,
	boolean underwater)
{
	short channel_index = dsound_virtual_touch(virtual_channel_index);

	if (channel_index!=NONE)
	{
		dsound_channel_set_location(channel_index, spatialize, location, obstruction, occlusion, underwater);
	}

	return;
}

static boolean dsound_initialize_channel(
	short channel_index,
	short type_flags)
{
	boolean result = FALSE;
	struct dsound_channel *channel = channel_get(channel_index);
	XBOXADPCMWAVEFORMAT format;
	DSSTREAMDESC description;
	long hr;

	channel->type_flags = type_flags;
	channel->virtual_channel_index = NONE;
	channel->stopping = FALSE;
	channel->playing_permutation = NULL;
	channel->queued_permutation = NULL;

	if (!TEST_FLAG(type_flags, _sound_channel_compressed_bit))
	{
		format.wfx.nSamplesPerSec = sound_samples_per_second(_sound_sample_rate_44k);
		format.wfx.wFormatTag = WAVE_FORMAT_PCM;
		format.wfx.wBitsPerSample = 16;
		format.wfx.nChannels = 2;
		format.wfx.nBlockAlign = 4;
		format.wfx.nAvgBytesPerSec = format.wfx.nSamplesPerSec*4;
	}
	else
	{
		format.wfx.wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
		format.wfx.wBitsPerSample = 4;
		format.wfx.nChannels = TEST_FLAG(type_flags, _sound_channel_stereo_bit) ? 2 : 1;
		format.wfx.nBlockAlign = format.wfx.nChannels*XBOX_ADPCM_BLOCK_SIZE;
		format.wfx.nSamplesPerSec = sound_samples_per_second(TEST_FLAG(type_flags, _sound_channel_44k_bit));
		format.wfx.nAvgBytesPerSec = (format.wfx.nSamplesPerSec>>6)*format.wfx.nBlockAlign;
		format.wfx.cbSize = 2;
		format.wSamplesPerBlock = 64;
	}

	csmemset(&description, 0, sizeof(description));
	description.dwFlags = 0;
	description.dwMaxAttachedPackets = MAXIMUM_PACKETS_PER_CHANNEL;
	description.lpwfxFormat = &format.wfx;
	description.lpfnCallback = dsound_channel_callback;
	description.lpvContext = (void *)(long)channel_index;

	if (TEST_FLAG(type_flags, _sound_channel_3d_bit))
	{
		description.dwFlags = DSSTREAMCAPS_CTRL3D;
	}

	hr = IDirectSound_CreateSoundStream(dsound_globals.dsound, &description, &channel->stream, NULL);
	if (SUCCEEDED(hr))
	{
		struct platform_sound_channel_properties properties;

		if (TEST_FLAG(type_flags, _sound_channel_3d_bit))
		{
			struct sound_location location;

			csmemset(&location, 0, sizeof(location));
			location.forward = *global_forward3d;
			dsound_channel_set_location(channel_index, FALSE, &location, 0.f, 0.f, FALSE);
		}
		else
		{
			DWORD speaker_config;
			long volumes[6];
			DWORD mixbins = 0;

			IDirectSound_GetSpeakerConfig(dsound_globals.dsound, &speaker_config);

			if (speaker_config&DSSPEAKER_ENABLE_AC3)
			{
				if (!TEST_FLAG(type_flags, _sound_channel_stereo_bit))
				{
					mixbins = DSMIXBIN_FRONT_LEFT | DSMIXBIN_FRONT_RIGHT | DSMIXBIN_FRONT_CENTER;
					volumes[0] = dsound_volume_from_gain(0.5f, 0);
					volumes[1] = dsound_volume_from_gain(0.5f, 0);
					volumes[2] = dsound_volume_from_gain(0.5f, 0);
				}
				else
				{
					mixbins = DSMIXBIN_FRONT_LEFT | DSMIXBIN_FRONT_RIGHT | DSMIXBIN_BACK_LEFT | DSMIXBIN_BACK_RIGHT | DSMIXBIN_FXSEND_0 | DSMIXBIN_FXSEND_1;
					volumes[0] = dsound_volume_from_gain(1.f, 0);
					volumes[1] = dsound_volume_from_gain(1.f, 0);
					volumes[2] = dsound_volume_from_gain(0.5f, 0);
					volumes[3] = dsound_volume_from_gain(0.5f, 0);
					volumes[4] = dsound_volume_from_gain(0.5f, 0);
					volumes[5] = dsound_volume_from_gain(0.5f, 0);
				}
			}
			else if (!TEST_FLAG(type_flags, _sound_channel_stereo_bit))
			{
				mixbins = DSMIXBIN_FRONT_LEFT | DSMIXBIN_FRONT_RIGHT;
				volumes[0] = dsound_volume_from_gain(0.5f, 0);
				volumes[1] = dsound_volume_from_gain(0.5f, 0);
			}

			if (mixbins)
			{
				IDirectSoundStream_SetMixBins(channel->stream, mixbins);
				IDirectSoundStream_SetMixBinVolumes(channel->stream, mixbins, volumes);
			}
		}

		result = TRUE;

		csmemset(&properties, 0, sizeof(properties));
		properties.minimum_distance = 1.f;
		properties.maximum_distance = 1.f;
		dsound_channel_set_properties(channel_index, &properties, FALSE);
	}
	else
	{
		dsound_error(hr, "couldn't create sound stream.");
	}

	return result;
}

static boolean dsound_initialize(
	struct sound_preferences *preferences)
{
	boolean result = FALSE;
	long hr;

	dsound_globals.initialized = FALSE;
	dsound_globals.paused = FALSE;
	dsound_globals.pause_gain = 1.f;
	dsound_globals.silent_buffer = NULL;

	match_assert(THIS_FILE, 234, preferences);

	hr = DirectSoundCreate(NULL, &dsound_globals.dsound, NULL);
	if (SUCCEEDED(hr))
	{
		DSCAPS caps;

		hr = IDirectSound_GetCaps(dsound_globals.dsound, &caps);
		if (SUCCEEDED(hr))
		{
			dsound_globals.caps = caps;

			hr = IDirectSound_SetDistanceFactor(dsound_globals.dsound, 3.048f, 0);
			if (SUCCEEDED(hr))
			{
				hr = IDirectSound_SetRolloffFactor(dsound_globals.dsound, 1.f, 0);
				if (SUCCEEDED(hr))
				{
					struct platform_sound_listener_properties listener;
					short virtual_channel_index;
					short channel_index;
					short type_index;

					csmemset(&listener, 0, sizeof(listener));
					listener.forward = *global_forward3d;
					listener.up = *global_up3d;
					listener.environment = &default_sound_environment;

					{
						DSEFFECTIMAGELOC location;
						LPDSEFFECTIMAGEDESC image_description;

						location.dwI3DL2ReverbIndex = 0;
						location.dwCrosstalkIndex = 1;

						hr = IDirectSound_DownloadEffectsImage(dsound_globals.dsound, dsound_effects_image, DSOUND_EFFECTS_IMAGE_SIZE, &location, &image_description);
						if (FAILED(hr))
						{
							dsound_error(hr, "could not download effects image.");
						}
					}

					IDirectSound_SetMixBinHeadroom(dsound_globals.dsound, 0x7fffffff, 0);
					DirectSoundUseFullHRTF();
					dsound_set_listener_properties(&listener);

					result = TRUE;
					virtual_channel_index = 0;
					for (type_index = 0; type_index<NUMBER_OF_SOUND_CHANNEL_TYPES; ++type_index)
					{
						short i;

						for (i = 0; i<preferences->virtual_channel_counts[type_index]; ++i)
						{
							++dsound_globals.virtual_channel_count;
							result = result && dsound_initialize_virtual_channel(virtual_channel_index++, type_index);
						}
					}

					channel_index = 0;
					for (type_index = 0; type_index<NUMBER_OF_SOUND_CHANNEL_TYPES; ++type_index)
					{
						short i;

						dsound_globals.first_channel_index_by_type[type_index] = channel_index;

						for (i = 0; i<preferences->actual_channel_counts[type_index]; ++i)
						{
							++dsound_globals.actual_channel_count;
							result = result && dsound_initialize_channel(channel_index++, sound_channel_type_flags[type_index]);
						}
					}

					if (result && dsound_fix_rear_speakers())
					{
						dsound_globals.initialized = result = TRUE;
					}
					else
					{
						result = FALSE;
						dsound_dispose();
					}
				}
				else
				{
					dsound_error(hr, "could not adjust rolloff factor");
					dsound_dispose();
				}
			}
			else
			{
				dsound_error(hr, "could not adjust distance factor");
				dsound_dispose();
			}
		}
		else
		{
			dsound_error(hr, "could not get caps for sound card?");
			dsound_dispose();
		}
	}
	else
	{
		dsound_error(hr, "could not create direct sound object");
		dsound_dispose();
	}

	return result;
}
