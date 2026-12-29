/* ---------- headers */

#include <string.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "effects/spheroids.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_SPHEROIDS_PER_MAP = 4,
	MAXIMUM_SPHEROID_LAYERS = 5
};

/* ---------- types */

struct spheroid_definition
{
	byte unknown0[28];
	struct tag_block layers;
};

struct spheroid_layer_definition
{
	byte unknown0[100];
	struct tag_block unknown100;
};

struct spheroid_layer
{
	real_vector3d direction;
	real unknown12;
	long unknown16;
};

struct spheroid_datum
{
	short identifier;
	short pad;
	long definition_index;
	long unknown8[2];
	real_point3d position;
	real_vector3d velocity;
	long unknown40;
	boolean unknown44;
	byte pad45[7];
	struct spheroid_layer layers[MAXIMUM_SPHEROID_LAYERS];
};

struct spheroid_globals
{
	long unknown0[6];
};

/* ---------- globals */

static struct data_array *spheroid_data;
static struct spheroid_globals spheroid_globals;

/* ---------- public code */

void spheroids_initialize(
	void)
{
	spheroid_data = game_state_data_new("spheroids", MAXIMUM_SPHEROIDS_PER_MAP, sizeof(struct spheroid_datum));

	if (!spheroid_data)
	{
		error(_error_immediate, "couldn't allocate spheroid globals");
	}

	memset(&spheroid_globals, 0, sizeof(spheroid_globals));
}

void spheroids_dispose(
	void)
{
	return;
}

void spheroids_initialize_for_new_map(
	void)
{
	data_make_valid(spheroid_data);
}

void spheroids_dispose_from_old_map(
	void)
{
	data_make_invalid(spheroid_data);
}

long spheroid_new(
	struct spheroid_new_data *data)
{
	long spheroid_index = NONE;

	if (data->definition_index != NONE)
	{
		struct spheroid_definition *definition = (struct spheroid_definition *)tag_get('boom', data->definition_index);

		spheroid_index = datum_new(spheroid_data);

		if (spheroid_index != NONE)
		{
			struct spheroid_datum *spheroid = (struct spheroid_datum *)datum_get(spheroid_data, spheroid_index);
			short layer_index;

			spheroid->definition_index = data->definition_index;
			spheroid->position = data->position;
			spheroid->unknown40 = 0;
			spheroid->unknown44 = TRUE;
			spheroid->velocity = data->velocity;

			for (layer_index = 0; layer_index < definition->layers.count; layer_index++)
			{
				struct spheroid_layer *layer = &spheroid->layers[layer_index];
				struct spheroid_layer_definition *layer_definition = TAG_BLOCK_GET_ELEMENT(&definition->layers, layer_index, struct spheroid_layer_definition);
				short element_index;

				random_direction3d(&layer->direction);
				layer->unknown12 = real_random();

				for (element_index = 0; element_index < layer_definition->unknown100.count; element_index++)
				{
					tag_block_get_element_with_size(&layer_definition->unknown100, element_index, 100);
				}
			}
		}
	}

	return spheroid_index;
}

void spheroid_delete(
	long spheroid_index)
{
	datum_delete(spheroid_data, spheroid_index);
}

void render_spheroids(
	void)
{
	return;
}

void *new_spheroid_geosphere(
	void)
{
	return NULL;
}

void delete_spheroid_geosphere(
	void)
{
	return;
}
