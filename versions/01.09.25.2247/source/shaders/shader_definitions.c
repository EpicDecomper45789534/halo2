/* ---------- headers */

#include "cseries/cseries.h"
#include "shaders/shader_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\shaders\\shader_definitions.c"

/* ---------- public code */

#ifdef DEBUG
struct shader *shader_get_and_verify_type(struct shader const *shader, short shader_type)
{
	match_assert(THIS_FILE, 2140, shader);
	match_assert(THIS_FILE, 2141, shader->base.type==shader_type);

	return (struct shader *)shader;
}
#endif
