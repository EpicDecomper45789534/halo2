#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp.h"
#include "physics/collision_usage.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/game_sound_transmission.h"
#include "sound/sound_manager.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\game_sound_transmission.cpp"

static real const k_maximum_cluster_distance = 256.0f;
static real const k_minimum_sound_path_distance = 0.001f;

/* ---------- types */

struct s_global_sound_transmission
{
	c_static_array<real, MAXIMUM_CLUSTERS_PER_STRUCTURE> cluster_occlusions;
};

struct s_sound_environment_propagation
{
	real exclusion;
	real portal_occlusion;
};

/* ---------- globals */

bool g_debug_dynamic_sound_transmission;

/* ---------- public code */

bool sound_occluded_simply(long user_index, s_sound_source const *source, real occlusion_multiplier)
{
	bool occluded = user_index == NONE;

	if (!occluded && !source->flags.test(_sound_source_dont_obstruct_bit) && source->spatialization_mode == _sound_spatialization_mode_absolute)
	{
		occluded = true;

		match_assert(THIS_FILE, 687, user_index!=NONE);

		s_sound_listener const *listener = sound_manager_get_listener(user_index);

		if (source->location.game_location.cluster_index != NONE && listener->cluster_index != NONE)
		{
			if (listener->leaf_index == source->location.game_location.leaf_index || listener->cluster_index == source->location.game_location.cluster_index)
			{
				occluded = false;
			}
			else
			{
				real path_distance = game_sound_get_cluster_distance(listener->cluster_index, source->location.game_location.cluster_index);

				if (path_distance * occlusion_multiplier < k_maximum_cluster_distance)
				{
					occluded = false;
				}
			}
		}
	}

	return occluded;
}
