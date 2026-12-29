/* ---------- headers */

#include "bitmaps/bitmap_utilities.h"
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "effects/particles.h"
#include "game/game_globals.h"
#include "math/geometry.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\physics\\breakable_surfaces.c"

enum
{
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16,

	BREAKABLE_SURFACE_FLAGS_SIZE = MAXIMUM_BREAKABLE_SURFACES_PER_MAP / CHAR_BITS,

	MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE = 1024
};

/* ---------- types */

struct breakable_surface_globals
{
	boolean enabled;
	byte breakable_surface_flags[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO][BREAKABLE_SURFACE_FLAGS_SIZE];
	struct breakable_surface_datum breakable_surfaces[MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO][MAXIMUM_BREAKABLE_SURFACES_PER_MAP];
};

/* ---------- prototypes */

static void breakable_surface_effect(short breakable_surface_index, struct damage_data const *damage_data, long seed_surface_index);

/* ---------- globals */

static struct breakable_surface_globals *globals;

boolean breakable_surface_effect_enabled = TRUE;

/* ---------- code */

struct breakable_surface_datum *breakable_surface_get(short breakable_surface_index)
{
	match_assert(THIS_FILE, 60, globals);
	match_assert(THIS_FILE, 61, global_structure_bsp_index>=0 && global_structure_bsp_index<MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO);
	match_assert(THIS_FILE, 62, breakable_surface_index>=0 && breakable_surface_index<MAXIMUM_BREAKABLE_SURFACES_PER_MAP);

	return &globals->breakable_surfaces[global_structure_bsp_index][breakable_surface_index];
}

void breakable_surfaces_initialize(void)
{
	match_assert(THIS_FILE, 72, !globals);

	globals = (struct breakable_surface_globals *)game_state_malloc("breakable surface globals", 0, sizeof(struct breakable_surface_globals));
}

void breakable_surfaces_dispose(void)
{
}

void breakable_surfaces_initialize_for_new_map(void)
{
	short bsp_index;

	match_assert(THIS_FILE, 89, globals);

	globals->enabled = TRUE;

	for (bsp_index = 0; bsp_index < MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO; bsp_index++)
	{
		short surface_index;

		csmemset(globals->breakable_surface_flags[bsp_index], NONE, sizeof(globals->breakable_surface_flags[bsp_index]));

		for (surface_index = 0; surface_index < MAXIMUM_BREAKABLE_SURFACES_PER_MAP; surface_index++)
		{
			globals->breakable_surfaces[bsp_index][surface_index].vitality = 1.0f;
		}
	}
}

void breakable_surfaces_dispose_from_old_map(void)
{
}

void breakable_surfaces_enable(boolean enable)
{
	match_assert(THIS_FILE, 120, globals);

	globals->enabled = enable;
}

void breakable_surfaces_reset(void)
{
	breakable_surfaces_initialize_for_new_map();
}

byte *breakable_surface_flags_get(void)
{
	match_assert(THIS_FILE, 125, globals);
	match_assert(THIS_FILE, 126, global_structure_bsp_index>=0 && global_structure_bsp_index<MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO);

	return globals->breakable_surface_flags[global_structure_bsp_index];
}

boolean breakable_surface_extant(short breakable_surface_index)
{
	match_assert(THIS_FILE, 134, breakable_surface_index==NONE || (breakable_surface_index>=0 && breakable_surface_index<MAXIMUM_BREAKABLE_SURFACES_PER_MAP));

	if (breakable_surface_index != NONE && !BIT_VECTOR_TEST_FLAG((unsigned long *)breakable_surface_flags_get(), breakable_surface_index))
	{
		return FALSE;
	}

	return TRUE;
}

void breakable_surface_damage(short breakable_surface_index, struct damage_data const *damage_data, long seed_surface_index)
{
	match_assert(THIS_FILE, 163, globals);

	if (globals->enabled &&
		breakable_surface_index != NONE &&
		damage_data->definition_index != NONE &&
		damage_data->material_type != NONE)
	{
		struct breakable_surface_datum *surface = breakable_surface_get(breakable_surface_index);

		if (surface->vitality > 0.0f)
		{
			struct material_definition *material = scenario_material_definition_get(damage_data->material_type);

			if (material && material->breakable_surface.maximum_vitality > 0.0f)
			{
				struct damage_definition *damage = &damage_effect_definition_get(damage_data->definition_index)->damage;
				real damage_amount = (real_random_range(damage->damage_lower_bound, damage->damage_upper_bound) - damage->damage_minimum) * damage_data->scale + damage->damage_minimum;

				damage_amount *= damage->material_modifiers[damage_data->material_type];
				surface->vitality -= damage_amount / material->breakable_surface.maximum_vitality;

				if (surface->vitality <= 0.0f)
				{
					((unsigned long *)breakable_surface_flags_get())[breakable_surface_index >> LONG_BITS_BITS] &= ~FLAG(breakable_surface_index & (LONG_BITS - 1));
					breakable_surface_effect(breakable_surface_index, damage_data, seed_surface_index);
				}
			}
		}
	}
}

void breakable_surface_damage_area_of_effect(struct damage_data const *damage_data)
{
	struct structure_bsp *structure = global_structure_bsp_get();
	struct damage_effect_definition *definition = damage_effect_definition_get(damage_data->definition_index);

	if (globals->enabled &&
		(definition->damage.damage_lower_bound != 0.0f || definition->damage.damage_upper_bound != 0.0f))
	{
		short breakable_surface_index;
		real radius = definition->cutoff_radius;

		if (radius > 4.0f)
		{
			error(_error_silent, "WARNING: area of effect breakable surface damage with radius %d", radius);
		}

		for (breakable_surface_index = 0; breakable_surface_index < structure->breakable_surfaces.count; breakable_surface_index++)
		{
			if (breakable_surface_extant(breakable_surface_index))
			{
				struct structure_breakable_surface *breakable_surface = TAG_BLOCK_GET_ELEMENT(&structure->breakable_surfaces, breakable_surface_index, struct structure_breakable_surface);
				real sphere_radius = breakable_surface->bounding_radius;

				sphere_radius += radius;

				if (point_in_sphere(&breakable_surface->centroid, &damage_data->epicenter, sphere_radius))
				{
					breakable_surface_get(breakable_surface_index)->vitality = 0.0f;
					((unsigned long *)breakable_surface_flags_get())[breakable_surface_index >> LONG_BITS_BITS] &= ~FLAG(breakable_surface_index & (LONG_BITS - 1));
					breakable_surface_effect(breakable_surface_index, damage_data, breakable_surface->collision_surface_index);
				}
			}
		}
	}
}

static void breakable_surface_effect(short breakable_surface_index, struct damage_data const *damage_data, long seed_surface_index)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	struct collision_bsp *collision_bsp = global_collision_bsp_get();

	match_assert(THIS_FILE, 232, damage_data);

	if (breakable_surface_effect_enabled)
	{
		struct collision_surface const *collision_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, seed_surface_index, struct collision_surface);
		struct structure_collision_material const *collision_material = TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_materials, collision_surface->material_index, struct structure_collision_material);
		struct breakable_surface const *breakable_surface = &TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->materials, collision_material->runtime_physics_material_type, struct material_definition)->breakable_surface;
		long surface_queue[MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE];
		boolean total_bounds_valid = FALSE;
		short surface_queue_read_index = 0;
		short surface_queue_write_index = 0;
		real_rectangle3d total_bounds;

		match_assert(THIS_FILE, 247, collision_surface->breakable_surface_index==breakable_surface_index);

		surface_queue[surface_queue_write_index++] = seed_surface_index;

		while (surface_queue_read_index < surface_queue_write_index)
		{
			real_point2d surface_vertices2d[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
			real_point3d surface_vertices3d[MAXIMUM_VERTICES_PER_COLLISION_SURFACE];
			struct collision_surface const *surface;
			real_plane3d surface_plane;
			real_rectangle2d surface_bounds;
			long surface_index;
			real_plane3d s_plane;
			real_plane3d t_plane;
			real_point3d origin;
			short projection;
			boolean projection_sign;
			short surface_vertex_index;
			long edge_index;
			short particle_effect_index;

			surface_index = surface_queue[surface_queue_read_index++];
			surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, struct collision_surface);

			edge_index = surface->first_edge_index;
			surface_vertex_index = 0;

			bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface->plane_designator, &surface_plane);
			projection = projection_from_vector3d(&surface_plane.n);
			projection_sign = projection_sign_from_vector3d(&surface_plane.n, projection);

			do
			{
				struct collision_edge const *surface_edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, struct collision_edge);
				boolean surface_edge_reversed = surface_edge->surface_indices[1] == surface_index;
				real_point3d const *vertex_point = &TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, surface_edge->vertex_indices[!surface_edge_reversed], struct collision_vertex)->point;
				long neighbor_surface_index = surface_edge->surface_indices[!surface_edge_reversed];
				short surface_queue_index;

				if (surface_vertex_index == 0)
				{
					struct collision_vertex const *next_surface_vertex = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, surface_edge->vertex_indices[surface_edge_reversed], struct collision_vertex);
					real_vector3d t_normal;
					real_vector3d s_normal;

					if (surface_index == seed_surface_index)
					{
						real_point2d temp_2d;

						project_point3d(&damage_data->epicenter, projection, projection_sign, &temp_2d);
						project_point2d(&temp_2d, &surface_plane, projection, projection_sign, &origin);
					}
					else
					{
						origin = *vertex_point;
					}

					vector_from_points3d(vertex_point, &next_surface_vertex->point, &s_normal);
					normalize3d(&s_normal);

					cross_product3d(&s_normal, &surface_plane.n, &t_normal);

					plane3d_from_point_and_normal(&s_plane, &origin, &s_normal);
					plane3d_from_point_and_normal(&t_plane, &origin, &t_normal);

					surface_bounds.x1 = dot_product3d((real_vector3d const *)vertex_point, &s_plane.n) - s_plane.d;
					surface_bounds.x0 = surface_bounds.x1;
					surface_bounds.y1 = dot_product3d((real_vector3d const *)vertex_point, &t_plane.n) - t_plane.d;
					surface_bounds.y0 = surface_bounds.y1;
				}
				else
				{
					real s = dot_product3d((real_vector3d const *)vertex_point, &s_plane.n) - s_plane.d;
					real t = dot_product3d((real_vector3d const *)vertex_point, &t_plane.n) - t_plane.d;

					surface_bounds.x0 = MIN(s, surface_bounds.x0);
					surface_bounds.y0 = MIN(t, surface_bounds.y0);
					surface_bounds.x1 = MAX(s, surface_bounds.x1);
					surface_bounds.y1 = MAX(t, surface_bounds.y1);
				}

				match_assert(THIS_FILE, 329, surface_vertex_index<MAXIMUM_VERTICES_PER_COLLISION_SURFACE);

				surface_vertices3d[surface_vertex_index] = *vertex_point;
				project_point3d(vertex_point, projection, projection_sign, &surface_vertices2d[surface_vertex_index]);

				if (total_bounds_valid)
				{
					total_bounds.x0 = MIN(vertex_point->x, total_bounds.x0);
					total_bounds.y0 = MIN(vertex_point->y, total_bounds.y0);
					total_bounds.z0 = MIN(vertex_point->z, total_bounds.z0);
					total_bounds.x1 = MAX(vertex_point->x, total_bounds.x1);
					total_bounds.y1 = MAX(vertex_point->y, total_bounds.y1);
					total_bounds.z1 = MAX(vertex_point->z, total_bounds.z1);
				}
				else
				{
					total_bounds.x0 = total_bounds.x1 = vertex_point->x;
					total_bounds.y0 = total_bounds.y1 = vertex_point->y;
					total_bounds.z0 = total_bounds.z1 = vertex_point->z;
					total_bounds_valid = TRUE;
				}

				for (surface_queue_index = 0; neighbor_surface_index != NONE && surface_queue_index < surface_queue_write_index; surface_queue_index++)
				{
					if (surface_queue[surface_queue_index] == neighbor_surface_index)
					{
						neighbor_surface_index = NONE;
					}
				}

				if (neighbor_surface_index != NONE)
				{
					struct collision_surface const *shared_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, neighbor_surface_index, struct collision_surface);

					if (shared_surface->breakable_surface_index == breakable_surface_index &&
						shared_surface->material_index == collision_surface->material_index)
					{
						match_assert(THIS_FILE, 369, surface_queue_write_index<MAXIMUM_BREAKABLE_SURFACE_QUEUE_SIZE);
						surface_queue[surface_queue_write_index++] = neighbor_surface_index;
					}
				}

				edge_index = surface_edge->edge_indices[surface_edge_reversed];
				++surface_vertex_index;
			}
			while (edge_index != surface->first_edge_index);

			for (particle_effect_index = 0; particle_effect_index < breakable_surface->particle_effects.count; ++particle_effect_index)
			{
				struct breakable_surface_particle_effect const *particle_effect = TAG_BLOCK_GET_ELEMENT(&breakable_surface->particle_effects, particle_effect_index, struct breakable_surface_particle_effect);

				if (particle_effect->particle.index != NONE)
				{
					rectangle2d bounds;
					short t_index;
					short s_index;

					if (particle_effect->density != 0.0f)
					{
						bounds.x0 = fast_ftol(ceil(PIN(surface_bounds.x0 / particle_effect->density, -1000.0f, 1000.0f)));
						bounds.y0 = fast_ftol(ceil(PIN(surface_bounds.y0 / particle_effect->density, -1000.0f, 1000.0f)));
						bounds.x1 = fast_ftol(floor(PIN(surface_bounds.x1 / particle_effect->density, -1000.0f, 1000.0f)));
						bounds.y1 = fast_ftol(floor(PIN(surface_bounds.y1 / particle_effect->density, -1000.0f, 1000.0f)));
					}
					else
					{
						if (surface_index == seed_surface_index)
						{
							bounds.x0 = bounds.y0 = bounds.x1 = bounds.y1 = 0;
						}
						else
						{
							bounds.x0 = bounds.y0 = 1;
							bounds.x1 = bounds.y1 = 0;
						}
					}

					for (t_index = bounds.y0; t_index <= bounds.y1; ++t_index)
					{
						for (s_index = bounds.x0; s_index <= bounds.x1; ++s_index)
						{
							real_point3d position = origin;
							real_point2d position_2d_test;

							{
								real const k_randomness = 0.75f;
								real_point2d random_offset;

								random_offset.x = real_local_random_range(-k_randomness, k_randomness);
								random_offset.y = real_local_random_range(-k_randomness, k_randomness);

								point_from_line3d(&position, &s_plane.n, ((real)s_index + random_offset.x) * particle_effect->density, &position);
								point_from_line3d(&position, &t_plane.n, ((real)t_index + random_offset.y) * particle_effect->density, &position);
							}

							project_point3d(&position, projection, projection_sign, &position_2d_test);

							if (convex_hull2d_test_point(surface_vertex_index, surface_vertices2d, &position_2d_test, 0.0f))
							{
								struct damage_breaking_effect_definition const *breaking_effect;
								real_vector3d outward_vector;
								real damage_distance;
								struct new_particle_data particle;
								real_vector3d velocity;
								real fraction;

								velocity = *global_zero_vector3d;
								breaking_effect = &damage_effect_definition_get(damage_data->definition_index)->breaking_effect;
								vector_from_points3d(&damage_data->epicenter, &position, &outward_vector);
								damage_distance = normalize3d(&outward_vector);

								if (breaking_effect->outward_radius > 0.0f)
								{
									real outward_scale = PIN(1.0f - damage_distance / breaking_effect->outward_radius, 0.0f, 1.0f);

									if (breaking_effect->outward_exponent != 0.0f)
									{
										outward_scale = pow(outward_scale, breaking_effect->outward_exponent);
									}

									point_from_line3d((real_point3d *)&velocity, &outward_vector, outward_scale * breaking_effect->outward_velocity, (real_point3d *)&velocity);
								}

								if (breaking_effect->forward_radius > 0.0f)
								{
									real forward_scale = PIN(1.0f - damage_distance / breaking_effect->forward_radius, 0.0f, 1.0f);

									if (breaking_effect->forward_exponent != 0.0f)
									{
										forward_scale = pow(forward_scale, breaking_effect->forward_exponent);
									}

									point_from_line3d((real_point3d *)&velocity, &damage_data->direction, forward_scale * breaking_effect->forward_velocity, (real_point3d *)&velocity);
								}

								if (particle_effect->velocity_scale_upper_bound > 0.0f)
								{
									scale_vector3d(&velocity, real_local_random_range(particle_effect->velocity_scale_lower_bound, particle_effect->velocity_scale_upper_bound), &velocity);
								}

								particle.definition_index = particle_effect->particle.index;
								particle.object_index = NONE;
								particle.node_index = NONE;
								particle.local_player_index = NONE;
								particle.attached_to_local_player = FALSE;
								particle.dont_draw_first_person = FALSE;
								particle.dont_draw_third_person = FALSE;
								particle.position = position;
								particle.velocity = velocity;
								particle.direction = particle.velocity;
								particle.initial_impulse = *global_zero_vector3d;
								particle.rotation = real_local_random_range(0.0f, _full_circle);
								particle.angular_velocity = real_local_random_range(particle_effect->angular_velocity_lower_bound, particle_effect->angular_velocity_upper_bound);
								particle.radius = real_local_random_range(particle_effect->radius_lower_bound, particle_effect->radius_upper_bound);

								fraction = real_local_random();
								rgb_colors_interpolate(
									&particle.color.rgb,
									particle_effect->flags & (
										FLAG(_breakable_surface_particle_effect_color_interpolate_in_hsv_bit) |
										FLAG(_breakable_surface_particle_effect_color_interpolate_along_farthest_hue_path_bit)
									),
									&particle_effect->tint_lower_bound.rgb,
									&particle_effect->tint_upper_bound.rgb,
									fraction);

								particle.color.alpha = PIN((particle_effect->tint_upper_bound.alpha - particle_effect->tint_lower_bound.alpha) * real_local_random() + particle_effect->tint_lower_bound.alpha, 0.0f, 1.0f);

								if (normalize3d(&particle.direction) == 0.0f)
								{
									local_random_direction3d(&particle.direction);
								}

								particle_new(&particle);
							}
						}
					}
				}
			}
		}

		if (breakable_surface->sound.index != NONE && total_bounds_valid)
		{
			struct sound_location sound_location;

			set_real_point3d(&sound_location.position, (total_bounds.x1 + total_bounds.x0) * 0.5f, (total_bounds.y1 + total_bounds.y0) * 0.5f, (total_bounds.z1 + total_bounds.z0) * 0.5f);
			sound_location.forward = *global_forward3d;
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = damage_data->location;
			unattached_impulse_sound_new(breakable_surface->sound.index, &sound_location, 1.0f);
		}
	}
}
