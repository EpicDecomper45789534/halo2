#ifndef __RENDER_SCREEN_FLASH_H__
#define __RENDER_SCREEN_FLASH_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- types */

struct render_screen_flash
{
	short type;
	real intensity;
	real_argb_color color;
};

#endif
