/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "sound/sound_import/sound_import.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\sound\\sound_import\\sound_wave.c"

enum
{
	RIFF_CHUNK_TYPE = 'RIFF',
	WAVE_CONTAINER_TYPE = 'WAVE',
	WAVE_FORMAT_CHUNK_TYPE = 'fmt ',
	WAVE_DATA_CHUNK_TYPE = 'data',

	WAVE_FORMAT_TAG_PCM = 1,
	WAVE_8BIT_SAMPLE_BIAS = 0x8080
};

/* ---------- types */

struct riff_container_chunk
{
	long form;
	long size;
	long form_type;
};

#pragma pack(push, 2)
struct riff_format_info
{
	short compression_method;
	short channel_count;
	long sample_rate;
	long average_bytes_per_second;
	short block_alignment;
	short bits_per_sample;
	short additional_info_length;
};
#pragma pack(pop)

/* ---------- globals */

static byte_swap_code riff_container_chunk_bs_codes[] =
{
	_begin_bs_array, 1,
		_4byte,
		_4byte,
		_4byte,
	_end_bs_array
};

static struct byte_swap_definition riff_container_chunk_bs_definition =
{
	"riff container chunk",
	sizeof(struct riff_container_chunk),
	riff_container_chunk_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code riff_chunk_type_bs_codes[] =
{
	_begin_bs_array, 1,
		_4byte,
	_end_bs_array
};

static struct byte_swap_definition riff_chunk_type_bs_definition =
{
	"riff chunk type",
	sizeof(long),
	riff_chunk_type_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

/* ---------- public code */

boolean sound_file_is_wave(struct file_reference *file)
{
	boolean result = FALSE;

	if (file_open(file, FLAG(_permission_read_bit)))
	{
		struct riff_container_chunk chunk;

		if (file_read_from_position(file, 0, sizeof(chunk), &chunk))
		{
			byte_swap_data(&riff_container_chunk_bs_definition, &chunk, 1);

			if (chunk.form == RIFF_CHUNK_TYPE && chunk.form_type == WAVE_CONTAINER_TYPE)
			{
				result = TRUE;
			}
		}

		file_close(file);
	}

	return result;
}

boolean sound_file_wave_info_get(struct file_reference *file, struct sound_file_info *info)
{
	boolean success = FALSE;
	long offset = sizeof(struct riff_container_chunk);

	if (file_open(file, FLAG(_permission_read_bit)))
	{
		long chunk_type;
		long chunk_length;

		while (file_read_from_position(file, offset, sizeof(chunk_type), &chunk_type))
		{
			offset += sizeof(chunk_type);

			if (file_read_from_position(file, offset, sizeof(chunk_length), &chunk_length))
			{
				byte_swap_data(&riff_chunk_type_bs_definition, &chunk_type, 1);

				if (chunk_type == WAVE_FORMAT_CHUNK_TYPE)
				{
					struct riff_format_info format_info;

					offset += sizeof(chunk_length);

					if (file_read_from_position(file, offset, sizeof(format_info), &format_info))
					{
						if (format_info.sample_rate == 11025
							|| format_info.sample_rate == 22050
							|| format_info.sample_rate == 44100)
						{
							info->sample_rate = format_info.sample_rate;
							info->channel_count = format_info.channel_count;
							info->significant_bits_per_sample = format_info.bits_per_sample;

							if (format_info.compression_method == WAVE_FORMAT_TAG_PCM)
							{
								success = TRUE;
							}
						}
						else
						{
							info->sample_rate = NONE;
						}
					}

					break;
				}
				else
				{
					offset += sizeof(chunk_length) + ((chunk_length & 1) ? chunk_length + 1 : chunk_length);
				}
			}
		}

		file_close(file);
	}

	return success;
}

boolean sound_file_wave_raw_data_get(struct file_reference *file, long *size, void *buffer)
{
	boolean success = FALSE;
	long offset = sizeof(struct riff_container_chunk);

	if (file_open(file, FLAG(_permission_read_bit)))
	{
		long chunk_type;
		long chunk_length;

		while (file_read_from_position(file, offset, sizeof(chunk_type), &chunk_type))
		{
			offset += sizeof(chunk_type);

			if (file_read_from_position(file, offset, sizeof(chunk_length), &chunk_length))
			{
				byte_swap_data(&riff_chunk_type_bs_definition, &chunk_type, 1);

				if (chunk_type == WAVE_DATA_CHUNK_TYPE)
				{
					*size = chunk_length;
					offset += sizeof(chunk_length);

					if (file_read_from_position(file, offset, chunk_length, buffer))
					{
						success = TRUE;
					}

					break;
				}
				else
				{
					offset += sizeof(chunk_length) + ((chunk_length & 1) ? chunk_length + 1 : chunk_length);
				}
			}
		}

		file_close(file);
	}

	return success;
}

void sound_file_wave_format(struct sound_file_info const *info, long *size, void *buffer)
{
	if (info->significant_bits_per_sample == 8)
	{
		long sample_index = *size - 1;
		byte *source = (byte *)buffer + sample_index;
		short *destination = (short *)buffer + sample_index;

		while (sample_index-- >= 0)
		{
			long sample = (*source << 8) + *source;

			sample -= WAVE_8BIT_SAMPLE_BIAS;
			*destination = (short)sample;
			destination--;
			source--;
		}

		*size <<= 1;
	}
	else
	{
		match_assert(THIS_FILE, 280, info->significant_bits_per_sample==16);
	}
}
