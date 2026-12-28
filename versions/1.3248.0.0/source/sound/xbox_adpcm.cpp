#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "sound/xbox_adpcm.h"

/* The names in this file are ours, except those of the three decoders. */

/* ---------- constants */

enum
{
	XBOX_ADPCM_BITS_PER_SAMPLE = 4,
	XBOX_ADPCM_SAMPLES_PER_BLOCK = 64
};

/* ---------- types */

typedef int (*xbox_adpcm_decode_proc)(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count);

/* ---------- prototypes */

int MSSDecodeM16(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count);
int MSSDecodeS16(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count);
int MSSDecodeMulti(void const *source, void *destination, size_t source_size, unsigned long block_alignment, unsigned long samples_per_block, long *step_index_left, long *step_index_right, long channel_count);

static word xbox_adpcm_get_block_alignment(short channel_count, long samples_per_block);

/* ---------- public code */

long xbox_adpcm_decompress(void const *compressed_data, long compressed_size, void *samples, long *samples_size, long channel_count)
{
	long block_count;
	long decompressed_size;
	long block_alignment;
	long decompressed_block_size;
	long result;

	block_alignment = xbox_adpcm_get_block_alignment((short)channel_count, XBOX_ADPCM_SAMPLES_PER_BLOCK);
	decompressed_block_size = channel_count * XBOX_ADPCM_SAMPLES_PER_BLOCK * SHORT_BITS / CHAR_BITS;
	block_count = compressed_size / block_alignment;
	decompressed_size = decompressed_block_size * block_count;
	result = decompressed_size;
	*samples_size = decompressed_size;

	if (samples)
	{
		xbox_adpcm_decode_proc decode_proc;
		long step_index_left;
		long step_index_right;

		if (channel_count == 1)
		{
			decode_proc = MSSDecodeM16;
		}
		else if (channel_count == 2)
		{
			decode_proc = MSSDecodeS16;
		}
		else
		{
			decode_proc = MSSDecodeMulti;
		}

		step_index_left = step_index_right = 0;

		if (!decode_proc(compressed_data, samples, compressed_size, block_alignment, XBOX_ADPCM_SAMPLES_PER_BLOCK, &step_index_left, &step_index_right, channel_count))
		{
			error(_error_silent, "Failed to decompress XBOX ADPCM tag.\n");
			return NONE;
		}

		result = 0;
	}

	return result;
}

/* ---------- private code */

static word xbox_adpcm_get_block_alignment(short channel_count, long samples_per_block)
{
	word bits_per_sample = channel_count * XBOX_ADPCM_BITS_PER_SAMPLE;
	word header_size = channel_count * sizeof(long);
	word block_alignment = samples_per_block - 1;

	/* the samples behind the header, rounded up to whole groups of eight bytes */
	block_alignment *= bits_per_sample;
	block_alignment += 7;
	block_alignment /= 8;
	block_alignment += 7;
	block_alignment /= 8;
	block_alignment *= 8;
	block_alignment += header_size;

	return block_alignment;
}
