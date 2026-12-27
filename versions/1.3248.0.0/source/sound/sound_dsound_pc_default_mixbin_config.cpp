#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_dsound_pc_default_mixbin_config.h"
#include "sound/sound_preferences.h"

/* The file of the Xbox without the calls to its hardware. */

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_dsound_pc_default_mixbin_config.cpp"

/* ---------- globals */

static real_decibel const k_default_speaker_gain_db = k_maximum_sound_gain_db;

/* ---------- public code */

void c_default_dsound_mixbin_config::setup_source_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	match_assert(THIS_FILE, 314, m_speaker_config);

	if (source_volumes->flags.test(_dsound_source_volume_default_output_bit))
	{
		if (!source_volumes->flags.test(_dsound_source_volume_ambient_mix_bit))
		{
			build_first_person_mixbins(source_volumes, supermix_enabled, channel_type, mixbins);
		}
		else
		{
			build_ambient_mixbins(source_volumes, supermix_enabled, channel_type, mixbins);
		}
	}
}

void c_default_dsound_mixbin_config::setup_voice_mixbins(e_dsound_mixbin voice_mixbin, long channel_type, real_decibel gain_db, c_platform_sound_mixbins *mixbins)
{
	match_assert(THIS_FILE, 337, m_speaker_config);

	switch (channel_type)
	{
	case _sound_channel_source_stereo:
		mixbins->add_mixbin_volume(voice_mixbin, gain_db + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
		mixbins->add_mixbin_volume(voice_mixbin, gain_db + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
		break;

	case _sound_channel_source_mono:
		mixbins->add_mixbin_volume(voice_mixbin, gain_db);
		break;

	default:
		match_vwarn(THIS_FILE, 350, false, "false");
		break;
	}
}
