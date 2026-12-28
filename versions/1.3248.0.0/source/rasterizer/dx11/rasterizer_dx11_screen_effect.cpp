#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "rasterizer_dx11_screen_effect.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_screen_effect.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "render/render_screen_flash.h"
#include "rasterizer_dx11_context.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_screen_effect.cpp"

#define global_d3d_device rasterizer_get_context()

/* ---------- globals */

/* The compiled shaders are not part of this source. */
extern void const *rasterizer_screen_effect[_NUM_rasterizer_screen_effect];
extern size_t const rasterizer_screen_effect_length[_NUM_rasterizer_screen_effect];

static ID3D11Buffer *g_screen_effect_vertices_buffer;
static ID3D11PixelShader *screen_effect_pixel_shaders[_NUM_rasterizer_screen_effect];

ID3D11Buffer *rasterizer_fullscreen_quad_get_vertex_buffer(void);
bool rasterizer_fullscreen_quad_initialize(void);
void rasterizer_fullscreen_quad_dispose(void);

/* ---------- public code */

void rasterizer_screen_effect_initialize(void)
{
	HRESULT hr;

	for (long shader_index= 0; shader_index < _NUM_rasterizer_screen_effect; shader_index++)
	{
		hr= global_d3d->CreatePixelShader(rasterizer_screen_effect[shader_index], rasterizer_screen_effect_length[shader_index], NULL, &screen_effect_pixel_shaders[shader_index]);
		match_assert(THIS_FILE, 45, SUCCEEDED(hr));
	}

	rasterizer_fullscreen_quad_initialize();

	if (global_d3d)
	{
		D3D11_BUFFER_DESC desc;

		desc.ByteWidth= 2048;
		desc.Usage= D3D11_USAGE_DYNAMIC;
		desc.BindFlags= D3D11_BIND_VERTEX_BUFFER;
		desc.CPUAccessFlags= D3D11_CPU_ACCESS_WRITE;
		desc.MiscFlags= 0;
		desc.StructureByteStride= 0;
		hr= global_d3d->CreateBuffer(&desc, NULL, &g_screen_effect_vertices_buffer);
		if (FAILED(hr))
		{
			rasterizer_dx11_error(hr, "global_d3d->CreateBuffer(&desc, NULL, &g_screen_effect_vertices_buffer)");
		}
	}
}

void rasterizer_screen_effect_dispose(void)
{
	rasterizer_fullscreen_quad_dispose();

	for (long shader_index= 0; shader_index < _NUM_rasterizer_screen_effect; shader_index++)
	{
		if (screen_effect_pixel_shaders[shader_index])
		{
			screen_effect_pixel_shaders[shader_index]->Release();
			screen_effect_pixel_shaders[shader_index]= NULL;
		}
	}

	if (g_screen_effect_vertices_buffer)
	{
		g_screen_effect_vertices_buffer->Release();
		g_screen_effect_vertices_buffer= NULL;
	}
}

void rasterizer_screen_effect_set_pixel_shader(long shader_index)
{
	match_assert(THIS_FILE, 83, shader_index<_NUM_rasterizer_screen_effect);
	global_d3d_device->PSSetShader(screen_effect_pixel_shaders[shader_index], NULL, 0);
}
