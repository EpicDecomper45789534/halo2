#ifndef __WIDGETS_H__
#define __WIDGETS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- forward declarations */

struct render_lighting;
struct render_animation;

/* ---------- prototypes */

void widgets_initialize(void);
void widgets_initialize_for_new_map(void);
void widgets_dispose_from_old_map(void);
void widgets_dispose(void);
void widgets_new(long object_index);
void widgets_delete(long object_index);
short tag_group_to_widget_type(unsigned long group_tag);
boolean widgets_need_lighting(long widget_index);
void widgets_render(long object_index, struct render_lighting const *lighting, struct render_animation const *animation);
void widgets_update(real dt);
void widgets_update(real dt);

#endif
