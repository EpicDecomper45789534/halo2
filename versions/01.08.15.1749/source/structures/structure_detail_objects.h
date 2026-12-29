#ifndef __STRUCTURE_DETAIL_OBJECTS_H__
#define __STRUCTURE_DETAIL_OBJECTS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	NUMBER_OF_DETAIL_OBJECT_PLAYER_VIEWS = 2,
	MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE = 32,
	MAXIMUM_DETAIL_OBJECT_CELLS_PER_LAYER = 27
};

/* ---------- types */

struct detail_object
{
	byte position[3];
	byte data;
	word color;
};

struct detail_object_cell_coord
{
	short x;
	short y;
	short z;
	boolean initialized;
};

struct detail_object_cell_data
{
	long first_detail_object_index;
	long detail_object_count;
	short cell_x;
	short cell_y;
	real cell_z;
	long internal__first_vertex_index;
	real_vector4d const *z_reference_vector;
};

struct detail_object_cell_definition
{
	short cell_x;
	short cell_y;
	short cell_z;
	short offset_z;
	unsigned long valid_layers;
	long start_index;
	long count_index;
	long unused[3];
};

struct detail_object_layer_data
{
	struct detail_object_cell_data *cells;
	short cell_count;
	short collection_definition_index;
};

struct detail_object_view_data
{
	struct detail_object_layer_data *layers;
	short layer_count;
	short pad;
};

struct detail_object_runtime_data
{
	struct detail_object_cell_data cells[MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE][MAXIMUM_DETAIL_OBJECT_CELLS_PER_LAYER];
	struct detail_object_layer_data layers[MAXIMUM_DETAIL_OBJECT_LAYERS_PER_STRUCTURE];
	struct detail_object_view_data view_data;
	struct detail_object_cell_coord last_cell_coord;
};

struct detail_object_global_runtime_data
{
	struct detail_object_runtime_data local_player_data[NUMBER_OF_DETAIL_OBJECT_PLAYER_VIEWS];
	real_vector4d default_z_reference_vector;
};

/* ---------- prototypes */

void structure_detail_objects_initialize(void);
void structure_detail_objects_initialize_for_new_map(void);
void structure_detail_objects_dispose_from_old_map(void);
void structure_detail_objects_dispose(void);
void structure_detail_objects_flush(void);
void detail_object_offset(real offset);
void structure_render_detail_objects(void);
void render_debug_detail_objects(void);

#endif
