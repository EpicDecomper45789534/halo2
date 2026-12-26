/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "sound/ima_adpcm.h"

/* ---------- constants */

enum
{
	MAXIMUM_STEP_INDEX = 88
};

/* ---------- globals */

static byte_swap_code const bungie_ima_adpcm_header_byte_swap_codes[] =
{
	_begin_bs_array, 1,
		_4byte,
		_2byte,
		_2byte,
	_end_bs_array
};

static struct byte_swap_definition bungie_ima_adpcm_header_byte_swap_definition =
{
	"bungie ima adpcm header",
	sizeof(struct bungie_ima_adpcm_header),
	bungie_ima_adpcm_header_byte_swap_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

long const step_size_adjustment_table[16] =
{
	-1, -1, -1, -1, 2, 4, 6, 8,
	-1, -1, -1, -1, 2, 4, 6, 8
};

long const step_size_table[MAXIMUM_STEP_INDEX + 1] =
{
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
	34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
	157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
	724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
	3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
	15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

/* ---------- public code */

long compress_ima_adpcm_audio_data(short const *samples, long sample_count, void *compressed, long compressed_size)
{
	long result = (sample_count >> 1) + (sample_count & 1) + sizeof(struct bungie_ima_adpcm_header);

	if (compressed)
	{
		boolean high_nibble = TRUE;
		long total_sample_count = sample_count;
		short step_index = 0;
		long predictor = samples[0];
		struct bungie_ima_adpcm_header *header = compressed;

		compressed = (byte *)compressed + sizeof(struct bungie_ima_adpcm_header);
		compressed_size -= sizeof(struct bungie_ima_adpcm_header);
		header->predictor = (short)predictor;

		while (sample_count > 0 && compressed_size)
		{
			long delta = *samples - predictor;
			long step = step_size_table[step_index];
			long difference;
			char code;
			char mask;

			if (delta < 0)
			{
				code = 8;
				delta = -delta;
			}
			else
			{
				code = 0;
			}

			for (mask = 4; mask; mask >>= 1, step >>= 1)
			{
				if (delta >= step)
				{
					code |= mask;
					delta -= step;
				}
			}

			step = step_size_table[step_index];
			difference = step >> 3;
			for (mask = 4; mask; mask >>= 1, step >>= 1)
			{
				if (code & mask)
				{
					difference += step;
				}
			}
			if (code & 8)
			{
				difference = -difference;
			}

			predictor = PIN(predictor + difference, -32768, SHORT_MAX);
			step_index = PIN(step_index + step_size_adjustment_table[code], 0, MAXIMUM_STEP_INDEX);

			if (high_nibble)
			{
				*(byte *)compressed = code << 4;
			}
			else
			{
				*(byte *)compressed |= code;
			}

			high_nibble = !high_nibble;
			if (high_nibble)
			{
				compressed = (byte *)compressed + 1;
				compressed_size--;
			}

			sample_count--;
			samples++;
		}

		header->sample_count = total_sample_count - sample_count;

		result = sample_count;
	}

	return result;
}

long decompress_ima_adpcm_audio_data(void const *compressed, long compressed_size, short *samples, long maximum_sample_count, struct ima_adpcm_state *state)
{
	struct bungie_ima_adpcm_header const *header = compressed;
	byte const *input = (byte const *)(header + 1);
	long result = header->sample_count * sizeof(short);

	compressed_size -= sizeof(struct bungie_ima_adpcm_header);

	if (samples)
	{
		long predictor;
		short step_index;
		long remaining_sample_count;
		boolean high_nibble;

		if (state)
		{
			if (!state->sample_count)
			{
				state->sample_count = header->sample_count;
				state->predictor = header->predictor;
				state->step_index = 0;
			}

			predictor = state->predictor;
			step_index = state->step_index;
			compressed_size -= state->sample_index >> 1;
			input += state->sample_index >> 1;
			remaining_sample_count = state->sample_count - state->sample_index;
			high_nibble = !(state->sample_index & 1);
		}
		else
		{
			predictor = header->predictor;
			step_index = 0;
			high_nibble = TRUE;
			remaining_sample_count = header->sample_count;
		}

		while (remaining_sample_count && maximum_sample_count && compressed_size)
		{
			long step = step_size_table[step_index];
			long difference = step >> 3;
			char code = *input;
			char mask;

			if (high_nibble)
			{
				code >>= 4;
			}
			code &= 0xf;

			for (mask = 4; mask; mask >>= 1, step >>= 1)
			{
				if (code & mask)
				{
					difference += step;
				}
			}
			if (code & 8)
			{
				difference = -difference;
			}

			predictor = PIN(predictor + difference, -32768, SHORT_MAX);
			step_index = PIN(step_index + step_size_adjustment_table[code], 0, MAXIMUM_STEP_INDEX);

			*samples = (short)predictor;

			high_nibble = !high_nibble;
			if (high_nibble)
			{
				input++;
				compressed_size--;
			}

			samples++;
			remaining_sample_count--;
			maximum_sample_count--;

			if (state)
			{
				state->sample_index++;
			}
		}

		if (state)
		{
			state->predictor = (short)predictor;
			state->step_index = step_index;
		}

		result = remaining_sample_count;
	}

	return result;
}

void byte_swap_bungie_ima_adpcm_header(struct bungie_ima_adpcm_header *header)
{
	byte_swap_data(&bungie_ima_adpcm_header_byte_swap_definition, header, 1);
}
