#ifndef __ATTRACT_MODE_H__
#define __ATTRACT_MODE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

boolean attract_mode_should_start(void);
void game_end_credits_start(void);
void attract_mode_reset_timer(void);
void attract_mode_start(void);

#endif
