#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "shell/shell.h"
#include <windows.h>
#include "rasterizer_dx11_constants.h"
#include "cache/cache_files.h"
#include "tag_files/tag_files.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "shaders/shader_definitions.h"
#include "cache/texture_cache.h"
#include "bitmaps/bitmap_group.h"
#include "game/game_globals.h"
#include "cseries/cseries_errors.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer_dx11_targets.h"
#include "rasterizer_dx11_window.h"
#include "shell/shell_pc.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "render/render.h"
#include "models/model_skinning.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "scenario/scenario.h"
#include "shaders/shader_postprocess_definitions.h"
#undef memset
#undef profile_enter
#undef profile_exit

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_main.cpp"

extern void *rasterizer_device;
extern void (*rasterizer_texture_release_callback)(void *hardware_format);

void **rasterizer_get_device_address(void)
{
	return &rasterizer_device;
}

void rasterizer_deallocate_texture(void *hardware_format)
{
	match_assert(THIS_FILE, 6170, hardware_format);
	if ((unsigned long)(size_t)hardware_format != 0xDEADBABE)
	{
		debug_track_nonheap_free(hardware_format, THIS_FILE, 6173);

		if (rasterizer_texture_release_callback)
			rasterizer_texture_release_callback(hardware_format);
		if (hardware_format)
			((IUnknown *)hardware_format)->Release();
	}
}

void rasterizer_deallocate_index_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 6191, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 6192);
	if (hardware_format)
		((IUnknown *)hardware_format)->Release();
}

void rasterizer_deallocate_vertex_buffer(void *hardware_format)
{
	match_assert(THIS_FILE, 6201, hardware_format);
	debug_track_nonheap_free(hardware_format, THIS_FILE, 6202);
	if (hardware_format)
		((IUnknown *)hardware_format)->Release();
}

struct s_rasterizer_bloom_values
{
	real_bounds2d time_bounds;
	real_bounds2d brightness_bounds;
	real_bounds2d overbright_bounds;
};

struct s_rasterizer_bloom_globals
{
	bool in_cinematics;
	s_rasterizer_bloom_values values;
	s_rasterizer_bloom_values cinematic_values;
};

s_rasterizer_bloom_globals *rasterizer_bloom_globals;
static long const palette_type_entry_counts[NUMBER_OF_RASTERIZER_PALETTE_TYPES] = { 32, 64, 128, 256 };

static void rasterizer_get_bloom_values(real *brightness, real *overbright);

void rasterizer_global_bloom_initialize_for_new_map(void)
{
	if (!shell_application_type())
	{
		return;
	}

	match_assert(THIS_FILE, 2454, rasterizer_bloom_globals!=NULL);
	memset(rasterizer_bloom_globals, 0, sizeof(*rasterizer_bloom_globals));
	rasterizer_bloom_globals->values.brightness_bounds.max= 0.5f;
	rasterizer_bloom_globals->values.overbright_bounds.max= 0.5f;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.max= 0.5f;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.max= 0.5f;
	rasterizer_bloom_override_globals_initialize_for_new_map();
}

void rasterizer_global_bloom_enter_cinematics(bool enter)
{
	match_assert(THIS_FILE, 2515, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->in_cinematics= enter;
}

void rasterizer_global_bloom_set_brightness(real brightness, real overbright, real time)
{
	real current_brightness;
	real current_overbright;
	real current_time= (real)rasterizer_time_get();

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 2532, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->values.time_bounds.min= current_time;
	rasterizer_bloom_globals->values.time_bounds.max= current_time + time;
	rasterizer_bloom_globals->values.brightness_bounds.min= current_brightness;
	rasterizer_bloom_globals->values.brightness_bounds.max= brightness;
	rasterizer_bloom_globals->values.overbright_bounds.min= current_overbright;
	rasterizer_bloom_globals->values.overbright_bounds.max= overbright;
}

void rasterizer_global_bloom_set_cinematic_brightness(real brightness, real overbright, real time)
{
	real current_brightness;
	real current_overbright;
	real current_time= (real)rasterizer_time_get();

	rasterizer_get_bloom_values(&current_brightness, &current_overbright);
	time= MAX(0.0f, time);
	match_assert(THIS_FILE, 2556, rasterizer_bloom_globals!=NULL);
	rasterizer_bloom_globals->cinematic_values.time_bounds.min= current_time;
	rasterizer_bloom_globals->cinematic_values.time_bounds.max= current_time + time;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.min= current_brightness;
	rasterizer_bloom_globals->cinematic_values.brightness_bounds.max= brightness;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.min= current_overbright;
	rasterizer_bloom_globals->cinematic_values.overbright_bounds.max= overbright;
}

static void rasterizer_get_bloom_values(real *brightness, real *overbright)
{
	real current_time= (real)rasterizer_time_get();
	real current_brightness= 0.0f;
	real current_overbright= 0.0f;
	real_bounds2d const *time_bounds= NULL;
	real_bounds2d const *brightness_bounds= NULL;
	real_bounds2d const *overbright_bounds= NULL;

	match_assert(THIS_FILE, 2578, rasterizer_bloom_globals!=NULL);
	if (rasterizer_bloom_globals->in_cinematics)
	{
		time_bounds= &rasterizer_bloom_globals->cinematic_values.time_bounds;
		brightness_bounds= &rasterizer_bloom_globals->cinematic_values.brightness_bounds;
		overbright_bounds= &rasterizer_bloom_globals->cinematic_values.overbright_bounds;
	}
	else
	{
		time_bounds= &rasterizer_bloom_globals->values.time_bounds;
		brightness_bounds= &rasterizer_bloom_globals->values.brightness_bounds;
		overbright_bounds= &rasterizer_bloom_globals->values.overbright_bounds;
	}
	match_assert(THIS_FILE, 2592, time_bounds);
	match_assert(THIS_FILE, 2593, brightness_bounds);
	match_assert(THIS_FILE, 2594, overbright_bounds);
	if (current_time <= time_bounds->min)
	{
		current_brightness= brightness_bounds->min;
		current_overbright= overbright_bounds->min;
	}
	else if (current_time > time_bounds->max)
	{
		current_brightness= brightness_bounds->max;
		current_overbright= overbright_bounds->max;
	}
	else if (time_bounds->max - time_bounds->min > 0.0001f)
	{
		real t= (current_time - time_bounds->min) / (time_bounds->max - time_bounds->min);

		current_brightness= (brightness_bounds->max - brightness_bounds->min) * t + brightness_bounds->min;
		current_overbright= (overbright_bounds->max - overbright_bounds->min) * t + overbright_bounds->min;
	}
	else
	{
		current_brightness= brightness_bounds->max;
		current_overbright= overbright_bounds->max;
	}
	*brightness= current_brightness;
	*overbright= current_overbright;
}

long rasterizer_palette_type_get_data_size(long palette_type)
{
	match_assert(THIS_FILE, 6212, (palette_type >= 0) && (palette_type < NUMBER_OF_RASTERIZER_PALETTE_TYPES));

	return palette_type_entry_counts[palette_type] * sizeof(unsigned long);
}

enum { k_max_texture_stages = 8 };
void rasterizer_get_texture_resolution(long stage_index, long *resolution_x, long *resolution_y)
{
	match_assert(THIS_FILE, 3472, stage_index>=0 && stage_index<k_max_texture_stages);
	match_assert(THIS_FILE, 3473, resolution_x);
	match_assert(THIS_FILE, 3474, resolution_y);
	*resolution_x= rasterizer_globals.texture_widths[stage_index];
	*resolution_y= rasterizer_globals.texture_heights[stage_index];
}

__declspec(noinline) void rasterizer_set_texture_resolution(long stage_index, long resolution_x, long resolution_y)
{
	match_assert(THIS_FILE, 3487, stage_index>=0 && stage_index<k_max_texture_stages);
	rasterizer_globals.texture_widths[stage_index]= resolution_x;
	rasterizer_globals.texture_heights[stage_index]= resolution_y;
}

extern ID3D11Device *rasterizer_d3d_device;

ID3D11Device **rasterizer_get_d3d_device(void)
{
	return &rasterizer_d3d_device;
}

real rasterizer_distance_to_z_value(real distance, long z_value_type)
{
	real const z_buffer_maximum= 1.0f;
	real z_value;

	if (z_value_type == _rasterizer_z_value_w_buffer)
	{
		z_value= (distance / rasterizer_globals.clip_planes.z_far) * z_buffer_maximum;
	}
	else
	{
		z_value= distance;
	}
	z_value= PIN(z_value, 0.0f, z_buffer_maximum);

	return z_value;
}

bool draw_all_mipmaps_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
	case _fullscreen_quad_position_register:
		rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
		break;
	case _fullscreen_quad_texture0_register:
	case _fullscreen_quad_texture0_register + 1:
	case _fullscreen_quad_texture0_register + 2:
	case _fullscreen_quad_texture0_register + 3:
		rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
		break;
	case _fullscreen_quad_texture0_register + 4:
	{
		real const *mipmap_fraction= (real const *)data;
		unsigned long color = (unsigned long)(*mipmap_fraction * 255.0f) << 24;

		output->i= *(real const *)&color;
		break;
	}
	default:
		return false;
	}

	return true;
}

struct ID3D11ShaderResourceView;
bool rasterizer_submit_texture(unsigned long stage, ID3D11ShaderResourceView *texture);
void rasterizer_submit_renderstate(unsigned long state, unsigned long value);

bool rasterizer_allocate_palette(void **out_hardware_format)
{
	*out_hardware_format = (void *)(size_t)0xDEADBABE;
	return true;
}

bool rasterizer_set_texture_bitmap_data(short stage, bitmap_data const *bitmap, real lod_bias)
{
	bool success= true;

	match_assert(THIS_FILE, 3502, stage>=0 && stage<k_max_texture_stages);
	if (bitmap)
	{
		void *hardware_format= texture_cache_bitmap_load((bitmap_data *)bitmap, lod_bias);

		if ((unsigned long)(size_t)hardware_format == 0xDEADBABE)
		{
			hardware_format = NULL;
		}

		((bitmap_data *)bitmap)->frame_indices.last_used= rasterizer_globals.frame_index;
		rasterizer_submit_texture(stage, (ID3D11ShaderResourceView *)hardware_format);
		rasterizer_set_texture_resolution(stage, bitmap->width, bitmap->height);
	}
	else
	{
		match_vwarn(THIS_FILE, 3526, false, "### NULL texture in rasterizer_set_texture_bitmap_data");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return success;
}

enum
{
	D3DBLEND_ONE = 2,
	D3DBLEND_SRCCOLOR = 3,
	D3DBLEND_DESTCOLOR = 9,
	D3DBLENDOP_REVSUBTRACT = 3,
	D3DBLENDOP_MIN = 4,
	D3DBLENDOP_MAX = 5
};

static long const srcblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
{
	D3DBLEND_SRCALPHA,
	D3DBLEND_DESTCOLOR,
	D3DBLEND_DESTCOLOR,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	0,
	0,
	NONE,
	NONE
};
static long const destblend_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
{
	D3DBLEND_INVSRCALPHA,
	D3DBLEND_ZERO,
	D3DBLEND_SRCCOLOR,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_ONE,
	D3DBLEND_INVSRCALPHA,
	0,
	0,
	NONE,
	NONE
};
static long const blendop_table[NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS + 1]=
{
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	D3DBLENDOP_REVSUBTRACT,
	D3DBLENDOP_MIN,
	D3DBLENDOP_MAX,
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	D3DBLENDOP_ADD,
	NONE,
	NONE
};

void rasterizer_set_framebuffer_blend_function(short framebuffer_blend_function)
{
	match_assert(THIS_FILE, 3441, framebuffer_blend_function>=0 && framebuffer_blend_function<NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, framebuffer_blend_function != _shader_framebuffer_blend_function_none);
	if (framebuffer_blend_function != _shader_framebuffer_blend_function_none)
	{
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, srcblend_table[framebuffer_blend_function]);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, destblend_table[framebuffer_blend_function]);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, blendop_table[framebuffer_blend_function]);
	}
}

#undef strlen
extern long g_current_vertex_shader_index;
extern GUID const WKPDID_D3DDebugObjectName;

ID3D11VertexShader *rasterizer_create_vertex_shader(unsigned long const *tokens, size_t length)
{
	ID3D11VertexShader *shader = NULL;
	HRESULT result = global_d3d->CreateVertexShader(tokens, length, NULL, &shader);
	if (result < 0)
		rasterizer_dx11_error(result, "global_d3d->CreateVertexShader(tokens, length, NULL, &shader)");
	bool success = result >= 0;
	match_assert(THIS_FILE, 6672, success);

	char const *name = g_current_vertex_shader_index != NONE ? tag_name_strip_path(tag_get_name(g_current_vertex_shader_index)) : "unknown";
	if (shader)
		shader->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT)strlen(name), name);
	return shader;
}

void rasterizer_deallocate_palette(void *hardware_format)
{
	debug_free(hardware_format, THIS_FILE, 6185);
}

static short last_texture_width;
static short last_texture_height;

void rasterizer_set_texture(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 3690, stage>=0 && stage<k_max_texture_stages);
	match_assert(THIS_FILE, 3691, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 3692, usage>=0 && usage<k_bitmap_usage_count);
	if ((rasterizer_debug_options.bump_mapping || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				if (bitmap->type == type)
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
					texture_found= true;
				}
				else
				{
					error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
				}
			}
		}
	}
	if (!texture_found)
	{
		long default_bitmap_group_index= global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index != NONE)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, (short)usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, lod_bias);
				texture_found= true;
			}
		}
		if (!texture_found)
		{
			match_vwarn(THIS_FILE, 3743, false, "### no texture in rasterizer_set_texture");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture failed");
	}
}

bool rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 3635, stage>=0 && stage<k_max_texture_stages);
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				texture_found= true;
				if (texture_cache_bitmap_precache(bitmap, 0.0f))
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
				}
				else
				{
					would_block= true;
				}
			}
		}
	}
	if (!texture_found)
	{
		match_vwarn(THIS_FILE, 3667, false, "### no texture in rasterizer_set_texture_direct_non_blocking");
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed");
	}

	return would_block;
}

bool rasterizer_set_texture_non_blocking(short stage, e_bitmap_type type, e_bitmap_usage usage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool texture_found= false;
	bool would_block= false;

	match_assert(THIS_FILE, 3768, stage>=0 && stage<k_max_texture_stages);
	match_assert(THIS_FILE, 3769, type>=0 && type<k_bitmap_type_count);
	match_assert(THIS_FILE, 3770, usage>=0 && usage<k_bitmap_usage_count);
	if ((rasterizer_debug_options.bump_mapping || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (texture_cache_bitmap_precache(bitmap, 0.0f))
			{
				if (bitmap->type == type)
				{
					if (bitmap)
					{
						rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
						texture_found= true;
						last_texture_width= bitmap->width;
						last_texture_height= bitmap->height;
					}
				}
				else
				{
					error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
				}
			}
			else
			{
				would_block= true;
				texture_found= true;
			}
		}
	}
	if (!texture_found)
	{
		long default_bitmap_group_index= global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index != NONE)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(default_bitmap_group_index, (short)usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap, 0.0f);
				texture_found= true;
				last_texture_width= bitmap->width;
				last_texture_height= bitmap->height;
			}
		}
		if (!texture_found)
		{
			match_vwarn(THIS_FILE, 3836, false, "### no texture in rasterizer_set_texture_non_blocking");
			error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
		}
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_non_blocking failed");
	}

	return would_block;
}

void *shell_get_game_engine(void);
struct s_rasterizer_game_engine
{
	struct s_vtable
	{
		void *unknown[0x248 / sizeof(void *)];
		void *(*get_texture)(s_rasterizer_game_engine *, void *);
	} *vtable;
};

extern void *rasterizer_texture_override;
extern long rasterizer_texture_override_offset;

bool rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index, real lod_bias)
{
	bool success= true;
	bool texture_found= false;

	match_assert(THIS_FILE, 3542, stage>=0 && stage<k_max_texture_stages);
	if (bitmap_group_index == NONE)
	{
		bitmap_index= 0;
		bitmap_group_index= global_rasterizer_data->default_textures[_bitmap_type_2d].index;
	}
	if (bitmap_group_index != NONE)
	{
		bitmap_group const *group= bitmap_group_get(bitmap_group_index);

		if (bitmap_index < 0 || bitmap_index >= group->bitmaps.count)
		{
			bitmap_index= 0;
			bitmap_group_index= global_rasterizer_data->default_textures[_bitmap_type_2d].index;
			group= bitmap_group_get(bitmap_group_index);
		}
		if (group && group->bitmaps.count > 0)
		{
			bitmap_data *bitmap= bitmap_group_try_and_get_bitmap(bitmap_group_index, bitmap_index);

			if (bitmap)
			{
				void *hardware_format;
				if (rasterizer_texture_override && bitmap->tag_index == rasterizer_texture_override_offset && bitmap_index != 0)
				{
					s_rasterizer_game_engine *engine= (s_rasterizer_game_engine *)shell_get_game_engine();
					hardware_format= engine->vtable->get_texture(engine, rasterizer_texture_override);
					rasterizer_texture_override= NULL;
				}
				else
				{
					hardware_format= texture_cache_bitmap_load(bitmap, lod_bias);
				}

				if ((unsigned long)(size_t)hardware_format == 0xDEADBABE)
					hardware_format= NULL;

				bitmap->frame_indices.last_used= rasterizer_globals.frame_index;
				rasterizer_submit_texture(stage, (ID3D11ShaderResourceView *)hardware_format);
				match_assert(THIS_FILE, 3597, stage>=0 && stage<k_max_texture_stages);
				rasterizer_globals.texture_widths[stage]= bitmap->width;
				rasterizer_globals.texture_heights[stage]= bitmap->height;
				texture_found= true;
			}
		}
	}
	if (!texture_found)
	{
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_texture_direct failed");
	}

	return texture_found;
}

#define RASTERIZER_DX11_H "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11.h"

enum { D3D11_BIND_CONSTANT_BUFFER = 4 };

template<unsigned int size>
void c_shader_constants<size>::initialize(void)
{
	if (buffer)
	{
		buffer->Release();
		buffer = NULL;
	}

	memset(registers, 0, sizeof(registers));
	D3D11_BUFFER_DESC desc;
	desc.ByteWidth = sizeof(registers);
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;

	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(RASTERIZER_DX11_H, 200);
	HRESULT result = global_d3d->CreateBuffer(&desc, NULL, &buffer);
	if (result < 0)
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &buffer)");
	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();
}

void rasterizer_initialize_shader_constants(void)
{
	g_vertex_shader_constants.initialize();
	g_pixel_shader_constants.initialize();
	g_vertex_shader_constants.update();
	rasterizer_get_context()->VSSetConstantBuffers(0, 1, g_vertex_shader_constants.get_buffer_address());
	g_pixel_shader_constants.update();
	rasterizer_get_context()->PSSetConstantBuffers(0, 1, g_pixel_shader_constants.get_buffer_address());
}

void rasterizer_set_debug_object_name(ID3D11DeviceChild *object, char const *name)
{
	if (object)
		object->SetPrivateData(WKPDID_D3DDebugObjectName, (UINT)strlen(name), name);
}

extern __declspec(thread) bool _global_d3d_context_stored;
extern __declspec(thread) bool _global_d3d_context_deferred;
extern __declspec(thread) void *_global_d3d_context_saved;

void rasterizer_set_d3d_context(void *context, bool deferred)
{
	match_assert(THIS_FILE, 373, !_global_d3d_context_stored);

	_global_d3d_context_saved= rasterizer_device;
	rasterizer_device= context;
	_global_d3d_context_stored= true;
	_global_d3d_context_deferred= deferred;
}

void rasterizer_restore_d3d_context(void)
{
	match_assert(THIS_FILE, 382, _global_d3d_context_stored);

	rasterizer_device= _global_d3d_context_saved;
	_global_d3d_context_saved= NULL;
	_global_d3d_context_stored= false;
	_global_d3d_context_deferred= false;
}

void rasterizer_targets_dispose(void);
__declspec(noinline) void rasterizer_secondary_targets_dispose(void);
__declspec(noinline) void rasterizer_primary_targets_dispose(void);
bool rasterizer_targets_initialize(void);
bool rasterizer_secondary_targets_initialize(void);
bool rasterizer_primary_targets_initialize(void);

void rasterizer_dispose_for_resolution_change(void)
{
	rasterizer_targets_dispose();
	rasterizer_secondary_targets_dispose();
	rasterizer_primary_targets_dispose();
}

bool rasterizer_initialize_for_resolution_change(void)
{
	return rasterizer_primary_targets_initialize()
		&& rasterizer_secondary_targets_initialize()
		&& rasterizer_targets_initialize();
}

void rasterizer_reset_state(void)
{
	if (!rasterizer_text_cache_is_initialized())
	{
		rasterizer_text_cache_initialize();
	}

	rasterizer_globals_initialize();
	rasterizer_profile_reset_state();
	rasterizer_transparent_geometry_reset();
	rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
	g_rasterizer_window_stack_top= NONE;
}

enum
{
	_rasterizer_clear_target = FLAG(_rasterizer_clear_target_bit),
	_rasterizer_clear_z = FLAG(_rasterizer_clear_z_bit),
	_rasterizer_clear_stencil = FLAG(_rasterizer_clear_stencil_bit)
};

#define global_d3d_device rasterizer_device

bool rasterizer_scene_begin(rasterizer_scene_begin_parameters const *parameters)
{
	bool success= true;

	match_assert(THIS_FILE, 2331, parameters);
	match_assert(THIS_FILE, 2332, global_d3d_device);
	global_scene_parameters= *parameters;
	global_rasterizer_state.selfibloomination= false;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_z_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_z_buffer);
	if (parameters->depth_range == _render_scene_depth_range_far || parameters->depth_range == _render_scene_depth_range_near)
	{
		if (parameters->depth_range == _render_scene_depth_range_far)
		{
			rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_z_buffer);
		}
		else if (parameters->depth_range == _render_scene_depth_range_near)
		{
			rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(parameters->depth, _rasterizer_z_value_z_buffer);
			global_rasterizer_state.rasterizer_target= _rasterizer_target_render_secondary;
			rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
			rasterizer_clear(_rasterizer_clear_target | _rasterizer_clear_z | _rasterizer_clear_stencil, 0, 1.0f, 0);
		}
	}
	rasterizer_transparent_geometry_begin();

	return success;
}

bool rasterizer_scene_end(void)
{
	bool success= true;

	rasterizer_transparent_geometry_end();
	if (global_scene_parameters.depth_range)
	{
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_primary;
		rasterizer_globals.z_near_value= 0.0f;
		rasterizer_globals.z_far_value= 1.0f;
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	return success;
}

void rasterizer_emblems_dispose_from_old_map(void)
{
	rasterizer_texture_override_offset= NONE;
}

void rasterizer_emblems_initialize_for_new_map(void)
{
	tag_iterator iterator;
	tag_iterator_new(&iterator, 'bitm');
	for (long index= tag_iterator_next(&iterator); index != NONE; index= tag_iterator_next(&iterator))
	{
		char const *name= tag_get_name_safe(index);
		if (name && !strcmp(name, "ui\\global_bitmaps\\emblems\\foreground"))
		{
			rasterizer_texture_override_offset= index;
			break;
		}
	}
}

void rasterizer_set_texture_override(void *player_identifier)
{
	rasterizer_texture_override= player_identifier;
}

void rasterizer_flush_palettes_for_new_bsp(void)
{
}

void rasterizer_crash_gpu(void)
{
}

static bool g_report_texture_usage;

void rasterizer_debug_frame_usage(bool enable)
{
	g_report_texture_usage= enable;
}

bool rasterizer_initialize(void);

void rasterizer_initialize_subsystem(void)
{
	rasterizer_initialize();
}

bool rasterizer_is_initialized(void)
{
	return global_d3d_device != NULL;
}

void rasterizer_postprocess_frame(void)
{
}

void rasterizer_set_stipple_mode(short mode)
{
}

void rasterizer_unset_hack_palette(long stage_index)
{
	match_assert(THIS_FILE, 6382, stage_index>=0 && stage_index<4);
}

void rasterizer_preload_texture_later(bitmap_data *bitmap)
{
	if (rasterizer_globals.texture_preload_queue.count < NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps) && bitmap->type != _bitmap_type_3d)
	{
		long queue_index= rasterizer_globals.texture_preload_queue.first_index;
		bool queued= false;

		for (long i= 0; i < rasterizer_globals.texture_preload_queue.count; i++)
		{
			if (rasterizer_globals.texture_preload_queue.bitmaps[queue_index] == bitmap)
			{
				queued= true;
				break;
			}

			queue_index++;
			if (queue_index == NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps))
			{
				queue_index= 0;
			}
		}

		if (!queued)
		{
			rasterizer_globals.texture_preload_queue.count++;
			rasterizer_globals.texture_preload_queue.bitmaps[queue_index]= bitmap;
		}
	}
}

/* Ten in one frame. Nothing is left of the preloading itself. */
void rasterizer_preload_queued_textures(void)
{
	if (global_rasterizer_data && rasterizer_globals.texture_preload_queue.count > 0)
	{
		long texture_count= MIN(10, MIN(rasterizer_globals.texture_preload_queue.count, NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps) - rasterizer_globals.texture_preload_queue.first_index));

		rasterizer_globals.texture_preload_queue.first_index+= texture_count;
		rasterizer_globals.texture_preload_queue.count-= texture_count;
		if (rasterizer_globals.texture_preload_queue.first_index >= NUMBEROF(rasterizer_globals.texture_preload_queue.bitmaps))
		{
			rasterizer_globals.texture_preload_queue.first_index= 0;
		}
	}
}

static rectangle2d dirty_message_bounds;
static byte const *dirty_message;
static long dirty_message_pixel_intensity_scale;

void rasterizer_set_dirty_message(rectangle2d const *bounds, byte const *message, long pixel_intensity_scale)
{
	match_assert(THIS_FILE, 2935, bounds);
	match_assert(THIS_FILE, 2936, pixel_intensity_scale>0 && pixel_intensity_scale<256);
	dirty_message= message;
	dirty_message_bounds= *bounds;
	dirty_message_pixel_intensity_scale= pixel_intensity_scale;
}

extern bool g_rasterizer_report_shader_code;
extern long current_vertex_shader_index;
void rasterizer_frame_end_helper_181201de0(void);
void rasterizer_profile_frame_end(void);

void rasterizer_frame_end(void)
{
	match_assert(THIS_FILE, 2899, global_d3d_device);
	g_rasterizer_report_shader_code= false;
	rasterizer_debug_options.frame_dump= false;
	rasterizer_frame_end_helper_181201de0();
	rasterizer_profile_frame_end();
	current_vertex_shader_index= NONE;
}

void rasterizer_setup_window(rasterizer_window_begin_parameters const *parameters);
enum { RASTERIZER_MAX_NESTED_WINDOW_DEPTH = 2 };

bool rasterizer_window_begin(rasterizer_window_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 2283, parameters);
	match_assert(THIS_FILE, 2284, g_rasterizer_window_stack_top<RASTERIZER_MAX_NESTED_WINDOW_DEPTH);
	g_rasterizer_window_stack_top++;
	g_window_parameters_stack[g_rasterizer_window_stack_top]= *parameters;
	rasterizer_setup_window(&g_window_parameters_stack[g_rasterizer_window_stack_top]);

	return true;
}

void rasterizer_window_end(void)
{
	match_assert(THIS_FILE, 2835, global_d3d_device);
	if (global_window_parameters.rasterizer_target)
	{
		rasterizer_profile_enable(true);
	}
	match_assert(THIS_FILE, 2868, g_rasterizer_window_stack_top>=0);
	if (--g_rasterizer_window_stack_top >= 0)
	{
		real_rectangle2d frustum_bounds;

		rasterizer_setup_window(&g_window_parameters_stack[g_rasterizer_window_stack_top]);
		render.player_window_index= g_window_parameters_stack[g_rasterizer_window_stack_top].window_index;
		render.fog= g_window_parameters_stack[g_rasterizer_window_stack_top].fog;
		render.camera= g_window_parameters_stack[g_rasterizer_window_stack_top].camera;
		render_camera_build_viewport_frustum_bounds(&render.camera, &frustum_bounds);
		render_camera_build_projection(&render.camera, &frustum_bounds, &render.projection);
	}
}

enum
{
	VSH_CONSTANTS__SCREENPROJ_START_INDEX = 177,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

void rasterizer_restore_screen_projection(void)
{
	__declspec(align(8)) real constants[VSH_CONSTANTS__SCREENPROJ_COUNT][4];

	real width= (real)(short)(global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0);
	constants[0][0]= 2.0f / width;
	constants[0][1]= 0.0f;
	constants[0][2]= 0.0f;
	constants[0][3]= -1.0f - 1.0f / width - (real)(2 * global_window_parameters.camera.viewport_bounds.x0) / width;
	real height= (real)(short)(global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0);
	constants[1][0]= 0.0f;
	constants[1][1]= -2.0f / height;
	constants[1][2]= 0.0f;
	constants[1][3]= 1.0f + 1.0f / height + (real)(2 * global_window_parameters.camera.viewport_bounds.y0) / height;
	constants[2][0]= 0.0f;
	constants[2][1]= 0.0f;
	constants[2][2]= 0.0f;
	constants[2][3]= 1.0f;
	constants[3][0]= 0.0f;
	constants[3][1]= 0.0f;
	constants[3][2]= 0.0f;
	constants[3][3]= 1.0f;
	constants[4][0]= 0.0f;
	constants[4][1]= 0.0f;
	constants[4][2]= 0.0f;
	constants[4][3]= 1.0f;
	g_vertex_shader_constants.set(VSH_CONSTANTS__SCREENPROJ_START_INDEX, constants, VSH_CONSTANTS__SCREENPROJ_COUNT);
}

extern bool g_rasterizer_letterbox;
long rasterizer_settings_get_level_of_detail(void);
long rasterizer_settings_get_screen_aspect_ratio(void);
void render_set_quality(long quality);

void rasterizer_set_display_resolution(long width, long height)
{
	short border_x= 0;
	short border_y= 0;
	short offset_x= 0;
	short offset_y= 0;
	real scale= 1.0f;
	real aspect_scale= 1.0f;

	if (g_rasterizer_letterbox)
	{
		real aspect= (real)height / (real)width;
		real const target_aspect= 9.0f / 16.0f;

		if (aspect < target_aspect)
		{
			real half_width= width * 0.5f;
			border_x= -(word)(half_width * (aspect / target_aspect - 1.0f));
		}
	}

	aspect_scale= height / 1200.0f;
	offset_x= (short)((aspect_scale * 1920.0f - width) * 0.5);
	rasterizer_globals_set_bounds(
		width,
		height,
		border_x,
		border_y,
		offset_x,
		offset_y,
		aspect_scale,
		scale);
	rasterizer_globals.display_width= (short)width;
	rasterizer_globals.display_height= (short)height;
	rasterizer_globals_unused(NONE, NONE);
	render_set_quality(rasterizer_settings_get_level_of_detail());
	rasterizer_globals.widescreen= rasterizer_settings_get_screen_aspect_ratio() != 0;
}

extern ID3D11ShaderResourceView *global_d3d_texture_depth_buffer;
extern ID3D11ShaderResourceView *global_d3d_texture_render_primary_msaa;
extern ID3D11RenderTargetView *global_d3d_surface_render_primary_msaa;
extern ID3D11RenderTargetView *global_d3d_surface_render_primary;
extern ID3D11RenderTargetView *global_d3d_surface_render_primary_depth_stencil;
extern ID3D11RenderTargetView *global_d3d_surface_back_buffer;
extern ID3D11Texture2D *global_d3d_surface_render_z;
extern ID3D11RenderTargetView *global_d3d_surface_render_z_as_target_z;

__declspec(noinline) void rasterizer_primary_targets_dispose(void)
{
	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_render_primary_msaa);
	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_render_primary);
	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_render_primary_depth_stencil);

	if (global_d3d_surface_render_z)
	{
		((IUnknown *)global_d3d_surface_render_z)->Release();
		global_d3d_surface_render_z= NULL;
	}
	if (global_d3d_texture_render_primary_msaa)
	{
		((IUnknown *)global_d3d_texture_render_primary_msaa)->Release();
		global_d3d_texture_render_primary_msaa= NULL;
	}
	if (global_d3d_surface_render_primary_msaa)
	{
		((IUnknown *)global_d3d_surface_render_primary_msaa)->Release();
		global_d3d_surface_render_primary_msaa= NULL;
	}
	if (global_d3d_texture_depth_buffer)
	{
		((IUnknown *)global_d3d_texture_depth_buffer)->Release();
		global_d3d_texture_depth_buffer= NULL;
	}
	if (global_d3d_texture_render_primary)
	{
		((IUnknown *)global_d3d_texture_render_primary)->Release();
		global_d3d_texture_render_primary= NULL;
	}
	if (global_d3d_surface_render_primary)
	{
		((IUnknown *)global_d3d_surface_render_primary)->Release();
		global_d3d_surface_render_primary= NULL;
	}
	if (global_d3d_surface_render_primary_depth_stencil)
	{
		((IUnknown *)global_d3d_surface_render_primary_depth_stencil)->Release();
		global_d3d_surface_render_primary_depth_stencil= NULL;
	}

	if (rasterizer_texture_release_callback)
		rasterizer_texture_release_callback(global_d3d_surface_back_buffer);
	if (global_d3d_surface_back_buffer)
	{
		((IUnknown *)global_d3d_surface_back_buffer)->Release();
		global_d3d_surface_back_buffer= NULL;
	}
}

extern ID3D11ShaderResourceView *global_d3d_texture_secondary_1;
extern ID3D11ShaderResourceView *global_d3d_texture_secondary_2;
extern ID3D11ShaderResourceView *global_d3d_texture_secondary_3;
extern ID3D11ShaderResourceView *global_d3d_texture_secondary_4;
extern ID3D11ShaderResourceView *global_d3d_texture_secondary_5;
extern ID3D11ShaderResourceView *global_d3d_texture_secondary_6;
extern ID3D11RenderTargetView *global_d3d_surface_secondary_1;
extern ID3D11RenderTargetView *global_d3d_surface_secondary_2;

__declspec(noinline) void rasterizer_secondary_targets_dispose(void)
{
	if (global_d3d_texture_secondary_1)
	{
		debug_track_nonheap_free(global_d3d_texture_secondary_1, THIS_FILE, 4478);
		if (global_d3d_texture_secondary_1)
		{
			((IUnknown *)global_d3d_texture_secondary_1)->Release();
			global_d3d_texture_secondary_1= NULL;
		}
	}
	if (global_d3d_texture_secondary_2)
	{
		rasterizer_deallocate_texture(global_d3d_texture_secondary_2);
		global_d3d_texture_secondary_2= NULL;
	}
	if (global_d3d_texture_secondary_3)
	{
		debug_track_nonheap_free(global_d3d_texture_secondary_3, THIS_FILE, 4490);
		if (global_d3d_texture_secondary_3)
		{
			((IUnknown *)global_d3d_texture_secondary_3)->Release();
			global_d3d_texture_secondary_3= NULL;
		}
	}
	if (global_d3d_texture_secondary_4)
	{
		debug_track_nonheap_free(global_d3d_texture_secondary_4, THIS_FILE, 4495);
		if (global_d3d_texture_secondary_4)
		{
			((IUnknown *)global_d3d_texture_secondary_4)->Release();
			global_d3d_texture_secondary_4= NULL;
		}
	}
	if (global_d3d_texture_secondary_5)
	{
		rasterizer_deallocate_texture(global_d3d_texture_secondary_5);
		global_d3d_texture_secondary_5= NULL;
	}
	if (global_d3d_texture_secondary_6)
	{
		rasterizer_deallocate_texture(global_d3d_texture_secondary_6);
		global_d3d_texture_secondary_6= NULL;
	}
	if (global_d3d_surface_secondary_1)
	{
		((IUnknown *)global_d3d_surface_secondary_1)->Release();
		global_d3d_surface_secondary_1= NULL;
	}
	if (global_d3d_surface_secondary_2)
	{
		((IUnknown *)global_d3d_surface_secondary_2)->Release();
		global_d3d_surface_secondary_2= NULL;
	}
	if (global_d3d_surface_render_z_as_target_z)
	{
		((IUnknown *)global_d3d_surface_render_z_as_target_z)->Release();
		global_d3d_surface_render_z_as_target_z= NULL;
	}
}

void rasterizer_preload_shaders_dispose(void);
void rasterizer_screen_effect_stop(void);
void rasterizer_particles_dispose(void);
void rasterizer_targets_dispose(void);
void rasterizer_default_bitmaps_dispose(void);
void rasterizer_transparent_geometry_dispose(void);
void rasterizer_vertex_shaders_dispose(void);
void rasterizer_dynavobgeom_dispose(void);
void rasterizer_screen_effect_dispose(void);
void rasterizer_vertex_shaders_unused_dispose(void);
void rasterizer_dispose_helper_18122f000(void);
void render_weather_release_pixel_shaders(void);
void rasterizer_dispose_helper_18120c6f0(void);
void rasterizer_dispose_helper_18118af90(void);
void rasterizer_debug_dispose(void);
void rasterizer_text_cache_dispose(void);
void rasterizer_profile_dispose(void);
void rasterizer_widgets_dispose(void);
void rasterizer_porn_dof_dispose(void);
void rasterizer_cinematics_dispose(void);
void texture_cache_delete(void);
void geometry_cache_delete(void);
void rasterizer_occlusion_dispose(void);
void rasterizer_text_dispose(void);
void rasterizer_shader_submit_dispose(void);
void rasterizer_dispose_helper_1811fd200(void);

void rasterizer_lock(void);
void rasterizer_unlock(void);

struct ID3D11DeviceContext_dispose : IUnknown
{
	virtual void __stdcall pad0(void) = 0; // wait - use explicit vtable struct below!
};

struct s_d3d11_context_dispose_vtbl
{
	void *methods[110];
	void (__stdcall *ClearState)(void *);
	void (__stdcall *Flush)(void *);
};

struct s_dxgi_swap_chain_present_vtbl
{
	void *methods[8];
	HRESULT (__stdcall *Present)(void *, UINT SyncInterval, UINT Flags);
};

struct s_shell_display;
struct s_shell_resource;
extern bool g_rasterizer_skip_dispose;
extern s_shell_display *g_rasterizer_display;
extern s_shell_resource *g_rasterizer_resource;

void rasterizer_dispose(void)
{
	if (!shell_application_type() && g_rasterizer_skip_dispose)
	{
		return;
	}
	if (!rasterizer_globals.initialized)
	{
		return;
	}

	rasterizer_lock();
	rasterizer_screen_effect_stop();
	rasterizer_particles_dispose();
	rasterizer_primary_targets_dispose();
	rasterizer_secondary_targets_dispose();
	rasterizer_targets_dispose();
	rasterizer_default_bitmaps_dispose();
	rasterizer_transparent_geometry_dispose();
	rasterizer_vertex_shaders_dispose();
	rasterizer_dynavobgeom_dispose();
	rasterizer_screen_effect_dispose();
	rasterizer_vertex_shaders_unused_dispose();
	rasterizer_dispose_helper_18122f000();
	render_weather_release_pixel_shaders();
	rasterizer_dispose_helper_18120c6f0();
	rasterizer_debug_dispose();
	rasterizer_text_cache_dispose();
	rasterizer_profile_dispose();
	rasterizer_dispose_helper_18118af90();
	rasterizer_widgets_dispose();
	rasterizer_porn_dof_dispose();
	rasterizer_cinematics_dispose();
	texture_cache_delete();
	geometry_cache_delete();
	rasterizer_occlusion_dispose();
	rasterizer_text_dispose();
	rasterizer_shader_submit_dispose();
	rasterizer_dispose_helper_1811fd200();
	if (rasterizer_device)
	{
		(*(s_d3d11_context_dispose_vtbl **)rasterizer_device)->ClearState(rasterizer_device);
		(*(s_d3d11_context_dispose_vtbl **)rasterizer_device)->Flush(rasterizer_device);
	}
	if (g_rasterizer_display)
	{
		((IUnknown *)g_rasterizer_display)->Release();
		g_rasterizer_display= NULL;
	}
	if (g_rasterizer_resource)
	{
		((IUnknown *)g_rasterizer_resource)->Release();
		g_rasterizer_resource= NULL;
	}
	if (rasterizer_device)
	{
		((IUnknown *)rasterizer_device)->Release();
		rasterizer_device= NULL;
	}
	if (rasterizer_d3d_device)
	{
		rasterizer_d3d_device->Release();
		rasterizer_d3d_device= NULL;
	}
	rasterizer_unlock();
	rasterizer_globals.initialized= false;
}

bool bink_playback_in_progress(void);
void rasterizer_synchronize_textures(void);
void rasterizer_particles_frame_end(void);
bool rasterizer_loading_screen_active(void);

extern void (*g_rasterizer_end_frame)(void *, void *);
extern bool g_is_allow_vsync;



void rasterizer_present(bitmap_data *bitmap, bool force)
{
	if (bink_playback_in_progress())
	{
		return;
	}

	match_assert(THIS_FILE, 3005, global_d3d_device);
	rasterizer_globals.unknownD5= false;
	rasterizer_synchronize_textures();

	UINT present_flags= 0;
	if (g_rasterizer_end_frame)
	{
		g_rasterizer_end_frame(g_rasterizer_display, &present_flags);
	}
	struct s_dxgi_swap_chain : IUnknown
	{
		virtual void __stdcall pad3() = 0;
		virtual void __stdcall pad4() = 0;
		virtual void __stdcall pad5() = 0;
		virtual void __stdcall pad6() = 0;
		virtual void __stdcall pad7() = 0;
		virtual HRESULT __stdcall Present(UINT SyncInterval, UINT Flags) = 0;
	};
	HRESULT hr= ((s_dxgi_swap_chain *)g_rasterizer_display)->Present(g_is_allow_vsync, present_flags);
	if (FAILED(hr))
	{
		rasterizer_dx11_error(hr, "global_d3d_chain->Present(g_is_allow_vsync, renderDisplayParameters.PresentFlags)");
		error(_error_silent, "### ERROR rasterizer_present failed");
		rasterizer_globals.device_lost= true;
		return;
	}
	rasterizer_globals.frame_index++;
	rasterizer_particles_frame_end();
	if (!rasterizer_loading_screen_active())
	{
		rasterizer_preload_queued_textures();
	}
}

void rasterizer_shader_signal_new_view(void);
bool rasterizer_is_fullscreen(void);
void render_scene(long, bool, bool, bool, long, long, real);
void profile_enter(wchar_t const *);
void profile_exit(void);
extern bool g_rasterizer_debug_flag_181ce94c4;
extern long g_rasterizer_debug_mode_181ce94d4;

void rasterizer_render_scene(bool force_simple)
{
	rasterizer_shader_signal_new_view();
	if (g_rasterizer_debug_flag_181ce94c4)
	{
		render_scene(4, false, false, false, 0, 0, 0.0f);
	}
	else if (rasterizer_debug_options.debug_view)
	{
		render_scene(5, false, false, false, 0, 0, 0.0f);
	}
	else if (g_rasterizer_debug_mode_181ce94d4 > 0 && !((1 << g_rasterizer_debug_mode_181ce94d4) & 0xC0))
	{
		render_scene(0, true, false, false, 0, 0, 0.0f);
	}
	else if (global_window_parameters.rasterizer_target == 2)
	{
		profile_enter(L"render_scene_dynamic_envmap");
		render_scene(1, true, false, false, 0, 0, 0.0f);
		profile_exit();
	}
	else
	{
		bool a= !force_simple && global_frame_parameters.frame_type != 6;
		bool b= !force_simple && global_frame_parameters.frame_type != 7 && rasterizer_is_fullscreen();
		profile_enter(L"render_scene_normally");
		render_scene(1, true, a, b, 0, 0, 0.0f);
		profile_exit();
	}
}

real rasterizer_get_near_clip_distance(void);
real rasterizer_get_far_clip_distance(void);
void rasterizer_profile_frame_begin(void);
void rasterizer_occlusion_frame_begin(void);
struct c_prt_manager
{
	static void init_frame(void);
};

void rasterizer_frame_begin(rasterizer_frame_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 1867, global_d3d_device);
	match_assert(THIS_FILE, 1869, parameters);
	match_assert(THIS_FILE, 1870, parameters->frame_type>_render_frame_none && parameters->frame_type<NUMBER_OF_RENDER_FRAME_TYPES);
	match_assert(THIS_FILE, 1871, parameters->time>=0.0f);
	global_frame_parameters= *parameters;
	rasterizer_globals.z_near_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_near, _rasterizer_z_value_z_buffer);
	rasterizer_globals.z_far_value= rasterizer_distance_to_z_value(rasterizer_globals.clip_planes.z_far, _rasterizer_z_value_z_buffer);
	if (rasterizer_globals.clip_planes.z_near == 0.0f)
	{
		rasterizer_globals.clip_planes.z_near= rasterizer_clip_defaults.z_near;
	}
	if (rasterizer_globals.clip_planes.z_far == 0.0f)
	{
		rasterizer_globals.clip_planes.z_far= rasterizer_clip_defaults.z_far;
	}
	rasterizer_globals.clip_planes.z_near= rasterizer_get_near_clip_distance();
	rasterizer_globals.clip_planes.z_far= rasterizer_get_far_clip_distance();
	rasterizer_profile_frame_begin();
	rasterizer_occlusion_frame_begin();
	match_assert(THIS_FILE, 1899, !rasterizer_loading_screen_active());
	global_rasterizer_state.light.unknown189= false;
	global_rasterizer_state.light.rendering_lightmap_shadows= false;
	rasterizer_globals.geometry_decompression_dirty= true;
	rasterizer_globals.particle_constants_dirty= true;
	c_prt_manager::init_frame();
}

enum
{
	NUMBER_OF_RASTERIZER_BUFFER_USAGES = 3,
	D3D11_BIND_INDEX_BUFFER = 2
};

extern void (*rasterizer_texture_alloc_callback)(void *hardware_format, size_t size, char const *file, long line, long type);
extern long global_d3d_index_buffer_count;
extern long g_index_buffer_next_index;
extern ID3D11Resource *g_index_buffers[100000];

bool rasterizer_allocate_vertex_buffer(long vertex_count, long vertex_size, long extra_bytes, long usage, void **out_hardware_format)
{
	bool success;
	ID3D11Buffer *pVertexBuffer= NULL;
	long byte_size= vertex_count * vertex_size + extra_bytes;

	match_assert(THIS_FILE, 6135, global_d3d_device);
	match_assert(THIS_FILE, 6136, out_hardware_format);
	match_assert(THIS_FILE, 6137, usage>=0 && usage<NUMBER_OF_RASTERIZER_BUFFER_USAGES);

	D3D11_BUFFER_DESC desc;
	desc.ByteWidth= byte_size;
	desc.Usage= D3D11_USAGE_DYNAMIC;
	desc.BindFlags= D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags= D3D11_CPU_ACCESS_WRITE;
	desc.MiscFlags= 0;
	desc.StructureByteStride= 0;

	if (rasterizer_d3d_call_begin)
		rasterizer_d3d_call_begin(THIS_FILE, 6147);
	HRESULT result= global_d3d->CreateBuffer(&desc, NULL, &pVertexBuffer);
	if (result >= 0)
	{
		success= true;
	}
	else
	{
		success= false;
		rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &pVertexBuffer)");
	}
	if (rasterizer_d3d_call_end)
		rasterizer_d3d_call_end();

	success= success && pVertexBuffer != NULL;
	if (pVertexBuffer && rasterizer_texture_alloc_callback)
		rasterizer_texture_alloc_callback(pVertexBuffer, byte_size, THIS_FILE, 6154, 2);

	*out_hardware_format= pVertexBuffer;
	if (success)
		debug_track_nonheap_alloc(pVertexBuffer, byte_size, (debug_memory_type)0, THIS_FILE, 6160, "DX11", "VertexBuffer", NULL);

	return success;
}

bool rasterizer_allocate_index_buffer(long index_count, long usage, long *out_hardware_format)
{
	enum
	{
		k_index_buffer_max_size = 0x40000,
		k_index_buffer_pool_size = 0x80000
	};
	bool success= index_count <= k_index_buffer_max_size;
	long hardware_format= NONE;

	match_assert(THIS_FILE, 6078, out_hardware_format);
	match_assert(THIS_FILE, 6079, (usage >= 0) && (usage < NUMBER_OF_RASTERIZER_BUFFER_USAGES));

	if (shell_application_type() && index_count <= k_index_buffer_max_size)
	{
		if (global_d3d_index_buffer_count == 0 || g_index_buffer_next_index + index_count > global_d3d_index_buffer_count * k_index_buffer_max_size)
		{
			D3D11_BUFFER_DESC desc;
			desc.ByteWidth= k_index_buffer_pool_size;
			desc.Usage= D3D11_USAGE_DYNAMIC;
			desc.BindFlags= D3D11_BIND_INDEX_BUFFER;
			desc.CPUAccessFlags= D3D11_CPU_ACCESS_WRITE;
			desc.MiscFlags= 0;
			desc.StructureByteStride= 0;

			ID3D11Buffer *pIndexBuffer= NULL;
			if (rasterizer_d3d_call_begin)
				rasterizer_d3d_call_begin(THIS_FILE, 6096);
			HRESULT result= global_d3d->CreateBuffer(&desc, NULL, &pIndexBuffer);
			if (result >= 0)
			{
				success= true;
			}
			else
			{
				success= false;
				rasterizer_dx11_error(result, "global_d3d->CreateBuffer(&desc, NULL, &pIndexBuffer)");
			}
			if (rasterizer_d3d_call_end)
				rasterizer_d3d_call_end();

			success= success && pIndexBuffer != NULL;
			if (pIndexBuffer && rasterizer_texture_alloc_callback)
				rasterizer_texture_alloc_callback(pIndexBuffer, k_index_buffer_pool_size, THIS_FILE, 6103, 2);

			if (success)
			{
				if (global_d3d_index_buffer_count < 100000)
				{
					debug_track_nonheap_alloc(pIndexBuffer, k_index_buffer_pool_size, (debug_memory_type)0, THIS_FILE, 6108, "DX11", "IndexBuffer", NULL);
					g_index_buffers[global_d3d_index_buffer_count]= (ID3D11Resource *)pIndexBuffer;
					global_d3d_index_buffer_count++;
					g_index_buffer_next_index= (global_d3d_index_buffer_count - 1) * k_index_buffer_max_size;
				}
			}
		}

		if (success)
		{
			hardware_format= g_index_buffer_next_index;
			g_index_buffer_next_index+= index_count;
		}
	}

	*out_hardware_format= hardware_format;
	return success;
}

void rasterizer_window_get_fog(s_render_fog *fog)
{
	match_assert(THIS_FILE, 2297, fog);
	*fog= global_window_parameters.fog;
}

void rasterizer_fog_scene_begin(s_render_fog const *fog, real_point3d const *camera_position, real_vector3d const *camera_forward);

void rasterizer_window_set_fog(s_render_fog const *fog)
{
	match_assert(THIS_FILE, 2309, fog);
	global_window_parameters.fog= *fog;
	rasterizer_fog_scene_begin(&global_window_parameters.fog, &render.camera.position, &render.camera.forward);
}

struct D3D11_BOX
{
	UINT left;
	UINT top;
	UINT front;
	UINT right;
	UINT bottom;
	UINT back;
};

struct s_d3d11_rtv_vtbl
{
	void *methods[7];
	void (__stdcall *GetResource)(void *, ID3D11Resource **);
};

struct s_d3d11_ctx_copy_vtbl
{
	void *methods[46];
	void (__stdcall *CopySubresourceRegion)(void *, ID3D11Resource *, UINT, UINT, UINT, UINT, ID3D11Resource *, UINT, D3D11_BOX const *);
};

void rasterizer_copy_surface(ID3D11RenderTargetView *src, RECT const *src_rect, ID3D11RenderTargetView *dst, RECT const *dst_rect)
{
	match_assert(THIS_FILE, 6707, src && dst);
	if (!src || !dst)
	{
		return;
	}

	ID3D11Resource *src_resource= NULL;
	ID3D11Resource *dst_resource= NULL;
	(*(s_d3d11_rtv_vtbl **)src)->GetResource(src, &src_resource);
	(*(s_d3d11_rtv_vtbl **)dst)->GetResource(dst, &dst_resource);
	match_assert(THIS_FILE, 6714, src_resource && dst_resource);

	if (!src_rect && !dst_rect)
	{
		(*(s_d3d11_ctx_copy_vtbl **)rasterizer_device)->CopySubresourceRegion(rasterizer_device, dst_resource, 0, 0, 0, 0, src_resource, 0, NULL);
	}
	else
	{
		match_assert(THIS_FILE, 6723, src_rect && dst_rect);
		match_assert(THIS_FILE, 6725, src_rect->right - src_rect->left == dst_rect->right - dst_rect->left);
		match_assert(THIS_FILE, 6726, src_rect->bottom - src_rect->top == dst_rect->bottom - dst_rect->top);
		if (src_rect->right - src_rect->left == dst_rect->right - dst_rect->left &&
			src_rect->bottom - src_rect->top == dst_rect->bottom - dst_rect->top)
		{
			D3D11_BOX src_box;
			src_box.left= src_rect->left;
			src_box.top= src_rect->top;
			src_box.front= 0;
			src_box.right= src_rect->right;
			src_box.bottom= src_rect->bottom;
			src_box.back= 0;
			(*(s_d3d11_ctx_copy_vtbl **)rasterizer_device)->CopySubresourceRegion(rasterizer_device, dst_resource, 0, dst_rect->left, dst_rect->top, 0, src_resource, 0, &src_box);
		}
	}

	if (src_resource)
	{
		((IUnknown *)src_resource)->Release();
		src_resource= NULL;
	}
	if (dst_resource)
	{
		((IUnknown *)dst_resource)->Release();
	}
}

void *rasterizer_get_current_render_target(void);
void *rasterizer_get_current_depth_stencil(void);
unsigned long rasterizer_get_renderstate(unsigned long state);
void rasterizer_submit_pixel_shader_18121e750(long index);
void rasterizer_submit_sampler_state(unsigned long stage, unsigned long state, unsigned long value);
bool rasterizer_submit_render_target(void const *surface, void const *depth_stencil, bool force);
bool rasterizer_viewport_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

struct s_dx11_viewport
{
	float TopLeftX;
	float TopLeftY;
	float Width;
	float Height;
	float MinDepth;
	float MaxDepth;
};

struct s_d3d11_ctx_viewport_vtbl
{
	void *pad_0_43[44];
	void (__stdcall *RSSetViewports)(void *, UINT NumViewports, s_dx11_viewport const *pViewports);
	void *pad_45_94[50];
	void (__stdcall *RSGetViewports)(void *, UINT *pNumViewports, s_dx11_viewport *pViewports);
};

void rasterizer_copy_texture_to_target(ID3D11ShaderResourceView *src, RECT const *src_rect, short dst_target, RECT const *dst_rect)
{
	if (!src || !dst_target)
	{
		return;
	}

	void *saved_target= rasterizer_get_current_render_target();
	void *saved_depth_stencil= rasterizer_get_current_depth_stencil();
	UINT num_viewports= 1;
	s_dx11_viewport saved_viewport;
	(*(s_d3d11_ctx_viewport_vtbl **)rasterizer_device)->RSGetViewports(rasterizer_device, &num_viewports, &saved_viewport);

	rasterizer_set_target(dst_target, 0, false);
	rasterizer_submit_texture(0, src);
	unsigned long saved_colorwrite= rasterizer_get_renderstate(0xa8);
	rasterizer_submit_renderstate(0xa8, 0xf);
	rasterizer_submit_pixel_shader_18121e750(1);
	rasterizer_submit_renderstate(0x1b, 0);
	rasterizer_submit_sampler_state(0, 5, 2);
	rasterizer_submit_sampler_state(0, 6, 2);
	rasterizer_submit_sampler_state(0, 1, 3);
	rasterizer_submit_sampler_state(0, 2, 3);

	real_rectangle2d bounds;
	real_rectangle2d *p_bounds= NULL;
	if (src_rect)
	{
		bounds.x0= (real)src_rect->left;
		bounds.x1= (real)src_rect->right;
		bounds.y0= (real)src_rect->top;
		bounds.y1= (real)src_rect->bottom;
		p_bounds= &bounds;
	}
	rasterizer_fullscreen_quad_draw(p_bounds, NULL, rasterizer_viewport_get_register, NULL, NULL, 1, true);

	rasterizer_submit_renderstate(0xa8, saved_colorwrite);
	rasterizer_submit_texture(0, NULL);
	rasterizer_submit_render_target(saved_target, saved_depth_stencil, true);
	(*(s_d3d11_ctx_viewport_vtbl **)rasterizer_device)->RSSetViewports(rasterizer_device, 1, &saved_viewport);
}

void rasterizer_set_stencil_mode(short mode);
void rasterizer_setup_windows_vertex_shader_constants(bool is_texture_camera, render_camera const &camera, render_projection const &projection, long rasterizer_target);
void rasterizer_profile_begin(long index);
void rasterizer_profile_end(long index);
unsigned long real_rgb_color_to_pixel32(real_rgb_color const *color);
void rasterizer_clear_helper_1811e7c30(long flags, unsigned long color, real z, unsigned char stencil);
void rasterizer_shader_submit_reset(void);

extern long g_rasterizer_cull_state_183d2d568;
extern long g_rasterizer_fill_state_183d2d44c;

void rasterizer_setup_window(rasterizer_window_begin_parameters const *parameters)
{
	global_window_parameters= *parameters;
	if (rasterizer_debug_options.tiny && parameters->window_index != NONE)
	{
		rasterizer_clear(0x61, 0, 1.0f, 0);
		global_window_parameters.camera.viewport_bounds.x0= (global_window_parameters.camera.viewport_bounds.x0 + 3 * global_window_parameters.camera.viewport_bounds.x1) / 4;
		global_window_parameters.camera.viewport_bounds.y0= (global_window_parameters.camera.viewport_bounds.y0 + 3 * global_window_parameters.camera.viewport_bounds.y1) / 4;
	}
	switch (parameters->rasterizer_target)
	{
	case _rasterizer_target_render_primary:
	case 2:
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_primary;
		break;
	case 1:
		global_rasterizer_state.rasterizer_target= _rasterizer_target_render_secondary;
		break;
	default:
		match_unreachable(THIS_FILE, 2171);
		break;
	}
	if (parameters->rasterizer_target == _rasterizer_target_render_primary)
	{
		match_assert(THIS_FILE, 2176, parameters->camera.z_near!=0.0f);
	}
	else
	{
		rasterizer_profile_enable(false);
	}
	match_assert(THIS_FILE, 2184, global_d3d_device);
	rasterizer_set_stencil_mode(0);
	g_rasterizer_cull_state_183d2d568= 3;
	g_rasterizer_fill_state_183d2d44c= 2;
	rasterizer_setup_windows_vertex_shader_constants(parameters->is_texture_camera, parameters->camera, parameters->projection, parameters->rasterizer_target);
	rasterizer_profile_begin(34);
	switch (global_window_parameters.clear_mode)
	{
	case 0:
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		break;
	case 1:
	case 2:
	{
		unsigned long color= real_rgb_color_to_pixel32(&global_window_parameters.clear_color);
		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
		rasterizer_clear_helper_1811e7c30(0x61, color, 1.0f, 0);
		break;
	}
	default:
		match_unreachable(THIS_FILE, 2258);
		break;
	}
	rasterizer_profile_end(34);
	rasterizer_submit_renderstate(8, rasterizer_debug_options.wireframe_enabled ? 2 : 3);
	rasterizer_shader_submit_reset();
	if (parameters->fog_valid)
	{
		rasterizer_window_set_fog(&parameters->fog);
	}
}

bool rasterizer_is_windowed(void)
{
	return rasterizer_globals.display_mode == _rasterizer_display_mode_windowed;
}

DWORD rasterizer_get_window_style(long display_mode, DWORD *extended_style)
{
	if (extended_style)
	{
		*extended_style= 0;
	}

	if (display_mode == _rasterizer_display_mode_windowed)
	{
		return WS_OVERLAPPEDWINDOW;
	}
	else if (display_mode == _rasterizer_display_mode_borderless)
	{
		if (extended_style)
		{
			*extended_style= WS_EX_TOPMOST;
		}

		return WS_POPUP;
	}
	else
	{
		return 0;
	}
}

void rasterizer_preload_created_textures(void)
{
}

unsigned long rasterizer_sample_hack_palette(long palette_index, long color_index)
{
	return 0x00FF4060;
}

bool rasterizer_dump_target_to_bmp_file_safe(short rasterizer_target, char const *file_name)
{
	match_unreachable(THIS_FILE, 3364);

	return false;
}

enum
{
	MAXIMUM_NODES_PER_RENDER_MODEL_SECTION = 40,
	VSH_CONSTANTS__NODE_MATRICES_START_INDEX = 50
};

void rasterizer_set_model_skinning(long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices(global_rasterizer_state.model_skinning, region_index, &count);

		match_assert(THIS_FILE, 5320, count>0 && count<=MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
		g_vertex_shader_constants.set(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3);
		rasterizer_globals.particle_constants_dirty= true;
	}
	else
	{
		s_model_skinning_matrix identity=
		{
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f }
		};

		count= 1;
		g_vertex_shader_constants.set(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, &identity, count * 3);
	}
}

void rasterizer_set_model_skinning_new(long model_skinning_memory_index, long region_index)
{
	long count= 0;

	if (region_index != NONE)
	{
		s_model_skinning_matrix const *matrices= model_skinning_get_region_matrices((s_model_skinning const *)rasterizer_memory_get(model_skinning_memory_index), region_index, &count);

		match_assert(THIS_FILE, 5358, count>0 && count<=MAXIMUM_NODES_PER_RENDER_MODEL_SECTION);
		g_vertex_shader_constants.copy(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, matrices, count * 3);
		rasterizer_globals.particle_constants_dirty= true;
	}
	else
	{
		s_model_skinning_matrix identity=
		{
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f }
		};

		count= 1;
		g_vertex_shader_constants.copy(VSH_CONSTANTS__NODE_MATRICES_START_INDEX, &identity, count * 3);
	}
}

void rasterizer_set_frustum_z(real z_near, real z_far)
{
	bool success= true;

	match_assert(THIS_FILE, 5409, global_d3d_device);
	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_frustum_z failed");
	}
}

void rasterizer_surface_clear(void const *surface, unsigned long color)
{
	match_unreachable(THIS_FILE, 5722);
}

void rasterizer_surface_unlock(void const *surface)
{
	match_unreachable(THIS_FILE, 5754);
}

long rasterizer_xbox_get_default_shader_implementation_index(long shader_index, long level_of_detail, long pass_index, long render_layer, bool skinned, bool first_person)
{
	long default_implementation_index= 0;
	s_shader_definition const *shader= (s_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
	long pass_count= shader_get_pass_count(shader_index, level_of_detail, render_layer);

	if (pass_count > 0)
	{
		switch (render_layer)
		{
		case _render_layer_shadow_buffer_generate:
			default_implementation_index= render_light_get_implementation_shadow_buffer_generate(skinned, first_person);
			break;
		case _render_layer_shadow_buffer_apply:
			default_implementation_index= render_light_get_implementation_shadow_buffer_apply(shader->specular_type != 0, true, first_person);
			break;
		case _render_layer_lightaccum_diffuse:
			default_implementation_index= render_light_get_implementation_lightaccum(shader->specular_type != 0, true, first_person);
			break;
		case _render_layer_lightaccum_specular:
			default_implementation_index= render_light_get_implementation_lightaccum_specular(shader->specular_type != 0, true);
			break;
		case _render_layer_lightmap_indirect:
			default_implementation_index= rasterizer_lightmaps_available() ? NONE : 3;
			break;
		}
	}
	else
	{
		default_implementation_index= NONE;
	}

	return default_implementation_index;
}

static HWND blackness_hwnd;

static LRESULT CALLBACK blackness_window_proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_ERASEBKGND:
		return TRUE;
	case WM_PAINT:
	{
		PAINTSTRUCT paint;
		RECT client_rect;
		HDC hdc= BeginPaint(hwnd, &paint);

		GetClientRect(hwnd, &client_rect);
		PatBlt(hdc, client_rect.left, client_rect.top, client_rect.right - client_rect.left, client_rect.bottom - client_rect.top, BLACKNESS);
		EndPaint(hwnd, &paint);
		return 0;
	}
	case WM_CREATE:
		SetWindowLongW(hwnd, GWL_STYLE, GetWindowLongW(hwnd, GWL_STYLE) & ~WS_CAPTION);
		return TRUE;
	case WM_DESTROY:
		match_assert(THIS_FILE, 1208, blackness_hwnd);
		if (blackness_hwnd)
		{
			DestroyWindow(blackness_hwnd);
			blackness_hwnd= NULL;
		}
		return 0;
	}

	return DefWindowProcW(hwnd, message, wParam, lParam);
}

/* A black window over the whole screen while a movie starts. The name is a guess after the texts. */
void rasterizer_blackness_window_initialize(void)
{
	static WNDCLASSEXW window_class;
	static bool registered;
	short width= rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	short height= rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

	match_assert(THIS_FILE, 1230, !blackness_hwnd);
	if (!blackness_hwnd)
	{
		if (!registered)
		{
			HICON icon= LoadIconA(GetModuleHandleA(NULL), MAKEINTRESOURCEA(101));

			if (!icon)
			{
				icon= LoadIconA(NULL, IDI_APPLICATION);
			}

			memset(&window_class, 0, sizeof(window_class));
			window_class.cbSize= sizeof(window_class);
			window_class.style= 0;
			window_class.lpfnWndProc= blackness_window_proc;
			window_class.cbClsExtra= 0;
			window_class.cbWndExtra= 0;
			window_class.hInstance= window_globals.hInstance;
			window_class.hIcon= icon;
			window_class.hCursor= LoadCursorA(NULL, IDC_ARROW);
			window_class.hbrBackground= NULL;
			window_class.lpszMenuName= NULL;
			window_class.lpszClassName= L"blackness window";
			window_class.hIconSm= NULL;
			registered= RegisterClassExW(&window_class)>0;
		}

		long screen_width;
		long screen_height;

		if (registered)
		{
			blackness_hwnd= CreateWindowExW(WS_EX_TOPMOST, L"blackness window", window_globals.window_title, WS_POPUP, 0, 0, width, height, GetDesktopWindow(), NULL, window_class.hInstance, NULL);
		}
		screen_width= GetSystemMetrics(SM_CXSCREEN);
		screen_height= GetSystemMetrics(SM_CYSCREEN);
		SetWindowPos(window_globals.hWnd, NULL, 0, 0, screen_width, screen_height, SWP_SHOWWINDOW);
		if (blackness_hwnd)
		{
			RECT client_rect;
			HDC hdc;

			ShowWindow(blackness_hwnd, SW_RESTORE);
			SetWindowPos(blackness_hwnd, NULL, 0, 0, screen_width, screen_height, SWP_SHOWWINDOW);
			hdc= GetDC(blackness_hwnd);
			GetClientRect(blackness_hwnd, &client_rect);
			PatBlt(hdc, client_rect.left, client_rect.top, client_rect.right - client_rect.left, client_rect.bottom - client_rect.top, BLACKNESS);
			ReleaseDC(blackness_hwnd, hdc);
			SendMessageA(blackness_hwnd, WM_PAINT, 0, 0);
			PostMessageA(blackness_hwnd, WM_DESTROY, 0, 0);
		}
	}
}

/* the name is a guess: rasterizer_flush_palettes_for_new_bsp follows it */
void rasterizer_flush_palettes_for_bsp_load(void)
{
}

bool rasterizer_reset_device(bool unused)
{
	rasterizer_globals.device_lost= false;

	return true;
}

bool rasterizer_surface_lock(void const *surface, long *width, long *height, long *pitch, void **data)
{
	return false;
}

void rasterizer_ui_begin(void)
{
}

void rasterizer_ui_end(void)
{
}

long rasterizer_vblank_callback(void const *data)
{
	return 0;
}

bool rasterizer_wait_complete(void)
{
	return true;
}
