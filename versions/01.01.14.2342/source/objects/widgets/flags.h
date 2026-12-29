#ifndef __FLAGS_H__
#define __FLAGS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct render_lighting;
struct render_animation;

void flags_initialize(void);
void flags_initialize_for_new_map(void);
void flags_dispose_from_old_map(void);
void flags_dispose(void);
long flag_new(long definition_index);
void flag_delete(long flag_index);
void flags_update(real dt);
void flag_render(long object_index, long flag_index, struct render_lighting const *lighting, struct render_animation const *animation);

#endif
