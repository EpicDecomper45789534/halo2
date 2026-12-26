/* ---------- headers */

#include <math.h>
#include <stdlib.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/objects.h"
#include "objects/widgets/flag_definitions.h"
#include "objects/widgets/flags.h"
#include "physics/point_physics.h"
#include "physics/point_physics_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_profile.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\widgets\\flags.c"

enum
{
	MAXIMUM_FLAG_VERTEX_AREA = 225,
	MAXIMUM_FLAG_CELL_AREA = 196,
	MAXIMUM_FLAG_HEIGHT = 40
};

enum
{
	_tesselate_both = 0,
	_tesselate_none,
	_tesselate_top_left,
	_tesselate_bottom_left,
	_tesselate_top_right,
	_tesselate_bottom_right
};

enum
{
	MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS = 3,
	MAXIMUM_FLAGS_PER_MAP = 2
};

enum
{
	_rasterizer_lock_flag = 11
};

#define FLAG_RENDER_CATCH_UP_UPDATE_THRESHOLD 5
#define FLAG_RENDER_CATCH_UP_DT 5.0f
#define FLAG_VERTEX_RADIUS 0.02f

/* ---------- macros */

#define flag_get(index) (DATUM_GET(flag_data, index, struct flag_datum))
#define flag_definition_get(index) ((struct flag_definition *)tag_get(FLAG_DEFINITION_TAG, index))
#define point_physics_definition_get(index) ((struct point_physics_definition *)tag_get(POINT_PHYSICS_DEFINITION_TAG, index))

/* ---------- types */

struct flag_vertex_datum
{
	real_point3d p;
	real_vector3d v;
};

struct flag_cell_datum
{
	short tesselation;
};

struct flag_datum
{
	short identifier;
	boolean error;
	boolean initialized;
	boolean update_state;
	short updates_since_last_render;
	long object_index;
	long definition_index;
	real_point3d first_attachment;
	struct flag_vertex_datum vertices[MAXIMUM_FLAG_VERTEX_AREA];
	struct flag_cell_datum cells[MAXIMUM_FLAG_CELL_AREA];
};

/* ---------- prototypes */

struct flag_vertex_datum *flag_datum_get_vertex(struct flag_datum *flag, struct flag_definition *definition, short x, short y);
struct flag_cell_datum *flag_datum_get_cell(struct flag_datum *flag, struct flag_definition *definition, short x, short y);
void flag_tesselate_region(struct flag_definition *definition, struct flag_datum *flag, short x, short y, short size, short tesselation);
void flag_update_attachment(struct flag_datum *flag, struct flag_definition *definition, struct location *attachment_location, real_point3d *attachment_points, real_point3d *attachment_force_points, short *attachment_y, short *y_attachments);
void flag_set_attachment_shape(struct flag_definition *definition, struct flag_datum *flag);
void flag_set_trailing_shape(struct flag_definition *definition, struct flag_datum *flag);
void flag_update(struct flag_datum *flag, struct flag_definition *definition, real time);
void flag_render_proper(struct flag_datum *flag, struct flag_definition *definition, struct render_lighting const *lighting, struct render_animation const *animation);

/* ---------- globals */

struct data_array *flag_data;

/* ---------- public code */

struct flag_vertex_datum *flag_datum_get_vertex(
	struct flag_datum *flag,
	struct flag_definition *definition,
	short x,
	short y)
{
	match_assert(THIS_FILE, 96, flag && definition);
	match_assert(THIS_FILE, 97, x>=0 && x<definition->width);
	match_assert(THIS_FILE, 98, y>=0 && y<definition->height);

	return &flag->vertices[x * definition->height + y];
}

struct flag_cell_datum *flag_datum_get_cell(
	struct flag_datum *flag,
	struct flag_definition *definition,
	short x,
	short y)
{
	match_assert(THIS_FILE, 109, flag && definition);
	match_assert(THIS_FILE, 110, x>=0 && x<definition->width-1);
	match_assert(THIS_FILE, 111, y>=0 && y<definition->height-1);

	return &flag->cells[x * (definition->height - 1) + y];
}

void flags_initialize(
	void)
{
	flag_data = game_state_data_new("flag", MAXIMUM_FLAGS_PER_MAP, sizeof(struct flag_datum));

	if (!flag_data)
	{
		error(_error_immediate, "couldn't allocate flag globals");
	}
}

void flags_initialize_for_new_map(
	void)
{
	data_make_valid(flag_data);
}

void flags_dispose_from_old_map(
	void)
{
	data_make_invalid(flag_data);
}

void flags_dispose(
	void)
{
	if (flag_data)
	{
		flag_data = NULL;
	}
}

void flag_tesselate_region(
	struct flag_definition *definition,
	struct flag_datum *flag,
	short x,
	short y,
	short size,
	short tesselation)
{
	short flag_x;

	for (flag_x = x; flag_x < x + size; flag_x++)
	{
		short flag_y;

		for (flag_y = y; flag_y < y + size; flag_y++)
		{
			if (flag_x >= 0 && flag_y >= 0 && flag_x < definition->width - 1 && flag_y < definition->height - 1)
			{
				short px = (tesselation == _tesselate_top_right || tesselation == _tesselate_bottom_right) ? flag_x - x : size - (flag_x - x) - 1;
				short py = (tesselation == _tesselate_top_right || tesselation == _tesselate_top_left) ? flag_y - y : size - (flag_y - y) - 1;
				struct flag_cell_datum *cell = flag_datum_get_cell(flag, definition, flag_x, flag_y);

				if (px == py)
				{
					cell->tesselation = tesselation;
				}
				else
				{
					cell->tesselation = px > py ? _tesselate_both : _tesselate_none;
				}
			}
		}
	}
}

void flag_delete(
	long flag_index)
{
	datum_delete(flag_data, flag_index);
}

void flag_update_attachment(
	struct flag_datum *flag,
	struct flag_definition *definition,
	struct location *attachment_location,
	real_point3d *attachment_points,
	real_point3d *attachment_force_points,
	short *attachment_y,
	short *y_attachments)
{
	short attachment_point_index;
	short y;

	for (attachment_point_index = 0; attachment_point_index < definition->attachment_points.count; attachment_point_index++)
	{
		struct flag_attachment_point *attachment_point = TAG_BLOCK_GET_ELEMENT(&definition->attachment_points, attachment_point_index, struct flag_attachment_point);
		struct object_marker marker;

		object_get_marker_by_name(flag->object_index, attachment_point->marker_name, &marker, 1);
		attachment_points[attachment_point_index] = marker.matrix.position;
	}

	scenario_location_from_point(attachment_location, attachment_points);

	if (!flag->error)
	{
		real_vector3d attachment_displacement;

		for (y = 0; y < definition->height; y++)
		{
			y_attachments[y] = NONE;
		}

		for (attachment_point_index = 0, y = 0;
			attachment_point_index < definition->attachment_points.count && y < definition->height;
			attachment_point_index++)
		{
			struct flag_attachment_point *attachment_point = TAG_BLOCK_GET_ELEMENT(&definition->attachment_points, attachment_point_index, struct flag_attachment_point);
			short attachment_size = PIN(attachment_point->height_to_next_attachment, 0, definition->height - y) & 0xfffe;
			short y0 = y;
			short y1 = y0 + attachment_size;

			attachment_y[attachment_point_index] = y;
			y_attachments[y] = attachment_point_index;

			for (; y <= y1; y++)
			{
				real fraction = ((real)y - (real)y0) / ((real)y1 - (real)y0);
				real one_minus_fraction = 1.0f - fraction;

				attachment_force_points[y].x = one_minus_fraction * attachment_points[attachment_point_index].x + fraction * attachment_points[attachment_point_index + 1].x;
				attachment_force_points[y].y = one_minus_fraction * attachment_points[attachment_point_index].y + fraction * attachment_points[attachment_point_index + 1].y;
				attachment_force_points[y].z = one_minus_fraction * attachment_points[attachment_point_index].z + fraction * attachment_points[attachment_point_index + 1].z;
			}

			y--;
		}

		attachment_displacement.i = attachment_points[0].x - flag->first_attachment.x;
		attachment_displacement.j = attachment_points[0].y - flag->first_attachment.y;
		attachment_displacement.k = attachment_points[0].z - flag->first_attachment.z;

		if (abs(attachment_displacement.i) > 1.0f ||
			abs(attachment_displacement.j) > 1.0f ||
			abs(attachment_displacement.k) > 1.0f)
		{
			short x;

			for (x = 0; x < definition->width; x++)
			{
				for (y = 0; y < definition->height; y++)
				{
					struct flag_vertex_datum *vertex = flag_datum_get_vertex(flag, definition, x, y);

					vertex->p.x += attachment_displacement.i;
					vertex->p.y += attachment_displacement.j;
					vertex->p.z += attachment_displacement.k;
				}
			}
		}

		flag->first_attachment = attachment_points[0];
	}
}

void flag_set_attachment_shape(
	struct flag_definition *definition,
	struct flag_datum *flag)
{
	if (definition->attached_edge_shape)
	{
		short attachment_point_index;
		short y;

		for (attachment_point_index = 0, y = 0;
			attachment_point_index < definition->attachment_points.count && y < definition->height;
			attachment_point_index++)
		{
			struct flag_attachment_point *attachment_point = TAG_BLOCK_GET_ELEMENT(&definition->attachment_points, attachment_point_index, struct flag_attachment_point);
			short height = PIN(attachment_point->height_to_next_attachment, 0, definition->height - y) & 0xfffe;
			short half_height = height >> 1;

			flag_tesselate_region(definition, flag, 0, y, half_height, _tesselate_top_right);
			flag_tesselate_region(definition, flag, 0, y + half_height, half_height, _tesselate_bottom_right);
			y += height;
		}
	}
}

void flag_set_trailing_shape(
	struct flag_definition *definition,
	struct flag_datum *flag)
{
	if (definition->trailing_edge_shape)
	{
		short size = definition->trailing_edge_shape == _trailing_edge_shape_trapezoid_short_top ||
			definition->trailing_edge_shape == _trailing_edge_shape_trapezoid_short_bottom ?
			definition->height - 1 :
			definition->height >> 1;
		short x = FLOOR(definition->width - size + definition->trailing_edge_offset - 1, 0);

		if (definition->trailing_edge_shape == _trailing_edge_shape_trapezoid_short_top)
		{
			flag_tesselate_region(definition, flag, x, 0, size, _tesselate_bottom_left);
		}
		else if (definition->trailing_edge_shape == _trailing_edge_shape_trapezoid_short_bottom)
		{
			flag_tesselate_region(definition, flag, x, 0, size, _tesselate_top_left);
		}
		else if (definition->trailing_edge_shape == _trailing_edge_shape_concave_triangular)
		{
			flag_tesselate_region(definition, flag, x, 0, size, _tesselate_top_left);
			flag_tesselate_region(definition, flag, x, size, size, _tesselate_bottom_left);
		}
		else if (definition->trailing_edge_shape == _trailing_edge_shape_convex_triangular)
		{
			flag_tesselate_region(definition, flag, x, 0, size, _tesselate_bottom_left);
			flag_tesselate_region(definition, flag, x, size, size, _tesselate_top_left);
		}
	}
}

void flag_update(
	struct flag_datum *flag,
	struct flag_definition *definition,
	real time)
{
	short new_update_state = !flag->update_state;
	struct object_datum *object = object_get(flag->object_index);
	struct location attachment_location;
	real_point3d attachment_points[MAXIMUM_NUMBER_OF_ATTACHMENT_POINTS];
	real_point3d attachment_force_points[MAXIMUM_FLAG_HEIGHT];
	short attachment_y[MAXIMUM_NUMBER_OF_ATTACHMENT_POINTS];
	short y_attachments[MAXIMUM_FLAG_HEIGHT];
	boolean under_water;
	short weather_palette_index;
	short x;

	flag_update_attachment(flag, definition, &attachment_location, attachment_points, attachment_force_points, attachment_y, y_attachments);
	under_water = scenario_location_underwater(&attachment_location, &attachment_points[definition->attachment_points.count - 1], &weather_palette_index);

	if (!flag->error)
	{
		point2d const parent_deltas[MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS] = { { -1, 0 }, { 0, 1 }, { 0, -1 } };
		real parent_distances[MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS];
		short i;

		for (i = 0; i < MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS; i++)
		{
			real_vector2d parent_vector;

			parent_vector.i = parent_deltas[i].x * definition->cell_width_scale;
			parent_vector.j = parent_deltas[i].y * definition->cell_height_scale;
			parent_distances[i] = magnitude2d(&parent_vector);
		}

		for (x = 0; x < definition->width; x++)
		{
			short delta = new_update_state ? 1 : -1;
			short y;

			for (y = new_update_state ? 0 : definition->height - 1;
				new_update_state ? y < definition->height : y > 0;
				y += delta)
			{
				struct flag_vertex_datum *vertex = flag_datum_get_vertex(flag, definition, x, y);
				real_vector3d turbulence;
				real turbulence_magnitude;
				real_point3d new_position;
				struct location new_location;
				short estimated_position_count = 0;
				real_point3d estimated_positions[MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS];
				unsigned long point_physics_flags = FLAG(_point_physics_ignore_position_bit);
				short attachment_index = y_attachments[y];

				if (!under_water)
				{
					turbulence_magnitude = point_physics_definition_get(definition->physics.index)->air_friction * definition->wind_noise * (FLAG_VERTEX_RADIUS * FLAG_VERTEX_RADIUS);
				}
				else
				{
					turbulence_magnitude = point_physics_definition_get(definition->physics.index)->water_friction * definition->wind_noise * (0.4f * FLAG_VERTEX_RADIUS * FLAG_VERTEX_RADIUS);
					SET_FLAG(point_physics_flags, _point_physics_ignore_position_under_water_bit, TRUE);
				}

				local_random_direction3d(&turbulence);
				turbulence.i *= turbulence_magnitude;
				turbulence.j *= turbulence_magnitude;
				turbulence.k *= turbulence_magnitude;
				new_position = vertex->p;
				new_location = attachment_location;
				point_physics_update(point_physics_flags, point_physics_definition_get(definition->physics.index), &new_location, weather_palette_index, &new_position, &vertex->v, &turbulence, NULL, NULL, FLAG_VERTEX_RADIUS, time);

				if (!x && attachment_index != NONE)
				{
					new_position = attachment_points[attachment_index];
				}
				else
				{
					for (i = 0; i < MAXIMUM_NUMBER_OF_ESTIMATED_POSITIONS; i++)
					{
						short parent_x = x + parent_deltas[i].x;
						short parent_y = y + parent_deltas[i].y;

						if (parent_x >= 0 && parent_x < definition->width && parent_y >= 0 && parent_y < definition->height)
						{
							struct flag_vertex_datum *parent_vertex = flag_datum_get_vertex(flag, definition, parent_x, parent_y);
							real_vector3d parent;

							parent.i = new_position.x - parent_vertex->p.x;
							parent.j = new_position.y - parent_vertex->p.y;
							parent.k = new_position.z - parent_vertex->p.z;
							normalize3d(&parent);
							estimated_positions[estimated_position_count].x = parent_distances[i] * parent.i + parent_vertex->p.x;
							estimated_positions[estimated_position_count].y = parent_distances[i] * parent.j + parent_vertex->p.y;
							estimated_positions[estimated_position_count].z = parent_distances[i] * parent.k + parent_vertex->p.z;
							estimated_position_count++;
						}
					}

					{
						short estimated_position_index;
						real total_weight = 0.0f;

						new_position.x = new_position.y = new_position.z = 0.0f;

						for (estimated_position_index = 0; estimated_position_index < estimated_position_count; estimated_position_index++)
						{
							real weight = (x && !estimated_position_index) ? 4.0f : 1.0f;

							new_position.x += weight * estimated_positions[estimated_position_index].x;
							new_position.y += weight * estimated_positions[estimated_position_index].y;
							new_position.z += weight * estimated_positions[estimated_position_index].z;
							total_weight += weight;
						}

						if (!x)
						{
							real weight = 4.0f;

							new_position.x += weight * attachment_force_points[y].x;
							new_position.y += weight * attachment_force_points[y].y;
							new_position.z += weight * attachment_force_points[y].z;
							total_weight += weight;
						}

						total_weight = 1.0f / total_weight;
						new_position.x *= total_weight;
						new_position.y *= total_weight;
						new_position.z *= total_weight;
					}
				}

				vertex->v.i = (new_position.x - vertex->p.x) / time;
				vertex->v.j = (new_position.y - vertex->p.y) / time;
				vertex->v.k = (new_position.z - vertex->p.z) / time;
				vertex->p = new_position;
			}
		}
	}
}

void flag_render_proper(
	struct flag_datum *flag,
	struct flag_definition *definition,
	struct render_lighting const *lighting,
	struct render_animation const *animation)
{
	struct object_datum *object = object_get(flag->object_index);
	long shader_index = object->object.owner_team_index ? definition->shader_blue.index : definition->shader_red.index;
	short maximum_triangles;
	long dynamic_triangle_buffer_index;
	long dynamic_vertex_buffer_index;

	if (shader_index == NONE)
	{
		shader_index = definition->shader_blue.index;
	}

	rasterizer_profile_lock_begin(_rasterizer_lock_flag);
	maximum_triangles = (definition->width - 1) * (2 * definition->height - 2);
	dynamic_triangle_buffer_index = rasterizer_dynamic_triangles_new(maximum_triangles);
	dynamic_vertex_buffer_index = rasterizer_dynamic_vertices_new(_rasterizer_vertex_type_model_compressed, definition->width * definition->height);

	if (dynamic_triangle_buffer_index != NONE && dynamic_vertex_buffer_index != NONE)
	{
		struct object_definition *object_definition = (struct object_definition *)tag_get('obje', object_get(flag->object_index)->definition_index);
		struct model_vertex_compressed *compressed_vertices = (struct model_vertex_compressed *)rasterizer_dynamic_vertices_lock(dynamic_vertex_buffer_index);
		struct rasterizer_triangle *triangles = rasterizer_dynamic_triangles_lock(dynamic_triangle_buffer_index);
		real one_over_width = 1.0f / (definition->width - 1);
		real one_over_height = 1.0f / (definition->height - 1);
		struct model_vertex_uncompressed vertex;
		short vertex_index;
		short i;
		short x;
		short y;

		csmemset(&vertex, 0, sizeof(vertex));

		for (vertex_index = x = 0; x < definition->width; x++)
		{
			for (y = 0; y < definition->height; y++, vertex_index++)
			{
				struct flag_vertex_datum *flag_vertex = flag_datum_get_vertex(flag, definition, x, y);
				short x0 = x < definition->width - 1 ? x : x - 1;
				short y0 = y < definition->height - 1 ? y : y - 1;
				struct flag_vertex_datum *v0 = flag_datum_get_vertex(flag, definition, x0, y0);
				struct flag_vertex_datum *v1 = flag_datum_get_vertex(flag, definition, x0 + 1, y0);
				struct flag_vertex_datum *v2 = flag_datum_get_vertex(flag, definition, x0, y0 + 1);
				real_vector3d edge1;
				real_vector3d edge2;

				vector_from_points3d(&v0->p, &v1->p, &edge1);
				vector_from_points3d(&v0->p, &v2->p, &edge2);
				cross_product3d(&edge1, &edge2, &vertex.normal);
				normalize3d(&vertex.normal);

				vertex.position = flag_vertex->p;
				vertex.texcoord.x = x * one_over_width;
				vertex.texcoord.y = y * one_over_height;

				rasterizer_geometry_compress_vertices(_rasterizer_vertex_type_model_uncompressed, 1, &compressed_vertices[vertex_index], sizeof(struct model_vertex_compressed), &vertex, sizeof(vertex));
			}
		}

		for (i = x = 0; x < definition->width - 1; x++)
		{
			for (y = 0; y < definition->height - 1; y++)
			{
				switch (flag_datum_get_cell(flag, definition, x, y)->tesselation)
				{
				case _tesselate_both:
					match_assert(THIS_FILE, 742, i<maximum_triangles);
					triangles[i].vertex_indices[0] = definition->height * x + y;
					triangles[i].vertex_indices[1] = definition->height * (x + 1) + y;
					triangles[i].vertex_indices[2] = definition->height * x + y + 1;
					i++;
					match_assert(THIS_FILE, 747, i<maximum_triangles);
					triangles[i].vertex_indices[0] = definition->height * x + y + 1;
					triangles[i].vertex_indices[1] = definition->height * (x + 1) + y;
					triangles[i].vertex_indices[2] = definition->height * (x + 1) + y + 1;
					i++;
					break;

				case _tesselate_top_left:
					match_assert(THIS_FILE, 754, i<maximum_triangles);
					triangles[i].vertex_indices[0] = definition->height * x + y;
					triangles[i].vertex_indices[1] = definition->height * x + y + 1;
					triangles[i].vertex_indices[2] = definition->height * (x + 1) + y;
					i++;
					break;

				case _tesselate_bottom_left:
					match_assert(THIS_FILE, 761, i<maximum_triangles);
					triangles[i].vertex_indices[0] = definition->height * x + y;
					triangles[i].vertex_indices[1] = definition->height * x + y + 1;
					triangles[i].vertex_indices[2] = definition->height * (x + 1) + y + 1;
					i++;
					break;

				case _tesselate_top_right:
					match_assert(THIS_FILE, 768, i<maximum_triangles);
					triangles[i].vertex_indices[0] = definition->height * x + y;
					triangles[i].vertex_indices[1] = definition->height * (x + 1) + y + 1;
					triangles[i].vertex_indices[2] = definition->height * (x + 1) + y;
					i++;
					break;

				case _tesselate_bottom_right:
					match_assert(THIS_FILE, 775, i<maximum_triangles);
					triangles[i].vertex_indices[0] = definition->height * x + y + 1;
					triangles[i].vertex_indices[1] = definition->height * (x + 1) + y + 1;
					triangles[i].vertex_indices[2] = definition->height * (x + 1) + y;
					i++;
					break;

				case _tesselate_none:
					break;

				default:
					match_vassert(THIS_FILE, 784, FALSE, NULL);
				}
			}
		}

		rasterizer_dynamic_triangles_unlock(dynamic_triangle_buffer_index);
		rasterizer_dynamic_vertices_unlock(dynamic_vertex_buffer_index);

		{
			struct shader *shader = (struct shader *)tag_get('shdr', shader_index);
			struct flag_vertex_datum *corner00 = flag_datum_get_vertex(flag, definition, 0, 0);
			struct flag_vertex_datum *corner10 = flag_datum_get_vertex(flag, definition, definition->width - 1, 0);
			struct flag_vertex_datum *corner01 = flag_datum_get_vertex(flag, definition, 0, definition->height - 1);
			struct flag_vertex_datum *corner11 = flag_datum_get_vertex(flag, definition, definition->width - 1, definition->height - 1);
			struct rasterizer_model_begin_parameters parameters;
			real_point3d centroid;

			centroid.x = (corner11->p.x + corner01->p.x + corner10->p.x + corner00->p.x) * 0.25f;
			centroid.y = (corner11->p.y + corner01->p.y + corner10->p.y + corner00->p.y) * 0.25f;
			centroid.z = (corner11->p.z + corner01->p.z + corner10->p.z + corner00->p.z) * 0.25f;

			csmemset(&parameters, 0, sizeof(parameters));
			parameters.unique_id = 1;
			parameters.skinning.node_matrices = (real_matrix4x3 *)global_identity4x3;
			parameters.skinning.node_matrix_count = 1;
			parameters.lighting = *lighting;
			parameters.animation = *animation;
			parameters.centroid = centroid;
			parameters.base_map_scale.i = parameters.base_map_scale.j = 1.0f;

			rasterizer_profile_enable(FALSE);
			rasterizer_models_begin(FALSE);
			rasterizer_model_begin(&parameters, FALSE);

			if (shader_type_is_transparent(shader->base.type))
			{
				rasterizer_model_transparent_geometry_submit(shader, 0, NULL, dynamic_triangle_buffer_index, i, NULL, dynamic_vertex_buffer_index, &centroid, NULL);
			}
			else
			{
				rasterizer_model_draw(shader, 0, NULL, dynamic_triangle_buffer_index, i, NULL, dynamic_vertex_buffer_index);
			}

			rasterizer_model_end();
			rasterizer_models_end();
			rasterizer_profile_enable(TRUE);
		}

		rasterizer_dynamic_triangles_delete(dynamic_triangle_buffer_index);
		rasterizer_dynamic_vertices_delete(dynamic_vertex_buffer_index);
	}

	rasterizer_profile_lock_end();
}

long flag_new(
	long definition_index)
{
	struct scenario *scenario = global_scenario_get();
	long flag_index = NONE;

	if (definition_index != NONE)
	{
		struct flag_definition *definition = flag_definition_get(definition_index);

		flag_index = datum_new(flag_data);

		if (flag_index != NONE)
		{
			struct flag_datum *flag = flag_get(flag_index);
			short x;
			short y;

			if (definition->width * definition->height < MAXIMUM_FLAG_VERTEX_AREA &&
				definition->width < MAXIMUM_FLAG_HEIGHT &&
				definition->shader_blue.index != NONE)
			{
				flag->error = FALSE;
				flag->initialized = FALSE;
				flag->object_index = NONE;
				flag->definition_index = definition_index;
				flag->first_attachment.x = flag->first_attachment.y = flag->first_attachment.z = 0.0f;

				for (x = 0; x < definition->width; x++)
				{
					for (y = 0; y < definition->height; y++)
					{
						struct flag_vertex_datum *vertex = flag_datum_get_vertex(flag, definition, x, y);

						vertex->p = *global_origin3d;
						vertex->v = *global_zero_vector3d;

						if (x < definition->width - 1 && y < definition->height - 1)
						{
							flag_datum_get_cell(flag, definition, x, y)->tesselation = _tesselate_both;
						}
					}
				}

				flag_set_attachment_shape(definition, flag);
				flag_set_trailing_shape(definition, flag);
			}
			else
			{
				flag->error = TRUE;
			}
		}
	}

	return flag_index;
}

void flag_render(
	long object_index,
	long flag_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation)
{
	struct object_datum *object = object_get(object_index);
	struct flag_datum *flag = flag_get(flag_index);
	struct flag_definition *definition = flag_definition_get(flag->definition_index);

	flag->object_index = object_index;

	if (flag->updates_since_last_render > FLAG_RENDER_CATCH_UP_UPDATE_THRESHOLD || !flag->initialized)
	{
		flag_update(flag, definition, FLAG_RENDER_CATCH_UP_DT);
		flag->initialized = TRUE;
	}

	flag->updates_since_last_render = 0;

	if (!flag->error)
	{
		flag_render_proper(flag, definition, lighting, animation);
	}
}

void flags_update(
	real dt)
{
	long flag_index;

	for (flag_index = data_next_index(flag_data, NONE); flag_index != NONE; flag_index = data_next_index(flag_data, flag_index))
	{
		struct flag_datum *flag = flag_get(flag_index);
		struct flag_definition *definition = flag_definition_get(flag->definition_index);

		flag->updates_since_last_render++;

		if (flag->object_index != NONE && flag->updates_since_last_render < FLAG_RENDER_CATCH_UP_UPDATE_THRESHOLD && dt != 0.0f)
		{
			flag_update(flag, definition, dt);
		}
	}
}
