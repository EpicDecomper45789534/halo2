#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "interface/attract_mode.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\bink\\wmv_playback.cpp"

/* ---------- types */

class mf_player;

struct _wmv_globals
{
	bool initialized;
	bool temporary_throttle_set;
	bool restore_display_mode;
	bool restore_display_settings;
	bool map_load_complete;
	bool movie_finished;
	unsigned long playback_flags;
	mf_player *player;
};

/* ---------- globals */

static _wmv_globals wmv_globals;

/* ---------- code */

/* for the script function bink_done */
bool bink_playback_done(void)
{
	return wmv_globals.player == NULL;
}

void bink_playback_stop_due_to_input_device_change(void)
{
	if (wmv_globals.initialized &&
		!TEST_FLAG(wmv_globals.playback_flags, _bink_playback_mask_loading_times_bit) &&
		!TEST_FLAG(wmv_globals.playback_flags, _bink_playback_outro_bit))
	{
		bink_playback_stop();
	}
}

void play_bink_movie(char const *name)
{
	c_static_string<256> fullpath;

	attract_mode_get_movie_path(name, &fullpath);
}
