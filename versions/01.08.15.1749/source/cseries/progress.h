#ifndef __PROGRESS_H__
#define __PROGRESS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define PROGRESS_STRING_LENGTH 255

/* ---------- types */

typedef void (*progress_update_proc)(void *user_data, char const *description, char const *message, long percent);

struct progress_callbacks
{
	progress_update_proc update_proc;
	void *user_data;
};

struct progress_data
{
	struct progress_callbacks callbacks;
	char description[PROGRESS_STRING_LENGTH + 1];
	long total;
	unsigned long last_milliseconds;
};

/* ---------- prototypes */

void progress_new(struct progress_data *data, struct progress_callbacks const *callbacks, char const *description, long total);
void progress_update(struct progress_data *data, char const *message, long completed, boolean force);
void progress_bar_initialize(void);
void progress_bar_dispose(void);
void progress_bar_begin(boolean show);
void progress_bar_end(void);

#endif
