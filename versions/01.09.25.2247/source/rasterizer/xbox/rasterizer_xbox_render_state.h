#ifndef __RASTERIZER_XBOX_RENDER_STATE_H__
#define __RASTERIZER_XBOX_RENDER_STATE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

#include <xtl.h>

/* ---------- inline code */

__inline void SetRenderStateSmart(D3DRENDERSTATETYPE state, DWORD value)
{
	IDirect3DDevice8_SetRenderState(global_d3d_device, state, value);
}

__inline void SetTextureStageStateSmart(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
{
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, type, value);
}

#endif
