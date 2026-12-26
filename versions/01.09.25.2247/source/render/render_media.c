/*
RENDER_MEDIA.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "render/render_media.h"

/* ---------- structures */

struct render_media_globals
{
	boolean initialized;
	long rendered_count;
};

/* ---------- globals */

real const media_wave_amplitude = 0.05f;

struct frame_level_of_detail standard_frame_level_of_detail =
{
	4,
	{ 0.0f, 0.33f, 0.66f, 1.0f },
	{ 0.0f },
	{ 0.0f, 200.0f, 400.0f, 700.0f },
	3.0f,
	2.0f
};

struct frame_level_of_detail render_target_frame_level_of_detail =
{
	6,
	{ 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f },
	{ 0.0f, 0.0f, 0.0f, 0.4f, 0.7f, 1.0f },
	{ 0.0f, 50.0f, 70.0f, 125.0f, 250.0f, 500.0f },
	6.0f,
	4.0f
};

static struct render_media_globals render_media_globals;

/* ---------- public code */

void render_media_initialize_for_new_map(
	void)
{
	render_media_globals.initialized = TRUE;
	render_media_globals.rendered_count = 0;

	return;
}

void render_media_dispose_from_old_map(
	void)
{
	render_media_globals.initialized = FALSE;

	return;
}

boolean render_media_build_render_target(
	long unknown0,
	long unknown1)
{
	return FALSE;
}

void render_media(
	long unknown0)
{
	return;
}
