#include "cseries/cseries.h"
#include "cseries/async.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shell\\shell.cpp"
#define BUILD_TARGET "halo2_pc_cache_"
#define BUILD_STRING "untracked version"
#define BUILD_NUMBER NONE
#define BUILD_CONFIGURATION "debug"
#define BUILD_PLATFORM "pc"
#define BUILD_DATE "Jul 12 2023"
#define BUILD_TIME "20:06:28"

enum e_shell_tool_type
{
	_shell_tool_invalid = 0,
	_shell_tool_interactive,
	_shell_tool_command_line,
	k_shell_tool_count
};

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

enum e_shell_command_line_flag
{
	_shell_command_line_flag_windowed = 0,
	_shell_command_line_flag_no_sound = 2,
	_shell_command_line_flag_no_vsync = 5,
	_shell_command_line_flag_monitor = 22,
	_shell_command_line_flag_seconds_before_sign_change = 26,
	_shell_command_line_flag_debug_shaders = 28,
	_shell_command_line_flag_screen_width = 29,
	_shell_command_line_flag_screen_height = 30,
	k_number_of_shell_command_line_flags
};

enum
{
	k_maximum_command_line_length = 32768,
	k_maximum_command_line_arguments = 1024,
	k_maximum_monitor_index = 9
};

// The parser state names are inferred.
enum e_command_line_state
{
	_command_line_state_white_space = 0,
	_command_line_state_argument,
	_command_line_state_quote_opened,
	_command_line_state_quote_closed,
	_command_line_state_quoted_argument,
	_command_line_state_finished
};

struct s_compatible_build
{
	long build_number;
	char const *build_string;
};

struct s_game_state_host;
extern s_game_state_host *g_game_state_host;

void cseries_initialize(void);
void cseries_dispose(void);
void errors_initialize(void);
void errors_dispose(void);
void real_math_initialize(void);
void real_math_dispose(void);
void main_time_reset(void);
void global_preferences_initialize(void);
void global_preferences_dispose(void);
void font_initialize(void);
void font_dispose(void);
void game_state_initialize(void);
void game_state_dispose(void);
void network_configuration_initialize(void);
bool input_initialize(void);
void input_dispose(void);
void sound_disable(void);
void sound_initialize(void);
void sound_dispose(void);
bool rasterizer_initialize(void);
void rasterizer_dispose(void);
bool tag_files_open(void);
void tag_files_close(void);
bool shell_platform_initialize(void);
void shell_platform_verify(void);
void shell_platform_dispose(void);
void shell_screen_pause(bool paused);

// Both of these hooks are empty in this build. Names inferred from call order.
void shell_initialize_before_cseries(void);
void shell_dispose_before_cseries(void);

static s_compatible_build const k_compatible_builds[] =
{
	{ 11012, "11012.07.03.16.1501.main" },
	{ BUILD_NUMBER, BUILD_STRING }
};

static bool shell_application_paused = false;
static long shell_command_line_flags[k_number_of_shell_command_line_flags];

static byte shell_unknown_data[32];

extern bool g_shell_game_start_requested;
extern bool g_shell_console_input_suppressed;

void shell_dispose(void)
{
	game_state_dispose();
	sound_dispose();
	input_dispose();
	rasterizer_dispose();
	real_math_dispose();
	tag_files_close();
	errors_dispose();
	font_dispose();
	global_preferences_dispose();
	async_dispose();
	shell_platform_dispose();
	runtime_state_shell_dispose();
	shell_dispose_before_cseries();
	cseries_dispose();
}

bool shell_application_is_paused(void)
{
	return shell_application_paused;
}

void shell_application_pause(bool paused)
{
	if (shell_application_paused != paused)
	{
		shell_application_paused = paused;
		shell_screen_pause(paused);

		if (!paused)
		{
			main_time_reset();
		}
	}
}

e_shell_application_type shell_application_type(void)
{
	return _shell_application_game;
}

e_shell_tool_type shell_tool_type(void)
{
	return _shell_tool_invalid;
}

char const *shell_get_version(void)
{
	return BUILD_TARGET "  " BUILD_CONFIGURATION " " BUILD_PLATFORM " " BUILD_STRING "  " BUILD_DATE " " BUILD_TIME;
}

char const *shell_get_target(void)
{
	return BUILD_TARGET;
}

bool shell_build_number_is_compatible(long build_number)
{
	bool compatible = false;

	for (long build_index = 0; build_index < NUMBEROF(k_compatible_builds); build_index++)
	{
		if (build_number == k_compatible_builds[build_index].build_number)
		{
			compatible = true;
			break;
		}
	}

	return compatible;
}

bool shell_build_string_is_compatible(char const *build_string)
{
	bool compatible = false;

	for (long build_index = 0; build_index < NUMBEROF(k_compatible_builds); build_index++)
	{
		if (strcmp_debug(build_string, k_compatible_builds[build_index].build_string) == 0)
		{
			compatible = true;
			break;
		}
	}

	return compatible;
}

bool is_dedicated_server(void)
{
	return false;
}

bool shell_command_line_flag_is_set(e_shell_command_line_flag flag)
{
	match_assert(THIS_FILE, 915, flag >=0 && flag < k_number_of_shell_command_line_flags);

	return shell_command_line_flags[flag] != 0;
}

long shell_command_line_flag_get(e_shell_command_line_flag flag)
{
	match_assert(THIS_FILE, 921, flag >=0 && flag < k_number_of_shell_command_line_flags);

	return shell_command_line_flags[flag];
}

// Its purpose is unknown. The name and size follow Vista.
void *shell_get_unknown_data(void)
{
	return shell_unknown_data;
}

// The names of these host, console and game start queries are inferred from callers.
bool shell_console_input_suppressed(void)
{
	return g_shell_console_input_suppressed;
}

bool shell_game_start_requested(void)
{
	return g_shell_game_start_requested;
}

void shell_clear_game_start_request(void)
{
	g_shell_game_start_requested = false;
}

void *shell_get_game_engine(void)
{
	return g_game_state_host;
}

bool shell_has_external_host(void)
{
	return g_game_state_host != NULL;
}

bool debug_assert_if_has_external_host(void)
{
	if (shell_has_external_host())
	{
		match_vassert(THIS_FILE, 948, false, "debug_assert_if_has_external_host");
		return true;
	}
	return false;
}

static void parse_command_line(wchar_t *command_line, wchar_t **arguments, long maximum_argument_count, long *argument_count)
{
	wchar_t *source = command_line;
	wchar_t *destination = NULL;
	long count = 0;
	long state = _command_line_state_white_space;

	while (state != _command_line_state_finished)
	{
		switch (state)
		{
		case _command_line_state_white_space:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				source++;
				break;
			case '"':
				source++;
				state = _command_line_state_quote_opened;
				break;
			default:
				state = _command_line_state_argument;
				break;
			}

			if (state == _command_line_state_quote_opened || state == _command_line_state_argument)
			{
				count++;

				if (count < maximum_argument_count)
				{
					arguments[count - 1] = source;
				}
				else
				{
					state = _command_line_state_finished;
				}
			}
			break;
		case _command_line_state_argument:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				*source = '\0';
				source++;
				state = _command_line_state_white_space;
				break;
			default:
				source++;
				break;
			}
			break;
		case _command_line_state_quote_opened:
			switch (*source)
			{
			case '\0':
				state = _command_line_state_finished;
				break;
			case '"':
				destination = source;
				source++;
				state = _command_line_state_quote_closed;
				break;
			default:
				source++;
				break;
			}
			break;
		case _command_line_state_quote_closed:
			switch (*source)
			{
			case '\0':
				*destination = '\0';
				state = _command_line_state_finished;
				break;
			case ' ':
			case '\t':
				source++;
				*destination = '\0';
				state = _command_line_state_white_space;
				break;
			case '"':
				source++;
				destination++;
				state = _command_line_state_quoted_argument;
				break;
			default:
				destination++;
				state = _command_line_state_quoted_argument;
				break;
			}
			break;
		case _command_line_state_quoted_argument:
			switch (*source)
			{
			case '\0':
				*destination = '\0';
				state = _command_line_state_finished;
				break;
			case '"':
				source++;
				state = _command_line_state_quote_closed;
				break;
			default:
				*destination = *source;
				destination++;
				source++;
				break;
			}
			break;
		}
	}

	*argument_count = count;
}

extern "C"
{
	__declspec(dllimport) wchar_t *GetCommandLineW(void);
	__declspec(dllimport) int wcsncpy_s(wchar_t *, size_t, wchar_t const *, size_t);
	__declspec(dllimport) int _wcsicmp(wchar_t const *, wchar_t const *);
	__declspec(dllimport) int _wcsnicmp(wchar_t const *, wchar_t const *, size_t);
	__declspec(dllimport) int _wtoi(wchar_t const *);
}

// The caller at 0x1800c7ab0 reserves 0x50 bytes for the host display settings.
// Only width and height are read here.
struct s_shell_resolution
{
	long width;
	long height;
	byte unknown08[0x48];
};

struct s_shell_display;
struct s_shell_display_vtable
{
	void *unknown[12];
	void (*get_resolution)(s_shell_display *, s_shell_resolution *);
};

struct s_shell_display
{
	s_shell_display_vtable *vtable;
};

extern s_shell_display *g_shell_display;
extern bool g_shell_use_host_resolution;
void rasterizer_dispose_for_resolution_change(void);
void rasterizer_set_display_resolution(long width, long height);
bool rasterizer_initialize_for_resolution_change(void);
// The routine visits each of 12 fonts with the string L"0123456789".
void font_preload_digits(void);

void shell_apply_display_resolution(void)
{
	s_shell_resolution resolution;
	g_shell_display->vtable->get_resolution(g_shell_display, &resolution);
	rasterizer_set_display_resolution(resolution.width, resolution.height);
}

void shell_refresh_display_resolution(void)
{
	if (g_shell_use_host_resolution && g_shell_display)
	{
		rasterizer_dispose_for_resolution_change();
		shell_apply_display_resolution();
		rasterizer_initialize_for_resolution_change();
	}
}

bool shell_initialize(void)
{
	bool success = false;
	shell_initialize_before_cseries();
	cseries_initialize();
	runtime_state_shell_initialize();
	system_debug_memory_internal("after cseries_initialize()", THIS_FILE, 268);

	for (long flag_index = 0; flag_index < k_number_of_shell_command_line_flags; flag_index++)
	{
		shell_command_line_flags[flag_index] = 0;
	}


	if (!shell_has_external_host())
	{
		shell_command_line_flags[_shell_command_line_flag_windowed] = 1;
	}

	wchar_t *system_command_line = GetCommandLineW();

	if (system_command_line)
	{
		wchar_t command_line[k_maximum_command_line_length];

		wcsncpy_s(command_line, NUMBEROF(command_line), system_command_line, (size_t)-1);

		wchar_t *args[k_maximum_command_line_arguments] = { NULL };
		long argc;

		parse_command_line(command_line, args, NUMBEROF(args), &argc);

		for (long argument_index = 0; argument_index < argc; argument_index++)
		{
			if (_wcsicmp(args[argument_index], L"-windowed") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_windowed] = 1;
			}
			else if (_wcsicmp(args[argument_index], L"-novsync") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_no_vsync] = 1;
			}
			else if (_wcsnicmp(args[argument_index], L"-monitor:", 9) == 0)
			{
				long monitor_index = _wtoi(args[argument_index] + 9);

				monitor_index = monitor_index < 0 ? 0 : MIN(monitor_index, k_maximum_monitor_index);
				shell_command_line_flags[_shell_command_line_flag_monitor] = monitor_index;
			}
			else if (_wcsnicmp(args[argument_index], L"-sy:", 4) == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_screen_height] = _wtoi(args[argument_index] + 4);
			}
			else if (_wcsnicmp(args[argument_index], L"-sx:", 4) == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_screen_width] = _wtoi(args[argument_index] + 4);
			}
			else if (_wcsicmp(args[argument_index], L"-nosound") == 0)
			{
				sound_disable();
				shell_command_line_flags[_shell_command_line_flag_no_sound] = 1;
			}
			else if (_wcsicmp(args[argument_index], L"-debugshaders") == 0)
			{
				shell_command_line_flags[_shell_command_line_flag_debug_shaders] = 1;
			}
		}
	}

	if (shell_platform_initialize())
	{
		system_debug_memory_internal("after shell_platform_initialize()", THIS_FILE, 470);
		errors_initialize();
		system_debug_memory_internal("after errors_initialize()", THIS_FILE, 474);
		if (shell_command_line_flag_is_set(_shell_command_line_flag_seconds_before_sign_change))
		{
			system_milliseconds_start_before_sign_change(shell_command_line_flag_get(_shell_command_line_flag_seconds_before_sign_change) * 1000);
		}

		real_math_initialize();
		system_debug_memory_internal("after real_math_initialize()", THIS_FILE, 484);
		async_initialize();
		system_debug_memory_internal("after async_initialize()", THIS_FILE, 486);
		global_preferences_initialize();
		system_debug_memory_internal("after global_preferences_initialize()", THIS_FILE, 488);
		font_initialize();
		system_debug_memory_internal("after font_initialize()", THIS_FILE, 491);
		system_debug_memory_internal("after tag_files_open()", THIS_FILE, 498);
		system_debug_memory_internal("after animation_cache_new()", THIS_FILE, 505);
		game_state_initialize();
		system_debug_memory_internal("after game_state_initialize()", THIS_FILE, 507);
		network_configuration_initialize();
		system_debug_memory_internal("after network_configuration_initialize()", THIS_FILE, 514);

		bool rasterizer_ready = rasterizer_initialize();
		if (rasterizer_ready)
		{
			shell_refresh_display_resolution();
		}
		font_preload_digits();

		if (rasterizer_ready && tag_files_open())
		{
			system_debug_memory_internal("after rasterizer_initialize()", THIS_FILE, 534);
			input_initialize();
			system_debug_memory_internal("after input_initialize()", THIS_FILE, 537);
			sound_initialize();
			system_debug_memory_internal("after sound_initialize()", THIS_FILE, 539);
			shell_platform_verify();
			success = true;
		}
	}
	return success;
}
