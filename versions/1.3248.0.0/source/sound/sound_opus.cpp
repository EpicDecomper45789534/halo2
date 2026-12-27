#include "sound_opus.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_opus.cpp"

extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);

extern "C" OpusDecoder *opus_decoder_create(long sample_rate, int channels, int *error);
extern "C" void opus_decoder_destroy(OpusDecoder *decoder);
extern "C" int opus_decoder_ctl(OpusDecoder *decoder, int request, ...);

long sound_opus_frame_size(long channels)
{
	return channels * SOUND_OPUS_FRAME_SAMPLES_COUNT * (long)sizeof(short);
}

long sound_align_sample_size(long size, long channels)
{
	long frame_size = sound_opus_frame_size(channels);

	return (size + frame_size - 1) / frame_size * frame_size;
}

bool sound_opus_destroy_decoder(s_sound_opus_state *state)
{
	opus_decoder_destroy(state->decoder);
	return true;
}

bool sound_opus_create_decoder(long channels, s_sound_opus_state *state)
{
	state->decoder = opus_decoder_create(k_sound_opus_sample_rate, channels, &sound_opus_globals.error);
	if (sound_opus_globals.error)
	{
		return false;
	}

	opus_decoder_ctl(state->decoder, 4024, -1000);
	state->channels = channels;
	return true;
}

long sound_opus_add_decoder(long block_index, long channels)
{
	long index = sound_opus_globals.decoder_queue.add_element();

	sound_opus_globals.block_indices[index] = block_index;
	sound_opus_globals.states[index].use_count = 0;
	sound_opus_create_decoder(channels, &sound_opus_globals.states[index]);
	return index;
}

long sound_opus_find_decoder(long block_index)
{
	long index = sound_opus_globals.decoder_queue.first_element();

	for (long i = 0; i < sound_opus_globals.decoder_queue.count();)
	{
		if (sound_opus_globals.block_indices[index] == block_index)
		{
			return index;
		}

		i++;
		index = (index + 1) % sound_opus_globals.decoder_queue.size();
	}

	return NONE;
}

long sound_opus_remove_decoder()
{
	long index = sound_opus_globals.decoder_queue.remove_element();

	sound_opus_destroy_decoder(&sound_opus_globals.states[index]);
	sound_opus_globals.block_indices[index] = NONE;
	sound_opus_globals.states[index] = s_sound_opus_state{};
	return index;
}

void sound_opus_dispose_from_old_map()
{
	sound_opus_globals.decoder_queue.clear();
	// MCC clears 128 bytes here, one quarter of the index array.
	memset(sound_opus_globals.block_indices, 0, k_sound_opus_decoder_count);

	for (unsigned long i = 0; i < k_sound_opus_decoder_count; i++)
	{
		if (sound_opus_globals.states[i].decoder)
		{
			sound_opus_destroy_decoder(&sound_opus_globals.states[i]);
			sound_opus_globals.states[i].decoder = NULL;
		}
		sound_opus_globals.states[i].channels = 0;
		sound_opus_globals.states[i].use_count = 0;
	}
}

void sound_opus_release_decoder(long idx)
{
	static unsigned long thread_id = GetCurrentThreadId();

	match_assert(THIS_FILE, 162, GetCurrentThreadId() == thread_id);
	match_assert(THIS_FILE, 163, idx != -1);

	sound_opus_destroy_decoder(&sound_opus_globals.states[idx]);
	sound_opus_globals.states[idx] = sound_opus_globals.states[sound_opus_globals.decoder_queue.first_element()];
	sound_opus_globals.block_indices[idx] = sound_opus_globals.block_indices[sound_opus_globals.decoder_queue.first_element()];
	sound_opus_globals.states[sound_opus_globals.decoder_queue.first_element()] = s_sound_opus_state{};
	sound_opus_globals.block_indices[sound_opus_globals.decoder_queue.first_element()] = NONE;
	sound_opus_globals.decoder_queue.remove_element();
}
