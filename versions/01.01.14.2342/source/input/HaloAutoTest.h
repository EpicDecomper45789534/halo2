#ifndef __HALOAUTOTEST_H__
#define __HALOAUTOTEST_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct gamepad_state;

#ifdef DEBUG
void HATInit(void);
void HATCleanup(void);
void HATReadMain(void);
void HATRun(struct gamepad_state *gamepad);
void HATRawRead(struct gamepad_state *gamepad);
void HATRawLoopRead(struct gamepad_state *gamepad);
void HATRawWrite(struct gamepad_state const *gamepad);
#else
#define HATInit() ((void)0)
#define HATCleanup() ((void)0)
#define HATRun(gamepad) ((void)0)
#endif

#endif
