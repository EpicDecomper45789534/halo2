#ifndef __LIGHT_VOLUMES_H__
#define __LIGHT_VOLUMES_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct render_lighting;
struct render_animation;

void light_volumes_initialize(void);
void light_volumes_initialize_for_new_map(void);
void light_volumes_dispose_from_old_map(void);
void light_volumes_dispose(void);
long light_volume_new(long definition_index);
void light_volume_delete(long light_volume_index);

void light_volume_submit(long object_index, long light_volume_index, struct render_lighting const *lighting, struct render_animation const *animation);

#endif
