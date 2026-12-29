/*
SHELL.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "input/input.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "saved_games/game_state.h"
#include "shell/shell.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_files.h"

/* ---------- globals */

static boolean shell_application_paused = FALSE;

/* ---------- public code */

boolean shell_initialize(void)
{
	boolean success = FALSE;

	cseries_initialize();

	if (shell_platform_initialize())
	{
		errors_initialize();
		tag_files_open();
		real_math_initialize();
		game_state_initialize();

		if (rasterizer_initialize())
		{
			input_initialize();
			sound_initialize();

			success = TRUE;
		}

		shell_platform_verify();
	}

	return success;
}

void shell_dispose(void)
{
	sound_dispose();
	input_dispose();
	rasterizer_dispose();
	real_math_dispose();
	tag_files_close();
	errors_dispose();
	shell_platform_dispose();
	cseries_dispose();
}

boolean shell_application_is_paused(void)
{
	return shell_application_paused;
}

void shell_application_pause(boolean paused)
{
	if (shell_application_paused != paused)
	{
		shell_application_paused = paused;
		shell_screen_pause(paused);
	}
}

boolean shell_running_import_tool(void)
{
	return FALSE;
}
