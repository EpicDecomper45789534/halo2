#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_windows.h"
#include "cseries/system_headers.h"
#include "interface/attract_mode.h"
#include "interface/user_interface.h"
#include "interface/user_interface_main_menu_music.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "main/loading.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\user_interface_main_menu_music.cpp"

enum
{
	k_music_fade_delay_milliseconds = 6000,
};

/* ---------- public code */

c_user_interface_main_menu_music::c_user_interface_main_menu_music()
{
	reset();
}

void c_user_interface_main_menu_music::stop()
{
	if (m_looping_sound_index != NONE)
	{
		unattached_looping_sound_stop(m_looping_sound_index);
		m_looping_sound_index = NONE;
#ifdef DEBUG
		console_printf("stopping music...");
#endif
		m_msecs_when_stopped = system_milliseconds();
	}
}

void c_user_interface_main_menu_music::reset()
{
	m_music_state = _music_state_stopped;
	m_next_music_state = _music_state_stopped;
	m_last_music_state_set_time = 0;
	m_game_shell_music_state = _music_state_stopped;
	m_looping_sound_index = NONE;
}
