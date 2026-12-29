#ifndef __PATH_OBSTACLE_AVOIDANCE_H__
#define __PATH_OBSTACLE_AVOIDANCE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"

/* ---------- forward declarations */

struct path_state;
struct path_step;

/* ---------- prototypes */

struct step *path_get_step(struct obstacle_path *path, short step_index);
short path_get_step_index(struct obstacle_path *path, short heap_index);
short heap_parent_index(short heap_index);
short heap_left_index(short heap_index);
short heap_right_index(short heap_index);
real heap_cost(struct obstacle_path *path, short heap_index);
void render_debug_path(struct obstacle_path const *path);
boolean path_avoid_obstacles(struct path_state *state, short input_step_count, struct path_step const *input_steps, short *avoided_step_count, struct path_step *avoided_steps, boolean *steps_finish_path);
void render_debug_obstacle_path(void);

#endif // __PATH_OBSTACLE_AVOIDANCE_H__
