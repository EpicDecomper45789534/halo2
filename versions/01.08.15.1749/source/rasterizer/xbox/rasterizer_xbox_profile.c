/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_profile.c"

enum
{
	NUMBER_OF_RASTERIZER_PROFILES = 29,
	NUMBER_OF_PROFILE_FRAMES = 16,
	MAXIMUM_PROFILE_ERRORS = 3
};

enum
{
	_profile_callback_invalid_context_bit = 0,
	_profile_callback_begin_out_of_synch_bit,
	_profile_callback_end_out_of_synch_bit
};

/* ---------- globals */

static LARGE_INTEGER profile_frequency;
static short current_profile = NONE;
static short profile_window_index;
static char const *profile_names[NUMBER_OF_RASTERIZER_PROFILES] =
{
	"clear",
	"model sky",
	"models",
	"env lightmaps",
	"env shadows",
	"env lights",
	"env decals light",
	"env decals alpha-tested",
	"env textures",
	"env decals primary",
	"env decals secondary",
	"env lights specular",
	"env lightmaps specular",
	"env lightmaps ref.mask",
	"env reflection mirrors",
	"env reflections",
	"env transparent",
	"env fog",
	"env fog screen",
	"water",
	"env decals water",
	"detail objects",
	"queued transparents",
	"lens flare occl. submit",
	"lens flare occl. query",
	"lens flares",
	"screen effect",
	"HUD",
	"screen flash"
};
static LARGE_INTEGER frame_times[NUMBER_OF_PROFILE_FRAMES];
static LARGE_INTEGER frame_end_times[NUMBER_OF_PROFILE_FRAMES];
static LARGE_INTEGER frame_start_times[NUMBER_OF_PROFILE_FRAMES];
static __int64 profile_pushbuffer_sizes[NUMBER_OF_RASTERIZER_PROFILES];
static LARGE_INTEGER profile_times[NUMBER_OF_RASTERIZER_PROFILES];
static LARGE_INTEGER profile_start_times[NUMBER_OF_RASTERIZER_PROFILES];
static __int64 profile_pushbuffer_total;
static __int64 profile_pushbuffer_size;
static short profile_frame_index;
static short profile_completed_frame_index;
static short local_profile_enable;
static unsigned long profile_completed_mask;
static volatile unsigned short profile_callback_flags;
static short profile_error_count;

/* ---------- private code */

static void profile_assert(boolean condition, char const *message, short profile)
{
	match_assert(THIS_FILE, 51, message);

	if (!condition && profile_error_count < MAXIMUM_PROFILE_ERRORS)
	{
		if (profile != NONE)
		{
			error(_error_silent, "### PROFILE (#%d): %s -- tell Bernie!", profile, message);
		}
		else
		{
			error(_error_silent, "### PROFILE: %s -- tell Bernie!", message);
		}

		profile_error_count++;
	}
}

static void __cdecl callback_function(DWORD context)
{
	boolean begin = (boolean)(context >> 31) & 1;
	short profile = (short)context;

	if (profile >= 0 && profile < NUMBER_OF_RASTERIZER_PROFILES)
	{
		LARGE_INTEGER counter;

		QueryPerformanceCounter(&counter);

		if (begin)
		{
			if (!profile_start_times[profile].QuadPart)
			{
				profile_start_times[profile] = counter;
			}
			else
			{
				profile_callback_flags |= FLAG(_profile_callback_begin_out_of_synch_bit);
			}
		}
		else
		{
			if (profile_start_times[profile].QuadPart)
			{
				profile_times[profile].QuadPart = counter.QuadPart - profile_start_times[profile].QuadPart;
				profile_start_times[profile].QuadPart = 0;
			}
			else
			{
				profile_callback_flags |= FLAG(_profile_callback_end_out_of_synch_bit);
			}
		}
	}
	else
	{
		profile_callback_flags |= FLAG(_profile_callback_invalid_context_bit);
	}
}

static void __cdecl frame_callback_function(DWORD context)
{
	short frame_index = (short)(context >> 1);

	if (frame_index >= 0 && frame_index < NUMBER_OF_PROFILE_FRAMES)
	{
		LARGE_INTEGER counter;

		QueryPerformanceCounter(&counter);

		if (context & 1)
		{
			frame_end_times[frame_index] = counter;
			frame_times[frame_index].QuadPart = counter.QuadPart - frame_start_times[frame_index].QuadPart;
			profile_completed_frame_index = frame_index;
		}
		else
		{
			frame_start_times[frame_index] = counter;
		}
	}
}

static boolean rasterizer_profile_enabled(void)
{
	return rasterizer_debug_options.statistics_mode == 3 || rasterizer_debug_options.profile_log_enabled;
}

/* ---------- public code */

boolean rasterizer_profile_initialize(void)
{
	long profile;

	for (profile = 0; profile < NUMBER_OF_RASTERIZER_PROFILES; profile++)
	{
		profile_start_times[profile].LowPart = 0;
		profile_start_times[profile].HighPart = 0;
		profile_times[profile].LowPart = 0;
		profile_times[profile].HighPart = 0;
	}

	csmemset(frame_start_times, 0, sizeof(frame_start_times));
	csmemset(frame_end_times, 0, sizeof(frame_end_times));
	csmemset(frame_times, 0, sizeof(frame_times));
	QueryPerformanceFrequency(&profile_frequency);

	return TRUE;
}

void rasterizer_profile_frame_begin(void)
{
	match_assert(THIS_FILE, 134, global_d3d_device);

	profile_assert(!TEST_FLAG(profile_callback_flags, _profile_callback_invalid_context_bit), "callback recieved invalid context", NONE);
	profile_assert(!TEST_FLAG(profile_callback_flags, _profile_callback_begin_out_of_synch_bit), "begin out of synch", NONE);
	profile_assert(!TEST_FLAG(profile_callback_flags, _profile_callback_end_out_of_synch_bit), "end out of synch", NONE);
	profile_callback_flags = 0;

	if (rasterizer_profile_enabled())
	{
		profile_completed_mask = 0;
		profile_window_index = 0;
		current_profile = NONE;
		profile_pushbuffer_total = 0;
		profile_frame_index = (profile_frame_index + 1) % NUMBER_OF_PROFILE_FRAMES;
		D3DDevice_InsertCallback(D3DCALLBACK_READ, frame_callback_function, profile_frame_index << 1);
	}
}

void rasterizer_profile_window_begin(void)
{
	profile_window_index = global_window_parameters.window_index;
	current_profile = NONE;
}

void _rasterizer_profile_enable(boolean enable)
{
	if (enable)
	{
		match_assert(THIS_FILE, 181, local_profile_enable>0);
		local_profile_enable--;
	}
	else
	{
		match_assert(THIS_FILE, 186, local_profile_enable<100);
		local_profile_enable++;
	}
}

void rasterizer_profile_begin(short profile)
{
	match_assert(THIS_FILE, 196, global_d3d_device);

	if (rasterizer_profile_enabled() && profile_window_index == 0 && local_profile_enable == 0)
	{
		match_assert(THIS_FILE, 203, profile>=0 && profile<NUMBER_OF_RASTERIZER_PROFILES);
		match_assert(THIS_FILE, 204, global_d3d_device);

		profile_assert(!(profile_completed_mask & FLAG(profile)), "profile duplication within frame (begin)", profile);
		profile_assert(current_profile == NONE, "profile begin/end pairing incorrect (begin)", profile);
		D3DDevice_InsertCallback(D3DCALLBACK_READ, callback_function, profile | 0x80000000);
		current_profile = profile;
		profile_pushbuffer_sizes[profile] = 0;
	}
}

void rasterizer_profile_end(short profile)
{
	match_assert(THIS_FILE, 232, global_d3d_device);

	if (rasterizer_profile_enabled() && profile_window_index == 0 && local_profile_enable == 0)
	{
		unsigned long mask;

		match_assert(THIS_FILE, 239, profile>=0 && profile<NUMBER_OF_RASTERIZER_PROFILES);
		match_assert(THIS_FILE, 240, global_d3d_device);

		mask = FLAG(profile);
		profile_assert(!(profile_completed_mask & mask), "profile duplication within frame (end)", profile);
		profile_assert(current_profile == profile, "profile begin/end pairing incorrect (end)", profile);
		D3DDevice_InsertCallback(D3DCALLBACK_WRITE, callback_function, profile);
		profile_pushbuffer_sizes[profile] = 0;
		current_profile = NONE;
		profile_completed_mask |= mask;
	}
}

char const *rasterizer_profile_get_string(short profile)
{
	match_assert(THIS_FILE, 302, profile>=0 && profile<NUMBER_OF_RASTERIZER_PROFILES);

	return profile_names[profile];
}

real rasterizer_profile_query(short profile)
{
	real result = 0.0f;

	if (rasterizer_profile_enabled())
	{
		match_assert(THIS_FILE, 315, global_d3d_device);

		if (profile == NUMBER_OF_RASTERIZER_PROFILES)
		{
			short i;

			for (i = 0; i < NUMBER_OF_RASTERIZER_PROFILES; i++)
			{
				LARGE_INTEGER time = profile_times[i];

				result += (real)time.QuadPart;
			}

			result /= (real)profile_frequency.QuadPart;
		}
		else
		{
			match_assert(THIS_FILE, 331, profile>=0 && profile<NUMBER_OF_RASTERIZER_PROFILES);

			profile_assert(current_profile == NONE, "profile not completed (query)", profile);

			if (profile_completed_mask & FLAG(profile))
			{
				LARGE_INTEGER time = profile_times[profile];

				result = (real)time.QuadPart / (real)profile_frequency.QuadPart;
			}
			else
			{
				result = -1.0f;
			}
		}
	}

	return result;
}

long rasterizer_profile_query_pushbuffer(short profile)
{
	long result = 0;

	if (rasterizer_profile_enabled())
	{
		match_assert(THIS_FILE, 356, global_d3d_device);

		if (profile == NUMBER_OF_RASTERIZER_PROFILES)
		{
			result = 0;
		}
		else
		{
			match_assert(THIS_FILE, 371, profile>=0 && profile<NUMBER_OF_RASTERIZER_PROFILES);

			profile_assert(current_profile == NONE, "profile not completed (query)", profile);

			if (profile_completed_mask & FLAG(profile))
			{
				result = (long)MIN(profile_pushbuffer_sizes[profile], 0x7fffffff);
			}
			else
			{
				result = NONE;
			}
		}
	}

	return result;
}

void rasterizer_profile_frame_end(void)
{
	if (rasterizer_profile_enabled())
	{
		__int64 pushbuffer_size;

		match_assert(THIS_FILE, 396, global_d3d_device);

		pushbuffer_size = -profile_pushbuffer_total;
		profile_pushbuffer_size = (long)MIN(pushbuffer_size, 0x7fffffff);
		D3DDevice_InsertCallback(D3DCALLBACK_WRITE, frame_callback_function, (profile_frame_index << 1) + 1);
		profile_rasterizer_stats((real)frame_times[profile_completed_frame_index].QuadPart * 1000.0f / (real)profile_frequency.QuadPart, (unsigned long)profile_pushbuffer_size);
	}
}

void rasterizer_profile_window_end(void)
{
}

void rasterizer_profile_dispose(void)
{
}
