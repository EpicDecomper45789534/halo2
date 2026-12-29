#ifndef __PLACEHOLDER_DEFINITIONS_H__
#define __PLACEHOLDER_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct scenario_object_datum;

void placeholder_initialize(void);
void placeholder_initialize_for_new_map(void);
void placeholder_dispose_from_old_map(void);
void placeholder_dispose(void);
void placeholder_place(long placeholder_index, struct scenario_object_datum *scenario_placeholder);
boolean placeholder_new(long placeholder_index);
void placeholder_delete(long placeholder_index);

#endif
