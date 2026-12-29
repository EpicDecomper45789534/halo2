#ifndef __RENDER_OBJECTS_H__
#define __RENDER_OBJECTS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void render_objects_initialize(void);
void render_objects_initialize_for_new_map(void);
void render_objects_dispose_from_old_map(void);
void render_objects_dispose(void);
void render_objects(void);
void render_object_shadows(void);

#endif
