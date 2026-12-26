#ifndef __DEVICE_LIGHT_FIXTURES_H__
#define __DEVICE_LIGHT_FIXTURES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_definitions.h"
#include "devices/devices.h"
#include "objects/object_definitions.h"

/* ---------- constants */

#define LIGHT_FIXTURE_DEFINITION_TAG 'lifi'

/* ---------- types */

struct _light_fixture_definition
{
	unsigned long unused[16];
};

struct light_fixture_definition
{
	struct _object_definition object;
	struct _device_definition device;
	struct _light_fixture_definition light_fixture;
};

/* ---------- macros */

#define light_fixture_definition_get(index) ((struct light_fixture_definition *)tag_get(LIGHT_FIXTURE_DEFINITION_TAG, index))

/* ---------- prototypes */

void light_fixtures_initialize(void);
void light_fixtures_dispose(void);
void light_fixtures_initialize_for_new_map(void);
void light_fixtures_dispose_from_old_map(void);
void light_fixture_place(long light_fixture_index, struct scenario_light_fixture_datum *scenario_light_fixture);
boolean light_fixture_new(long light_fixture_index);
void light_fixture_delete(long light_fixture_index);
boolean light_fixture_update(long light_fixture_index);

#endif
