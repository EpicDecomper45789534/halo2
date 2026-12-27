#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_time.h"
#include "interface/user_interface.h"
#include "main/console.h"
#include "main/main.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_files.h"
#include "text/draw_string.h"

#include <stdio.h>
#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main_time.cpp"

enum
{
	k_main_time_default_vblank_rate = 60
};

/* ---------- types */

/* Vblank intervals are the number of vertical blanks that a frame stays on the screen. */
struct s_main_time_globals
{
	bool temporary_throttle_control;
	bool temporary_throttle;
	bool always_throttled; /* the names of this member and of the next bool are guesses */
	long last_game_time;
	__int64 last_milliseconds;
	bool reset;
	__int64 last_vblank_index;
	__int64 last_initial_vblank_index;
	__int64 last_achieved_vblank_index;
	__int64 last_present_vblank_index;
};

/* ---------- prototypes */

__int64 main_time_get_absolute_milliseconds(void);

/* ---------- globals */

real last_framerate_time = 0.0f;

static s_main_time_globals main_time_globals = { false };

bool debug_frame_rate = false;
bool display_framerate = false;
bool display_frame_deltas = false;
bool debug_disable_frame_rate_throttle = false;
bool debug_frame_rate_based_on_system_time = false;
bool debug_frame_rate_stabilization = false;
bool enable_time_profiling = false;

/* ---------- code */

/* the names of this function, the next one, main_time_get_elapsed_ticks, main_time_advance and main_time_set_always_throttled are guesses */

/* how many ticks the game is behind; last_framerate_time becomes the time of these ticks */

/* Extends the 32 bits of the system's clock to 64. */
__int64 main_time_get_absolute_milliseconds(void)
{
	__int64 milliseconds = system_milliseconds();

	milliseconds = (main_time_globals.last_milliseconds & 0xffffffff00000000) | milliseconds;
	if (milliseconds < main_time_globals.last_milliseconds)
	{
		milliseconds += 0x100000000;
	}
	match_assert(THIS_FILE, 590, milliseconds>=main_time_globals.last_milliseconds);

	return milliseconds;
}
