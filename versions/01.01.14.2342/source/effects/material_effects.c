/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MATERIAL_EFFECT_VISIBLE_DISTANCE 10.0f

enum
{
	_material_effect_material_water = 28
};

/* ---------- macros */

#define material_effects_definition_get(index) ((struct material_effects_definition *)tag_get(MATERIAL_EFFECTS_DEFINITION_TAG, index))

/* ---------- globals */

boolean debug_material_effects;

/* ---------- public code */

boolean material_effect_visible(real_point3d const *origin)
{
	boolean visible = FALSE;

	if (local_player_count() > 2)
	{
		visible = TRUE;
	}
	else
	{
		short local_player_index;

		for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
		{
			if (local_player_get_player_index(local_player_index) != NONE)
			{
				struct observer_result const *camera = observer_get_camera(local_player_index);

				if (distance_squared3d(&camera->position, origin) < MATERIAL_EFFECT_VISIBLE_DISTANCE * MATERIAL_EFFECT_VISIBLE_DISTANCE)
				{
					visible = TRUE;
					break;
				}
			}
		}
	}

	return visible;
}

void material_effect_new(long effects_definition_index, short effect_index, short material_index, real_point3d const *origin, real_vector3d const *normal, struct location const *location, real scale)
{
	struct material_effects_definition const *definition = material_effects_definition_get(effects_definition_index);

	if (effect_index < definition->effects.count)
	{
		struct material_effect const *effect = TAG_BLOCK_GET_ELEMENT(&definition->effects, effect_index, struct material_effect);

		if (material_index != NONE && material_index < effect->materials.count)
		{
			struct material_effect_material const *material = TAG_BLOCK_GET_ELEMENT(&effect->materials, material_index, struct material_effect_material);
			real_point3d point;

			point.x = normal->i * 0.01f + origin->x;
			point.y = normal->j * 0.01f + origin->y;
			point.z = normal->k * 0.01f + origin->z;

			if (material->effect.index != NONE)
			{
				effect_new_unattached_from_markers(material->effect.index, NONE, NULL, 1, NULL, &point, normal, scale, 0.0f, NULL, NULL, FALSE);
			}

			if (material->sound.index != NONE)
			{
				struct sound_location sound_location;

				sound_location.position = point;
				sound_location.forward = *normal;
				sound_location.translational_velocity = *global_zero_vector3d;
				sound_location.game_location = *location;

				unattached_impulse_sound_new(material->sound.index, &sound_location, scale);
			}

#ifdef DEBUG
			if (debug_material_effects)
			{
				render_debug_sphere(FALSE, origin, 0.05f, global_real_argb_cyan);
			}
#endif
		}
	}
}

void material_effect_new_from_point(long effects_definition_index, short effect_index, real_point3d const *origin, real scale)
{
	struct material_effects_definition const *definition = material_effects_definition_get(effects_definition_index);

	if (effect_index < definition->effects.count)
	{
		struct material_effect const *effect = TAG_BLOCK_GET_ELEMENT(&definition->effects, effect_index, struct material_effect);
		real_point3d point = *origin;
		real_vector3d vector;
		struct collision_result collision;

		point.z += 0.15f;
		vector.i = global_down3d->i * 0.3f;
		vector.j = global_down3d->j * 0.3f;
		vector.k = global_down3d->k * 0.3f;

		if (collision_test_vector(0xC2A0, &point, &vector, NONE, &collision))
		{
			short material_index = scenario_location_underwater(&collision.location, &collision.point, NULL) ? _material_effect_material_water : collision.material_type;

			material_effect_new(effects_definition_index, effect_index, material_index, &collision.point, &collision.plane.n, &collision.location, scale);
		}
#ifdef DEBUG
		else if (debug_material_effects)
		{
			render_debug_sphere(FALSE, origin, 0.05f, global_real_argb_red);
		}
#endif
	}
}
