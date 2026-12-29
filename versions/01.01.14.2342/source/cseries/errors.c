/*
ERRORS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "cseries/stack_walk_windows.h"
#include "interface/terminal.h"

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

#define THIS_FILE "c:\\halo\\SOURCE\\cseries\\errors.c"

/* ---------- constants */

#define ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE 0x800
#define MAXIMUM_ERROR_MESSAGE_LENGTH 0x400
#define MAXIMUM_ERRORS_PER_PERIOD 10
#define ERROR_OVERFLOW_PERIOD 900

/* ---------- types */

struct error_globals_type
{
	boolean errors_delayed;
	boolean output_to_debug_file;
	boolean unknown_2;
	boolean in_error;
	boolean overflow_suppression;
	short message_length;
	char message[ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE];
};

/* ---------- globals */

static struct error_globals_type error_globals;

boolean find_all_fucked_up_shit = FALSE;
long fucked_up_shit_count = 0;

static long last_time;
static long count;

/* ---------- prototypes */

static void reset_error_state(void);

/* ---------- code */

void errors_initialize(void)
{
	error_globals.output_to_debug_file = TRUE;
	error_globals.overflow_suppression = TRUE;
	reset_error_state();
	stack_walk_initialize();

	return;
}

void errors_dispose(void)
{
	stack_walk_dispose();

	return;
}

void errors_output_to_debug_file(
	boolean output_to_debug_file)
{
	error_globals.output_to_debug_file = output_to_debug_file;

	return;
}

void errors_overflow_suppression_enable(
	boolean overflow_suppression)
{
	error_globals.overflow_suppression = overflow_suppression;

	return;
}

char const *error_get(void)
{
	return error_globals.message;
}

void error(
	short priority,
	char const *format,
	...)
{
	match_assert(THIS_FILE, 97, priority>=0 && priority<NUMBER_OF_ERROR_MESSAGE_PRIORITIES);

	if (error_globals.overflow_suppression && priority == _error_silent)
	{
		long time_now = system_milliseconds();

		if (time_now > last_time + ERROR_OVERFLOW_PERIOD)
		{
			memset(&count, 0, sizeof(count));
			last_time = time_now;
		}

		if (count == MAXIMUM_ERRORS_PER_PERIOD)
		{
			terminal_printf(global_real_argb_white, "too many errors, only printing to debug.txt");
		}

		if (++count >= MAXIMUM_ERRORS_PER_PERIOD)
		{
			priority = _error_log;
		}
	}

	if (!error_globals.in_error)
	{
		error_globals.in_error = TRUE;

		if (priority == _error_delayed)
		{
			error_globals.errors_delayed = TRUE;
		}

		if (format)
		{
			va_list arguments;
			char message[MAXIMUM_ERROR_MESSAGE_LENGTH];
			long new_size;

			va_start(arguments, format);
			vsprintf(message, format, arguments);
			csstrcat(message, "\r\n");

			if (priority != _error_log)
			{
				terminal_printf(global_real_argb_white, "%s", message);
			}

			write_to_error_file(message, TRUE);

			new_size = csstrlen(message);
			if (error_globals.message_length + new_size >= ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE)
			{
				char const *prefix = "[...too many errors to print...]\r\n";
				long prefix_size = csstrlen(prefix);
				char *newline = strchr(&error_globals.message[PIN(prefix_size + new_size + MAXIMUM_ERROR_MESSAGE_LENGTH, 0, error_globals.message_length - 1)], '\n');
				long copy_start = newline == NULL ? error_globals.message_length : newline - error_globals.message + 1;
				long copy_size = error_globals.message_length - copy_start;

				match_assert(THIS_FILE, 191, prefix_size + copy_size + new_size < ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE);

				csstrncpy(error_globals.message, prefix, prefix_size);
				if (copy_size > 0)
				{
					csmemmove(error_globals.message + prefix_size, newline, copy_size);
				}
				error_globals.message[prefix_size + copy_size] = 0;
				error_globals.message_length = (short)(prefix_size + copy_size);
			}

			if (error_globals.message_length + new_size < ERROR_MESSAGE_BUFFER_MAXIMUM_SIZE)
			{
				csstrcpy(error_globals.message + error_globals.message_length, message);
				error_globals.message_length += (short)new_size;
			}
		}

		if (priority == _error_immediate)
		{
			system_exit(-4998);
		}

		error_globals.in_error = FALSE;
	}

	return;
}

boolean errors_handle(void)
{
	boolean result;

	result = error_globals.errors_delayed;
	reset_error_state();

	return result;
}

void errors_clear(void)
{
	reset_error_state();

	return;
}

void write_to_error_file(
	char const *string,
	boolean date)
{
	static boolean first_time = TRUE;

	if (first_time)
	{
		char buffer[MAXIMUM_ERROR_MESSAGE_LENGTH];

		first_time = FALSE;
		write_to_error_file("\r\n\r\n", FALSE);
#ifdef DEBUG
		write_to_error_file("halobeta xbox 01.01.14.2342(CACHE) ----------------------------------------------\r\n", TRUE);
#else
		write_to_error_file("halo xbox 01.01.14.2342(CACHE) ----------------------------------------------\r\n", TRUE);
#endif
		sprintf(buffer, "reference function: %s\r\n", "_write_to_error_file");
		write_to_error_file(buffer, TRUE);
		sprintf(buffer, "reference address: %x\r\n", write_to_error_file);
		write_to_error_file(buffer, TRUE);
	}

	if (error_globals.output_to_debug_file)
	{
		FILE *file;

		file = fopen("d:\\debug.txt", "a+b");
		if (file)
		{
			if (date)
			{
				time_t current_time;
				struct tm *local;

				time(&current_time);
				local = localtime(&current_time);
				if (local)
				{
					fprintf(file, "%02d.%02d.%02d %02d:%02d:%02d  ",
						local->tm_mon + 1, local->tm_mday, local->tm_year % 100,
						local->tm_hour, local->tm_min, local->tm_sec);
				}
				else
				{
					fprintf(file, "<TIME UNAVAILABLE>  ");
				}
			}

			fprintf(file, "%s", string);
			fclose(file);
		}
	}

	return;
}

static void reset_error_state(void)
{
	error_globals.errors_delayed = FALSE;
	error_globals.message_length = 0;

	return;
}
