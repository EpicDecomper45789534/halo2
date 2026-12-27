#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"

static bool rasterizer_debug_globals_active;

void rasterizer_debug_end(void)
{
	rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
	rasterizer_debug_globals_active= false;
}
