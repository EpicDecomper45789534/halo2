/* BIPED_LIMP_NOODLE.C */

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_features.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/biped_limp_noodle.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\units\\biped_limp_noodle.c"

enum
{
	MAXIMUM_LIMP_NOODLE_RELAXATION_ITERATIONS = 20,
	MAXIMUM_LIMP_NOODLE_NODES = 64,
	NUMBER_OF_LIMP_NOODLE_PASSES = 4,
	MAXIMUM_LIMP_NOODLE_COLLISIONS = 10,
	_limp_noodle_collision_flags = 0xc0a8
};

enum
{
	_limp_node_hinge_bit = 1,
	_limp_node_rigid_bit
};

/* ---------- prototypes */

static boolean biped_limp_noodle_valid_joint_rotation(long biped_index, long node_index, real_matrix4x3 *node_matrices, real_point3d *new_position, real_point3d *position, unsigned long *valid_nodes);
static void biped_limp_noodle_move_relax_and_constrain_positions(long biped_index, real_matrix4x3 *node_matrices);
void validate_real_vector3d_axes3(real_vector3d *forward, real_vector3d *left, real_vector3d *up);
static void biped_limp_noodle_adjust_orientations(long biped_index, real_matrix4x3 *node_matrices, long node_count, real_point3d *old_positions);

/* ---------- globals */

static struct collision_feature_list limp_noodle_features;
static real_point3d limp_noodle_old_positions[MAXIMUM_LIMP_NOODLE_NODES];

/* ---------- code */

long biped_limp_noodle_get_max_relaxation_iterations(
	long biped_index)
{
	return MAXIMUM_LIMP_NOODLE_RELAXATION_ITERATIONS;
}

static boolean biped_limp_noodle_valid_joint_rotation(
	long biped_index,
	long node_index,
	real_matrix4x3 *node_matrices,
	real_point3d *new_position,
	real_point3d *position,
	unsigned long *valid_nodes)
{
	boolean result = FALSE;
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	struct animation_graph *graph = (struct animation_graph *)tag_get('antr', biped_definition->object.animation_graph.index);
	struct animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->nodes, node_index, struct animation_graph_node);
	struct animation_graph_node *parent_node = TAG_BLOCK_GET_ELEMENT(&graph->nodes, node->parent_node_index, struct animation_graph_node);
	real radius = graph->limp_body_node_collision_radius;

	if (realcmp(radius, 0.0f) || radius < 0.0f || radius > 0.07f)
	{
		radius = 0.03f;
	}

	if (node->parent_node_index != 0 && !TEST_FLAG(parent_node->flags, _limp_node_rigid_bit))
	{
		real_vector3d old_vector;
		real_vector3d new_vector;
		real_vector3d axis;
		real cosine_angle;

		vector_from_points3d(&node_matrices[node->parent_node_index].position, &node_matrices[node_index].position, &old_vector);
		vector_from_points3d(&node_matrices[node->parent_node_index].position, new_position, &new_vector);
		normalize3d(&old_vector);
		normalize3d(&new_vector);
		cross_product3d(&old_vector, &new_vector, &axis);
		normalize3d(&axis);
		cosine_angle = dot_product3d(&old_vector, &new_vector);

		if (!realcmp(cosine_angle, 1.0f))
		{
			real angle = (real)acos(cosine_angle);
			real_matrix4x3 inverse;
			real_matrix4x3 parent_inverse;
			real_vector3d local_axis;
			real_vector3d forward;

			matrix4x3_inverse(&node_matrices[node->parent_node_index], &inverse);
			matrix4x3_inverse(&node_matrices[parent_node->parent_node_index], &parent_inverse);
			matrix4x3_transform_vector(&inverse, &axis, &local_axis);
			forward = node_matrices[node->parent_node_index].forward;
			matrix4x3_transform_vector(&parent_inverse, &forward, &forward);

			if (TEST_FLAG(parent_node->flags, _limp_node_hinge_bit))
			{
				real_vector3d hinge_normal = node_matrices[node->parent_node_index].up;
				real_plane3d plane;
				real_point3d projected_position;
				real_vector3d projected_vector;
				real_vector3d local_vector;

				plane3d_from_point_and_normal(&plane, &node_matrices[node->parent_node_index].position, &hinge_normal);
				point_from_line3d(new_position, &hinge_normal, plane3d_distance_to_point(&plane, new_position) * -1.0f, &projected_position);
				match_assert(THIS_FILE, 231, realcmp(plane3d_distance_to_point(&plane, &projected_position), 0.0f));
				vector_from_points3d(&node_matrices[node->parent_node_index].position, &projected_position, &projected_vector);
				normalize3d(&projected_vector);
				matrix4x3_transform_vector(&inverse, &projected_vector, &local_vector);

				if (!realcmp(dot_product3d(&local_vector, &parent_node->base_vector), 1.0f))
				{
					BIT_VECTOR_SET_FLAG(valid_nodes, node_index, TRUE);
					if (position->z >= projected_position.z && !collision_test_sphere(&projected_position, radius, biped_index))
					{
						*position = projected_position;
						result = TRUE;
					}
				}
			}
			else
			{
				real cosine_limit;

				rotate_vector_about_axis(&forward, &local_axis, (real)sin(angle), cosine_angle);
				cosine_limit = dot_product3d(&forward, &parent_node->base_vector);
				if (!realcmp(cosine_limit, 1.0f))
				{
					if (parent_node->range > (real)fabs(acos(cosine_limit)))
					{
						if (position->z > new_position->z)
						{
							result = TRUE;
							BIT_VECTOR_SET_FLAG(valid_nodes, node_index, TRUE);
							*position = *new_position;
						}
					}
				}
			}
		}
	}

	if (TEST_FLAG(parent_node->flags, _limp_node_rigid_bit) || !result)
	{
		if (BIT_VECTOR_TEST_FLAG(valid_nodes, node->parent_node_index) && position->z > new_position->z)
		{
			BIT_VECTOR_SET_FLAG(valid_nodes, node_index, TRUE);
			*position = *new_position;
		}

		return TRUE;
	}

	return result;
}

static void biped_limp_noodle_move_relax_and_constrain_positions(
	long biped_index,
	real_matrix4x3 *node_matrices)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	struct animation_graph *graph = (struct animation_graph *)tag_get('antr', biped_definition->object.animation_graph.index);
	real radius = graph->limp_body_node_collision_radius;

	collision_log_begin_user(THIS_FILE, 319, _collision_user_limp_body_physics);

	if (realcmp(radius, 0.0f) || radius < 0.0f || radius > 0.07f)
	{
		radius = 0.03f;
	}

	if (biped->biped.limp_body_max_relaxation_iterations > 0 && biped->biped.limp_body_max_relaxation_iterations < 30)
	{
		real fraction = (real)(biped->biped.limp_body_current_relaxation_iterations + 1) / (real)biped->biped.limp_body_max_relaxation_iterations;

		if (!realcmp(fraction, 0.0f) && biped->biped.limp_body_current_relaxation_iterations < biped->biped.limp_body_max_relaxation_iterations)
		{
			struct collision_plane collisions[MAXIMUM_LIMP_NOODLE_COLLISIONS];
			unsigned long valid_nodes[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_LIMP_NOODLE_NODES)];
			long pass;

			collision_get_features_in_sphere(_limp_noodle_collision_flags, &biped->object.position, biped->object.bounding_sphere_radius + 0.0625f, 0.0f, radius, biped_index, &limp_noodle_features);
			csmemset(valid_nodes, 0, sizeof(valid_nodes));

			for (pass = 0; pass < NUMBER_OF_LIMP_NOODLE_PASSES; pass++)
			{
				short queue[MAXIMUM_LIMP_NOODLE_NODES];
				short head = 0;
				short tail = 1;

				queue[0] = 0;
				do
				{
					short node_index = queue[head++];
					struct animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->nodes, node_index, struct animation_graph_node);

					if (node_index != 0)
					{
						real_vector3d velocity;
						real_vector3d vector;
						real_point3d *position;
						real_point3d *parent_position;

						velocity.k = fraction * -(9.78f / 304.8f);
						velocity.i = 0.0f;
						velocity.j = 0.0f;
						position = &node_matrices[node_index].position;
						parent_position = &node_matrices[node->parent_node_index].position;
						vector_from_points3d(parent_position, position, &vector);

						if (pass == 0 && !collision_test_sphere(position, radius, biped_index))
						{
							real_vector3d new_velocity;
							real_point3d new_position;

							collision_move_point(position, &velocity, &limp_noodle_features, &new_position, &new_velocity, 3, collisions);
							if (realcmp(new_velocity.i, 0.0f) && realcmp(new_velocity.j, 0.0f))
							{
								biped_limp_noodle_valid_joint_rotation(biped_index, node_index, node_matrices, &new_position, position, valid_nodes);
							}
						}

						vector_from_points3d(parent_position, position, &vector);

						{
							struct collision_result collision;
							real_point3d point;

							point_from_line3d(parent_position, &vector, -0.015f, &point);
							scale_vector3d(&vector, 1.03f, &vector);
							if (collision_test_vector(_limp_noodle_collision_flags, &point, &vector, biped_index, &collision))
							{
								boolean inside[2];
								short inside_count;

								inside[0] = collision_test_sphere(position, 0.03f, biped_index);
								inside[1] = collision_test_sphere(parent_position, 0.03f, biped_index);
								inside_count = inside[0] + inside[1];
								if (inside_count)
								{
									real t[2];
									long i;

									if (inside_count == 2)
									{
										for (i = 0; i < 2; i++)
										{
											t[i] = -plane3d_distance_to_point(&collision.plane, i ? parent_position : position) / magnitude_squared3d(&collision.plane.n);
											if (t[i] != 0.0f)
											{
												t[i] += radius * 2.5f;
											}
										}
									}
									else
									{
										for (i = 0; i < 2; i++)
										{
											if (inside[i])
											{
												t[i] = -(plane3d_distance_to_point(&collision.plane, i ? parent_position : position) / magnitude_squared3d(&collision.plane.n));
												if (t[i] != 0.0f)
												{
													t[i] += radius * 2.5f;
												}
											}
											else
											{
												t[i] = 0.0f;
											}
										}
									}

									for (i = 0; i < 2; i++)
									{
										if (!realcmp(t[i], 0.0f))
										{
											point_from_line3d(i ? parent_position : position, &collision.plane.n, fraction * t[i], i ? parent_position : position);
										}
									}
								}
							}
						}

						vector_from_points3d(parent_position, position, &vector);

						{
							struct model *model = (struct model *)tag_get('mode', biped_definition->object.model.index);
							struct model_node *model_node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);
							real distance = model_node->node_distance_from_parent;
							real length = distance3d(position, parent_position);

							if (distance > 0.0f && distance <= 10.0f && length >= 0.0f && length < 20.0f)
							{
								if (!realcmp(length, 0.0f) && !realcmp(distance, 0.0f) && distance != length && !realcmp(length, 0.0f))
								{
									real stretch = (distance - length) / length;
		
									if (node->parent_node_index != 0)
									{
										stretch *= 0.5f;
										scale_vector3d(&vector, -stretch, &velocity);
										collision_move_point(parent_position, &velocity, &limp_noodle_features, parent_position, &velocity, 3, collisions);
										scale_vector3d(&vector, stretch, &velocity);
										collision_move_point(position, &velocity, &limp_noodle_features, position, &velocity, 3, collisions);
									}
									else
									{
										scale_vector3d(&vector, stretch, &velocity);
										if (!collision_test_sphere(position, radius, biped_index))
										{
											collision_move_point(position, &velocity, &limp_noodle_features, position, &velocity, 3, collisions);
										}
									}
								}
							}
						}
					}

					if (node->next_sibling_node_index != NONE)
					{
						queue[tail++] = node->next_sibling_node_index;
					}
					if (node->first_child_node_index != NONE)
					{
						queue[tail++] = node->first_child_node_index;
					}
				}
				while (head != tail);
			}
		}
	}

	collision_log_end_user(THIS_FILE, 530);
}

void validate_real_vector3d_axes3(
	real_vector3d *forward,
	real_vector3d *left,
	real_vector3d *up)
{
	match_assert(THIS_FILE, 535, forward); match_assert(THIS_FILE, 535, left); match_assert(THIS_FILE, 535, up);

	if (normalize3d(forward) == 0.0f)
	{
		*forward = *global_forward3d;
	}

	if (normalize3d(up) == 0.0f)
	{
		*up = *global_up3d;
	}

	cross_product3d(up, forward, left);
	if (normalize3d(left) == 0.0f)
	{
		*left = *global_left3d;
	}

	cross_product3d(forward, left, up);
	if (normalize3d(up) == 0.0f)
	{
		*up = *global_up3d;
	}

	cross_product3d(up, forward, left);
	if (normalize3d(left) == 0.0f)
	{
		*left = *global_left3d;
	}
}

static void biped_limp_noodle_adjust_orientations(
	long biped_index,
	real_matrix4x3 *node_matrices,
	long node_count,
	real_point3d *old_positions)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	struct animation_graph *graph = (struct animation_graph *)tag_get('antr', biped_definition->object.animation_graph.index);
	long node_index;

	for (node_index = 0; node_index < graph->nodes.count; node_index++)
	{
		if (node_index != 0)
		{
			struct animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->nodes, node_index, struct animation_graph_node);

			if (!TEST_FLAG(TAG_BLOCK_GET_ELEMENT(&graph->nodes, node->parent_node_index, struct animation_graph_node)->flags, _limp_node_rigid_bit))
			{
				real_vector3d old_vector;
				real_vector3d new_vector;
				real_vector3d axis;
				real cosine_angle;

				vector_from_points3d(&old_positions[node->parent_node_index], &old_positions[node_index], &old_vector);
				vector_from_points3d(&node_matrices[node->parent_node_index].position, &node_matrices[node_index].position, &new_vector);
				normalize3d(&old_vector);
				normalize3d(&new_vector);
				cross_product3d(&old_vector, &new_vector, &axis);
				normalize3d(&axis);
				cosine_angle = dot_product3d(&old_vector, &new_vector);

				if (!realcmp(cosine_angle, 1.0f))
				{
					real angle = (real)acos(cosine_angle);

					if (!realcmp(angle, 0.0f) && fabs(angle) < _pi / 4.0f)
					{
						real sine_angle;

						if (!valid_real_vector3d_axes3(&node_matrices[node->parent_node_index].forward, &node_matrices[node->parent_node_index].left, &node_matrices[node->parent_node_index].up))
						{
							validate_real_vector3d_axes3(&node_matrices[node->parent_node_index].forward, &node_matrices[node->parent_node_index].left, &node_matrices[node->parent_node_index].up);
						}

						sine_angle = (real)sin(angle);
						rotate_vector_about_axis(&node_matrices[node->parent_node_index].forward, &axis, sine_angle, cosine_angle);
						rotate_vector_about_axis(&node_matrices[node->parent_node_index].up, &axis, sine_angle, cosine_angle);
						normalize3d(&node_matrices[node->parent_node_index].forward);
						normalize3d(&node_matrices[node->parent_node_index].up);
						cross_product3d(&node_matrices[node->parent_node_index].up, &node_matrices[node->parent_node_index].forward, &node_matrices[node->parent_node_index].left);
						normalize3d(&node_matrices[node->parent_node_index].left);

						if (!valid_real_vector3d_axes3(&node_matrices[node->parent_node_index].forward, &node_matrices[node->parent_node_index].left, &node_matrices[node->parent_node_index].up))
						{
							validate_real_vector3d_axes3(&node_matrices[node->parent_node_index].forward, &node_matrices[node->parent_node_index].left, &node_matrices[node->parent_node_index].up);
						}
					}
				}
			}
		}
	}
}

boolean biped_limp_noodle_relax_nodes_onto_environment(
	long biped_index)
{
	struct biped_datum *biped = biped_get(biped_index);
	struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);
	struct animation_graph *graph = (struct animation_graph *)tag_get('antr', biped_definition->object.animation_graph.index);
	real_matrix4x3 *node_matrices = (real_matrix4x3 *)object_header_block_get(biped_index, &object_get(biped_index)->object.node_matrices);
	boolean done = biped->biped.limp_body_current_relaxation_iterations >= biped->biped.limp_body_max_relaxation_iterations;

	if (!done)
	{
		long node_index;

		for (node_index = 0; node_index < graph->nodes.count; node_index++)
		{
			limp_noodle_old_positions[node_index] = node_matrices[node_index].position;
		}

		biped_limp_noodle_move_relax_and_constrain_positions(biped_index, node_matrices);
		biped_limp_noodle_adjust_orientations(biped_index, node_matrices, graph->nodes.count, limp_noodle_old_positions);

		if (biped->biped.limp_body_current_relaxation_iterations < 127)
		{
			biped->biped.limp_body_current_relaxation_iterations++;
		}
	}

	return done;
}
