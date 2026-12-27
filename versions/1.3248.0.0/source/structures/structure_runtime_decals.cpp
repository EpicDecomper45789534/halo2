#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/decals.h"
#include "game/game.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\structures\\structure_runtime_decals.cpp"

/* ---------- public code */

void structure_decals_initialize_for_new_structure_bsp(void)
{
}

void structure_decals_dispose_from_old_structure_bsp(void)
{
	structure_bsp *structure = global_structure_bsp_get();

	if (structure->runtime_decals.count != 0)
	{
		short cluster_index;

		for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster);

			if (cluster->first_runtime_decal_index != NONE && cluster->runtime_decal_count > 0)
			{
				decals_delete_permanent_from_cluster(cluster_index);
			}
		}
	}
}
