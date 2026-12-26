#ifndef __STRUCTURE_RUNTIME_DECALS_H__
#define __STRUCTURE_RUNTIME_DECALS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/decals.h"

/* ---------- prototypes */

void structure_decals_initialize(void);
void structure_decals_initialize_for_new_map(void);
void structure_decals_reconnect_to_structure_bsp(void);
void structure_decals_disconnect_from_structure_bsp(void);
void structure_decals_dispose_from_old_map(void);
void structure_decals_dispose(void);

#endif
