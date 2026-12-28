#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "decorators/decorator_definitions.h"

/* ---------- public code */

void c_decorator_set_definition::delete_index_buffer()
{
	if (m_index_buffer != NONE && m_index_buffer != 0)
	{
		rasterizer_index_buffer_delete(m_index_buffer);
		m_index_buffer = NONE;
	}
}

bool c_decorator_set_definition::loaded_in_cache() const
{
	return geometry_cache_block_load((geometry_block_info *)&m_geometry_block_info);
}
