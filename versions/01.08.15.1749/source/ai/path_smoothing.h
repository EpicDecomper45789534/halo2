#ifndef __PATH_SMOOTHING_H__
#define __PATH_SMOOTHING_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */


struct path_state;
struct path_step;

/* ---------- prototypes */

void path_smooth(struct path_state *state, short raw_step_count, struct path_step const *raw_steps, short *smoothed_step_count, struct path_step *smoothed_steps, boolean *steps_finish_path);

#endif // __PATH_SMOOTHING_H__
