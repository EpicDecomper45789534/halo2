/*
STRUCTURE_RUNTIME_DECALS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "effects/decals.h"
#include "math/real_math.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\structures\\structure_runtime_decals.c"

/* ---------- types */

struct structure_decals_globals
{
	boolean reconnected;
	byte pad[3];
};

/* ---------- globals */

static struct structure_decals_globals *structure_decals_globals;

/* ---------- public code */

void structure_decals_initialize(
	void)
{
	structure_decals_globals= (struct structure_decals_globals *)game_state_malloc("structure decals", NULL, sizeof(struct structure_decals_globals));
	match_assert(THIS_FILE, 28, structure_decals_globals);

	return;
}

void structure_decals_initialize_for_new_map(
	void)
{
	match_assert(THIS_FILE, 36, structure_decals_globals);

	structure_decals_globals->reconnected= FALSE;

	return;
}

void structure_decals_reconnect_to_structure_bsp(
	void)
{
	match_assert(THIS_FILE, 45, structure_decals_globals);

	structure_decals_globals->reconnected= TRUE;

	return;
}

void structure_decals_disconnect_from_structure_bsp(
	void)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();

	if (structure_bsp->runtime_decals.count)
	{
		short cluster_count= (short)structure_bsp->clusters.count;
		short cluster_index;

		for (cluster_index= 0; cluster_index<cluster_count; cluster_index++)
		{
			struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);

			if (cluster->first_runtime_decal_index!=NONE && cluster->runtime_decal_count)
			{
				decals_delete_permanent_from_cluster(cluster_index);
			}
		}
	}

	return;
}

void structure_decals_dispose_from_old_map(
	void)
{
	return;
}

void structure_decals_dispose(
	void)
{
	return;
}

void structure_decals_update(
	unsigned long const *old_cluster_bits,
	unsigned long const *new_cluster_bits,
	short cluster_count)
{
	struct structure_bsp *structure_bsp= global_structure_bsp_get();

	match_assert(THIS_FILE, 98, structure_decals_globals);

	if (structure_bsp->runtime_decals.count)
	{
		short cluster_index;

		for (cluster_index= 0; cluster_index<cluster_count; cluster_index++)
		{
			struct structure_cluster *cluster= TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, struct structure_cluster);
			boolean has_decals= cluster->first_runtime_decal_index!=NONE && cluster->runtime_decal_count;
			boolean erase_cluster= has_decals && !structure_decals_globals->reconnected &&
				BIT_VECTOR_TEST_FLAG(old_cluster_bits, cluster_index) && !BIT_VECTOR_TEST_FLAG(new_cluster_bits, cluster_index);
			boolean fill_cluster= has_decals &&
				(!BIT_VECTOR_TEST_FLAG(old_cluster_bits, cluster_index) || structure_decals_globals->reconnected) &&
				BIT_VECTOR_TEST_FLAG(new_cluster_bits, cluster_index);

			if (erase_cluster)
			{
				decals_delete_permanent_from_cluster(cluster_index);
			}
			else if (fill_cluster)
			{
				long decal_index;

				for (decal_index= 0; decal_index<cluster->runtime_decal_count; decal_index++)
				{
					struct structure_runtime_decal *decal= TAG_BLOCK_GET_ELEMENT(&structure_bsp->runtime_decals, cluster->first_runtime_decal_index+decal_index, struct structure_runtime_decal);
					long definition_index= TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->decal_palette, decal->palette_index, struct tag_reference)->index;
					real_euler_angles2d angles;
					real_vector3d direction;

					tag_get('deca', definition_index);

					angles.yaw= decal->yaw*(_pi/127.0f);
					angles.pitch= decal->pitch*(_pi/254.0f);
					vector3d_from_euler_angles2d(&direction, &angles);

					decal_new(definition_index, &decal->position, &direction, 1.0f, TRUE, NONE, NULL);
				}
			}
		}
	}

	structure_decals_globals->reconnected= FALSE;

	return;
}
