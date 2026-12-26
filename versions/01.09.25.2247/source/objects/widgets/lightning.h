#ifndef __LIGHTNING_H__
#define __LIGHTNING_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct render_lighting;
struct render_animation;

void lightnings_initialize(void);
void lightnings_initialize_for_new_map(void);
void lightnings_dispose_from_old_map(void);
void lightnings_dispose(void);
long lightning_new(long definition_index);
void lightning_delete(long lightning_index);

void lightning_submit(long object_index, long lightning_index, struct render_lighting const *lighting, struct render_animation const *animation);

#endif
