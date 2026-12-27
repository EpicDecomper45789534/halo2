#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

enum { D3DTADDRESS_BORDER = 4 };

typedef void (*widget_render_proc)(long object_index, long widget_index);

struct s_widget_node_data
{
	long object_index;
	long widget_index;
	widget_render_proc render_proc;
};

__declspec(noinline) void rasterizer_widget_set_texture_stage(
	short stage,
	long texture_flags)
{
	if (TEST_FLAG(texture_flags, _rasterizer_widget_texture_clamp_bit))
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_BORDER);
	}
	else
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
		rasterizer_submit_sampler_state(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
	}

	if (TEST_FLAG(texture_flags, _rasterizer_widget_texture_point_sample_bit))
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
	}
	else
	{
		rasterizer_submit_sampler_state(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
	}

	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXANISOTROPY, 1);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MIPMAPLODBIAS, 0);
	rasterizer_submit_sampler_state(stage, D3DSAMP_MAXMIPLEVEL, 0);
}

bool rasterizer_widget_set_texture_direct(
	short stage,
	bitmap_data *bitmap,
	long texture_flags)
{
	bool texture_missing= false;

	if (texture_cache_bitmap_precache(bitmap, 0.0f))
	{
		rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
	}
	else
	{
		texture_missing= true;
	}

	if (!texture_missing)
	{
		rasterizer_widget_set_texture_stage(stage, texture_flags);
	}

	return texture_missing;
}

void rasterizer_widget_set_texture_border_color(
	short stage,
	unsigned long color)
{
	rasterizer_submit_sampler_state(stage, D3DSAMP_BORDERCOLOR, color);
}

void widget_node_draw(byte *data)
{
	s_widget_node_data *node_data= (s_widget_node_data *)data;

	rasterizer_shader_submit_reset();
	node_data->render_proc(node_data->object_index, node_data->widget_index);
}
