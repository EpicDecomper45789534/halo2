#ifndef __SHADER_TRANSPARENT_GENERIC_PREPROCESSOR_H__
#define __SHADER_TRANSPARENT_GENERIC_PREPROCESSOR_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct pixel_shader;
struct shader;

boolean shader_transparent_generic_create(struct shader const *shader, struct pixel_shader *pixel_shader);

#endif
