/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "sound/sound_import/sound_import.h"

/* ---------- constants */

enum
{
	AIFF_FORM_CHUNK_TYPE = 'FORM',
	AIFF_CONTAINER_TYPE = 'AIFF',
	AIFC_CONTAINER_TYPE = 'AIFC',
	AIFF_COMMON_CHUNK_TYPE = 'COMM',
	AIFF_SOUND_DATA_CHUNK_TYPE = 'SSND',
	AIFF_NO_COMPRESSION_TYPE = 'NONE',

	AIFF_EXTENDED_REAL_SIZE = 10
};

/* ---------- types */

struct aiff_container_chunk
{
	long form;
	long size;
	long form_type;
};

struct aiff_chunk
{
	long chunk_type;
	long length;
};

/* The offset and the block size of the samples are in front of them. */
struct aiff_sound_data_header
{
	long offset;
	long block_size;
};

#pragma pack(push, 2)
struct aiff_format_info
{
	short channel_count;
	long sample_frames;
	short bits_per_sample;
	byte sample_rate[AIFF_EXTENDED_REAL_SIZE];
	long compression_method;
};
#pragma pack(pop)

/* ---------- globals */

static byte_swap_code aiff_container_chunk_bs_codes[] =
{
	_begin_bs_array, 1,
		_4byte,
		_4byte,
		_4byte,
	_end_bs_array
};

static struct byte_swap_definition aiff_container_chunk_bs_definition =
{
	"aiff container chunk",
	sizeof(struct aiff_container_chunk),
	aiff_container_chunk_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code aiff_chunk_bs_codes[] =
{
	_begin_bs_array, 1,
		_4byte,
		_4byte,
	_end_bs_array
};

static struct byte_swap_definition aiff_chunk_bs_definition =
{
	"aiff chunk",
	sizeof(struct aiff_chunk),
	aiff_chunk_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code aiff_format_info_p1_bs_codes[] =
{
	_begin_bs_array, 1,
		_2byte,
		_4byte,
		_2byte,
		AIFF_EXTENDED_REAL_SIZE,
		_4byte,
	_end_bs_array
};

static struct byte_swap_definition aiff_format_info_p1_bs_definition =
{
	"aiff format info p1",
	sizeof(struct aiff_format_info),
	aiff_format_info_p1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

/* ---------- public code */

boolean sound_file_is_aiff(struct file_reference *file)
{
	boolean result = FALSE;

	if (file_open(file, FLAG(_permission_read_bit)))
	{
		struct aiff_container_chunk chunk;

		if (file_read_from_position(file, 0, sizeof(chunk), &chunk))
		{
			byte_swap_data(&aiff_container_chunk_bs_definition, &chunk, 1);

			if (chunk.form == AIFF_FORM_CHUNK_TYPE
				&& (chunk.form_type == AIFF_CONTAINER_TYPE || chunk.form_type == AIFC_CONTAINER_TYPE))
			{
				result = TRUE;
			}
		}

		file_close(file);
	}

	return result;
}

boolean sound_file_aiff_info_get(struct file_reference *file, struct sound_file_info *info)
{
	boolean success = FALSE;
	long offset = sizeof(struct aiff_container_chunk);

	if (file_open(file, FLAG(_permission_read_bit)))
	{
		struct aiff_chunk chunk;

		while (file_read_from_position(file, offset, sizeof(chunk), &chunk))
		{
			byte_swap_data(&aiff_chunk_bs_definition, &chunk, 1);

			if (chunk.chunk_type == AIFF_COMMON_CHUNK_TYPE)
			{
				struct aiff_format_info format_info;

				offset += sizeof(chunk);

				if (file_read_from_position(file, offset, sizeof(format_info), &format_info))
				{
					byte sample_rate_11k[AIFF_EXTENDED_REAL_SIZE] = { 0x40, 0x0c, 0xac, 0x44, 0, 0, 0, 0, 0, 0 };
					byte sample_rate_22k[AIFF_EXTENDED_REAL_SIZE] = { 0x40, 0x0d, 0xac, 0x44, 0, 0, 0, 0, 0, 0 };
					byte sample_rate_44k[AIFF_EXTENDED_REAL_SIZE] = { 0x40, 0x0e, 0xac, 0x44, 0, 0, 0, 0, 0, 0 };

					byte_swap_data(&aiff_format_info_p1_bs_definition, &format_info, 1);

					if (!csmemcmp(sample_rate_11k, format_info.sample_rate, sizeof(format_info.sample_rate)))
					{
						info->sample_rate = 11025;
						info->significant_bits_per_sample = format_info.bits_per_sample;
						info->channel_count = format_info.channel_count;

						if (chunk.length == 18 || format_info.compression_method == AIFF_NO_COMPRESSION_TYPE)
						{
							success = TRUE;
						}
					}
					else if (!csmemcmp(sample_rate_22k, format_info.sample_rate, sizeof(format_info.sample_rate)))
					{
						info->sample_rate = 22050;
						info->significant_bits_per_sample = format_info.bits_per_sample;
						info->channel_count = format_info.channel_count;

						if (chunk.length == 18 || format_info.compression_method == AIFF_NO_COMPRESSION_TYPE)
						{
							success = TRUE;
						}
					}
					else if (!csmemcmp(sample_rate_44k, format_info.sample_rate, sizeof(format_info.sample_rate)))
					{
						info->sample_rate = 44100;
						info->significant_bits_per_sample = format_info.bits_per_sample;
						info->channel_count = format_info.channel_count;

						if (chunk.length == 18 || format_info.compression_method == AIFF_NO_COMPRESSION_TYPE)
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
				offset += sizeof(chunk) + ((chunk.length & 1) ? chunk.length + 1 : chunk.length);
			}
		}

		file_close(file);
	}

	return success;
}

boolean sound_file_aiff_raw_data_get(struct file_reference *file, long *size, void *buffer)
{
	boolean success = FALSE;
	long offset = sizeof(struct aiff_container_chunk);

	if (file_open(file, FLAG(_permission_read_bit)))
	{
		struct aiff_chunk chunk;

		while (file_read_from_position(file, offset, sizeof(chunk), &chunk))
		{
			byte_swap_data(&aiff_chunk_bs_definition, &chunk, 1);

			if (chunk.chunk_type == AIFF_SOUND_DATA_CHUNK_TYPE)
			{
				*size = chunk.length - sizeof(struct aiff_sound_data_header);
				offset += sizeof(chunk) + sizeof(struct aiff_sound_data_header);

				if (file_read_from_position(file, offset, *size, buffer))
				{
					success = TRUE;
				}

				break;
			}
			else
			{
				offset += sizeof(chunk) + ((chunk.length & 1) ? chunk.length + 1 : chunk.length);
			}
		}

		file_close(file);

		if (success)
		{
			byte_swap_memory(buffer, *size >> 1, _2byte);
		}
	}

	return success;
}

void sound_file_aiff_format(struct sound_file_info const *info, long *size, void *buffer)
{
}
