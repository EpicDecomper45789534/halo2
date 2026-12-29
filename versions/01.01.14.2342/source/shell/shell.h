#ifndef __SHELL_H__
#define __SHELL_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

boolean shell_initialize(void);
void shell_dispose(void);
boolean shell_application_is_paused(void);
void shell_application_pause(boolean paused);
boolean shell_running_import_tool(void);

boolean shell_platform_initialize(void);
void shell_platform_verify(void);
void shell_platform_dispose(void);
void shell_screen_pause(boolean paused);
char *shell_get_command_line(void);
void shell_idle(void);

#endif
