#ifndef __PANORAMA_ACHIEVEMENTS_H__
#define __PANORAMA_ACHIEVEMENTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

/* The achievements that Live knows of the user. The names of the class and its functions are ours. */
class c_panorama_achievements
{
public:
	void cancel(void);
	void start_enumeration(void);
};

/* ---------- prototypes */

c_panorama_achievements *user_interface_controller_get_achievements(void);

#endif // __PANORAMA_ACHIEVEMENTS_H__
