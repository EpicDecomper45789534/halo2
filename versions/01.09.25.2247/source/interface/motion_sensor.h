#ifndef __MOTION_SENSOR_H__
#define __MOTION_SENSOR_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"

/* ---------- prototypes */

void motion_sensor_initialize(void);
void motion_sensor_dispose(void);
void motion_sensor_initialize_for_new_map(void);
void motion_sensor_dispose_from_old_map(void);
void motion_sensor_draw_screen(short local_player_index, boolean in_multiplayer, point2d const *pt);
void motion_sensor_tick(void);

#endif
