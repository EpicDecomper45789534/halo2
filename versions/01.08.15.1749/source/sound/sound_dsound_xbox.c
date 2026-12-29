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
#include "memory/data.h"
#include "cache/physical_memory_map.h"
#include "render/render_debug.h"
#include "text/draw_string.h"
#include "sound/platform_sound.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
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
	COMPRESSED_SOUND_PACKET_SIZE = 0x900,
	SOUND_CACHE_SIZE = 0x400000,
	DSOUND_EFFECTS_IMAGE_SIZE = 0x4694,
	XBOX_ADPCM_BLOCK_SIZE = 36,
	INTERRUPT_ERROR_BUFFER_SIZE = 256,
	DSOUND_CHANNEL_DATUM_SALT = 0x4a
};

/* DirectSound's y axis points up */
#define DIRECTSOUND_AXIS(coordinate) (TRUE ? (coordinate) : 0.f)

/* ---------- macros */

#define channel_get(index) DATUM_GET(dsound_globals.channels, index, struct dsound_channel)

/* ---------- types */

struct dsound_channel
{
	short identifier;
	short state;
	boolean discontinuity;
	boolean spatialized;
	short packet_count;
	struct sound_location location;
	short type;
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

static boolean initialize_dsound(struct sound_preferences *preferences);
static void dispose_dsound(void);
static void set_listener_properties_dsound(struct platform_sound_listener_properties const *properties);
static void end_scene_dsound(void);
static void queue_sound_to_channel_dsound(short channel_index, struct sound_permutation *permutation);
static void update_channel_dsound(short channel_index);
static void stop_channel_dsound(short channel_index);
static short get_channel_state_dsound(short channel_index);
static void set_channel_location_dsound(short channel_index, boolean spatialize, struct sound_location const *location, real obstruction, real occlusion);
static void set_channel_properties_dsound(short channel_index, struct platform_sound_channel_properties const *properties, boolean update);

static void channel_fill(short channel_index);
static void WINAPI channel_callback(void *stream_context, void *packet_context, DWORD status);

/* ---------- globals */

real dsound_rolloff = 1.f;

struct platform_sound_manager_definition platform_sound_dsound =
{
	0,
	initialize_dsound,
	dispose_dsound,
	set_listener_properties_dsound,
	end_scene_dsound,
	queue_sound_to_channel_dsound,
	update_channel_dsound,
	stop_channel_dsound,
	get_channel_state_dsound,
	set_channel_location_dsound,
	set_channel_properties_dsound
};

extern byte dsound_effects_image[];

long interrupt_result;

struct
{
	boolean initialized;
	struct data_array *channels;
	struct platform_sound_listener_properties listener;
	struct sound_environment environment;
	DSCAPS caps;
	IDirectSound *dsound;
} dsound_globals;

static char interrupt_error_buffer[INTERRUPT_ERROR_BUFFER_SIZE];
static boolean heinous_asspain;

/* ---------- code */

static void dispose_dsound(
	void)
{
	if (dsound_globals.channels)
	{
		long channel_index;

		for (channel_index = data_next_index(dsound_globals.channels, NONE); channel_index!=NONE; channel_index = data_next_index(dsound_globals.channels, channel_index))
		{
			struct dsound_channel *channel = channel_get(channel_index);

			if (channel->stream)
			{
				IDirectSoundStream_Release(channel->stream);
			}
			datum_delete(dsound_globals.channels, channel_index);
		}

		data_make_invalid(dsound_globals.channels);
		data_dispose(dsound_globals.channels);
		dsound_globals.channels = NULL;
	}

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

static void set_channel_I3DL2_properties_dsound(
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
		properties.lRoomHF = properties.lRoom = dsound_volume_from_gain(1.f - channel->reverb_damping_factor, 0);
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

static short get_channel_state_dsound(
	short channel_index)
{
	return channel_get(channel_index)->state;
}

static struct dsound_channel *channel_try_and_get(
	short channel_index)
{
	struct dsound_channel *channel = NULL;

	if (dsound_globals.channels && dsound_globals.channels->valid)
	{
		channel = (struct dsound_channel *)datum_try_and_get(dsound_globals.channels, channel_index);
	}

	return channel;
}

static boolean channel_queue_packet(
	short channel_index)
{
	struct dsound_channel *channel = channel_try_and_get(channel_index);
	boolean result = FALSE;

	if (channel)
	{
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
					boolean finished = FALSE;

					++channel->packet_count;

					packet.pvBuffer = (byte *)permutation->cache_base_address + channel->sample_position;
					packet.pdwCompletedSize = NULL;
					packet.pdwStatus = NULL;
					packet.pContext = NULL;
					packet.prtTimestamp = NULL;

					if (remaining_size<=COMPRESSED_SOUND_PACKET_SIZE)
					{
						packet.dwMaxSize = remaining_size;
						channel->playing_permutation = channel->queued_permutation;
						channel->queued_permutation = NULL;
						channel->sample_position = 0;
						if (channel->state==_sound_channel_playing_and_queued)
						{
							channel->state = _sound_channel_playing;
						}
						else
						{
							finished = TRUE;
						}
					}
					else
					{
						packet.dwMaxSize = COMPRESSED_SOUND_PACKET_SIZE;
						channel->sample_position += COMPRESSED_SOUND_PACKET_SIZE;
					}

					if (packet.dwMaxSize)
					{
						long hr = IDirectSoundStream_Process(channel->stream, &packet, NULL);

						if (SUCCEEDED(hr))
						{
							result = TRUE;
						}
						else
						{
							interrupt_time_error(&hr, "couldn't queue sound packet.");
						}
					}

					if (finished)
					{
						IDirectSoundStream_Discontinuity(channel->stream);
						channel->discontinuity = TRUE;
					}
				}
				else
				{
					sprintf(temporary, "trying to queue sound %s but it's outside the valid range. (%ld)", channel->playing_permutation->name, channel->playing_permutation->cache_base_address);
					interrupt_time_error(NULL, temporary);
					match_assert(THIS_FILE, 908, !heinous_asspain);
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
	}
	else
	{
		interrupt_time_error(NULL, "trying to queue sound to invalid channel.");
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


static void end_scene_dsound(
	void)
{
	long hr;

	IDirectSound_SetRolloffFactor(dsound_globals.dsound, dsound_rolloff, DS3D_IMMEDIATE);

	hr = IDirectSound_CommitDeferredSettings(dsound_globals.dsound);
	if (FAILED(hr))
	{
		dsound_error(hr, "couldn't commit deferred settings.");
	}

	DirectSoundDoWork();

	if (debug_sound_channels)
	{
		short tab_stops[3] = { 280 };
		char buffer[8192];
		short channel_index;

		draw_string_set_tab_stops(tab_stops, 1);
		buffer[0] = '\0';

		for (channel_index = 0; channel_index<dsound_globals.channels->count; ++channel_index)
		{
			struct dsound_channel *channel = channel_get(channel_index);

			if (channel_index<16 || channel_index>32)
			{
				if (channel->state!=_sound_channel_idle)
				{
					sprintf(buffer + csstrlen(buffer), "%d %1.2f %1.2f %s(%s)",
						channel->packet_count,
						channel->gain,
						channel->pitch,
						channel->playing_permutation ? channel->playing_permutation->name : "finishing",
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

static void set_listener_properties_dsound(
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


static void set_channel_properties_dsound(
	short channel_index,
	struct platform_sound_channel_properties const *properties,
	boolean update)
{
	struct dsound_channel *channel = channel_get(channel_index);
	long hr;

	match_assert(THIS_FILE, 565, channel->stream);

	if (!(fabs(properties->gain - channel->gain)<0.001f &&
		dsound_globals.initialized))
	{
		hr = IDirectSoundStream_SetVolume(channel->stream, dsound_volume_from_gain(properties->gain, 0));
		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't set channel volume.");
		}
		channel->gain = properties->gain;
	}

	if (!update)
	{
		if (!(fabs(properties->pitch - channel->pitch)<0.001f &&
			dsound_globals.initialized))
		{
			long samples_per_second = channel->type==_sound_channel_type_stereo_adpcm_44k ?
				sound_samples_per_second(_sound_sample_rate_44k) :
				sound_samples_per_second(_sound_sample_rate_22k);

			hr = IDirectSoundStream_SetFrequency(channel->stream, dsound_frequency_from_pitch(samples_per_second, properties->pitch));
			if (FAILED(hr))
			{
				dsound_error(hr, "couldn't set channel pitch.");
			}
			channel->pitch = properties->pitch;
		}

		if (channel->type==_sound_channel_type_mono_adpcm_22k)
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
				set_channel_I3DL2_properties_dsound(channel_index);
			}
		}
	}

	return;
}

static void update_channel_dsound(
	short channel_index)
{
	struct dsound_channel *channel = channel_get(channel_index);

	if (csstrlen(interrupt_error_buffer))
	{
		dsound_error(interrupt_result, interrupt_error_buffer);
		interrupt_error_buffer[0] = '\0';
		interrupt_result = 0;
	}

	return;
}

static void channel_fill(
	short channel_index)
{
	struct dsound_channel *channel = channel_try_and_get(channel_index);

	if (channel)
	{
		while (channel->packet_count<MAXIMUM_PACKETS_PER_CHANNEL && channel->playing_permutation)
		{
			DWORD status;
			long hr = IDirectSoundStream_GetStatus(channel->stream, &status);

			if (FAILED(hr))
			{
				interrupt_time_error(&hr, "couldn't get channel status.");
				break;
			}

			if (!(status&XMO_STATUSF_ACCEPT_INPUT_DATA) || !channel_queue_packet(channel_index))
			{
				break;
			}
		}
	}
	else
	{
		interrupt_time_error(NULL, "called channel_fill() with invalid channel_index");
	}

	return;
}

static void queue_sound_to_channel_dsound(
	short channel_index,
	struct sound_permutation *permutation)
{
	struct dsound_channel *channel = channel_get(channel_index);

	switch (channel->state)
	{
		case _sound_channel_idle:
		{
			long hr;

			channel->state = _sound_channel_playing;
			channel->playing_permutation = permutation;
			channel->sample_position = 0;
			channel->packet_count = 0;
			channel->discontinuity = FALSE;

			hr = IDirectSound_CommitDeferredSettings(dsound_globals.dsound);
			if (FAILED(hr))
			{
				dsound_error(hr, "couldn't commit deferred settings.");
			}

			heinous_asspain = TRUE;
			channel_fill(channel_index);
			heinous_asspain = FALSE;
			break;
		}
		case _sound_channel_playing:
			channel->state = _sound_channel_playing_and_queued;
			channel->queued_permutation = permutation;
			break;
		case _sound_channel_playing_and_queued:
			channel->queued_permutation = permutation;
			break;
		default:
			match_vassert(THIS_FILE, 787, FALSE, "bad DirectSound channel state.");
	}

	return;
}

static void stop_channel_dsound(
	short channel_index)
{
	struct dsound_channel *channel = channel_get(channel_index);

	channel->playing_permutation = NULL;
	channel->queued_permutation = NULL;

	if (channel->state!=_sound_channel_idle)
	{
		long hr = IDirectSoundStream_Flush(channel->stream);

		if (FAILED(hr))
		{
			dsound_error(hr, "couldn't flush channel.");
		}
		channel->state = _sound_channel_idle;
	}

	return;
}

static void WINAPI channel_callback(
	void *stream_context,
	void *packet_context,
	DWORD status)
{
	short channel_index = (short)(long)stream_context;
	struct dsound_channel *channel = channel_try_and_get(channel_index);

	if (channel)
	{
		if (status==XMEDIAPACKET_STATUS_SUCCESS || status==XMEDIAPACKET_STATUS_FLUSHED)
		{
			--channel->packet_count;

			if (!channel->packet_count)
			{
				channel->state = _sound_channel_idle;
			}
			else
			{
				channel_fill(channel_index);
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

static void set_channel_location_dsound(
	short channel_index,
	boolean spatialize,
	struct sound_location const *location,
	real obstruction,
	real occlusion)
{
	struct dsound_channel *channel = channel_get(channel_index);
	boolean changed = FALSE;
	long hr;

	match_assert(THIS_FILE, 494, channel->type==_sound_channel_type_mono_adpcm_22k);
	match_assert(THIS_FILE, 495, channel->stream);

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
		match_assert(THIS_FILE, 521, valid_real_normal3d(&location->forward));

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
		!changed &&
		dsound_globals.initialized))
	{
		channel->obstruction = obstruction;
		channel->occlusion = occlusion;
		set_channel_I3DL2_properties_dsound(channel_index);
	}

	return;
}


static boolean initialize_channel(
	short channel_index,
	short type)
{
	boolean result = FALSE;
	long datum_index = datum_new_at_index(dsound_globals.channels, BUILD_DATUM_INDEX(DSOUND_CHANNEL_DATUM_SALT, channel_index));

	match_assert(THIS_FILE, 232, DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index)==channel_index);

	if (DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index)==channel_index)
	{
		struct dsound_channel *channel = channel_get(channel_index);
		XBOXADPCMWAVEFORMAT format;
		DSSTREAMDESC description;
		long hr;

		format.wfx.wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
		format.wfx.nChannels = type!=_sound_channel_type_mono_adpcm_22k ? 2 : 1;
		format.wfx.nBlockAlign = format.wfx.nChannels*XBOX_ADPCM_BLOCK_SIZE;
		format.wfx.nSamplesPerSec = sound_samples_per_second(_sound_sample_rate_44k);
		format.wfx.nAvgBytesPerSec = (format.wfx.nSamplesPerSec>>6)*format.wfx.nBlockAlign;
		format.wfx.wBitsPerSample = 4;
		format.wfx.cbSize = 2;
		format.wSamplesPerBlock = 64;

		channel->playing_permutation = NULL;
		channel->queued_permutation = NULL;
		channel->type = type;

		csmemset(&description, 0, sizeof(description));
		description.lpwfxFormat = &format.wfx;
		description.dwFlags = 0;
		description.dwMaxAttachedPackets = MAXIMUM_PACKETS_PER_CHANNEL;
		description.lpfnCallback = channel_callback;
		description.lpvContext = (void *)(long)channel_index;

		if (type==_sound_channel_type_mono_adpcm_22k)
		{
			description.dwFlags = DSSTREAMCAPS_CTRL3D;
		}

		hr = IDirectSound_CreateSoundStream(dsound_globals.dsound, &description, &channel->stream, NULL);
		if (SUCCEEDED(hr))
		{
			struct platform_sound_channel_properties properties;

			if (type==_sound_channel_type_mono_adpcm_22k)
			{
				struct sound_location location;

				csmemset(&location, 0, sizeof(location));
				location.forward = *global_forward3d;
				set_channel_location_dsound(channel_index, FALSE, &location, 0.f, 0.f);
			}

			result = TRUE;

			csmemset(&properties, 0, sizeof(properties));
			properties.minimum_distance = 1.f;
			properties.maximum_distance = 1.f;
			set_channel_properties_dsound(channel_index, &properties, FALSE);
		}
		else
		{
			dsound_error(hr, "couldn't create sound stream.");
		}
	}

	return result;
}

static boolean initialize_dsound(
	struct sound_preferences *preferences)
{
	boolean result = FALSE;
	long hr;

	dsound_globals.initialized = FALSE;

	match_assert(THIS_FILE, 126, preferences);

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
				hr = IDirectSound_SetRolloffFactor(dsound_globals.dsound, dsound_rolloff, 0);
				if (SUCCEEDED(hr))
				{
					struct platform_sound_listener_properties listener;
					DSEFFECTIMAGELOC location;
					LPDSEFFECTIMAGEDESC image_description;

					csmemset(&listener, 0, sizeof(listener));
					listener.forward = *global_forward3d;
					listener.up = *global_up3d;
					listener.environment = &default_sound_environment;

					location.dwI3DL2ReverbIndex = 0;
					location.dwCrosstalkIndex = 1;

					hr = IDirectSound_DownloadEffectsImage(dsound_globals.dsound, dsound_effects_image, DSOUND_EFFECTS_IMAGE_SIZE, &location, &image_description);
					if (FAILED(hr))
					{
						dsound_error(hr, "could not download effects image.");
					}

					DirectSoundUseFullHRTF();
					set_listener_properties_dsound(&listener);

					dsound_globals.channels = data_new("dsound channels", MAXIMUM_SOUND_CHANNELS, sizeof(struct dsound_channel));
					if (dsound_globals.channels)
					{
						short channel_index;

						data_make_valid(dsound_globals.channels);
						result = TRUE;

						for (channel_index = 0; result && channel_index<preferences->channel_count; ++channel_index)
						{
							result = initialize_channel(channel_index, preferences->channel_types[channel_index]);
						}
					}
				}
				else
				{
					dsound_error(hr, "could not adjust rolloff factor");
				}
			}
			else
			{
				dsound_error(hr, "could not adjust distance factor");
			}
		}
		else
		{
			dsound_error(hr, "could not get caps for sound card?");
		}
	}
	else
	{
		dsound_error(hr, "could not create direct sound object");
	}

	if (result)
	{
		dsound_globals.initialized = TRUE;
	}
	else
	{
		dispose_dsound();
	}

	return result;
}
