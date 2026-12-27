#include "mcc/vista.h"

#include "cseries/cseries.h"
#undef memcpy

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_dynamic_geometry.cpp"

bool rasterizer_dynamic_geometry_build_vertices_default(
	void *data,
	unsigned long size,
	void *context)
{
	match_assert(THIS_FILE, 578, data);
	match_assert(THIS_FILE, 579, context);

	memcpy(data, context, size);

	return true;
}
