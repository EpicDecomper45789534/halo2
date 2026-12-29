#ifndef __BORED_CAMERA_H__
#define __BORED_CAMERA_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct bored_camera
{
	long last_time;
	long command_time;
	long command_count;
};

/* ---------- prototypes */

void bored_camera_new(struct bored_camera *camera);
boolean is_bored(void);
boolean is_still_bored(void);
void bored_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);

#endif
