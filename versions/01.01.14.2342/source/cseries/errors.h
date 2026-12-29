#ifndef __ERRORS_H__
#define __ERRORS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* The higher the priority, the less is shown. */
enum
{
	_error_immediate = 0,
	_error_delayed,
	_error_silent,
	_error_log,
	NUMBER_OF_ERROR_MESSAGE_PRIORITIES
};

/* ---------- prototypes */

void errors_initialize(void);
void errors_dispose(void);
void error(short priority, char const *format, ...);
void errors_output_to_debug_file(boolean output_to_debug_file);
void errors_overflow_suppression_enable(boolean overflow_suppression);
char const *error_get(void);
boolean errors_handle(void);
void errors_clear(void);
void write_to_error_file(char const *string, boolean date);

#endif
