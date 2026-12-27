#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "camera/observer.h"
#include "cseries/profile.h"
#include "main/console.h"
#include "math/real_math.h"
#include "physics/havok_memory.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_objects.h"
#include "render/render_section_visibility.h"
#include "render/render_visibility.h"
#include "render/render_visibility_collection.h"
#include "render/render_visible_geometry.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_portal_traversal.h"

#include <float.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_visibility_collection.cpp"

/* ---------- types */

struct s_render_visibility_collection_globals
{
	unsigned long visible_clusters_bitvector_frame[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
};

/* ---------- globals */

s_render_visibility_collection_globals render_visibility_collection_globals;

/* ---------- public code */

unsigned long *render_visibility_get_visible_clusters_bitvector_frame(void)
{
	return render_visibility_collection_globals.visible_clusters_bitvector_frame;
}

void render_visibility_add_current_visible_clusters_to_frame_visible_clusters(void)
{
	c_visibility_collection *collection = visibility_collection_get_global_camera_collection();
	s_visibility_region const *region = collection->get_region();
	unsigned long *visible_clusters = render_visibility_get_visible_clusters_bitvector_frame();

	for (long cluster_index = 0; cluster_index < region->cluster_count; cluster_index++)
	{
		visibility_cluster const *cluster = visibility_region_get_cluster(region, cluster_index);

		match_assert(THIS_FILE, 158, cluster->cluster_index>=0 && cluster->cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
		BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 146, visible_clusters), cluster->cluster_index, true);
	}
}
