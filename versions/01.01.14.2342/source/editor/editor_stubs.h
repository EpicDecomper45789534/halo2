#ifndef __EDITOR_STUBS_H__
#define __EDITOR_STUBS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

boolean game_in_editor(void);
void editor_render(void);
boolean editor_preprocess_rendered_object(long object_index, struct render_lighting *lighting);
void editor_initialize(void);
void editor_dispose(void);
void editor_initialize_for_new_map(void);
void editor_dispose_from_old_map(void);
void editor_update(void);

#endif
