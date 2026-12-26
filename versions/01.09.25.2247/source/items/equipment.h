#ifndef __EQUIPMENT_H__
#define __EQUIPMENT_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "items/equipment_definitions.h"
#include "items/items.h"
#include "objects/object_scenario_definitions.h"

/* ---------- constants */

/* scenario_object_datum.misc_flags */
enum
{
	_equipment_created_at_rest_bit = 0,
	_equipment_obsolete_bit,
	_equipment_does_accelerate_bit,
	NUMBER_OF_SCENARIO_EQUIPMENT_FLAGS
};

/* ---------- types */

struct scenario_equipment_datum
{
	struct scenario_object_datum object;
};

/* ---------- macros */

#define equipment_get(index) ((struct item_datum *)object_get_and_verify_type(index, _object_mask_equipment))

/* ---------- prototypes */

void equipment_place(long equipment_index, struct scenario_equipment_datum *scenario_equipment);
void equipment_handle_pickup(long equipment_index);
void equipment_definition_handle_pickup(long equipment_definition_index);

#endif
