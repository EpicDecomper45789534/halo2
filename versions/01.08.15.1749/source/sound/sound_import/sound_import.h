#ifndef __SOUND_IMPORT_H__
#define __SOUND_IMPORT_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/files.h"

/* ---------- types */

struct sound_file_info
{
	long sample_rate;
	short channel_count;
	unsigned short pad;
	short significant_bits_per_sample;
};

/* ---------- prototypes */

/* sound_import.c */
boolean sound_file_info_get(struct sound_file_info *info, struct file_reference *file);
boolean sound_raw_sample_data_get(struct file_reference *file, struct sound_file_info const *info, long *size, void *buffer);

/* sound_aiff.c */
boolean sound_file_is_aiff(struct file_reference *file);
boolean sound_file_aiff_info_get(struct file_reference *file, struct sound_file_info *info);
boolean sound_file_aiff_raw_data_get(struct file_reference *file, long *size, void *buffer);
void sound_file_aiff_format(struct sound_file_info const *info, long *size, void *buffer);

/* sound_wave.c */
boolean sound_file_is_wave(struct file_reference *file);
boolean sound_file_wave_info_get(struct file_reference *file, struct sound_file_info *info);
boolean sound_file_wave_raw_data_get(struct file_reference *file, long *size, void *buffer);
void sound_file_wave_format(struct sound_file_info const *info, long *size, void *buffer);

#endif
