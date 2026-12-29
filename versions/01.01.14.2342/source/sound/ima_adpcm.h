#ifndef __IMA_ADPCM_H__
#define __IMA_ADPCM_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct bungie_ima_adpcm_header
{
	long sample_count;
	short predictor;
	short unused;
};

struct ima_adpcm_state
{
	long sample_count;
	long sample_index;
	short predictor;
	short step_index;
};

/* ---------- prototypes */

long compress_ima_adpcm_audio_data(short const *samples, long sample_count, void *compressed, long compressed_size);
long decompress_ima_adpcm_audio_data(void const *compressed, long compressed_size, short *samples, long maximum_sample_count, struct ima_adpcm_state *state);
void byte_swap_bungie_ima_adpcm_header(struct bungie_ima_adpcm_header *header);

#endif
