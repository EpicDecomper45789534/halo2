#ifndef __CONSOLE_H__
#define __CONSOLE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void console_initialize(void);
void console_initialize_for_new_map(void);
void console_dispose(void);
void console_startup(void);
void console_open(void);
void console_close(void);
boolean console_is_active(void);
boolean console_update(void);
void console_printf(boolean clear, char const *format, ...);
void console_warning(char const *format, ...);

/* ---------- globals */

extern boolean console_dump_to_file;

#endif
