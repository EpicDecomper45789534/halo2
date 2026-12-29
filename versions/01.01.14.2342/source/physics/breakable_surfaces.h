#ifndef __BREAKABLE_SURFACES_H__
#define __BREAKABLE_SURFACES_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	MAXIMUM_BREAKABLE_SURFACES_PER_MAP = 256
};

/* ---------- types */

struct breakable_surface_datum
{
	real vitality;
};

/* ---------- forward declarations */

struct damage_data;

/* ---------- prototypes */

struct breakable_surface_datum *breakable_surface_get(short breakable_surface_index);
void breakable_surfaces_initialize(void);
void breakable_surfaces_dispose(void);
void breakable_surfaces_initialize_for_new_map(void);
void breakable_surfaces_dispose_from_old_map(void);
void breakable_surfaces_enable(boolean enable);
void breakable_surfaces_reset(void);
byte *breakable_surface_flags_get(void);
boolean breakable_surface_extant(short breakable_surface_index);
void breakable_surface_damage(short breakable_surface_index, struct damage_data const *damage_data, long seed_surface_index);
void breakable_surface_damage_area_of_effect(struct damage_data const *damage_data);

/* ---------- globals */

extern boolean breakable_surface_effect_enabled;

#endif
