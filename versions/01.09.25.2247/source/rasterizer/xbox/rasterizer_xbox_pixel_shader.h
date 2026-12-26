#ifndef __RASTERIZER_XBOX_PIXEL_SHADER_H__
#define __RASTERIZER_XBOX_PIXEL_SHADER_H__

/* ---------- headers */

#include "cseries/cseries.h"

#include <xtl.h>

/* ---------- types */

struct pixel_shader
{
	D3DPIXELSHADERDEF definition;
};

/* ---------- globals */

extern struct pixel_shader pixel_shader;

#endif
