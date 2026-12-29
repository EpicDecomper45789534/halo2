/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "cseries/debug_memory.h"
#include "effects/decals.h"
#include "game/game_globals.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_memory_pool.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_active_camouflage.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_water.h"
#include "render/render_cameras.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox.c"

#define RASTERIZER_DEVICE_CREATION_FLAGS D3DCREATE_HARDWARE_VERTEXPROCESSING

enum
{
	RASTERIZER_MAXIMUM_TEXTURE_STAGES = 4,
	RASTERIZER_MAXIMUM_NODES_PER_MODEL = 44
};

enum
{
	MAXIMUM_RENDERED_DISTANT_LIGHTS = 2,
	MAXIMUM_RENDERED_POINT_LIGHTS = 2
};

enum
{
	RASTERIZER_TARGET_RENDER_SECONDARY_WIDTH = 320,
	RASTERIZER_TARGET_RENDER_SECONDARY_HEIGHT = 240,
	RASTERIZER_TARGET_WATER_SIZE = 128,
	RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS = 4,
	RASTERIZER_TARGET_UNKNOWN_SIZE = 64,
	RASTERIZER_TARGET_SHADOW_PRIMARY_SIZE = 128,
	RASTERIZER_TARGET_SHADOW_SECONDARY_SIZE = 128,
	RASTERIZER_TARGET_SUN_GLOW_SIZE = 64
};

enum
{
	VSH_CONSTANTS__FRUSTUM_OFFSET = -96,
	VSH_CONSTANTS__FRUSTUM_COUNT = 8,

	VSH_CONSTANTS__FOG_OFFSET = -88,
	VSH_CONSTANTS__FOG_COUNT = 4,

	VSH_CONSTANTS__LIGHTING_OFFSET = -79,
	VSH_CONSTANTS__LIGHTING_COUNT = 11,

	VSH_CONSTANTS__SCREENPROJ_OFFSET = -68,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

/* the headers of the back buffer's textures and of the surfaces that alias others */
#define SCREEN_HEADER_COMMON (D3DCOMMON_TYPE_TEXTURE | 1)
#define SCREEN_HEADER_FORMAT 0x00011229
#define SCREEN_HEADER_SIZE 0x271DF27F

#define D3DFORMAT_MIPMAP_LEVELS_MASK 0x000F0000
#define D3DFORMAT_MIPMAP_LEVELS_SHIFT 16

/* ---------- types */

struct rasterizer_point_light_constants
{
	real_point3d position;
	real inverse_radius_squared;
	real_vector3d direction;
	real falloff_scale;
	real_rgb_color color;
	real falloff_offset;
};

struct rasterizer_distant_light_constants
{
	real_vector3d direction;
	real unused0;
	real_rgb_color color;
	real unused1;
};

struct rasterizer_lighting_constants
{
	struct rasterizer_point_light_constants point_lights[MAXIMUM_RENDERED_POINT_LIGHTS];
	struct rasterizer_distant_light_constants distant_lights[MAXIMUM_RENDERED_DISTANT_LIGHTS];
	real_rgb_color ambient_color;
	real unused;
};

struct window_globals
{
	HINSTANCE instance;
	HWND window;
	HWND hWndPresentTarget;
};

/* ---------- prototypes */

void SetupSmartStates(void);
void *rasterizer_get_target(short target, short mipmap_index);
void rasterizer_set_model_lighting_point_light(long light_index, short index, struct rasterizer_lighting_constants *lighting_constants);
void rasterizer_set_model_lighting_distant_light(struct render_distant_light const *light, short index, struct rasterizer_lighting_constants *lighting_constants);

/* ---------- globals */

static short current_vertex_shader_index = NONE;

static IDirect3D8 *d3d;
static D3DPalette *d3d_palette;

/* the back buffers as textures */
static IDirect3DBaseTexture8 *global_d3d_texture_render_primary[2];
static IDirect3DSurface8 *global_d3d_surface_render_primary;
static IDirect3DSurface8 *global_d3d_surface_render_primary_z;
static IDirect3DSurface8 *global_d3d_surface_render_primary_z_as_target;
static IDirect3DBaseTexture8 *global_d3d_texture_render_primary_z;
static IDirect3DTexture8 *global_d3d_texture_render_secondary;
static IDirect3DTexture8 *global_d3d_texture_render_secondary_z;
static IDirect3DSurface8 *global_d3d_surface_render_secondary;
static IDirect3DSurface8 *global_d3d_surface_render_secondary_z;
static IDirect3DTexture8 *global_d3d_texture_water;
static IDirect3DSurface8 *global_d3d_surface_water[RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS];
static IDirect3DTexture8 *global_d3d_texture_unknown7;
static IDirect3DSurface8 *global_d3d_surface_unknown7;
static IDirect3DTexture8 *global_d3d_texture_unknown8[NUMBER_OF_UNKNOWN_TARGETS];
static IDirect3DSurface8 *global_d3d_surface_unknown8[NUMBER_OF_UNKNOWN_TARGETS];
static HWND global_present_target_window;
static IDirect3DTexture8 *global_d3d_texture_shadow_primary;
static IDirect3DSurface8 *global_d3d_surface_shadow_primary;
static IDirect3DTexture8 *global_d3d_texture_shadow_secondary;
static IDirect3DSurface8 *global_d3d_surface_shadow_secondary;
static IDirect3DTexture8 *global_d3d_texture_sun_glow_primary;
static IDirect3DSurface8 *global_d3d_surface_sun_glow_primary;
static IDirect3DTexture8 *global_d3d_texture_sun_glow_secondary;
static IDirect3DSurface8 *global_d3d_surface_sun_glow_secondary;


IDirect3DDevice8 *global_d3d_device = NULL;
D3DCAPS8 global_d3d_caps;
IDirect3DBaseTexture8 *texture_table[RASTERIZER_MAXIMUM_TEXTURE_STAGES];
DWORD texturestagestate_table[D3DTSS_MAXSTAGES][D3DTSS_MAX];
DWORD renderstate_table[D3DRS_MAX];

extern struct window_globals window_globals;

/* ---------- public code */

boolean rasterizer_preinitialize__fill_you_up_with_the_devils_cock(void)
{
	boolean success = TRUE;

	d3d = Direct3DCreate8(D3D_SDK_VERSION);

	if (!d3d)
	{
		error(_error_silent, "### ERROR failed to create D3D object");
		success = FALSE;
	}
	else
	{
		D3DPRESENT_PARAMETERS d3d_present_parameters;

		csmemset(&d3d_present_parameters, 0, sizeof(d3d_present_parameters));
		d3d_present_parameters.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
		d3d_present_parameters.Windowed = FALSE;
		d3d_present_parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
		d3d_present_parameters.EnableAutoDepthStencil = TRUE;
		d3d_present_parameters.AutoDepthStencilFormat = D3DFMT_D24S8;
		d3d_present_parameters.BackBufferFormat = D3DFMT_A8R8G8B8;
		d3d_present_parameters.BackBufferWidth = 640;
		d3d_present_parameters.BackBufferHeight = 480;
		d3d_present_parameters.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_DEFAULT;

		RASTERIZER_XBOX_CALL(IDirect3D8_CreateDevice(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, NULL, RASTERIZER_DEVICE_CREATION_FLAGS, &d3d_present_parameters, &global_d3d_device));

		if (!global_d3d_device)
		{
			success = FALSE;
		}

		if (!success)
		{
			global_d3d_device = NULL;
			error(_error_silent, "### ERROR failed to create D3D device");
		}
		else
		{
			IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &global_d3d_caps);
			IDirect3DDevice8_Present(global_d3d_device, NULL, NULL, NULL, NULL);
			success = TRUE;

			if (global_d3d_device)
			{
				IDirect3DDevice8_Release(global_d3d_device);
				global_d3d_device = NULL;
			}

			if (d3d)
			{
				IDirect3D8_Release(d3d);
				d3d = NULL;
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_preinitialize failed");
	}

	return success;
}

void *rasterizer_get_bitmap_default_hardware_format(struct bitmap_data *bitmap)
{
	void *hardware_format;

	match_assert(THIS_FILE, 162, bitmap);

	switch (bitmap->type)
	{
	case _bitmap_type_2d:
		hardware_format = rasterizer_globals.default_2d_hardware_format;
		break;
	case _bitmap_type_3d:
		hardware_format = rasterizer_globals.default_2d_hardware_format;
		break;
	case _bitmap_type_cube_map:
		hardware_format = rasterizer_globals.default_cm_hardware_format;
		break;
	default:
		match_vassert(THIS_FILE, 176, FALSE, "### ERROR unsupported bitmap type");
		break;
	}

	match_assert(THIS_FILE, 179, hardware_format);

	return hardware_format;
}

void _rasterizer_reset_state(void)
{
}

void rasterizer_spin_begin(short stall_type)
{
}

void rasterizer_spin_end(void)
{
}

void _rasterizer_windows_begin(void)
{
	match_assert(THIS_FILE, 901, global_d3d_device);
}

void _rasterizer_window_get_fog(struct render_fog *fog)
{
	match_assert(THIS_FILE, 1000, fog);

	*fog = global_window_parameters.fog;
}

void _rasterizer_windows_end(void)
{
	match_assert(THIS_FILE, 1174, global_d3d_device);
}

void _rasterizer_frame_end(struct bitmap_data *screenshot_bitmap)
{
	boolean success = TRUE;
	short index;

	match_assert(THIS_FILE, 1193, global_d3d_device);

	for (index = 0; index < RASTERIZER_MAXIMUM_TEXTURE_STAGES; index++)
	{
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTexture(global_d3d_device, index, NULL));
	}

	for (index = 0; index < 16; index++)
	{
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, index, NULL, 0));
	}

	RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetIndices(global_d3d_device, NULL, 0));

	if (screenshot_bitmap && screenshot_bitmap->base_address)
	{
		if ((screenshot_bitmap->format == _bitmap_format_a8r8g8b8 || screenshot_bitmap->format == _bitmap_format_x8r8g8b8) &&
			screenshot_bitmap->mipmap_count == 0 &&
			screenshot_bitmap->width == rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0 &&
			screenshot_bitmap->height == rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0)
		{
			IDirect3DSurface8 *d3d_backbuffer = NULL;
			D3DSURFACE_DESC d3d_surface_desc;

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_backbuffer));
			RASTERIZER_XBOX_CALL(IDirect3DSurface8_GetDesc(d3d_backbuffer, &d3d_surface_desc));

			if (d3d_surface_desc.Size == d3d_surface_desc.Height * d3d_surface_desc.Width * 4)
			{
				D3DLOCKED_RECT d3d_locked_rect;

				IDirect3DSurface8_LockRect(d3d_backbuffer, &d3d_locked_rect, NULL, D3DLOCK_TILED | D3DLOCK_READONLY);

				if (d3d_locked_rect.pBits)
				{
					csmemcpy(screenshot_bitmap->base_address, d3d_locked_rect.pBits, bitmap_mipmap_get_pixel_data_size(screenshot_bitmap, 0));
					RASTERIZER_XBOX_CALL(IDirect3DSurface8_UnlockRect(d3d_backbuffer));
				}
				else
				{
					error(_error_silent, "### ERROR rasterizer_frame_end: failed to lock backbuffer surface");
					success = FALSE;
				}
			}
			else
			{
				error(_error_silent, "### ERROR rasterizer_frame_end: failed to get backbuffer surface");
				success = FALSE;
			}
		}
		else
		{
			error(_error_silent, "### ERROR rasterizer_frame_end: invalid bitmap");
			success = FALSE;
		}
	}

	RASTERIZER_XBOX_CALL(IDirect3DDevice8_Present(global_d3d_device, NULL, NULL, global_present_target_window, NULL));

	rasterizer_globals.frame_index++;

	rasterizer_profile_frame_end();
	rasterizer_frame_statistics_end();

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_frame_end failed");
	}
}

void _rasterizer_dispose(void)
{
	rasterizer_memory_pool_dispose();
	rasterizer_dynamic_geometry_dispose();
	rasterizer_transparent_geometry_dispose();
	rasterizer_vertex_shaders_dispose();
	rasterizer_debug_dispose();
	rasterizer_frame_statistics_dispose();
	rasterizer_text_cache_dispose();
	rasterizer_detail_objects_dispose();
	rasterizer_profile_dispose();
	rasterizer_environment_fog_screen_dispose();
	rasterizer_screen_effects_dispose();
	texture_cache_delete();

	if (global_d3d_device)
	{
		IDirect3DDevice8_Release(global_d3d_device);
		global_d3d_device = NULL;
	}

	if (d3d)
	{
		IDirect3D8_Release(d3d);
		d3d = NULL;
	}
}

void _rasterizer_set_vblank_callback(void (__cdecl *callback)(void const *))
{
	IDirect3DDevice8_SetVerticalBlankCallback(global_d3d_device, (D3DCALLBACK)callback);
}

boolean rasterizer_set_texture_bitmap_data(short stage, struct bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 1430, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);

	if (bitmap)
	{
		IDirect3DDevice8_SetTexture(global_d3d_device, stage, (IDirect3DBaseTexture8 *)texture_cache_bitmap_load(bitmap));
	}
	else
	{
#ifdef DEBUG
		display_assert("### YOU GOT FUCKED in rasterizer_set_texture_bitmap_data", THIS_FILE, 1940, TRUE);
#endif
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return TRUE;
}

boolean rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 1453, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);

	if (bitmap_group_index != NONE)
	{
		struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap);
				success = TRUE;
			}
		}
	}

	if (!success)
	{
#ifdef DEBUG
		display_assert("### YOU GOT FUCKED in rasterizer_set_texture_direct", THIS_FILE, 1979, TRUE);
#endif
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return success;
}

boolean rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index)
{
	boolean success = FALSE;
	boolean pending = FALSE;

	match_assert(THIS_FILE, 1498, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);

	if (bitmap_group_index != NONE)
	{
		struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap)
			{
				if (_texture_cache_bitmap_get_hardware_format(bitmap, FALSE, TRUE))
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap);
				}
				else
				{
					pending = TRUE;
				}

				success = TRUE;
			}
		}
	}

	if (!success)
	{
#ifdef DEBUG
		display_assert("### YOU GOT FUCKED in rasterizer_set_texture_direct_non_blocking", THIS_FILE, 2032, TRUE);
#endif
		error(_error_silent, "### ERROR direct texture not found (stage=%d)", stage);
	}

	return pending;
}

point2d *rasterizer_set_texture(short stage, short type, short usage, long bitmap_group_index, short bitmap_index)
{
	static point2d texture_size;

	boolean success = FALSE;

	match_assert(THIS_FILE, 1553, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	match_assert(THIS_FILE, 1554, type>=0 && type<NUMBER_OF_BITMAP_TYPES);
	match_assert(THIS_FILE, 1555, usage>=0 && usage<NUMBER_OF_BITMAP_USAGES);

	if ((rasterizer_debug_options.bump_mapping_enabled || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (bitmap->type == type)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap);
				texture_size.x = bitmap->width;
				texture_size.y = bitmap->height;
				success = TRUE;
			}
			else
			{
				error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
			}
		}
	}

	if (!success)
	{
		long default_bitmap_group_index = global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index != NONE)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(default_bitmap_group_index, usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap);
				texture_size.x = bitmap->width;
				texture_size.y = bitmap->height;
				success = TRUE;
			}
		}
	}

	if (!success)
	{
#ifdef DEBUG
		display_assert("### YOU GOT FUCKED in rasterizer_set_texture", THIS_FILE, 2114, TRUE);
#endif
		error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
	}

	return success ? &texture_size : NULL;
}

boolean rasterizer_set_texture_non_blocking(short stage, short type, short usage, long bitmap_group_index, short bitmap_index)
{
	static point2d texture_size;

	boolean success = FALSE;
	boolean pending = FALSE;

	match_assert(THIS_FILE, 1637, stage>=0 && stage<RASTERIZER_MAXIMUM_TEXTURE_STAGES);
	match_assert(THIS_FILE, 1638, type>=0 && type<NUMBER_OF_BITMAP_TYPES);
	match_assert(THIS_FILE, 1639, usage>=0 && usage<NUMBER_OF_BITMAP_USAGES);

	if ((rasterizer_debug_options.bump_mapping_enabled || usage != _bitmap_usage_vector) && bitmap_group_index != NONE)
	{
		struct bitmap_group *group = bitmap_group_get(bitmap_group_index);

		if (group->bitmaps.count > 0)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(bitmap_group_index, (short)(bitmap_index % group->bitmaps.count));

			if (_texture_cache_bitmap_get_hardware_format(bitmap, FALSE, TRUE))
			{
				if (bitmap->type == type)
				{
					rasterizer_set_texture_bitmap_data(stage, bitmap);
					texture_size.x = bitmap->width;
					texture_size.y = bitmap->height;
					success = TRUE;
				}
				else
				{
					error(_error_silent, "### ERROR incompatible bitmap type in shader got %s expected %s", bitmap_type_get_string(bitmap->type), bitmap_type_get_string(type));
				}
			}
			else
			{
				pending = TRUE;
				success = TRUE;
			}
		}
	}

	if (!success)
	{
		long default_bitmap_group_index = global_rasterizer_data->default_textures[type].index;

		if (default_bitmap_group_index != NONE)
		{
			struct bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(default_bitmap_group_index, usage);

			if (bitmap)
			{
				rasterizer_set_texture_bitmap_data(stage, bitmap);
				texture_size.x = bitmap->width;
				texture_size.y = bitmap->height;
				success = TRUE;
			}
		}
	}

	if (!success)
	{
#ifdef DEBUG
		display_assert("### YOU GOT FUCKED in rasterizer_set_texture_non_blocking", THIS_FILE, 2207, TRUE);
#endif
		error(_error_silent, "### ERROR default texture not found (stage=%d, type=%d, usage=%d)", stage, type, usage);
	}

	return pending;
}

void *rasterizer_get_target(short target, short mipmap_index)
{
	IDirect3DSurface8 *d3d_surface = NULL;

	switch (target)
	{
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 1727, mipmap_index==0);
		d3d_surface = global_d3d_surface_render_primary;
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 1731, mipmap_index==0);
		d3d_surface = global_d3d_surface_render_secondary;
		break;
	case _rasterizer_target_shadow_primary:
		match_assert(THIS_FILE, 1735, mipmap_index==0);
		d3d_surface = global_d3d_surface_shadow_primary;
		break;
	case _rasterizer_target_shadow_secondary:
		match_assert(THIS_FILE, 1739, mipmap_index==0);
		d3d_surface = global_d3d_surface_shadow_secondary;
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 1743, mipmap_index==0);
		d3d_surface = global_d3d_surface_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 1747, mipmap_index==0);
		d3d_surface = global_d3d_surface_sun_glow_secondary;
		break;
	case _rasterizer_target_water:
		match_assert(THIS_FILE, 1751, mipmap_index>=0 && mipmap_index<RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS);
		d3d_surface = global_d3d_surface_water[mipmap_index];
		break;
	default:
		match_vassert(THIS_FILE, 1755, FALSE, "### ERROR unsupported rasterizer target");
		break;
	}

	return d3d_surface;
}

void rasterizer_set_vertex_shader(short vertex_shader_index)
{
	match_assert(THIS_FILE, 2107, vertex_shader_index>=0);
	match_assert(THIS_FILE, 2108, vertex_shader_index<NUMBER_OF_VERTEX_SHADERS);

	if (vertex_shader_index != current_vertex_shader_index)
	{
		boolean success;

		if (vertex_shader_table[vertex_shader_index].handle != NONE)
		{
			IDirect3DDevice8_SetVertexShader(global_d3d_device, vertex_shader_table[vertex_shader_index].handle);
			success = TRUE;
			if (rasterizer_debug_options.statistics_mode)
			{
				rasterizer_frame_statistics.unknown_158 += vertex_shader_table[vertex_shader_index].code_size;
			}
		}
		else
		{
			error(_error_silent, "### ERROR vertex shader not valid (#%d)", vertex_shader_index);
			success = FALSE;
		}

		current_vertex_shader_index = vertex_shader_index;

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_set_vertex_shader failed");
		}
	}
}

void rasterizer_set_pixel_shader(struct pixel_shader const *pixel_shader)
{
	short combiner_count;

	match_assert(THIS_FILE, 2145, pixel_shader);

	combiner_count = (short)(pixel_shader->definition.PSCombinerCount & 0xF);

	if (combiner_count < 6)
	{
		boolean unique_constant0 = (pixel_shader->definition.PSCombinerCount & (PS_COMBINERCOUNT_UNIQUE_C0 << 8)) != 0;
		boolean unique_constant1 = (pixel_shader->definition.PSCombinerCount & (PS_COMBINERCOUNT_UNIQUE_C1 << 8)) != 0;
		short combiner_index;

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSTEXTUREMODES, pixel_shader->definition.PSTextureModes);
		SetRenderStateSmart(D3DRS_PSCOMBINERCOUNT, pixel_shader->definition.PSCombinerCount);
		SetRenderStateSmart(D3DRS_PSINPUTTEXTURE, pixel_shader->definition.PSInputTexture);
		SetRenderStateSmart(D3DRS_PSDOTMAPPING, pixel_shader->definition.PSDotMapping);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERINPUTSABCD, pixel_shader->definition.PSFinalCombinerInputsABCD);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERINPUTSEFG, pixel_shader->definition.PSFinalCombinerInputsEFG);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERCONSTANT0, pixel_shader->definition.PSFinalCombinerConstant0);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERCONSTANT1, pixel_shader->definition.PSFinalCombinerConstant1);

		for (combiner_index = 0; combiner_index < combiner_count; combiner_index++)
		{
			IDirect3DDevice8_SetRenderStateNotInline(global_d3d_device, (D3DRENDERSTATETYPE)(D3DRS_PSALPHAINPUTS0 + combiner_index), pixel_shader->definition.PSAlphaInputs[combiner_index]);
			IDirect3DDevice8_SetRenderStateNotInline(global_d3d_device, (D3DRENDERSTATETYPE)(D3DRS_PSALPHAOUTPUTS0 + combiner_index), pixel_shader->definition.PSAlphaOutputs[combiner_index]);
			IDirect3DDevice8_SetRenderStateNotInline(global_d3d_device, (D3DRENDERSTATETYPE)(D3DRS_PSRGBINPUTS0 + combiner_index), pixel_shader->definition.PSRGBInputs[combiner_index]);
			IDirect3DDevice8_SetRenderStateNotInline(global_d3d_device, (D3DRENDERSTATETYPE)(D3DRS_PSRGBOUTPUTS0 + combiner_index), pixel_shader->definition.PSRGBOutputs[combiner_index]);

			if (unique_constant0 || combiner_index == 0)
			{
				IDirect3DDevice8_SetRenderStateNotInline(global_d3d_device, (D3DRENDERSTATETYPE)(D3DRS_PSCONSTANT0_0 + combiner_index), pixel_shader->definition.PSConstant0[combiner_index]);
			}

			if (unique_constant1 || combiner_index == 0)
			{
				IDirect3DDevice8_SetRenderStateNotInline(global_d3d_device, (D3DRENDERSTATETYPE)(D3DRS_PSCONSTANT1_0 + combiner_index), pixel_shader->definition.PSConstant1[combiner_index]);
			}
		}

		if (rasterizer_debug_options.statistics_mode == 2)
		{
			rasterizer_frame_statistics.unknown_15C += (4 + unique_constant0 + unique_constant1) * combiner_count * 4 + 32;
		}
	}
	else
	{
		IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, (D3DPIXELSHADERDEF *)&pixel_shader->definition);

		if (rasterizer_debug_options.statistics_mode == 2)
		{
			rasterizer_frame_statistics.unknown_15C += 228;
		}
	}
}

void rasterizer_set_model_skinning(struct render_skinning const *skinning)
{
	static real vsh_constants__nodes[RASTERIZER_MAXIMUM_NODES_PER_MODEL * 3][4];
	short node_index;

	match_assert(THIS_FILE, 2242, skinning);
	match_assert(THIS_FILE, 2243, skinning->node_matrices);
	match_assert(THIS_FILE, 2244, skinning->node_matrix_count>0 && skinning->node_matrix_count<RASTERIZER_MAXIMUM_NODES_PER_MODEL);

	for (node_index = 0; node_index < skinning->node_matrix_count; node_index++)
	{
		real (*constants)[4] = &vsh_constants__nodes[node_index * 3];
		real_matrix4x3 const *matrix = &skinning->node_matrices[node_index];
		real scale = matrix->scale;

		constants[0][0] = scale * matrix->forward.i;
		constants[0][1] = scale * matrix->left.i;
		constants[0][2] = scale * matrix->up.i;
		constants[0][3] = matrix->position.x;
		constants[1][0] = scale * matrix->forward.j;
		constants[1][1] = scale * matrix->left.j;
		constants[1][2] = scale * matrix->up.j;
		constants[1][3] = matrix->position.y;
		constants[2][0] = scale * matrix->forward.k;
		constants[2][1] = scale * matrix->left.k;
		constants[2][2] = scale * matrix->up.k;
		constants[2][3] = matrix->position.z;
	}

	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -36, vsh_constants__nodes, skinning->node_matrix_count * 3);

	if (rasterizer_debug_options.statistics_mode)
	{
		rasterizer_frame_statistics.unknown_150 += skinning->node_matrix_count * 48;
	}
}

void rasterizer_set_model_lighting_point_light(long light_index, short index, struct rasterizer_lighting_constants *lighting_constants)
{
	match_assert(THIS_FILE, 2319, lighting_constants);

	if (light_index != NONE)
	{
		struct rasterizer_light_submit_parameters const *light;

		match_vassert(THIS_FILE, 2328, light_index>=0 && light_index<rasterizer_lights.light_count,
			csprintf(temporary, "### ERROR invalid light index #%d (count=#%d)", light_index, rasterizer_lights.light_count));
		light = &rasterizer_lights.lights[light_index];
		match_assert(THIS_FILE, 2330, light->radius>0.0f);

		lighting_constants->point_lights[index].position = light->position;
		lighting_constants->point_lights[index].inverse_radius_squared = 1.0f / (light->radius * light->radius);
		lighting_constants->point_lights[index].direction = light->forward;
		lighting_constants->point_lights[index].color = light->color;

		if (light->definition->geometry.runtime_cosine_falloff_angle != -1.0f)
		{
			real falloff_scale = 1.0f / (light->definition->geometry.runtime_cosine_falloff_angle - light->definition->geometry.runtime_cosine_cutoff_angle);

			lighting_constants->point_lights[index].falloff_scale = falloff_scale;
			lighting_constants->point_lights[index].falloff_offset = -(falloff_scale * light->definition->geometry.runtime_cosine_cutoff_angle);
		}
		else
		{
			lighting_constants->point_lights[index].falloff_scale = 0.0f;
			lighting_constants->point_lights[index].falloff_offset = 1.0f;
		}
	}
	else
	{
		csmemset(&lighting_constants->point_lights[index], 0, sizeof(lighting_constants->point_lights[index]));
		lighting_constants->point_lights[index].falloff_scale = 0.0f;
		lighting_constants->point_lights[index].falloff_offset = 1.0f;
	}
}

void rasterizer_set_model_lighting_distant_light(struct render_distant_light const *light, short index, struct rasterizer_lighting_constants *lighting_constants)
{
	match_assert(THIS_FILE, 2367, lighting_constants);

	if (light)
	{
		lighting_constants->distant_lights[index].direction = light->direction;
		lighting_constants->distant_lights[index].color = light->color;
	}
	else
	{
		csmemset(&lighting_constants->distant_lights[index], 0, sizeof(lighting_constants->distant_lights[index]));
	}
}

void rasterizer_set_model_lighting(struct render_lighting const *lighting)
{
	struct rasterizer_lighting_constants lighting_constants;

	match_assert(THIS_FILE, 2389, lighting);
	match_assert(THIS_FILE, 2390, lighting->point_light_count>=0 && lighting->point_light_count<=MAXIMUM_RENDERED_POINT_LIGHTS);
	match_assert(THIS_FILE, 2391, lighting->distant_light_count>=0 && lighting->distant_light_count<=MAXIMUM_RENDERED_DISTANT_LIGHTS);

	if (rasterizer_debug_options.model_lighting_ambient > 0.0f)
	{
		csmemset(&lighting_constants, 0, sizeof(lighting_constants));
		lighting_constants.ambient_color.red = lighting_constants.ambient_color.green = lighting_constants.ambient_color.blue = rasterizer_debug_options.model_lighting_ambient;
	}
	else
	{
		short light_index;

		for (light_index = 0; light_index < MAXIMUM_RENDERED_POINT_LIGHTS; light_index++)
		{
			rasterizer_set_model_lighting_point_light(lighting->point_light_count > light_index ? lighting->point_light_indices[light_index] : NONE, light_index, &lighting_constants);
		}

		for (light_index = 0; light_index < MAXIMUM_RENDERED_DISTANT_LIGHTS; light_index++)
		{
			rasterizer_set_model_lighting_distant_light(lighting->distant_light_count > light_index ? &lighting->distant_lights[light_index] : NULL, light_index, &lighting_constants);
		}

		lighting_constants.ambient_color = lighting->ambient_color;
	}

	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__LIGHTING_OFFSET, &lighting_constants, VSH_CONSTANTS__LIGHTING_COUNT);

	if (rasterizer_debug_options.statistics_mode)
	{
		rasterizer_frame_statistics.unknown_154 += sizeof(lighting_constants);
	}
}

void rasterizer_set_frustum_z(real z_near, real z_far)
{
	real constants[VSH_CONSTANTS__FRUSTUM_COUNT][4];
	struct render_frustum const *frustum = &global_window_parameters.frustum;
	short row;
	short column;

	match_assert(THIS_FILE, 2460, global_d3d_device);

	render_camera_hack_frustum_z(&global_window_parameters.frustum, z_near, z_far);

	{
		real const (*view)[3] = frustum->world_to_view.n;
		real const (*projection)[4] = frustum->projection_matrix;

		for (row = 0; row < 4; row++)
		{
			for (column = 0; column < 4; column++)
			{
				constants[row][column] =
					view[column][0] * projection[0][row] +
					view[column][1] * projection[1][row] +
					view[column][2] * projection[2][row];
			}

			constants[row][3] += projection[3][row];
		}
	}

	constants[4][0] = global_window_parameters.camera.position.x;
	constants[4][1] = global_window_parameters.camera.position.y;
	constants[4][2] = global_window_parameters.camera.position.z;
	constants[4][3] = 2.0f;
	constants[5][0] = global_window_parameters.camera.forward.i;
	constants[5][1] = global_window_parameters.camera.forward.j;
	constants[5][2] = global_window_parameters.camera.forward.k;
	constants[5][3] = 0.5f;
	constants[6][0] = frustum->view_to_world.forward.i;
	constants[6][1] = frustum->view_to_world.forward.j;
	constants[6][2] = frustum->view_to_world.forward.k;
	constants[6][3] = 1.0f;
	constants[7][0] = frustum->view_to_world.left.i;
	constants[7][1] = frustum->view_to_world.left.j;
	constants[7][2] = frustum->view_to_world.left.k;
	constants[7][3] = 255.9375f;

	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__FRUSTUM_OFFSET, constants, VSH_CONSTANTS__FRUSTUM_COUNT);
}

void SetupSmartStates(void)
{
	long state;
	long stage;

	for (state = 0; state < D3DRS_MAX; state++)
	{
		IDirect3DDevice8_GetRenderState(global_d3d_device, (D3DRENDERSTATETYPE)state, &renderstate_table[state]);
	}

	for (state = 0; state < D3DTSS_MAX; state++)
	{
		for (stage = 0; stage < D3DTSS_MAXSTAGES; stage++)
		{
			IDirect3DDevice8_GetTextureStageState(global_d3d_device, stage, (D3DTEXTURESTAGESTATETYPE)state, &texturestagestate_table[stage][state]);
		}
	}

	for (stage = 0; stage < RASTERIZER_MAXIMUM_TEXTURE_STAGES; stage++)
	{
		texture_table[stage] = NULL;
	}
}

static void rasterizer_filthy_bitmap_defaults_initialize(void)
{
	boolean success = TRUE;
	void *default_2d_hardware_format;
	void *default_3d_hardware_format;
	void *default_cm_hardware_format;

	match_assert(THIS_FILE, 192, global_d3d_device);

	RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, 4, 4, 1, 0, D3DFMT_A4R4G4B4, D3DPOOL_MANAGED, &(IDirect3DTexture8*)default_2d_hardware_format));
	RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVolumeTexture(global_d3d_device, 4, 4, 4, 1, 0, D3DFMT_A4R4G4B4, D3DPOOL_MANAGED, &(IDirect3DVolumeTexture8*)default_3d_hardware_format));
	RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateCubeTexture(global_d3d_device, 4, 1, 0, D3DFMT_A4R4G4B4, D3DPOOL_MANAGED, &(IDirect3DCubeTexture8*)default_cm_hardware_format));

	if (success && default_2d_hardware_format && default_3d_hardware_format && default_cm_hardware_format)
	{
		word colors[2];
		D3DLOCKED_RECT d3d_locked_rect;
		D3DLOCKED_BOX d3d_locked_box;
		short pixel_index;
		short face_index;

		colors[0] = 0x0F00;
		colors[1] = 0xF0F0;

		IDirect3DTexture8_LockRect((IDirect3DTexture8 *)default_2d_hardware_format, 0, &d3d_locked_rect, NULL, 0);
		for (pixel_index = 0; pixel_index < 4 * 4; pixel_index++)
		{
			((word *)d3d_locked_rect.pBits)[pixel_index] = colors[pixel_index & 1];
		}
		IDirect3DTexture8_UnlockRect((IDirect3DTexture8 *)default_2d_hardware_format, 0);

		IDirect3DVolumeTexture8_LockBox((IDirect3DVolumeTexture8 *)default_3d_hardware_format, 0, &d3d_locked_box, NULL, 0);
		for (pixel_index = 0; pixel_index < 4 * 4 * 4; pixel_index++)
		{
			((word *)d3d_locked_box.pBits)[pixel_index] = colors[pixel_index & 1];
		}
		RASTERIZER_XBOX_CALL(IDirect3DVolumeTexture8_UnlockBox((IDirect3DVolumeTexture8*)default_3d_hardware_format, 0));

		for (face_index = 0; face_index < NUMBER_OF_FACES_PER_CUBE; face_index++)
		{
			RASTERIZER_XBOX_CALL(IDirect3DCubeTexture8_LockRect((IDirect3DCubeTexture8*)default_cm_hardware_format, face_index, 0, &d3d_locked_rect, NULL, 0));
			for (pixel_index = 0; pixel_index < 4 * 4; pixel_index++)
			{
				((word *)d3d_locked_rect.pBits)[pixel_index] = colors[pixel_index & 1];
			}
			RASTERIZER_XBOX_CALL(IDirect3DCubeTexture8_UnlockRect((IDirect3DCubeTexture8*)default_cm_hardware_format, face_index, 0));
		}
	}
	else
	{
		success = FALSE;
	}

	match_vassert(THIS_FILE, 264, success, "### ERROR rasterizer_filthy_bitmap_default_initialize failed");

	rasterizer_globals.default_2d_hardware_format = default_2d_hardware_format;
	rasterizer_globals.default_3d_hardware_format = default_3d_hardware_format;
	rasterizer_globals.default_cm_hardware_format = default_cm_hardware_format;
}

boolean _rasterizer_initialize(void)
{
	boolean success = TRUE;

	if (!rasterizer_globals.pushbuffer_size)
	{
		rasterizer_globals.pushbuffer_size = 512;
	}
	if (!rasterizer_globals.pushbuffer_kickoff_size)
	{
		rasterizer_globals.pushbuffer_kickoff_size = 32;
	}

	Direct3D_SetPushBufferSize(rasterizer_globals.pushbuffer_size << 10, rasterizer_globals.pushbuffer_kickoff_size << 10);

	d3d = Direct3DCreate8(D3D_SDK_VERSION);

	if (!d3d)
	{
		error(_error_silent, "### ERROR failed to create D3D object");
		success = FALSE;
	}
	else
	{
		D3DPRESENT_PARAMETERS d3d_present_parameters;

		rasterizer_globals.screen_bounds.y0 = 0;
		rasterizer_globals.screen_bounds.x0 = 0;
		rasterizer_globals.screen_bounds.x1 = 640;
		rasterizer_globals.screen_bounds.y1 = 480;
		rasterizer_globals.frame_bounds.x0 = 48;
		rasterizer_globals.frame_bounds.x1 = 592;
		rasterizer_globals.frame_bounds.y0 = 36;
		rasterizer_globals.frame_bounds.y1 = 444;
		rasterizer_globals.frame_index = 1;

		csmemset(&d3d_present_parameters, 0, sizeof(d3d_present_parameters));
		d3d_present_parameters.Flags = D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
		d3d_present_parameters.Windowed = FALSE;
		d3d_present_parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
		d3d_present_parameters.EnableAutoDepthStencil = TRUE;
		d3d_present_parameters.AutoDepthStencilFormat = rasterizer_globals.use_floating_point_zbuffer ? D3DFMT_F24S8 : D3DFMT_D24S8;
		d3d_present_parameters.BackBufferFormat = D3DFMT_A8R8G8B8;
		d3d_present_parameters.BackBufferWidth = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
		d3d_present_parameters.BackBufferHeight = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

		d3d_present_parameters.FullScreen_PresentationInterval = D3DPRESENT_INTERVAL_DEFAULT;

		RASTERIZER_XBOX_CALL(IDirect3D8_CreateDevice(d3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, NULL, RASTERIZER_DEVICE_CREATION_FLAGS, &d3d_present_parameters, &global_d3d_device));

		if (!global_d3d_device)
		{
			success = FALSE;
		}

		if (!success)
		{
			global_d3d_device = NULL;
			error(_error_silent, "### ERROR failed to create D3D device");
		}
		else
		{
			D3DCOLOR *palette_data;
			short index;

			IDirect3DDevice8_GetDeviceCaps(global_d3d_device, &global_d3d_caps);
			SetupSmartStates();

			palette_data = NULL;
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreatePalette(global_d3d_device, D3DPALETTE_256, &d3d_palette));
			RASTERIZER_XBOX_CALL(IDirect3DPalette8_Lock(d3d_palette, &palette_data, 0));
			csmemcpy(palette_data, global_vector_palette, sizeof(global_vector_palette));
			RASTERIZER_XBOX_CALL(IDirect3DPalette8_Unlock(d3d_palette));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetPalette(global_d3d_device, 0, d3d_palette));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetPalette(global_d3d_device, 1, d3d_palette));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetPalette(global_d3d_device, 2, d3d_palette));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetPalette(global_d3d_device, 3, d3d_palette));

			if (success)
			{
				IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &global_d3d_surface_render_primary);
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_GetDepthStencilSurface(global_d3d_device, &global_d3d_surface_render_primary_z));

				global_d3d_texture_render_primary[0] = (IDirect3DBaseTexture8 *)match_malloc(THIS_FILE, 413, sizeof(IDirect3DBaseTexture8));
				global_d3d_texture_render_primary[1] = (IDirect3DBaseTexture8 *)match_malloc(THIS_FILE, 414, sizeof(IDirect3DBaseTexture8));
				if (global_d3d_texture_render_primary[0] && global_d3d_texture_render_primary[1])
				{
					for (index = 0; index < 2; index++)
					{
						IDirect3DBaseTexture8 *texture = global_d3d_texture_render_primary[index];

						texture->Common = SCREEN_HEADER_COMMON;
						texture->Data = index == 1 ? global_d3d_surface_render_primary->Data : 0;
						texture->Lock = 0;
						texture->Size = SCREEN_HEADER_SIZE;
						texture->Format = SCREEN_HEADER_FORMAT;
					}
				}
				else
				{
					success = FALSE;
				}

				global_d3d_surface_render_primary_z_as_target = (IDirect3DSurface8 *)match_malloc(THIS_FILE, 459, sizeof(IDirect3DBaseTexture8));
				if (global_d3d_surface_render_primary_z_as_target)
				{
					*global_d3d_surface_render_primary_z_as_target = *global_d3d_surface_render_primary;
					global_d3d_surface_render_primary_z_as_target->Data = global_d3d_surface_render_primary_z->Data;
				}
				else
				{
					success = FALSE;
				}

				global_d3d_texture_render_primary_z = (IDirect3DBaseTexture8 *)match_malloc(THIS_FILE, 472, sizeof(IDirect3DBaseTexture8));
				if (global_d3d_texture_render_primary_z)
				{
					global_d3d_texture_render_primary_z->Common = SCREEN_HEADER_COMMON;
					global_d3d_texture_render_primary_z->Data = global_d3d_surface_render_primary_z->Data;
					global_d3d_texture_render_primary_z->Lock = 0;
					global_d3d_texture_render_primary_z->Size = SCREEN_HEADER_SIZE;
					global_d3d_texture_render_primary_z->Format = SCREEN_HEADER_FORMAT;
				}
				else
				{
					success = FALSE;
				}

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, RASTERIZER_TARGET_RENDER_SECONDARY_WIDTH, RASTERIZER_TARGET_RENDER_SECONDARY_HEIGHT, 1, D3DUSAGE_RENDERTARGET, D3DFMT_LIN_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_render_secondary));
				RASTERIZER_XBOX_CALL(IDirect3DTexture8_GetSurfaceLevel(global_d3d_texture_render_secondary, 0, &global_d3d_surface_render_secondary));
				if (!global_d3d_texture_render_secondary || !global_d3d_surface_render_secondary)
				{
					success = FALSE;
				}

				global_d3d_texture_render_secondary_z = NULL;
				global_d3d_surface_render_secondary_z = NULL;

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, RASTERIZER_TARGET_SHADOW_PRIMARY_SIZE, RASTERIZER_TARGET_SHADOW_PRIMARY_SIZE, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R5G6B5, D3DPOOL_DEFAULT, &global_d3d_texture_shadow_primary));
				RASTERIZER_XBOX_CALL(IDirect3DTexture8_GetSurfaceLevel(global_d3d_texture_shadow_primary, 0, &global_d3d_surface_shadow_primary));
				if (!global_d3d_texture_shadow_primary || !global_d3d_surface_shadow_primary)
				{
					success = FALSE;
				}

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, RASTERIZER_TARGET_SHADOW_SECONDARY_SIZE, RASTERIZER_TARGET_SHADOW_SECONDARY_SIZE, 1, D3DUSAGE_RENDERTARGET, D3DFMT_R5G6B5, D3DPOOL_DEFAULT, &global_d3d_texture_shadow_secondary));
				RASTERIZER_XBOX_CALL(IDirect3DTexture8_GetSurfaceLevel(global_d3d_texture_shadow_secondary, 0, &global_d3d_surface_shadow_secondary));
				if (!global_d3d_texture_shadow_secondary || !global_d3d_surface_shadow_secondary)
				{
					success = FALSE;
				}

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, RASTERIZER_TARGET_SUN_GLOW_SIZE, RASTERIZER_TARGET_SUN_GLOW_SIZE, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_sun_glow_primary));
				RASTERIZER_XBOX_CALL(IDirect3DTexture8_GetSurfaceLevel(global_d3d_texture_sun_glow_primary, 0, &global_d3d_surface_sun_glow_primary));
				if (!global_d3d_texture_sun_glow_primary || !global_d3d_surface_sun_glow_primary)
				{
					success = FALSE;
				}

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, RASTERIZER_TARGET_SUN_GLOW_SIZE, RASTERIZER_TARGET_SUN_GLOW_SIZE, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_sun_glow_secondary));
				RASTERIZER_XBOX_CALL(IDirect3DTexture8_GetSurfaceLevel(global_d3d_texture_sun_glow_secondary, 0, &global_d3d_surface_sun_glow_secondary));
				if (!global_d3d_texture_sun_glow_secondary || !global_d3d_surface_sun_glow_secondary)
				{
					success = FALSE;
				}

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, RASTERIZER_TARGET_WATER_SIZE, RASTERIZER_TARGET_WATER_SIZE, RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_water));
				if (!global_d3d_texture_water)
				{
					success = FALSE;
				}

				{
					short mipmap_index;

					for (mipmap_index = 0; success && mipmap_index < RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS; mipmap_index++)
					{
						RASTERIZER_XBOX_CALL(IDirect3DTexture8_GetSurfaceLevel(global_d3d_texture_water, mipmap_index, &global_d3d_surface_water[mipmap_index]));
						if (!global_d3d_surface_water[mipmap_index])
						{
							success = FALSE;
						}
					}
				}

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, RASTERIZER_TARGET_UNKNOWN_SIZE, RASTERIZER_TARGET_UNKNOWN_SIZE, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_unknown7));
				RASTERIZER_XBOX_CALL(IDirect3DTexture8_GetSurfaceLevel(global_d3d_texture_unknown7, 0, &global_d3d_surface_unknown7));
				if (!global_d3d_texture_unknown7 || !global_d3d_surface_unknown7)
				{
					success = FALSE;
				}

				for (index = 0; index < NUMBER_OF_UNKNOWN_TARGETS; index++)
				{
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateTexture(global_d3d_device, RASTERIZER_TARGET_UNKNOWN_SIZE, RASTERIZER_TARGET_UNKNOWN_SIZE, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &global_d3d_texture_unknown8[index]));
					RASTERIZER_XBOX_CALL(IDirect3DTexture8_GetSurfaceLevel(global_d3d_texture_unknown8[index], 0, &global_d3d_surface_unknown8[index]));
					if (!global_d3d_texture_unknown8[index] || !global_d3d_surface_unknown8[index])
					{
						success = FALSE;
					}
				}

				if (!success)
				{
					error(_error_silent, "### ERROR failed to create offscreen surface(s)");
				}
				else
				{
					IDirect3DDevice8_SetShaderConstantMode(global_d3d_device, D3DSCM_192CONSTANTS);
					SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
					SetRenderStateSmart(D3DRS_ZWRITEENABLE, TRUE);
					SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
					SetRenderStateSmart(D3DRS_ZBIAS, 0);
					SetRenderStateSmart(D3DRS_SOLIDOFFSETENABLE, TRUE);
					SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
					SetRenderStateSmart(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
					SetRenderStateSmart(D3DRS_ALPHAREF, 0);
					SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
					SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
					SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_ZERO);
					SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
					SetRenderStateSmart(D3DRS_FOGENABLE, TRUE);
					SetRenderStateSmart(D3DRS_LIGHTING, FALSE);
					SetRenderStateSmart(D3DRS_SPECULARENABLE, TRUE);
					SetTextureStageStateSmart(0, D3DTSS_TEXCOORDINDEX, 0);
					SetTextureStageStateSmart(1, D3DTSS_TEXCOORDINDEX, 1);
					SetTextureStageStateSmart(2, D3DTSS_TEXCOORDINDEX, 2);
					SetTextureStageStateSmart(3, D3DTSS_TEXCOORDINDEX, 3);
				}
			}
		}
	}

	rasterizer_filthy_bitmap_defaults_initialize();

	success = success &&
		rasterizer_memory_pool_initialize() &&
		rasterizer_dynamic_geometry_initialize() &&
		rasterizer_transparent_geometry_initialize() &&
		rasterizer_vertex_shaders_initialize() &&
		rasterizer_debug_initialize() &&
		rasterizer_frame_statistics_initialize() &&
		rasterizer_text_cache_initialize() &&
		rasterizer_detail_objects_initialize() &&
		rasterizer_profile_initialize() &&
		rasterizer_environment_fog_screen_initialize();

	rasterizer_screen_effects_initialize();
	texture_cache_new();
	rasterizer_debug_begin();

	if (success)
	{
		rasterizer_globals.active = TRUE;
	}
	else
	{
		error(_error_silent, "### ERROR failed to initialize rasterizer");
	}

	return success;
}

void _rasterizer_frame_begin(struct rasterizer_frame_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 845, global_d3d_device);

	global_frame_parameters.game_time_sec = parameters->game_time_sec;

	rasterizer_profile_frame_begin();
	rasterizer_frame_statistics_begin();
	rasterizer_water_set_visibility_for_frame(FALSE);
	rasterizer_lights_begin_for_new_frame();
	texture_cache_idle();

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DXT1NOISEENABLE, rasterizer_debug_options.DXTC_noise_enabled);
	IDirect3DDevice8_SetSoftDisplayFilter(global_d3d_device, rasterizer_debug_options.soft_filter_enabled);

	if (rasterizer_debug_options.draw_environment_decals)
	{
		rasterizer_decal_vertices_begin_update();
		decals_update();
		rasterizer_decal_vertices_end_update();
	}
}

void _rasterizer_window_set_fog(struct render_fog const *fog)
{
	real constants[VSH_CONSTANTS__FOG_COUNT][4];
	real atmospheric_scale;
	real camera_plane_distance;
	real camera_forward_distance;
	real planar_distance_scale;
	real planar_depth_scale;

	match_assert(THIS_FILE, 1012, fog);

	global_window_parameters.fog = *fog;

	if (global_window_parameters.fog.atmospheric_maximum_density <= 0.0f)
	{
		global_window_parameters.fog.atmospheric_maximum_density = 1.0f;
	}
	if (global_window_parameters.fog.atmospheric_maximum_distance == 0.0f || !rasterizer_debug_options.fog_atmospheric_enabled)
	{
		global_window_parameters.fog.atmospheric_maximum_density = 0.0f;
		global_window_parameters.fog.atmospheric_minimum_distance = global_window_parameters.camera.z_far;
		global_window_parameters.fog.atmospheric_maximum_distance = global_window_parameters.camera.z_far * 2.0f;
	}
	if (global_window_parameters.fog.planar_maximum_density <= 0.0f)
	{
		global_window_parameters.fog.planar_maximum_density = 1.0f;
	}

	if (global_window_parameters.fog.planar_mode && !TEST_FLAG(fog->fog_definition_flags, 2) && rasterizer_debug_options.fog_planar_enabled)
	{
		if (global_window_parameters.fog.planar_mode == 2)
		{
			match_assert(THIS_FILE, 1058, global_window_parameters.fog.planar_maximum_distance!=0.0f);
			global_window_parameters.fog.planar_maximum_depth = 1.0f;
			plane3d_from_point_and_normal(&global_window_parameters.fog.plane, &global_window_parameters.camera.position, &global_window_parameters.camera.forward);
			global_window_parameters.fog.plane.d += global_window_parameters.camera.z_far;
		}
	}
	else
	{
		global_window_parameters.fog.planar_mode = 0;
		global_window_parameters.fog.planar_maximum_density = 0.0f;
		global_window_parameters.fog.planar_maximum_distance = 1.0f;
		global_window_parameters.fog.planar_maximum_depth = 1.0f;
		global_window_parameters.fog.planar_color = *global_real_rgb_white;
		plane3d_from_point_and_normal(&global_window_parameters.fog.plane, &global_window_parameters.camera.position, &global_window_parameters.camera.forward);
	}

	match_assert(THIS_FILE, 1071, global_window_parameters.fog.atmospheric_maximum_distance>=global_window_parameters.fog.atmospheric_minimum_distance);
	match_assert(THIS_FILE, 1072, global_window_parameters.fog.planar_maximum_distance>0.0f);
	match_assert(THIS_FILE, 1073, global_window_parameters.fog.planar_maximum_depth>0.0f);

	atmospheric_scale = 1.0f / (global_window_parameters.fog.atmospheric_maximum_distance - global_window_parameters.fog.atmospheric_minimum_distance);
	camera_plane_distance = plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position);
	camera_forward_distance = dot_product3d((real_vector3d const *)&global_window_parameters.camera.position, &global_window_parameters.camera.forward);
	planar_distance_scale = 1.0f / global_window_parameters.fog.planar_maximum_distance;
	planar_depth_scale = 1.0f / global_window_parameters.fog.planar_maximum_depth;

	constants[0][0] = global_window_parameters.camera.forward.i * atmospheric_scale;
	constants[0][1] = global_window_parameters.camera.forward.j * atmospheric_scale;
	constants[0][2] = global_window_parameters.camera.forward.k * atmospheric_scale;
	constants[0][3] = -((global_window_parameters.fog.atmospheric_minimum_distance + camera_forward_distance) * atmospheric_scale);
	constants[1][0] = -(global_window_parameters.fog.plane.n.i * planar_depth_scale);
	constants[1][1] = -(global_window_parameters.fog.plane.n.j * planar_depth_scale);
	constants[1][2] = -(global_window_parameters.fog.plane.n.k * planar_depth_scale);
	constants[1][3] = global_window_parameters.fog.plane.d * planar_depth_scale;
	constants[2][0] = global_window_parameters.camera.forward.i * planar_distance_scale;
	constants[2][1] = global_window_parameters.camera.forward.j * planar_distance_scale;
	constants[2][2] = global_window_parameters.camera.forward.k * planar_distance_scale;
	constants[2][3] = -(camera_forward_distance * planar_distance_scale);
	constants[3][0] = PIN(global_window_parameters.fog.atmospheric_maximum_density, 0.0f, 1.0f);
	constants[3][1] = PIN(-(planar_depth_scale * camera_plane_distance), 0.0f, 1.0f);
	constants[3][2] = PIN(global_window_parameters.fog.planar_maximum_density, 0.0f, 1.0f);
	constants[3][3] = 0.0f;

	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__FOG_OFFSET, constants, VSH_CONSTANTS__FOG_COUNT);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FOGCOLOR, real_rgb_color_to_pixel32(&global_window_parameters.fog.atmospheric_color));
}

void rasterizer_set_framebuffer_blend_function(short framebuffer_blend_function)
{
	static DWORD const source_blend[] =
	{
		D3DBLEND_SRCALPHA, D3DBLEND_DESTCOLOR, D3DBLEND_DESTCOLOR, D3DBLEND_ONE,
		D3DBLEND_ONE, D3DBLEND_ONE, D3DBLEND_ONE, D3DBLEND_ONE, NONE
	};
	static DWORD const destination_blend[] =
	{
		D3DBLEND_INVSRCALPHA, D3DBLEND_ZERO, D3DBLEND_SRCCOLOR, D3DBLEND_ONE,
		D3DBLEND_ONE, D3DBLEND_ONE, D3DBLEND_ONE, D3DBLEND_INVSRCALPHA, NONE
	};
	static DWORD const blend_operation[] =
	{
		D3DBLENDOP_ADD, D3DBLENDOP_ADD, D3DBLENDOP_ADD, D3DBLENDOP_ADD,
		D3DBLENDOP_REVSUBTRACT, D3DBLENDOP_MIN, D3DBLENDOP_MAX, D3DBLENDOP_ADD, NONE
	};

	match_assert(THIS_FILE, 1402, framebuffer_blend_function>=0 && framebuffer_blend_function<NUMBER_OF_SHADER_FRAMEBUFFER_BLEND_FUNCTIONS);

	SetRenderStateSmart(D3DRS_SRCBLEND, source_blend[framebuffer_blend_function]);
	SetRenderStateSmart(D3DRS_DESTBLEND, destination_blend[framebuffer_blend_function]);
	SetRenderStateSmart(D3DRS_BLENDOP, blend_operation[framebuffer_blend_function]);
}

void rasterizer_set_target(short target, short mipmap_index, pixel32 clear_color, boolean clear, boolean zbuffer)
{
	IDirect3DSurface8 *d3d_surface = NULL;
	IDirect3DSurface8 *d3d_surface_z = NULL;
	D3DVIEWPORT8 viewport;

	switch (target)
	{
	case _rasterizer_target_render_primary:
		match_assert(THIS_FILE, 1775, mipmap_index==0);
		d3d_surface = global_d3d_surface_render_primary;
		d3d_surface_z = global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 1779, d3d_surface);
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 1782, mipmap_index==0);
		d3d_surface = global_d3d_surface_render_secondary;
		d3d_surface_z = global_d3d_surface_render_secondary_z ? global_d3d_surface_render_secondary_z : global_d3d_surface_render_primary_z;
		match_assert(THIS_FILE, 1785, d3d_surface);
		break;
	case _rasterizer_target_shadow_primary:
		match_assert(THIS_FILE, 1788, mipmap_index==0);
		d3d_surface = global_d3d_surface_shadow_primary;
		match_assert(THIS_FILE, 1790, d3d_surface);
		break;
	case _rasterizer_target_shadow_secondary:
		match_assert(THIS_FILE, 1793, mipmap_index==0);
		d3d_surface = global_d3d_surface_shadow_secondary;
		match_assert(THIS_FILE, 1795, d3d_surface);
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 1798, mipmap_index==0);
		d3d_surface = global_d3d_surface_sun_glow_primary;
		match_assert(THIS_FILE, 1800, d3d_surface);
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 1803, mipmap_index==0);
		d3d_surface = global_d3d_surface_sun_glow_secondary;
		match_assert(THIS_FILE, 1805, d3d_surface);
		break;
	case _rasterizer_target_water:
		match_assert(THIS_FILE, 1808, mipmap_index>=0 && mipmap_index<RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS);
		d3d_surface = global_d3d_surface_water[mipmap_index];
		match_assert(THIS_FILE, 1810, d3d_surface);
		break;
	case _rasterizer_target_unknown7:
		match_assert(THIS_FILE, 1813, mipmap_index==0);
		d3d_surface = global_d3d_surface_unknown7;
		match_assert(THIS_FILE, 1815, d3d_surface);
		break;
	case _rasterizer_target_unknown8:
	case _rasterizer_target_unknown9:
	case _rasterizer_target_unknown10:
	case _rasterizer_target_unknown11:
		match_assert(THIS_FILE, 1821, mipmap_index==0);
		d3d_surface = global_d3d_surface_unknown8[target - _rasterizer_target_unknown8];
		match_assert(THIS_FILE, 1823, d3d_surface);
		break;
	case _rasterizer_target_render_primary_z:
		match_assert(THIS_FILE, 1826, mipmap_index==0);
		d3d_surface = global_d3d_surface_render_primary_z_as_target;
		match_assert(THIS_FILE, 1828, d3d_surface);
		break;
	default:
		match_vassert(THIS_FILE, 1831, FALSE, "### ERROR unsupported rasterizer target");
		break;
	}

	match_assert(THIS_FILE, 1835, !zbuffer||d3d_surface_z);

	IDirect3DDevice8_SetRenderTarget(global_d3d_device, d3d_surface, zbuffer ? d3d_surface_z : NULL);

	if (target == _rasterizer_target_render_primary)
	{
		viewport.X = global_window_parameters.camera.viewport_bounds.x0;
		viewport.Y = global_window_parameters.camera.viewport_bounds.y0;
		viewport.Width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		viewport.Height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
	}
	else
	{
		D3DSURFACE_DESC d3d_surface_desc;

		IDirect3DSurface8_GetDesc(d3d_surface, &d3d_surface_desc);
		viewport.X = 0;
		viewport.Y = 0;
		viewport.Width = d3d_surface_desc.Width;
		viewport.Height = d3d_surface_desc.Height;
	}
	viewport.MinZ = 0.0f;
	viewport.MaxZ = 1.0f;

	IDirect3DDevice8_SetViewport(global_d3d_device, &viewport);

	if (clear)
	{
		DWORD clear_flags = D3DCLEAR_TARGET;

		if (target == _rasterizer_target_render_primary || target == _rasterizer_target_render_secondary)
		{
			clear_flags = D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL;
		}

		IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, clear_flags, clear_color, 1.0f, 0);
	}
}

void rasterizer_set_target_as_texture(short stage, short target, short max_mipmap)
{
	boolean success = TRUE;
	IDirect3DBaseTexture8 *d3d_texture = NULL;

	switch (target)
	{
	case _rasterizer_target_render_primary:
		d3d_texture = global_d3d_texture_render_primary[rasterizer_globals.frame_index & 1];
		match_assert(THIS_FILE, 1910, max_mipmap==0);
		if (!d3d_texture->Data)
		{
			IDirect3DSurface8 *d3d_backbuffer;

			IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, D3DBACKBUFFER_TYPE_MONO, &d3d_backbuffer);
			d3d_texture->Common = SCREEN_HEADER_COMMON;
			d3d_texture->Data = d3d_backbuffer->Data;
			d3d_texture->Lock = 0;
			d3d_texture->Size = SCREEN_HEADER_SIZE;
			d3d_texture->Format = SCREEN_HEADER_FORMAT;
			RASTERIZER_XBOX_CALL(IDirect3DSurface8_Release(d3d_backbuffer));
		}
		d3d_texture = global_d3d_texture_render_primary[rasterizer_globals.frame_index & 1];
		break;
	case _rasterizer_target_render_secondary:
		match_assert(THIS_FILE, 1952, max_mipmap==0);
		d3d_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_render_secondary;
		break;
	case _rasterizer_target_shadow_primary:
		match_assert(THIS_FILE, 1956, max_mipmap==0);
		d3d_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_shadow_primary;
		break;
	case _rasterizer_target_shadow_secondary:
		match_assert(THIS_FILE, 1960, max_mipmap==0);
		d3d_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_shadow_secondary;
		break;
	case _rasterizer_target_sun_glow_primary:
		match_assert(THIS_FILE, 1964, max_mipmap==0);
		d3d_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_sun_glow_primary;
		break;
	case _rasterizer_target_sun_glow_secondary:
		match_assert(THIS_FILE, 1968, max_mipmap==0);
		d3d_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_sun_glow_secondary;
		break;
	case _rasterizer_target_water:
		match_assert(THIS_FILE, 1972, max_mipmap>=0 && max_mipmap<=RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS);
		d3d_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_water;
		break;
	case _rasterizer_target_unknown7:
		match_assert(THIS_FILE, 1976, max_mipmap==0);
		d3d_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_unknown7;
		break;
	case _rasterizer_target_unknown8:
	case _rasterizer_target_unknown9:
	case _rasterizer_target_unknown10:
	case _rasterizer_target_unknown11:
		match_assert(THIS_FILE, 1983, max_mipmap==0);
		d3d_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_unknown8[target - _rasterizer_target_unknown8];
		break;
	case _rasterizer_target_render_primary_z:
		match_assert(THIS_FILE, 1987, max_mipmap==0);
		d3d_texture = global_d3d_texture_render_primary_z;
		break;
	default:
		match_vassert(THIS_FILE, 1991, FALSE, "### ERROR unsupported rasterizer target");
		break;
	}

	match_assert(THIS_FILE, 1994, d3d_texture);

	{
		IDirect3DBaseTexture8 *water_texture = (IDirect3DBaseTexture8 *)global_d3d_texture_water;

		if (max_mipmap == 0)
		{
			max_mipmap = RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS;
		}
		else
		{
			match_assert(THIS_FILE, 2003, max_mipmap>=0 && max_mipmap<=RASTERIZER_TARGET_WATER_MAX_MIPMAP_LEVELS);
		}

		water_texture->Format &= ~D3DFORMAT_MIPMAP_LEVELS_MASK;
		water_texture->Format |= max_mipmap << D3DFORMAT_MIPMAP_LEVELS_SHIFT;
	}

	RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTexture(global_d3d_device, stage, (IDirect3DBaseTexture8*)d3d_texture));

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_set_target_as_texture failed");
	}
}

void rasterizer_secondary_render_target_debug(rectangle2d const *bounds)
{
	match_assert(THIS_FILE, 2026, bounds);
	match_assert(THIS_FILE, 2027, global_d3d_device);

	if (rasterizer_debug_options.secondary_render_target_debug_enabled && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		real constants[VSH_CONSTANTS__SCREENPROJ_COUNT][4];
		short width;
		short height;
		real inverse_width;
		real inverse_height;

		rasterizer_set_target_as_texture(0, _rasterizer_target_render_secondary, 0);

		SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader_permutation(35, 8, 0);

		width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		inverse_width = 1.0f / width;
		constants[0][0] = inverse_width + inverse_width;
		constants[0][1] = 0.0f;
		constants[0][2] = 0.0f;
		constants[0][3] = -1.0f - inverse_width;
		inverse_height = 1.0f / height;
		constants[1][0] = 0.0f;
		constants[1][1] = -2.0f * inverse_height;
		constants[1][2] = 0.0f;
		constants[1][3] = inverse_height + 1.0f;
		constants[2][0] = 0.0f;
		constants[2][1] = 0.0f;
		constants[2][2] = 0.0f;
		constants[2][3] = 0.5f;
		constants[3][0] = 0.0f;
		constants[3][1] = 0.0f;
		constants[3][2] = 0.0f;
		constants[3][3] = 1.0f;
		constants[4][0] = 320.0f;
		constants[4][1] = 240.0f;
		constants[4][2] = 0.0f;
		constants[4][3] = 1.0f;

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, constants, VSH_CONSTANTS__SCREENPROJ_COUNT);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = 1;
		pixel_shader.definition.PSFinalCombinerInputsABCD = 8;
		rasterizer_set_pixel_shader(&pixel_shader);

		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 1);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, D3DVSDE_POSITION, bounds->x0, bounds->y0);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 1);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, D3DVSDE_POSITION, bounds->x1, bounds->y0);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 0);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, D3DVSDE_POSITION, bounds->x1, bounds->y1);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 0);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, D3DVSDE_POSITION, bounds->x0, bounds->y1);
		IDirect3DDevice8_End(global_d3d_device);
	}
}

void rasterizer_set_stencil_mode(short stencil_mode)
{
	match_assert(THIS_FILE, 2525, global_d3d_device);

	if (!rasterizer_debug_options.stencil_mask_enabled)
	{
		stencil_mode = 0;
	}

	switch (stencil_mode)
	{
	case 0:
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, FALSE);
		break;
	case 1:
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILREF, 1);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILMASK, 1);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILWRITEMASK, 1);
		break;
	case 2:
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILREF, 0);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILMASK, 1);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILWRITEMASK, 0);
		break;
	case 3:
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFUNC, D3DCMP_NOTEQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILREF, 0);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILMASK, 1);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILWRITEMASK, 0);
		break;
	case 4:
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILREF, 2);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILMASK, 1);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILWRITEMASK, 2);
		break;
	case 5:
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILFUNC, D3DCMP_EQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILREF, 0);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILMASK, 3);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_STENCILWRITEMASK, 0);
		break;
	default:
		match_vassert(THIS_FILE, 2588, FALSE, "### ERROR unsupported stencil mode");
		break;
	}
}

void _rasterizer_window_begin(struct rasterizer_window_begin_parameters const *parameters)
{
	pixel32 clear_color;

	match_assert(THIS_FILE, 918, parameters);
	match_assert(THIS_FILE, 919, global_d3d_device);

	global_window_parameters = *parameters;

	rasterizer_memory_pool_begin();
	rasterizer_dynamic_geometry_begin();
	rasterizer_transparent_geometry_begin();
	rasterizer_environment_fog_screen_window_begin();
	rasterizer_lights_begin();
	rasterizer_water_set_visibility_for_window(FALSE);
	rasterizer_active_camouflage_set_visibility(FALSE);
	rasterizer_profile_window_begin();
	rasterizer_set_stencil_mode(0);
	rasterizer_window_set_fog(&parameters->fog);

	clear_color = rasterizer_debug_options.drawing_mode == 1 ? 0 : real_rgb_color_to_pixel32(&global_window_parameters.fog.atmospheric_color);

	if (parameters->rasterizer_target != _rasterizer_target_render_primary && parameters->rasterizer_target != _rasterizer_target_render_secondary)
	{
		match_vassert(THIS_FILE, 980, FALSE, "### ERROR unsupported rasterizer target for scene rendering");
	}
	else
	{
		rasterizer_profile_begin(0);
		rasterizer_set_target(parameters->rasterizer_target, 0, clear_color, !parameters->suppress_clear, TRUE);
		rasterizer_profile_end(0);
		if (parameters->rasterizer_target == _rasterizer_target_render_primary)
		{
			match_assert(THIS_FILE, 975, parameters->camera.z_near!=0.0f);
		}
	}

	rasterizer_set_frustum_z(-1.0f, -1.0f);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_FILLMODE, rasterizer_debug_options.wireframe_enabled ? D3DFILL_WIREFRAME : D3DFILL_SOLID);
	IDirect3DDevice8_BeginScene(global_d3d_device);
}

void _rasterizer_window_end(void)
{
	match_assert(THIS_FILE, 1127, global_d3d_device);

	if (global_window_parameters.has_mirror)
	{
		rectangle2d bounds;

		bounds.x0 = 512;
		bounds.x1 = 640;
		bounds.y0 = 0;
		bounds.y1 = 96;
		rasterizer_secondary_render_target_debug(&bounds);
	}

	if (global_window_parameters.window_index == NONE)
	{
		rasterizer_frame_statistics_get_fps(&rasterizer_frame_statistics);
		rasterizer_frame_statistics_draw();
	}

	rasterizer_memory_pool_end();
	rasterizer_dynamic_geometry_end();
	rasterizer_transparent_geometry_end();
	rasterizer_environment_fog_screen_window_end();
	rasterizer_lights_end();
	rasterizer_debug_end();
	rasterizer_debug_begin();

	rasterizer_profile_window_end();
	IDirect3DDevice8_EndScene(global_d3d_device);
}
