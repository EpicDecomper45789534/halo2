#ifndef __EDIT_TEXT_H__
#define __EDIT_TEXT_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct edit_text
{
	char *buffer;
	short maximum_length;
	short insertion_point_index;
	short selection_start_index;
};

struct key_stroke;

/* ---------- prototypes */

void edit_text_new(struct edit_text *edit);
void edit_text_handle_key(struct edit_text *edit, struct key_stroke const *key);
void edit_text_selection_reset(struct edit_text *edit);
boolean edit_text_get_selection_indices(struct edit_text *edit, short *start_index, short *end_index);

#endif
