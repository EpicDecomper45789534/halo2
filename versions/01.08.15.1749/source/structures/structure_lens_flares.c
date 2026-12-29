/* ---------- headers */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "cseries/sort.h"
#include "math/geometry.h"
#include "math/real_math.h"
#include "math/connected_geometry.h"
#include "memory/array.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "rasterizer/rasterizer_geometry.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lens_flares.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\structures\\structure_lens_flares.c"

enum
{
	MAXIMUM_TRIANGLES_PER_CONNECTED_GEOMETRY_COPLANAR_GROUP = 20000,
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3
};

#define MAXIMUM_LENS_FLARE_MARKER_POINTS (MAXIMUM_TRIANGLES_PER_CONNECTED_GEOMETRY_COPLANAR_GROUP*NUMBER_OF_VERTICES_PER_TRIANGLE)

/* ---------- types */

struct temp_marker
{
	struct structure_lens_flare_marker marker;
	short cluster_index;
};

/* ---------- prototypes */

static int __cdecl compare_temp_markers(void const *a, void const *b);

/* ---------- code */

static int __cdecl compare_temp_markers(
	void const *a,
	void const *b)
{
	return ((struct temp_marker const *)a)->cluster_index > ((struct temp_marker const *)b)->cluster_index ? 1 : -1;
}

long cluster_index_from_point(
	struct structure_bsp const *structure_bsp,
	real_point3d const *point)
{
	long leaf_index = bsp3d_test_point(&TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, struct collision_bsp)->bsp3d, 0, point);
	long cluster_index = NONE;

	if (leaf_index != NONE)
	{
		cluster_index = TAG_BLOCK_GET_ELEMENT(&structure_bsp->leaves, leaf_index & LONG_MAX, struct structure_leaf)->cluster_index;
	}

	return cluster_index;
}

boolean build_structure_lens_flares(
	struct structure_bsp *structure_bsp)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 66, structure_bsp);

	fprintf(stdout, "building structure lens flares...");
	fflush(stdout);

	if (tag_block_resize(&structure_bsp->lens_flares, 0) && tag_block_resize(&structure_bsp->lens_flare_markers, 0))
	{
		real_point2d *projected_points = (real_point2d *)match_malloc(THIS_FILE, 73, MAXIMUM_LENS_FLARE_MARKER_POINTS*sizeof(real_point2d));
		real_point3d *points = (real_point3d *)match_malloc(THIS_FILE, 74, MAXIMUM_LENS_FLARE_MARKER_POINTS*sizeof(real_point3d));
		short *hull_indices = (short *)match_malloc(THIS_FILE, 75, MAXIMUM_LENS_FLARE_MARKER_POINTS*sizeof(short));

		if (structure_bsp && projected_points && points && hull_indices)
		{
			short lightmap_index;
			struct temp_marker *temp_markers;
			short cluster_index;

			for (cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
			{
				TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster)->first_lens_flare_marker_index = 0;
				TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster)->lens_flare_marker_count = 0;
			}

			for (lightmap_index = 0; lightmap_index < structure_bsp->lightmaps.count; lightmap_index++)
			{
				struct structure_lightmap *lightmap = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lightmaps, lightmap_index, struct structure_lightmap);
				short material_index;

				for (material_index = 0; material_index < lightmap->materials.count; material_index++)
				{
					struct structure_material *material = TAG_BLOCK_GET_ELEMENT(&lightmap->materials, material_index, struct structure_material);

					if (material->shader.index != NONE)
					{
						struct shader *shader = (struct shader *)tag_get('shdr', material->shader.index);
						struct tag_reference *lens_flare = NULL;
						real lens_flare_spacing;

						switch (shader->base.type)
						{
						case _shader_type_environment:
							lens_flare = &((struct shader_environment *)shader_get_and_verify_type(shader, _shader_type_environment))->environment.lens_flare;
							lens_flare_spacing = ((struct shader_environment *)shader_get_and_verify_type(shader, _shader_type_environment))->environment.lens_flare_spacing;
							break;
						case _shader_type_transparent_generic:
							lens_flare = &((struct shader_transparent_generic *)shader_get_and_verify_type(shader, _shader_type_transparent_generic))->generic.lens_flare;
							lens_flare_spacing = ((struct shader_transparent_generic *)shader_get_and_verify_type(shader, _shader_type_transparent_generic))->generic.lens_flare_spacing;
							break;
						case _shader_type_transparent_chicago:
							lens_flare = &((struct shader_transparent_chicago *)shader_get_and_verify_type(shader, _shader_type_transparent_chicago))->chicago.lens_flare;
							lens_flare_spacing = ((struct shader_transparent_chicago *)shader_get_and_verify_type(shader, _shader_type_transparent_chicago))->chicago.lens_flare_spacing;
							break;
						}

						if (lens_flare && lens_flare->index != NONE)
						{
							short lens_flare_index;

							for (lens_flare_index = 0; lens_flare_index < structure_bsp->lens_flares.count; lens_flare_index++)
							{
								if (lens_flare->index == TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flares, lens_flare_index, struct structure_lens_flare)->lens_flare.index)
								{
									break;
								}
							}

							if (lens_flare_index == structure_bsp->lens_flares.count)
							{
								if (structure_bsp->lens_flares.count < MAXIMUM_LENS_FLARES_PER_STRUCTURE)
								{
									struct structure_lens_flare *structure_lens_flare = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flares, tag_block_add_element(&structure_bsp->lens_flares), struct structure_lens_flare);

									tag_reference_set(&structure_lens_flare->lens_flare, lens_flare->group_tag, lens_flare->name);
									structure_lens_flare->lens_flare.index = lens_flare->index;
								}
								else
								{
									error(_error_silent, "### WARNING failed to add lens flare to structure_bsp (max=#%d)", MAXIMUM_LENS_FLARES_PER_STRUCTURE);
									lens_flare_index = NONE;
								}
							}

							if (lens_flare_index != NONE)
							{
								struct environment_vertex_uncompressed *vertices = (struct environment_vertex_uncompressed *)material->uncompressed_vertex_data.address;
								struct connected_geometry geometry;
								long surface_index;
								long group_count;
								long group_index;

								connected_geometry_new(&geometry);

								for (surface_index = 0; surface_index < material->surface_count; surface_index++)
								{
									struct structure_surface *surface = TAG_BLOCK_GET_ELEMENT(&structure_bsp->surfaces, material->first_surface_index + surface_index, struct structure_surface);

									match_assert(THIS_FILE, 178, surface->vertex_indices[0]>=0 && surface->vertex_indices[0]<material->vertices.count);
									match_assert(THIS_FILE, 179, surface->vertex_indices[1]>=0 && surface->vertex_indices[1]<material->vertices.count);
									match_assert(THIS_FILE, 180, surface->vertex_indices[2]>=0 && surface->vertex_indices[2]<material->vertices.count);

									connected_geometry_add_triangle(&geometry,
										&vertices[surface->vertex_indices[0]].position,
										&vertices[surface->vertex_indices[1]].position,
										&vertices[surface->vertex_indices[2]].position,
										FALSE);
								}

								group_count = connected_geometry_group_coplanar(&geometry);

								for (group_index = 0; group_index < group_count; group_index++)
								{
									real_plane3d plane;
									short projection;
									boolean projection_sign;
									short point_count = 0;
									short hull_count;
									short triangle_index;

									for (triangle_index = 0; triangle_index < geometry.triangles.count; triangle_index++)
									{
										struct connected_triangle *triangle = (struct connected_triangle *)dynamic_array_get_element(&geometry.triangles, triangle_index, sizeof(struct connected_triangle));

										if (triangle->group_index == group_index)
										{
											real_point3d *point0 = (real_point3d *)dynamic_array_get_element(&geometry.vertices,
												((struct connected_edge *)dynamic_array_get_element(&geometry.edges, triangle->edge_designators[0] & LONG_MAX, sizeof(struct connected_edge)))->vertex_indices[(triangle->edge_designators[0] & LONG_MIN) != 0],
												sizeof(real_point3d));
											real_point3d *point1 = (real_point3d *)dynamic_array_get_element(&geometry.vertices,
												((struct connected_edge *)dynamic_array_get_element(&geometry.edges, triangle->edge_designators[1] & LONG_MAX, sizeof(struct connected_edge)))->vertex_indices[(triangle->edge_designators[1] & LONG_MIN) != 0],
												sizeof(real_point3d));
											real_point3d *point2 = (real_point3d *)dynamic_array_get_element(&geometry.vertices,
												((struct connected_edge *)dynamic_array_get_element(&geometry.edges, triangle->edge_designators[2] & LONG_MAX, sizeof(struct connected_edge)))->vertex_indices[(triangle->edge_designators[2] & LONG_MIN) != 0],
												sizeof(real_point3d));

											if (point_count == 0)
											{
												plane3d_from_points(&plane, point2, point1, point0);
												projection = projection_from_vector3d(&plane.n);
												projection_sign = projection_sign_from_vector3d(&plane.n, projection);
											}

											match_assert(THIS_FILE, 216, point_count+2<MAXIMUM_TRIANGLES_PER_CONNECTED_GEOMETRY_COPLANAR_GROUP*NUMBER_OF_VERTICES_PER_TRIANGLE);

											points[point_count] = *point0;
											points[point_count + 1] = *point1;
											points[point_count + 2] = *point2;
											project_point3d(point0, projection, projection_sign, &projected_points[point_count]);
											project_point3d(point1, projection, projection_sign, &projected_points[point_count + 1]);
											project_point3d(point2, projection, projection_sign, &projected_points[point_count + 2]);
											point_count += 3;
										}
									}

									hull_count = convex_hull2d(point_count, projected_points, hull_indices);

									if (hull_count >= 3)
									{
										real_point3d centroid = *global_origin3d;
										real_vector3d tangent;
										real_vector3d binormal;
										real_rectangle2d bounds;
										rectangle2d cells;
										real tangent_offset;
										real binormal_offset;
										real scale;
										short point_index;
										short x;
										short y;

										for (point_index = 0; point_index < hull_count; point_index++)
										{
											centroid.x += points[hull_indices[point_index]].x;
											centroid.y += points[hull_indices[point_index]].y;
											centroid.z += points[hull_indices[point_index]].z;
										}

										scale = 1.0f / hull_count;
										centroid.x *= scale;
										centroid.y *= scale;
										centroid.z *= scale;

										vector_from_points3d(&points[0], &points[1], &tangent);
										normalize3d(&tangent);
										cross_product3d(&plane.n, &tangent, &binormal);

										tangent_offset = dot_product3d(&tangent, (real_vector3d const *)&centroid);
										binormal_offset = dot_product3d(&binormal, (real_vector3d const *)&centroid);

										bounds.x0 = bounds.x1 = dot_product3d(&tangent, (real_vector3d const *)&points[hull_indices[0]]) - tangent_offset;
										bounds.y0 = bounds.y1 = dot_product3d(&binormal, (real_vector3d const *)&points[hull_indices[0]]) - binormal_offset;

										for (point_index = 0; point_index < hull_count; point_index++)
										{
											real_vector3d const *point = (real_vector3d const *)&points[hull_indices[point_index]];
											real u = dot_product3d(&tangent, point) - tangent_offset;
											real v = dot_product3d(&binormal, point) - binormal_offset;

											if (!(u > bounds.x0))
											{
												bounds.x0 = u;
											}

											if (!(v > bounds.y0))
											{
												bounds.y0 = v;
											}

											if (u > bounds.x1)
											{
												bounds.x1 = u;
											}

											if (v > bounds.y1)
											{
												bounds.y1 = v;
											}
										}

										if (lens_flare_spacing != 0.0f)
										{
											real one_over_spacing = 1.0f / lens_flare_spacing;

											cells.x0 = (short)fast_ftol((real)ceil(PIN(one_over_spacing * bounds.x0, -1000.0f, 1000.0f)));
											cells.y0 = (short)fast_ftol((real)ceil(PIN(one_over_spacing * bounds.y0, -1000.0f, 1000.0f)));
											cells.x1 = (short)fast_ftol((real)floor(PIN(one_over_spacing * bounds.x1, -1000.0f, 1000.0f)));
											cells.y1 = (short)fast_ftol((real)floor(PIN(one_over_spacing * bounds.y1, -1000.0f, 1000.0f)));
										}
										else
										{
											cells.x0 = cells.y0 = cells.x1 = cells.y1 = 0;
										}

										for (y = cells.y0; y <= cells.y1; y++)
										{
											for (x = cells.x0; x <= cells.x1; x++)
											{
												real_point3d position;
												real_point2d projected_position;

												position = centroid;
												point_from_line3d(&position, &tangent, x * lens_flare_spacing, &position);
												point_from_line3d(&position, &binormal, y * lens_flare_spacing, &position);
												project_point3d(&position, projection, projection_sign, &projected_position);

												if (convex_hull2d_test_point_indexed(hull_count, hull_indices, projected_points, &projected_position, 0.0f))
												{
													long marker_index = tag_block_add_element(&structure_bsp->lens_flare_markers);

													if (marker_index != NONE)
													{
														struct structure_lens_flare_marker *marker = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flare_markers, marker_index, struct structure_lens_flare_marker);

														marker->position = position;
														marker->direction[0] = (char)fast_ftol((real)floor(plane.n.i * 127.5f));
														marker->direction[1] = (char)fast_ftol((real)floor(plane.n.j * 127.5f));
														marker->direction[2] = (char)fast_ftol((real)floor(plane.n.k * 127.5f));
														marker->lens_flare_index = (char)lens_flare_index;
													}
													else
													{
														error(_error_silent, "### WARNING failed to add lens flare marker to structure_bsp (max=#%d)", MAXIMUM_LENS_FLARE_MARKERS_PER_STRUCTURE);
													}
												}
											}
										}
									}
								}

								connected_geometry_delete(&geometry);
							}
							else
							{
								error(_error_silent, "### WARNING failed to add lens flare to structure_bsp (max=#%d)", MAXIMUM_LENS_FLARES_PER_STRUCTURE);
							}
						}
					}
				}
			}

			temp_markers = (struct temp_marker *)match_malloc(THIS_FILE, 361, structure_bsp->lens_flare_markers.count * sizeof(struct temp_marker));

			if (temp_markers)
			{
				long output_count = 0;
				short cluster_index = NONE;
				long marker_index;

				for (marker_index = 0; marker_index < structure_bsp->lens_flare_markers.count; marker_index++)
				{
					struct structure_lens_flare_marker *marker = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flare_markers, marker_index, struct structure_lens_flare_marker);
					real_point3d position = marker->position;
					real_vector3d direction;
					real distance;

					set_real_vector3d(&direction,
						marker->direction[0] * (1.0f / 127.0f),
						marker->direction[1] * (1.0f / 127.0f),
						marker->direction[2] * (1.0f / 127.0f));
					distance = 1.0f / 65536.0f;

					csmemcpy(&temp_markers[marker_index].marker, marker, sizeof(struct structure_lens_flare_marker));

					do
					{
						temp_markers[marker_index].cluster_index = (short)cluster_index_from_point(structure_bsp, &position);
						position.x += distance * direction.i;
						position.y += distance * direction.j;
						position.z += distance * direction.k;
						distance += distance;
					}
					while (temp_markers[marker_index].cluster_index == NONE && distance < 1.0f);
				}

				qsort(temp_markers, structure_bsp->lens_flare_markers.count, sizeof(struct temp_marker), compare_temp_markers);

				for (marker_index = 0; marker_index < structure_bsp->lens_flare_markers.count; marker_index++)
				{
					if (temp_markers[marker_index].cluster_index != NONE)
					{
						struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, temp_markers[marker_index].cluster_index, struct structure_cluster);
						struct structure_lens_flare_marker *marker;

						if (cluster_index != temp_markers[marker_index].cluster_index)
						{
							match_assert(THIS_FILE, 413, cluster_index<temp_markers[marker_index].cluster_index);

							cluster_index = temp_markers[marker_index].cluster_index;
							cluster->first_lens_flare_marker_index = (word)output_count;
						}

						marker = TAG_BLOCK_GET_ELEMENT(&structure_bsp->lens_flare_markers, output_count, struct structure_lens_flare_marker);
						csmemcpy(marker, &temp_markers[marker_index].marker, sizeof(struct structure_lens_flare_marker));
						output_count++;
						cluster->lens_flare_marker_count++;
					}
				}

				if (tag_block_resize(&structure_bsp->lens_flare_markers, output_count))
				{
					short cluster_index;

					for (cluster_index = 0; cluster_index < structure_bsp->clusters.count; cluster_index++)
					{
						struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);

						if (cluster->lens_flare_marker_count > 0)
						{
							match_assert(THIS_FILE, 442, cluster->first_lens_flare_marker_index<structure_bsp->lens_flare_markers.count);
							match_assert(THIS_FILE, 443, cluster->first_lens_flare_marker_index+cluster->lens_flare_marker_count<=structure_bsp->lens_flare_markers.count);
						}
					}
				}
				else
				{
					error(_error_silent, "### ERROR failed to resize lens flare marker block");
					success = FALSE;
				}

				match_free(THIS_FILE, 452, temp_markers);
			}
			else
			{
				error(_error_silent, "### ERROR failed to sort lens flare markers by cluster (out of memory)");
				success = FALSE;
			}
		}
		else
		{
			error(_error_silent, "### ERROR failed to allocate temporary buffers for lens flare placement");
			success = FALSE;
		}

		if (projected_points)
		{
			match_free(THIS_FILE, 465, projected_points);
		}

		if (points)
		{
			match_free(THIS_FILE, 466, points);
		}

		if (hull_indices)
		{
			match_free(THIS_FILE, 467, hull_indices);
		}

		if (success)
		{
			fprintf(stdout, "done\r\n");
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to clear lens flares and/or markers from structure_bsp");
		success = FALSE;
	}

	return success;
}

void structure_lens_flares_place(
	void)
{
	build_structure_lens_flares(global_structure_bsp_get());

	return;
}
