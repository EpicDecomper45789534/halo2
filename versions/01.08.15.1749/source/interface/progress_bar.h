#ifndef __PROGRESS_BAR_H__
#define __PROGRESS_BAR_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void progress_bar_display(real progress);
void progress_bar_eachframe(void);
void progress_bar_initialize(void);
void progress_bar_dispose(void);
void progress_bar_begin(boolean preserve_screen);
void progress_bar_end(void);
boolean progress_bar_is_active(void);
void progress_bar_enable(boolean enabled);

#endif
