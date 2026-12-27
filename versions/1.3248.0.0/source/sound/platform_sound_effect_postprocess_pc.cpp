#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/crc.h" /* only for the number of its declarations: it decides the registers in some functions */
#include "cache/cache_files.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "sound/game_sound.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/platform_sound_effects_xbox.h"
#include "sound/sound_effect_template_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\platform_sound_effect_postprocess_pc.cpp"

/* ---------- macros */

#define TAG_BLOCK_TRY_AND_GET_ELEMENT(block, index, type) \
	(IN_RANGE(index, 0, (block)->count - 1) ? TAG_BLOCK_GET_ELEMENT(block, index, type) : NULL)

/* ---------- prototypes */

real calculate_speaker_volume(real_point3d const *local_position, e_platform_sound_effect_speaker_type speaker);

/* ---------- code */

real calculate_speaker_volume(real_point3d const *local_position, e_platform_sound_effect_speaker_type speaker)
{
	real volume = 1.0f;

	if (IN_RANGE(speaker, _platform_sound_effect_speaker_front_left, k_number_of_platform_sound_effect_speakers))
	{
		real_vector3d normalized_position = *(real_vector3d const *)local_position;

		normalize3d(&normalized_position);
		volume = calculate_individual_positional_speaker_gain(&normalized_position, (e_sound_speaker)speaker, true);
	}

	return PIN(volume, 0.0f, 1.0f);
}

c_platform_sound_dsp_effect_iterator::c_platform_sound_dsp_effect_iterator(s_platform_sound_dsp_effect_header const *dsp_effect_header, long total_size) :
	m_dsp_effect_header(dsp_effect_header),
	m_effect_data_storage_index(0),
	m_max_effect_data_storage_index((total_size - offsetof(s_platform_sound_dsp_effect_header, effect_data_storage)) / sizeof(dword))
{
	match_assert(THIS_FILE, 480, m_dsp_effect_header);
	match_assert(THIS_FILE, 481, (total_size-offsetof(s_platform_sound_dsp_effect_header, effect_data_storage))%sizeof(dword)==0);
}

s_platform_sound_effect_data *c_platform_sound_dsp_effect_iterator::get_sound_effect_data() const
{
	match_assert(THIS_FILE, 486, m_effect_data_storage_index<m_max_effect_data_storage_index);

	return (s_platform_sound_effect_data *)&m_dsp_effect_header->effect_data_storage[m_effect_data_storage_index];
}

unsigned long c_platform_sound_dsp_effect_iterator::get_sound_effect_size() const
{
	s_platform_sound_effect_data *effect_data = get_sound_effect_data();

	return effect_data->header.effect_size + sizeof(effect_data->header);
}

void c_platform_sound_dsp_effect_iterator::next()
{
	s_platform_sound_effect_data *effect_data = get_sound_effect_data();
	long effect_size = align_up(effect_data->header.effect_size + sizeof(effect_data->header), 2);

	m_effect_data_storage_index += effect_size >> 2;
	match_assert(THIS_FILE, 502, m_effect_data_storage_index<=m_max_effect_data_storage_index);
}
