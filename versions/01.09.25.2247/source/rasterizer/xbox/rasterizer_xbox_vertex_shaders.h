#ifndef __RASTERIZER_XBOX_VERTEX_SHADERS_H__
#define __RASTERIZER_XBOX_VERTEX_SHADERS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	NUMBER_OF_VERTEX_SHADERS = 67
};

/* ---------- types */

struct vertex_shader
{
	unsigned long const *declaration;
	unsigned long const *code;
	long handle;
	long code_size;
};

/* ---------- prototypes */

boolean rasterizer_vertex_shaders_initialize(void);
void rasterizer_vertex_shaders_dispose(void);
void rasterizer_set_vertex_shader_permutation(short vertex_shader_index, short vertex_type, short permutation_index);

/* ---------- globals */

extern struct vertex_shader vertex_shader_table[NUMBER_OF_VERTEX_SHADERS];

#endif
