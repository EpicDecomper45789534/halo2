#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/cloth.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "saved_games/game_state_allocation.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\widgets\\cloth.cpp"

/* A cloth is updated every tick, whatever time has passed. */
#define CLOTH_UPDATES_EVERY_TICK true

enum
{
	k_cloth_new_iterations = 5,
	k_cloth_maximum_iterations = 15
};

/* ---------- types */

struct cloth_vertex
{
	real_point3d position;
	real_point3d last_position;
	real_vector3d normal;
};

struct cloth_vertex_attachment
{
	short vertex_index;
	short marker_index;
	short unknown4;
};

struct cloth_datum
{
	s_datum_header header;
	long definition_index;
	long object_index;
	real time_accumulator;
	real_point3d last_attached_object_position;
	real object_velocity;
	cloth_vertex dynamic_vertices[k_maximum_vertices_per_cloth];
	unsigned long attached_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(k_maximum_vertices_per_cloth)];
	cloth_vertex_attachment attachments[k_maximum_attachments_per_cloth];
	short attachment_count;
};

/* what cloth_render_opaque builds for the device; the names of this type and of its members are ours */
struct cloth_render_vertex
{
	real_point3d position;
	real_vector3d normal;
	real_vector3d tangent;
	real_vector3d binormal;
	real_point2d uvs;
};

/* ---------- prototypes */

void rasterizer_submit_geometry_decompression(unsigned long compression_flags, struct geometry_compression_info const *compression_info);

bool cloth_new_attachment(long cloth_datum_index, long object_index);

/* ---------- globals */

s_data_array *cloth_data;
bool render_debug_cloth;

/* both names are ours */
static bool cloth_dump_to_file = true;
static real cloth_vertex_shader_constant[4] = { 2.0f, 2.0f, -0.5f, -0.225f };

static profile_section cloth_section = { "cloth", NONE, true };

/* ---------- public code */

long cloth_new(long cloth_definition_index, long object_index)
{
	long cloth_index = NONE;

	if (cloth_definition_index != NONE && object_index != NONE)
	{
		cloth_index = datum_new(cloth_data);

		if (cloth_index != NONE)
		{
			cloth_datum *cloth = DATUM_GET(cloth_data, cloth_index, cloth_datum);

			cloth->definition_index = cloth_definition_index;
			cloth->object_index = object_index;
			cloth->time_accumulator = 0.0f;

			if (!cloth_new_attachment(cloth_index, object_index))
			{
				datum_delete(cloth_data, cloth_index);
				cloth_index = NONE;
			}
		}
	}

	return cloth_index;
}
