#ifndef __SCENERY_H__
#define __SCENERY_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"

/* ---------- types */

enum
{
	_scenery_self_animated_bit = 0
};

struct scenario_scenery
{
	struct scenario_object_datum object;
	struct scenario_object_permutation permutation;
};

struct _scenery_datum
{
	unsigned long flags;
};

struct scenery_datum
{
	long definition_index;
	struct _object_datum object;
	struct _scenery_datum scenery;
};

/* ---------- prototypes */

void scenery_initialize(void);
void scenery_initialize_for_new_map(void);
void scenery_dispose_from_old_map(void);
void scenery_dispose(void);
void scenery_place(long scenery_index, struct scenario_scenery *scenario_scenery);
boolean scenery_new(long scenery_index);
void scenery_delete(long scenery_index);
boolean scenery_update(long scenery_index);
short scenery_get_animation_time(long scenery_index);
void scenery_animation_start(long scenery_index, long animation_graph_index, char const *animation_name);
void scenery_disconnect_from_structure_bsp(void);
void scenery_place_objects(boolean place);
void scenery_reconnect_to_structure_bsp(void);

#endif
