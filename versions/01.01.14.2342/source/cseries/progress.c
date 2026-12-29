/*
PROGRESS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"

#define THIS_FILE "c:\\halo\\SOURCE\\cseries\\progress.c"

/* ---------- constants */

#define PROGRESS_UPDATE_MILLISECONDS 125

/* ---------- code */

void progress_new(
	struct progress_data *data,
	struct progress_callbacks const *callbacks,
	char const *description,
	long total)
{
	csmemset(data, 0, sizeof(*data));

	if (callbacks && callbacks->update_proc)
	{
		data->callbacks.update_proc = callbacks->update_proc;
		data->callbacks.user_data = callbacks->user_data;
		if (description)
		{
			csstrncpy(data->description, description, PROGRESS_STRING_LENGTH);
		}
		data->total = total;
	}

	return;
}

void progress_update(
	struct progress_data *data,
	char const *message,
	long completed,
	boolean force)
{
	match_assert(THIS_FILE, 35, data);

	if (data->callbacks.update_proc && data->total)
	{
		unsigned long milliseconds = system_milliseconds();

		if (milliseconds - data->last_milliseconds > PROGRESS_UPDATE_MILLISECONDS || force)
		{
			data->callbacks.update_proc(data->callbacks.user_data, data->description, message, completed * 100 / data->total);
			data->last_milliseconds = milliseconds;
		}
	}

	return;
}
