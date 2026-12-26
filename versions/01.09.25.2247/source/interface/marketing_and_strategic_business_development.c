/*
MARKETING_AND_STRATEGIC_BUSINESS_DEVELOPMENT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files_windows.h"
#include "cseries/errors.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "main/main.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/files.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\marketing_and_strategic_business_development.c"

/* ---------- prototypes */

static void clean_up_for_image_launch(void);

/* ---------- globals */

static boolean check_for_demos = TRUE;
static boolean demos_available;

/* ---------- public code */

boolean xbox_demos_available(void)
{
	struct file_reference file;

	if (check_for_demos == TRUE)
	{
		if (file_reference_create_from_path(&file, "d:\\XDemos\\XDemos.xbe", FALSE) &&
			file_exists(&file))
		{
			demos_available = TRUE;
		}

		check_for_demos = FALSE;
	}

	return demos_available;
}

void xbox_demos_launch(void)
{
	LAUNCH_DATA launch_data;

	if (xbox_demos_available())
	{
		clean_up_for_image_launch();

		XLaunchNewImage("d:\\XDemos\\XDemos.xbe", &launch_data);
		XLaunchNewImage(NULL, &launch_data);

		while (TRUE)
		{
		}
	}
	else
	{
		error(_error_silent, "XDEMOS not found!");
	}
}

void xbox_dashboard_launch(void)
{
	LAUNCH_DATA launch_data;

	clean_up_for_image_launch();

	XLaunchNewImage(NULL, &launch_data);

	while (TRUE)
	{
	}
}

/* ---------- private code */

static void clean_up_for_image_launch(void)
{
	HRESULT hr;

	error(_error_silent, "preparing for XLaunchNewImage()...");
	saved_game_files_take_mutex();

	if (cache_files_precache_in_progress())
	{
		error(_error_silent, "stopping map file precaching...");
		cache_files_precache_map_end();
	}

	hr = IDirect3DDevice8_PersistDisplay(global_d3d_device);

	match_vassert(THIS_FILE, 62, SUCCEEDED(hr), "IDirect3DDevice8_PersistDisplay() failed in clean_up_for_image_launch()");
}
