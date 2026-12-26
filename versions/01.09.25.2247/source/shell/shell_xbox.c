/*
SHELL_XBOX.C
*/

/* ---------- headers */

#include <xtl.h>
#ifdef DEBUG
#include <xbdm.h>
#endif

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cache/physical_memory_map.h"
#include "main/main.h"
#include "rasterizer/rasterizer.h"
#include "shell/shell.h"

/* ---------- globals */

static char shell_command_line[8];

/* ---------- private prototypes */

static void fuck_code_in_the_eye(void);

/* ---------- public code */

boolean shell_platform_initialize(void)
{
	DWORD launch_data_type;
	LAUNCH_DATA launch_data;

	if (XGetLaunchInfo(&launch_data_type, &launch_data) == ERROR_SUCCESS &&
		launch_data_type == LDT_TITLE &&
		csstrcmp((char const *)launch_data.Data, "XDEMOS") == 0)
	{
		csstrncat(shell_command_line, "xdemo ", NUMBEROF(shell_command_line) - 1);
		shell_command_line[NUMBEROF(shell_command_line) - 1] = 0;
	}

	return TRUE;
}

void shell_platform_verify(void)
{
	physical_memory_verify();
}

void shell_platform_dispose(void)
{
}

void shell_screen_pause(boolean paused)
{
}

char *shell_get_command_line(void)
{
	return shell_command_line;
}

void shell_idle(void)
{
}

/* ---------- private code */

static void fuck_code_in_the_eye(void)
{
#ifdef DEBUG
	PDM_WALK_MODSECT section_walk = NULL;
	PDM_WALK_MODULES module_walk = NULL;
	DMN_MODLOAD module;
	DMN_SECTIONLOAD section;
	DWORD old_protection;

	while (DmWalkLoadedModules(&module_walk, &module) != XBDM_ENDOFLIST)
	{
		section_walk = NULL;

		while (DmWalkModuleSections(&section_walk, module.Name, &section) != XBDM_ENDOFLIST)
		{
			if ((char *)section.BaseAddress < (char *)fuck_code_in_the_eye &&
				(char *)section.BaseAddress + section.Size > (char *)fuck_code_in_the_eye)
			{
				VirtualProtect(section.BaseAddress, section.Size, PAGE_READONLY, &old_protection);
				break;
			}
		}

		DmCloseModuleSections(section_walk);
	}
#endif
}

int __cdecl main(void)
{
	fuck_code_in_the_eye();
	rasterizer_preinitialize__fill_you_up_with_the_devils_cock();
	physical_memory_allocate();

#ifdef DEBUG
	__try
#endif
	{
		if (shell_initialize())
		{
			main_loop();
			shell_dispose();
		}
	}
#ifdef DEBUG
	__except (generic_exception_filter(GetExceptionCode(), GetExceptionInformation()))
	{
		halt_and_catch_fire();
	}
#endif

	return 0;
}
