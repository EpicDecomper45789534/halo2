#ifndef __TELNET_CONSOLE_H__
#define __TELNET_CONSOLE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void telnet_console_initialize(void);
void telnet_console_dispose(void);
void telnet_console_print(char const *string);
void telnet_console_process(void);

#endif
