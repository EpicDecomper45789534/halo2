#ifndef __DETERMINISM_DEBUG_LOG_H__
#define __DETERMINISM_DEBUG_LOG_H__
#pragma once

/* ---------- constants */

enum
{
	_determinism_log_silent = 0,
	_determinism_log_failure
};

/* ---------- prototypes */

void determinism_log_printf(long type, char const *format, ...);

#endif // __DETERMINISM_DEBUG_LOG_H__
