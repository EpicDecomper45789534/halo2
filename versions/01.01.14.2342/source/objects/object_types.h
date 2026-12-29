#ifndef __OBJECT_TYPES_H__
#define __OBJECT_TYPES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_object_type_biped = 0,
	_object_type_vehicle,
	_object_type_weapon,
	_object_type_equipment,
	_object_type_garbage,
	_object_type_projectile,
	_object_type_scenery,
	_object_type_machine,
	_object_type_control,
	_object_type_light_fixture,
	_object_type_placeholder,
	_object_type_sound_scenery,
	NUMBER_OF_OBJECT_TYPES
};

enum
{
	MAXIMUM_OBJECT_TYPE_PART_DEFINITIONS = 16
};

/* ---------- forward declarations */

struct object_placement_data;
struct scenario;
struct scenario_object_datum;
struct tag_block;

/* ---------- types */

/* An object is made of parts, such as object, unit and biped, and each of them has a definition. */
struct object_type_definition
{
	char const *name;
	unsigned long group_tag;
	short game_datum_size;
	short placement_tag_block_offset;
	short palette_tag_block_offset;
	short placement_tag_block_element_size;

	void (*initialize)(void);
	void (*dispose)(void);
	void (*initialize_for_new_map)(void);
	void (*dispose_from_old_map)(void);
	void (*datum_adjust_placement)(long object_index, struct object_placement_data *data);
	boolean (*datum_new)(long object_index);
	void (*datum_place)(long object_index, void *scenario_object);
	void (*datum_delete)(long object_index);
	boolean (*datum_update)(long object_index);
	void (*datum_export_function_values)(long object_index);
	void (*handle_deleted_object)(long object_index, long deleted_object_index);
	void (*handle_region_destroyed)(long object_index, short region_index, unsigned long damage_region_flags);
	boolean (*handle_parent_destroyed)(long object_index);
	void (*datum_preprocess_node_orientations)(long object_index, real_orientation *node_orientations);
	void (*datum_postprocess_node_matrices)(long object_index, real_matrix4x3 *node_matrices);
	void (*reset)(long object_index);
	void (*disconnect_from_structure_bsp)(long object_index);
	void (*notify_impulse_sound)(long object_index, long sound_definition_index, long impulse_sound_index);
	void (*render_debug)(long object_index);

	struct object_type_definition *part_definitions[MAXIMUM_OBJECT_TYPE_PART_DEFINITIONS];
	struct object_type_definition *next;
};

/* ---------- globals */

extern struct object_type_definition *object_type_definitions[NUMBER_OF_OBJECT_TYPES];

/* ---------- prototypes */

struct object_type_definition *object_type_definition_get(short object_type);
short object_type_get_datum_size(short object_type);
char const *object_type_get_name(short object_type);
void object_types_initialize(void);
void object_types_dispose(void);
void object_types_initialize_for_new_map(void);
void object_types_dispose_from_old_map(void);
void object_type_adjust_placement(long object_index, struct object_placement_data *data);
boolean object_type_new(long object_index);
void object_type_place(long object_index, void *scenario_object);
void object_type_delete(long object_index);
boolean object_type_update(long object_index);
void object_type_export_function_values(long object_index);
void object_type_handle_deleted_object(long object_index, long deleted_object_index);
void object_type_handle_region_destroyed(long object_index, short region_index, unsigned long damage_region_flags);
boolean object_type_handle_parent_destroyed(long object_index);
void object_type_preprocess_node_orientations(long object_index, real_orientation *node_orientations);
void object_type_postprocess_node_matrices(long object_index, real_matrix4x3 *node_matrices);
void object_type_reset(long object_index);
void object_type_disconnect_from_structure_bsp(long object_index);
void object_type_render_debug(long object_index);
void object_type_notify_impulse_sound(long object_index, long sound_definition_index, long impulse_sound_index);
short object_definition_index_to_object_type(long definition_index);
struct tag_block *scenario_get_object_type_scenario_datums(struct scenario *scenario, short object_type, long *element_size);
struct tag_block *scenario_get_object_type_scenario_palette(struct scenario *scenario, short object_type);
void object_types_disconnect_from_structure_bsp(void);
void object_types_place_objects(boolean create_objects);
void object_types_place_all(struct scenario *scenario);
void object_names_postprocess(struct scenario *scenario, boolean for_editing);
void object_types_reconnect_to_structure_bsp(void);
long object_type_synchronize(long object_index, struct scenario_object_datum *datum, struct tag_block *palette, short object_type, short scenario_datum_index);

#endif
