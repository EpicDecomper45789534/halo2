#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/antenna.h"
#include "objects/widgets/antenna_definitions.h"
#include "physics/point_physics.h"
#include "rasterizer/rasterizer_widgets.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_collection.h"
/* The original sees a type aligned to 16 here, so that cl passes no parameter in ebx; which of its headers brings it is not known. */
#include <xmmintrin.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\widgets\\antenna.cpp"

#define ANTENNA_VERTEX_RADIUS 0.02f
#define ANTENNA_RENDER_CATCH_UP_DT 0.05f

enum
{
	MAXIMUM_ANTENNAS_PER_MAP = 12,
	ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD = 5
};

/* ---------- macros */

#define antenna_get(index) (DATUM_GET(antenna_data, index, antenna_datum))

/* ---------- types */

struct antenna_vertex_datum
{
	real_point3d p;
	real_vector3d v;
	real sprite_scale;
	short sprite_index;
	word pad;
};

struct antenna_datum
{
	short identifier;
	word pad;
	bool initialized;
	bool error;
	short updates_since_last_render;
	long definition_index;
	long object_index;
	real_point3d last_attachment_location;
	antenna_vertex_datum vertices[MAXIMUM_NUMBER_OF_ANTENNA_VERTICES + 1];
};

/* ---------- prototypes */

void antenna_update(antenna_datum *antenna, antenna_definition *antenna_definition, real dt);

/* ---------- globals */

s_data_array *antenna_data;

/* ---------- public code */

void antenna_render(long object_index, long antenna_index)
{
	antenna_datum *antenna = antenna_get(antenna_index);
	antenna_definition *definition = antenna_definition_get(antenna->definition_index);

	if (!antenna->error)
	{
		match_assert(THIS_FILE, 214, antenna->object_index==object_index);

		if (antenna->updates_since_last_render > ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD)
		{
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
			antenna_update(antenna, definition, ANTENNA_RENDER_CATCH_UP_DT);
		}

		antenna->updates_since_last_render = 0;
	}
}

void antennas_update(real dt)
{
	long antenna_index;

	for (antenna_index = data_next_index(antenna_data, NONE); antenna_index != NONE; antenna_index = data_next_index(antenna_data, antenna_index))
	{
		antenna_datum *antenna = antenna_get(antenna_index);
		struct antenna_definition *antenna_definition = antenna_definition_get(antenna->definition_index);

		if (!antenna->error)
		{
			antenna->updates_since_last_render++;

			if (antenna->object_index != NONE && antenna->updates_since_last_render < ANTENNA_RENDER_CATCH_UP_UPDATE_THRESHOLD)
			{
				real const maximum_update_dt = 2 * (1.0f / 30.0f);

				antenna_update(antenna, antenna_definition, MIN(dt, maximum_update_dt));
			}
		}
	}
}
