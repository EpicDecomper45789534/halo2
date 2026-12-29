#ifndef __GLOW_H__
#define __GLOW_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct render_lighting;
struct render_animation;

void glow_initialize(void);
void glow_initialize_for_new_map(void);
void glow_dispose_from_old_map(void);
void glow_dispose(void);
long glow_new(long definition_index);
void glow_delete(long glow_index);

void glow_submit(long object_index, long glow_index, struct render_lighting const *lighting, struct render_animation const *animation);

#endif
