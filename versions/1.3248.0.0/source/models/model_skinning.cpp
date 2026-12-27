#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef _XBOX
#include <xmmintrin.h>
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\models\\model_skinning.cpp"

/* ---------- macros */

/* Only the Xbox has something to prefetch with, see sse_prefetch_L1 of collision_bsp.cpp. That the function is one for prefetching is inferred from the
	Vista build of August 2007, which calls an empty function with these addresses; its name is a guess. */
#ifdef _XBOX
#define sse_prefetch(address) _mm_prefetch((char const *)(address), _MM_HINT_T0)
#else
#endif

/* ---------- globals */

bool debug_render_model_skinning_disable = false;

/* ---------- public code */

long render_model_get_skinning_size_in_bytes(long skinning_matrix_count)
{
	long result = 0;

	if (skinning_matrix_count > 0)
	{
		s_model_skinning z;
		long const k_header_size = sizeof(z) - sizeof(z.matrices);

		result = skinning_matrix_count * sizeof(s_model_skinning_matrix) + k_header_size;
	}

	return result;
}
