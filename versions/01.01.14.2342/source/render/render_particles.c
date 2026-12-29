/*
RENDER_PARTICLES.C
*/

/* ---------- headers */

#include <stdlib.h>

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "camera/director.h"
#include "effects/particle_definitions.h"
#include "effects/particles.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_particles.h"
#include "render/render_sprite.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\render_particles.c"

enum
{
	MAXIMUM_RENDERED_PARTICLES = 1024,
	MAXIMUM_RENDERED_SPRITE_GROUPS = 512
};

enum
{
	_particle_mirror_horizontally_bit = 2,
	_particle_mirror_vertically_bit
};

/* ---------- structures */

struct rendered_particle_datum
{
	short particle_index;
	short definition_index;
	short cluster_index;
	boolean attached_to_first_person_weapon;
};

/* ---------- public code */

boolean local_player_is_first_person(
	short local_player_index)
{
	boolean result = director_get_perspective(local_player_index)==0;

	if (!result)
	{
		struct player_datum *player = player_get(local_player_get_player_index(local_player_index));

		if (player->unit_index!=NONE)
		{
			struct unit_datum *unit = unit_get(player->unit_index);

			if (unit->object.parent_object_index!=NONE && unit->unit.parent_seat_index!=NONE)
			{
				struct unit_datum *vehicle = unit_get(unit->object.parent_object_index);
				struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(vehicle->definition_index)->unit.seats,
					unit->unit.parent_seat_index, struct unit_seat);

				if (TEST_FLAG(seat->flags, 3))
				{
					result = TRUE;
				}
			}
		}
	}

	return result;
}

/* ---------- private code */

static int __cdecl compare_rendered_particles(
	void const *element_a,
	void const *element_b)
{
	struct rendered_particle_datum const *a = (struct rendered_particle_datum const *)element_a;
	struct rendered_particle_datum const *b = (struct rendered_particle_datum const *)element_b;
	int result = a->definition_index-b->definition_index;

	if (!result)
	{
		result = a->cluster_index-b->cluster_index;
		if (!result)
		{
			result = a->attached_to_first_person_weapon-b->attached_to_first_person_weapon;
		}
	}

	return result;
}

/* ---------- public code */

void render_particles(
	void)
{
	short rendered_particle_count = 0;

	profile_function_enter(render_particles);

	if (render_particles_enabled)
	{
		struct rendered_particle_datum rendered_particles[MAXIMUM_RENDERED_PARTICLES];
		short sprite_groups[MAXIMUM_RENDERED_SPRITE_GROUPS];
		short local_player_index = render.local_player_index;
		long particle_index;

		if (local_player_index==NONE || !local_player_is_first_person(local_player_index))
		{
			local_player_index = MAXIMUM_NUMBER_OF_LOCAL_PLAYERS;
		}

		for (particle_index = data_next_index(particle_data, NONE);
			particle_index!=NONE;
			particle_index = data_next_index(particle_data, particle_index))
		{
			struct particle_datum *particle = (struct particle_datum *)datum_get(particle_data, particle_index);
			boolean local = particle->local_player_index==local_player_index;

			if (render_location_visible(&particle->location) &&
				!(TEST_FLAG(particle->flags, _particle_hidden_in_first_person_bit) && local) &&
				!(TEST_FLAG(particle->flags, _particle_first_person_only_bit) && !local))
			{
				struct rendered_particle_datum *rendered_particle = &rendered_particles[rendered_particle_count++];

				rendered_particle->particle_index = (short)particle_index;
				rendered_particle->definition_index = (short)particle->definition_index;
				rendered_particle->cluster_index = particle->location.cluster_index;
				rendered_particle->attached_to_first_person_weapon = local && TEST_FLAG(particle->flags, _particle_first_person_only_bit);
			}
		}

		if (rendered_particle_count>0)
		{
			short sprite_group_count;
			short previous_definition_index;
			short previous_cluster_index;
			boolean previous_attached;
			short *current_sprite_group;
			struct rendered_particle_datum *rendered_particle;
			short group_index;

			qsort(rendered_particles, rendered_particle_count, sizeof(struct rendered_particle_datum), compare_rendered_particles);

			sprite_group_count = 0;
			previous_definition_index = NONE;
			previous_cluster_index = NONE;
			previous_attached = FALSE;
			for (rendered_particle = rendered_particles; rendered_particle_count>0; rendered_particle_count--, rendered_particle++)
			{
				if (rendered_particle->definition_index==previous_definition_index &&
					rendered_particle->cluster_index==previous_cluster_index &&
					rendered_particle->attached_to_first_person_weapon==previous_attached)
				{
					(*current_sprite_group)++;
				}
				else
				{
					if (sprite_group_count>=MAXIMUM_RENDERED_SPRITE_GROUPS)
					{
						break;
					}
					current_sprite_group = &sprite_groups[sprite_group_count++];
					*current_sprite_group = 1;
					previous_definition_index = rendered_particle->definition_index;
					previous_cluster_index = rendered_particle->cluster_index;
					previous_attached = rendered_particle->attached_to_first_person_weapon;
				}
			}

			rendered_particle = rendered_particles;
			current_sprite_group = sprite_groups;
			for (group_index = 0; group_index<sprite_group_count; group_index++)
			{
				struct particle_definition *definition = (struct particle_definition *)tag_get(PARTICLE_DEFINITION_TAG, rendered_particle->definition_index);
				short count = *current_sprite_group;
				struct build_sprite_data data;
				real total_radius = 0.0f;
				short actual_count = 0;
				short index;

				build_sprites_begin(&data, count, definition->bitmap.index, (struct shader_effect *)definition->shader,
					rendered_particle->attached_to_first_person_weapon ? FLAG(_build_sprites_first_person_bit) : 0);

				for (index = 0; index<count; index++)
				{
					struct particle_datum *particle = (struct particle_datum *)datum_get(particle_data, rendered_particle->particle_index);
					real radius = particle_get_radius(rendered_particle->particle_index);
					real_point3d world_position;
					real_vector3d world_direction;
					real pixels;

					if (particle->object_index!=NONE)
					{
						real_matrix4x3 *matrix;

						if (TEST_FLAG(particle->flags, _particle_attached_to_first_person_weapon_bit))
						{
							matrix = first_person_weapon_get_node_matrix(particle->local_player_index, particle->node_index);
						}
						else if (object_try_and_get_and_verify_type(particle->object_index, NONE))
						{
							matrix = object_get_node_matrix(particle->object_index, particle->node_index);
						}
						else
						{
							particle_delete(rendered_particle->particle_index);
							rendered_particle++;
							continue;
						}

						matrix4x3_transform_point(matrix, &particle->position, &world_position);
						matrix4x3_transform_normal(matrix, &particle->direction, &world_direction);
					}
					else
					{
						world_position = particle->position;
						world_direction = particle->direction;
						particle->object_index = NONE;
					}

					pixels = render_frustum_sphere_diameter_in_pixels(&render.frustum, &world_position, radius);
					if (pixels>definition->lod_cutoff)
					{
						real fade = 1.0f;
						real scale;
						real time_until_death;
						unsigned long flags;

						actual_count++;
						scale = 2.0f*radius*definition->runtime_oo_width;
						time_until_death = particle->life_span-particle->life_time;
						total_radius += radius;

						if (pixels<definition->minimum_pixels)
						{
							scale *= definition->minimum_pixels/pixels;
						}
						if (definition->fade_in_time>0.0f && particle->life_time<definition->fade_in_time)
						{
							fade = particle->life_time/definition->fade_in_time;
						}
						if (definition->fade_out_time>0.0f && time_until_death<definition->fade_out_time)
						{
							fade *= time_until_death/definition->fade_out_time;
						}

						flags = 0;
						SET_FLAG(flags, _build_sprite_mirror_vertically_bit, TEST_FLAG(particle->flags, _particle_mirror_horizontally_bit));
						SET_FLAG(flags, _build_sprite_fade_bit, TEST_FLAG(particle->flags, _particle_mirror_vertically_bit));

						build_sprite(&data, definition->sprite_orientation, particle->sequence_index, particle->frame_index,
							&world_position, &world_direction, particle->rotation, scale, &particle->color, fade, flags);
						particle->last_rendered_frame_index = render.frame_index;
					}

					rendered_particle++;
				}

				data.shader->effect.secondary_map_radius = total_radius/actual_count;
				build_sprites_end(&data);
				current_sprite_group++;
			}
		}
	}

	profile_function_exit(render_particles);

	return;
}
