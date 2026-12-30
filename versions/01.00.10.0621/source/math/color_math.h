#ifndef __COLOR_MATH_H__
#define __COLOR_MATH_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

typedef unsigned long pixel32;

typedef union real_rgb_color
{
	real n[3];
	struct
	{
		real red;
		real green;
		real blue;
	};
} real_rgb_color;

typedef union real_argb_color
{
	real n[4];
	struct
	{
		real alpha;
		union
		{
			real_rgb_color rgb;
			struct
			{
				real red;
				real green;
				real blue;
			};
		};
	};
} real_argb_color;

typedef union real_hsv_color
{
	real n[3];
	struct
	{
		real hue;
		real saturation;
		real value;
	};
} real_hsv_color;

typedef union rgb_color
{
	unsigned short n[3];
	struct
	{
		unsigned short red;
		unsigned short green;
		unsigned short blue;
	};
} rgb_color;

typedef union argb_color
{
	unsigned short n[4];
	struct
	{
		unsigned short alpha;
		union
		{
			rgb_color rgb;
			struct
			{
				unsigned short red;
				unsigned short green;
				unsigned short blue;
			};
		};
	};
} argb_color;

/* ---------- globals */

extern real_argb_color const *global_real_argb_white;
extern real_argb_color const *global_real_argb_grey;
extern real_argb_color const *global_real_argb_black;
extern real_argb_color const *global_real_argb_red;
extern real_argb_color const *global_real_argb_green;
extern real_argb_color const *global_real_argb_blue;
extern real_argb_color const *global_real_argb_cyan;
extern real_argb_color const *global_real_argb_yellow;
extern real_argb_color const *global_real_argb_magenta;
extern real_argb_color const *global_real_argb_pink;
extern real_argb_color const *global_real_argb_lightblue;
extern real_argb_color const *global_real_argb_orange;
extern real_argb_color const *global_real_argb_purple;
extern real_argb_color const *global_real_argb_aqua;
extern real_argb_color const *global_real_argb_darkgreen;
extern real_argb_color const *global_real_argb_salmon;
extern real_argb_color const *global_real_argb_violet;
extern real_rgb_color const *global_real_rgb_white;
extern real_rgb_color const *global_real_rgb_grey;
extern real_rgb_color const *global_real_rgb_black;
extern real_rgb_color const *global_real_rgb_red;
extern real_rgb_color const *global_real_rgb_green;
extern real_rgb_color const *global_real_rgb_blue;
extern real_rgb_color const *global_real_rgb_cyan;
extern real_rgb_color const *global_real_rgb_yellow;
extern real_rgb_color const *global_real_rgb_magenta;
extern real_rgb_color const *global_real_rgb_pink;
extern real_rgb_color const *global_real_rgb_lightblue;
extern real_rgb_color const *global_real_rgb_orange;
extern real_rgb_color const *global_real_rgb_purple;
extern real_rgb_color const *global_real_rgb_aqua;
extern real_rgb_color const *global_real_rgb_darkgreen;
extern real_rgb_color const *global_real_rgb_salmon;
extern real_rgb_color const *global_real_rgb_violet;

#endif
