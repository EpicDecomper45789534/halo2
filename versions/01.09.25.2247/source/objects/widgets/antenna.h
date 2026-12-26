#ifndef __ANTENNA_H__
#define __ANTENNA_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct render_lighting;
struct render_animation;

void antennas_initialize(void);
void antennas_initialize_for_new_map(void);
void antennas_dispose_from_old_map(void);
void antennas_dispose(void);
long antenna_new(long definition_index);
void antenna_delete(long antenna_index);
void antennas_update(real dt);
void antenna_render(long object_index, long antenna_index, struct render_lighting const *lighting, struct render_animation const *animation);

#endif
