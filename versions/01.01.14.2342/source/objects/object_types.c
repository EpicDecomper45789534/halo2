/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/cinematics.h"
#include "devices/device_controls.h"
#include "devices/device_definitions.h"
#include "devices/device_light_fixtures.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "items/equipment.h"
#include "items/equipment_definitions.h"
#include "items/garbage.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/placeholder_definitions.h"
#include "objects/scenery.h"
#include "scenario/scenario.h"
#include "sound/sound_scenery.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\object_types.c"

/* ---------- globals */

struct object_type_definition object_data_definition =
{
	"object",
	OBJECT_DEFINITION_TAG,
	sizeof(struct object_datum),
	NONE,
	NONE,
	NONE,

	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	object_export_function_values,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	object_render_debug,

	{ &object_data_definition }
};

struct object_type_definition unit_data_definition =
{
	"unit",
	UNIT_DEFINITION_TAG,
	sizeof(struct unit_datum),
	NONE,
	NONE,
	NONE,

	units_initialize,
	units_dispose,
	units_initialize_for_new_map,
	units_dispose_from_old_map,
	NULL,
	unit_new,
	NULL,
	unit_delete,
	unit_update,
	unit_export_function_values,
	unit_handle_deleted_object,
	unit_handle_region_destroyed,
	NULL,
	unit_preprocess_node_orientations,
	unit_postprocess_node_matrices,
	NULL,
	NULL,
	unit_notify_impulse_sound,
	unit_render_debug,

	{ &object_data_definition, &unit_data_definition }
};

struct object_type_definition biped_data_definition =
{
	"biped",
	BIPED_DEFINITION_TAG,
	sizeof(struct biped_datum),
	offsetof(struct scenario, bipeds),
	offsetof(struct scenario, biped_palette),
	sizeof(struct scenario_biped_datum),

	bipeds_initialize,
	bipeds_dispose,
	bipeds_initialize_for_new_map,
	bipeds_dispose_from_old_map,
	biped_adjust_placement,
	biped_new,
	biped_place,
	biped_delete,
	biped_update,
	biped_export_function_values,
	NULL,
	NULL,
	NULL,
	biped_preprocess_node_orientations,
	NULL,
	biped_reset,
	biped_disconnect_from_structure_bsp,
	NULL,
	biped_render_debug,

	{ &object_data_definition, &unit_data_definition, &biped_data_definition }
};

struct object_type_definition vehicle_data_definition =
{
	"vehicle",
	VEHICLE_DEFINITION_TAG,
	sizeof(struct vehicle_datum),
	offsetof(struct scenario, vehicles),
	offsetof(struct scenario, vehicle_palette),
	sizeof(struct scenario_vehicle_datum),

	vehicles_initialize,
	vehicles_dispose,
	vehicles_initialize_for_new_map,
	vehicles_dispose_from_old_map,
	NULL,
	vehicle_new,
	vehicle_place,
	vehicle_delete,
	vehicle_update,
	vehicle_export_function_values,
	NULL,
	NULL,
	NULL,
	vehicle_preprocess_node_orientations,
	NULL,
	vehicle_reset,
	NULL,
	NULL,
	vehicle_render_debug,

	{ &object_data_definition, &unit_data_definition, &vehicle_data_definition }
};

struct object_type_definition item_data_definition =
{
	"item",
	ITEM_DEFINITION_TAG,
	sizeof(struct item_datum),
	NONE,
	NONE,
	NONE,

	items_initialize,
	items_dispose,
	items_initialize_for_new_map,
	items_dispose_from_old_map,
	NULL,
	item_new,
	NULL,
	item_delete,
	item_update,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &item_data_definition }
};

struct object_type_definition weapon_data_definition =
{
	"weapon",
	WEAPON_DEFINITION_TAG,
	sizeof(struct weapon_datum),
	offsetof(struct scenario, weapons),
	offsetof(struct scenario, weapon_palette),
	0x5c,

	weapons_initialize,
	weapons_dispose,
	weapons_initialize_for_new_map,
	weapons_dispose_from_old_map,
	NULL,
	weapon_new,
	weapon_place,
	weapon_delete,
	weapon_update,
	weapon_export_function_values,
	NULL,
	NULL,
	NULL,
	weapon_preprocess_node_orientations,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &item_data_definition, &weapon_data_definition }
};

struct object_type_definition equipment_data_definition =
{
	"equipment",
	EQUIPMENT_DEFINITION_TAG,
	0x1f4,
	offsetof(struct scenario, equipment),
	offsetof(struct scenario, equipment_palette),
	sizeof(struct scenario_equipment_datum),

	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	equipment_place,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &item_data_definition, &equipment_data_definition }
};

struct object_type_definition garbage_data_definition =
{
	"garbage",
	'garb',
	sizeof(struct garbage_datum),
	NONE,
	NONE,
	NONE,

	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	garbage_new,
	NULL,
	NULL,
	garbage_update,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &item_data_definition, &garbage_data_definition }
};

struct object_type_definition projectile_data_definition =
{
	"projectile",
	PROJECTILE_DEFINITION_TAG,
	sizeof(struct projectile_datum),
	NONE,
	NONE,
	NONE,

	projectiles_initialize,
	projectiles_dispose,
	projectiles_initialize_for_new_map,
	projectiles_dispose_from_old_map,
	NULL,
	projectile_new,
	NULL,
	projectile_delete,
	projectile_update,
	projectile_export_function_values,
	projectile_handle_deleted_object,
	NULL,
	projectile_handle_parent_destroyed,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &projectile_data_definition }
};

struct object_type_definition scenery_data_definition =
{
	"scenery",
	'scen',
	sizeof(struct scenery_datum),
	offsetof(struct scenario, scenery),
	offsetof(struct scenario, scenery_palette),
	sizeof(struct scenario_scenery),

	scenery_initialize,
	scenery_dispose,
	scenery_initialize_for_new_map,
	scenery_dispose_from_old_map,
	NULL,
	scenery_new,
	scenery_place,
	scenery_delete,
	scenery_update,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &scenery_data_definition }
};

struct object_type_definition sound_scenery_data_definition =
{
	"sound_scenery",
	'ssce',
	0x1a8,
	offsetof(struct scenario, sound_scenery),
	offsetof(struct scenario, sound_scenery_palette),
	0x28,

	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	sound_scenery_new,
	NULL,
	sound_scenery_delete,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &sound_scenery_data_definition }
};

struct object_type_definition device_data_definition =
{
	"device",
	DEVICE_DEFINITION_TAG,
	sizeof(struct device_datum),
	NONE,
	NONE,
	NONE,

	devices_initialize,
	devices_dispose,
	devices_initialize_for_new_map,
	devices_dispose_from_old_map,
	NULL,
	device_new,
	NULL,
	device_delete,
	device_update,
	device_export_function_values,
	NULL,
	NULL,
	NULL,
	device_preprocess_node_orientations,
	NULL,
	NULL,
	NULL,
	NULL,
	device_render_debug,

	{ &object_data_definition, &device_data_definition }
};

struct object_type_definition machine_data_definition =
{
	"machine",
	MACHINE_DEFINITION_TAG,
	sizeof(struct machine_datum),
	offsetof(struct scenario, machines),
	offsetof(struct scenario, machine_palette),
	sizeof(struct scenario_machine_datum),

	machines_initialize,
	machines_dispose,
	machines_initialize_for_new_map,
	machines_dispose_from_old_map,
	NULL,
	machine_new,
	machine_place,
	machine_delete,
	machine_update,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &device_data_definition, &machine_data_definition }
};

struct object_type_definition control_data_definition =
{
	"control",
	CONTROL_DEFINITION_TAG,
	sizeof(struct control_datum),
	offsetof(struct scenario, controls),
	offsetof(struct scenario, control_palette),
	sizeof(struct scenario_control_datum),

	controls_initialize,
	controls_dispose,
	controls_initialize_for_new_map,
	controls_dispose_from_old_map,
	NULL,
	control_new,
	control_place,
	control_delete,
	control_update,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &device_data_definition, &control_data_definition }
};

struct object_type_definition light_fixture_data_definition =
{
	"light_fixture",
	LIGHT_FIXTURE_DEFINITION_TAG,
	sizeof(struct light_fixture_datum),
	offsetof(struct scenario, light_fixtures),
	offsetof(struct scenario, light_fixtures_palette),
	sizeof(struct scenario_light_fixture_datum),

	light_fixtures_initialize,
	light_fixtures_dispose,
	light_fixtures_initialize_for_new_map,
	light_fixtures_dispose_from_old_map,
	NULL,
	light_fixture_new,
	light_fixture_place,
	light_fixture_delete,
	light_fixture_update,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &device_data_definition, &light_fixture_data_definition }
};

struct object_type_definition placeholder_data_definition =
{
	"placeholder",
	'plac',
	0x1fc,
	NONE,
	NONE,
	NONE,

	placeholder_initialize,
	placeholder_dispose,
	placeholder_initialize_for_new_map,
	placeholder_dispose_from_old_map,
	NULL,
	placeholder_new,
	placeholder_place,
	placeholder_delete,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,

	{ &object_data_definition, &placeholder_data_definition }
};

struct object_type_definition *object_type_definitions[NUMBER_OF_OBJECT_TYPES] =
{
	&biped_data_definition,
	&vehicle_data_definition,
	&weapon_data_definition,
	&equipment_data_definition,
	&garbage_data_definition,
	&projectile_data_definition,
	&scenery_data_definition,
	&machine_data_definition,
	&control_data_definition,
	&light_fixture_data_definition,
	&placeholder_data_definition,
	&sound_scenery_data_definition
};
struct object_type_definition *first_object_type_definition;

static word structure_bsps_with_objects_placed;

/* ---------- public code */

struct object_type_definition *object_type_definition_get(
	short object_type)
{
	match_vassert(THIS_FILE, 631, object_type>=0 && object_type<NUMBER_OF_OBJECT_TYPES,
		csprintf(temporary, "#%d isn't a valid object type in [#0,#%d)", object_type, NUMBER_OF_OBJECT_TYPES));
	match_assert(THIS_FILE, 632, object_type_definitions[object_type]);
	match_assert(THIS_FILE, 633, object_type_definitions[object_type]->group_tag);

	return object_type_definitions[object_type];
}

short object_type_get_datum_size(
	short object_type)
{
	match_vassert(THIS_FILE, 642, object_type>=0 && object_type<NUMBER_OF_OBJECT_TYPES,
		csprintf(temporary, "#%d isn't a valid object type in [#0,#%d)", object_type, NUMBER_OF_OBJECT_TYPES));
	match_assert(THIS_FILE, 643, object_type_definitions[object_type]);

	return object_type_definitions[object_type]->game_datum_size;
}

char const *object_type_get_name(
	short object_type)
{
	match_vassert(THIS_FILE, 652, object_type>=0 && object_type<NUMBER_OF_OBJECT_TYPES,
		csprintf(temporary, "#%d isn't a valid object type in [#0,#%d)", object_type, NUMBER_OF_OBJECT_TYPES));
	match_assert(THIS_FILE, 653, object_type_definitions[object_type]);

	return object_type_definitions[object_type]->name;
}

void object_types_initialize(
	void)
{
	struct object_type_definition **reference = &first_object_type_definition;
	struct object_type_definition *definition;
	short object_type;

	for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		short child_index;

		definition = object_type_definition_get(object_type);

		match_assert(THIS_FILE, 746, !definition->next);

		*reference = definition;
		reference = &definition->next;

		for (child_index = 0; child_index < MAXIMUM_OBJECT_TYPE_PART_DEFINITIONS; child_index++)
		{
			struct object_type_definition *child_definition = definition->part_definitions[child_index];

			if (!child_definition)
			{
				break;
			}

			if (!child_definition->next)
			{
				*reference = child_definition;
				reference = &child_definition->next;
			}
		}
	}

	*reference = NULL;

	for (definition = first_object_type_definition; definition; definition = definition->next)
	{
		if (definition->initialize)
		{
			definition->initialize();
		}
	}
}

void object_types_dispose(
	void)
{
	struct object_type_definition *definition;

	for (definition = first_object_type_definition; definition; definition = definition->next)
	{
		if (definition->dispose)
		{
			definition->dispose();
		}
	}
}

void object_types_initialize_for_new_map(
	void)
{
	struct object_type_definition *definition;

	structure_bsps_with_objects_placed = 0;

	for (definition = first_object_type_definition; definition; definition = definition->next)
	{
		if (definition->initialize_for_new_map)
		{
			definition->initialize_for_new_map();
		}
	}
}

void object_types_dispose_from_old_map(
	void)
{
	struct object_type_definition *definition;

	for (definition = first_object_type_definition; definition; definition = definition->next)
	{
		if (definition->dispose_from_old_map)
		{
			definition->dispose_from_old_map();
		}
	}
}

void object_type_adjust_placement(
	long object_index,
	struct object_placement_data *data)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_adjust_placement)
		{
			part_definition->datum_adjust_placement(object_index, data);
		}
	}
}

boolean object_type_new(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;
	boolean success = TRUE;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_new)
		{
			if (!part_definition->datum_new(object_index))
			{
				success = FALSE;
				break;
			}
		}
	}

	return success;
}

void object_type_place(
	long object_index,
	void *scenario_object)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_place)
		{
			part_definition->datum_place(object_index, scenario_object);
		}
	}
}

void object_type_delete(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_delete)
		{
			part_definition->datum_delete(object_index);
		}
	}
}

boolean object_type_update(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;
	boolean awake = FALSE;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_update && part_definition->datum_update(object_index))
		{
			awake = TRUE;
		}
	}

	return awake;
}

void object_type_export_function_values(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_export_function_values)
		{
			part_definition->datum_export_function_values(object_index);
		}
	}
}

void object_type_handle_deleted_object(
	long object_index,
	long deleted_object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->handle_deleted_object)
		{
			part_definition->handle_deleted_object(object_index, deleted_object_index);
		}
	}
}

void object_type_handle_region_destroyed(
	long object_index,
	short region_index,
	unsigned long damage_region_flags)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->handle_region_destroyed)
		{
			part_definition->handle_region_destroyed(object_index, region_index, damage_region_flags);
		}
	}
}

boolean object_type_handle_parent_destroyed(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;
	boolean handled = FALSE;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->handle_parent_destroyed && part_definition->handle_parent_destroyed(object_index))
		{
			handled = TRUE;
		}
	}

	return handled;
}

void object_type_preprocess_node_orientations(
	long object_index,
	real_orientation *node_orientations)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_preprocess_node_orientations)
		{
			part_definition->datum_preprocess_node_orientations(object_index, node_orientations);
		}
	}
}

void object_type_postprocess_node_matrices(
	long object_index,
	real_matrix4x3 *node_matrices)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->datum_postprocess_node_matrices)
		{
			part_definition->datum_postprocess_node_matrices(object_index, node_matrices);
		}
	}
}

void object_type_reset(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->reset)
		{
			part_definition->reset(object_index);
		}
	}
}

void object_type_disconnect_from_structure_bsp(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->disconnect_from_structure_bsp)
		{
			part_definition->disconnect_from_structure_bsp(object_index);
		}
	}
}

void object_type_render_debug(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->render_debug)
		{
			part_definition->render_debug(object_index);
		}
	}
}

void object_type_notify_impulse_sound(
	long object_index,
	long sound_definition_index,
	long impulse_sound_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_type_definition *definition = object_type_definition_get(object->object.type);
	short part_index;

	for (part_index = 0; definition->part_definitions[part_index]; part_index++)
	{
		struct object_type_definition *part_definition = definition->part_definitions[part_index];

		if (part_definition->notify_impulse_sound)
		{
			part_definition->notify_impulse_sound(object_index, sound_definition_index, impulse_sound_index);
		}
	}
}

short object_definition_index_to_object_type(
	long definition_index)
{
	tag group_tag = tag_get_group_tag(definition_index);
	short result = NONE;
	short object_type;

	for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		if (object_type_definition_get(object_type)->group_tag == group_tag)
		{
			result = object_type;
			break;
		}
	}

	return result;
}

struct tag_block *scenario_get_object_type_scenario_datums(
	struct scenario *scenario,
	short object_type,
	long *element_size)
{
	struct object_type_definition *definition = object_type_definition_get(object_type);

	match_assert(THIS_FILE, 1279, definition->placement_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 1280, definition->placement_tag_block_offset>=0 && definition->placement_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));

	if (element_size)
	{
		*element_size = definition->placement_tag_block_element_size;
	}

	return (struct tag_block *)((byte *)scenario + definition->placement_tag_block_offset);
}

struct tag_block *scenario_get_object_type_scenario_palette(
	struct scenario *scenario,
	short object_type)
{
	struct object_type_definition *definition = object_type_definition_get(object_type);

	match_assert(THIS_FILE, 1293, definition->palette_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 1294, definition->palette_tag_block_offset>=0 && definition->palette_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));

	return (struct tag_block *)((byte *)scenario + definition->palette_tag_block_offset);
}

void object_types_disconnect_from_structure_bsp(
	void)
{
	struct object_iterator iterator;
	struct object_datum *object;

	object_iterator_new(&iterator, _object_mask_scenery | _object_mask_light_fixture, 0);

	while ((object = (struct object_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (object->object.name_index == NONE)
		{
			object_delete(iterator.index);
		}
	}
}

void object_types_place_objects(
	boolean create_objects)
{
	if (!game_in_editor() && global_structure_bsp_index != NONE)
	{
		struct scenario *scenario = global_scenario_get();
		short object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (TEST_FLAG(_object_mask_scenery | _object_mask_light_fixture, object_type))
			{
				struct object_type_definition *definition = object_type_definition_get(object_type);

				if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
				{
					long element_size;
					struct tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &element_size);
					struct tag_block *palette = scenario_get_object_type_scenario_palette(scenario, object_type);
					short datum_index;

					if (!TEST_FLAG(structure_bsps_with_objects_placed, global_structure_bsp_index))
					{
						for (datum_index = 0; datum_index < datums->count; datum_index++)
						{
							struct scenario_object_datum *datum = (struct scenario_object_datum *)tag_block_get_element_with_size(datums, datum_index, element_size);

							if (datum->palette_entry_index != NONE)
							{
								struct scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, datum->palette_entry_index, struct scenario_object_palette_entry);
								struct object_definition *object_definition = object_definition_get(palette_entry->reference.index);
								real_matrix4x3 matrix;
								real_point3d center;

								matrix4x3_rotation_from_angles(&matrix, datum->rotation.yaw, datum->rotation.pitch, datum->rotation.roll);
								matrix.position = datum->position;
								matrix4x3_transform_point(&matrix, &object_definition->object.bounding_offset, &center);

								if (scenario_leaf_index_from_point(&datum->position) == NONE && scenario_leaf_index_from_point(&center) == NONE)
								{
									datum->on_bsp_flags &= ~FLAG(global_structure_bsp_index);
								}
								else
								{
									datum->on_bsp_flags |= FLAG(global_structure_bsp_index);
								}
							}
						}
					}

					if (create_objects)
					{
						objects_memory_compact();

						for (datum_index = 0; datum_index < datums->count; datum_index++)
						{
							struct scenario_object_datum *datum = (struct scenario_object_datum *)tag_block_get_element_with_size(datums, datum_index, element_size);

							if ((datum->name_index == NONE || object_index_from_name_index(datum->name_index) == NONE) &&
								!TEST_FLAG(datum->placement_flags, _scenario_object_placement_not_automatic_bit) &&
								TEST_FLAG(datum->on_bsp_flags, global_structure_bsp_index))
							{
								object_new_from_scenario(datum, palette);
								objects_garbage_collection();
							}
						}
					}
				}
			}
		}

		structure_bsps_with_objects_placed |= FLAG(global_structure_bsp_index);
	}
}

void object_types_place_all(
	struct scenario *scenario)
{
	if (!game_in_editor())
	{
		short object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			if (!TEST_FLAG(_object_mask_scenery | _object_mask_light_fixture, object_type))
			{
				struct object_type_definition *definition = object_type_definition_get(object_type);

				if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
				{
					long element_size;
					struct tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &element_size);
					struct tag_block *palette = scenario_get_object_type_scenario_palette(scenario, object_type);
					short datum_index;

					for (datum_index = 0; datum_index < datums->count; datum_index++)
					{
						struct scenario_object_datum *datum = (struct scenario_object_datum *)tag_block_get_element_with_size(datums, datum_index, element_size);

						object_new_from_scenario(datum, palette);
						objects_garbage_collection();
					}
				}
			}
		}

		object_types_place_objects(TRUE);
	}
}

void object_names_postprocess(
	struct scenario *scenario,
	boolean for_editing)
{
	if (!for_editing)
	{
		short object_type;

		for (object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			struct object_type_definition *definition = object_type_definition_get(object_type);

			if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
			{
				long element_size;
				struct tag_block *datums = scenario_get_object_type_scenario_datums(scenario, object_type, &element_size);
				short datum_index;

				for (datum_index = 0; datum_index < datums->count; datum_index++)
				{
					struct scenario_object_datum *datum = (struct scenario_object_datum *)tag_block_get_element_with_size(datums, datum_index, element_size);

					if (datum->name_index != NONE)
					{
						struct scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, datum->name_index, struct scenario_object_name);

						name->runtime_object_type = object_type;
						name->runtime_scenario_datum_index = datum_index;
					}
				}
			}
		}
	}
}

void object_types_reconnect_to_structure_bsp(
	void)
{
	if (!cinematic_in_progress() || !cinematic_globals->cinematic_suppress_bsp_object_creation)
	{
		object_types_place_objects(TRUE);
	}
}

long object_type_synchronize(
	long object_index,
	struct scenario_object_datum *datum,
	struct tag_block *palette,
	short object_type,
	short scenario_datum_index)
{
	if (datum->palette_entry_index == NONE)
	{
		if (object_index != NONE)
		{
			object_delete(object_index);
			object_index = NONE;
		}
	}
	else
	{
		if (object_index == NONE)
		{
			struct scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, datum->palette_entry_index, struct scenario_object_palette_entry);

			if (palette_entry->reference.index != object_index)
			{
				struct object_placement_data data;

				object_placement_data_new(&data, palette_entry->reference.index, object_index);
				data.position = datum->position;
				vectors3d_from_euler_angles3d(&data.forward, &data.up, &datum->rotation);
				data.variant_number = datum->variant_number;
				object_index = object_new(&data);

				if (object_index != NONE)
				{
					object_type_place(object_index, datum);
				}
			}
		}
		else
		{
			struct object_datum *object = (struct object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_all);
			struct scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, datum->palette_entry_index, struct scenario_object_palette_entry);

			if (!object || object->definition_index != palette_entry->reference.index)
			{
				object_delete(object_index);
				object_index = NONE;

				if (palette_entry->reference.index != NONE)
				{
					struct object_placement_data data;

					object_placement_data_new(&data, palette_entry->reference.index, NONE);
					data.position = datum->position;
					vectors3d_from_euler_angles3d(&data.forward, &data.up, &datum->rotation);
					data.variant_number = datum->variant_number;
					object_index = object_new(&data);

					if (object_index != NONE)
					{
						object_type_place(object_index, datum);
					}
				}
			}
		}

		if (object_index != NONE)
		{
			struct object_datum *object = object_get(object_index);
			struct object_definition *definition;
			real_matrix4x3 matrix;
			real_point3d position;

			object_activate(object_index);
			matrix4x3_rotation_from_angles(&matrix, datum->rotation.yaw, datum->rotation.pitch, datum->rotation.roll);
			match_assert_valid_real_matrix4x3(THIS_FILE, 975, &matrix);

			definition = object_definition_get(object->definition_index);

			if (definition->object.physics.index != NONE)
			{
				position = datum->position;
				position.z += object->object.bounding_sphere_radius * 0.5f;
				object_set_position(object_index, &position, &matrix.forward, &matrix.up);
			}
			else
			{
				object_set_position(object_index, &datum->position, &matrix.forward, &matrix.up);
			}

			object->object.name_index = datum->name_index;
		}
	}

	if (datum->name_index != NONE)
	{
		struct scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, datum->name_index, struct scenario_object_name);

		name->runtime_object_type = object_type;
		name->runtime_scenario_datum_index = scenario_datum_index;
		object_set_object_index_for_name_index(datum->name_index, object_index);
	}

	return object_index;
}
