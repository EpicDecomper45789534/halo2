/*
PROGRESS_BAR.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "interface/progress_bar.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"

#include <xtl.h>
#include <d3dx8.h>
#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\progress_bar.c"

#define PROGRESS_BAR_SCREEN_WIDTH 640.0f
#define PROGRESS_BAR_SCREEN_HEIGHT 480.0f
#define PROGRESS_BAR_PROJECTION_DEPTH 1000.0f

enum
{
	NUMBER_OF_PROGRESS_BAR_SOUNDS = 4,
	NEW_LOGO_WIDTH = 320,
	NEW_LOGO_HEIGHT = 240,
	MAXIMUM_PROGRESS_BAR_PATH_LENGTH = 40,
	COMPRESSED_MONK_TONE_SIZE = 0x47dc,
	MASK_TEXTURE_WIDTH = 128,
	MASK_TEXTURE_HEIGHT = 16,
	PROGRESS_BAR_MODE_STARTED = 1
};

/* ---------- types */

struct progress_bar_layer
{
	real width;
	real height;
	real x;
	real y;
	real x_radius;
	real y_radius;
	real z;
};

struct progress_bar_rect
{
	real x0;
	real y0;
	real x1;
	real y1;
};

struct tga_info
{
	long status;
	byte type;
	byte pixel_depth;
	short width;
	short height;
	unsigned long *image_data;
};

/* ---------- prototypes */

static boolean progress_bar_is_stuff_ready(void);
static void progress_bar_create_noise_texture(void);
static void this_is_awful(D3DBaseTexture *texture, D3DSurface const *surface);
static void do_convoluation_coords(real x, real y);
static void draw_fade_layer(real x_shift, real y_shift, real alpha);
static void progress_bar_load_logo_texture(D3DTexture **texture);
static void progress_bar_create_mask_texture(void);
static void draw_layer_int(struct progress_bar_layer const *layer, real const *color, real alpha, real t);
static void draw_layer(real z, real alpha, real const *color, real t);
static void draw_initial_layer(real const *color, real t);
static void progress_bar_make_stuff_ready(void);
static void progress_bar_render(real progress);

/* ---------- globals */

extern byte compressed_monk_tone[];

D3DPIXELSHADERDEF blur_shader;
D3DPIXELSHADERDEF regular_shader;
unsigned long current_time;

long progress_bar_mode;
real last_t;
real delta_z = 5.0f;
real num_layers = 40.0f;

static real blur_offset = 0.1f;
static boolean progress_bar_first_frame = TRUE;
static boolean progress_bar_enabled = TRUE;

static unsigned long last_frame_time;
static real start_progress;
static D3DXMATRIX saved_projection_matrix;
static D3DXMATRIX saved_world_matrix;
static D3DXMATRIX saved_view_matrix;
static D3DXMATRIX logo_projection_matrix;
static D3DXMATRIX projection_matrix;
static D3DXMATRIX world_matrix;
static D3DXMATRIX view_matrix;
static IDirectSoundBuffer *sound_buffers[NUMBER_OF_PROGRESS_BAR_SOUNDS];
static boolean clear_screen;
static D3DTexture *logo_texture;
static D3DTexture *mask_texture;
static boolean progress_bar_active;
static real wobble_time;

/* ---------- public code */

static boolean progress_bar_is_stuff_ready(void)
{
	if (logo_texture)
	{
		return TRUE;
	}
	return FALSE;
}

void tgaLoadHeader(FILE *file, struct tga_info *info)
{
	byte unused_byte;
	short unused_word;

	fread(&unused_byte, sizeof(byte), 1, file);
	fread(&unused_byte, sizeof(byte), 1, file);
	fread(&info->type, sizeof(byte), 1, file);
	fread(&unused_word, sizeof(short), 1, file);
	fread(&unused_word, sizeof(short), 1, file);
	fread(&unused_byte, sizeof(byte), 1, file);
	fread(&unused_word, sizeof(short), 1, file);
	fread(&unused_word, sizeof(short), 1, file);
	fread(&info->width, sizeof(short), 1, file);
	fread(&info->height, sizeof(short), 1, file);
	fread(&info->pixel_depth, sizeof(byte), 1, file);
	fread(&unused_byte, sizeof(byte), 1, file);
}

void tgaLoadImageData(FILE *file, struct tga_info *info)
{
	long y;

	for (y = 0; y < info->height; y++)
	{
		unsigned long *pixel = info->image_data + (info->height - y - 1) * info->width;
		long x;

		for (x = 0; x < info->width; x++)
		{
			byte color[3];

			fread(color, sizeof(byte), 3, file);
			*pixel++ = (color[0] << 16) | ((color[0] >> 1) << 8) | (color[0] >> 2);
		}
	}
}

void tgaLoad(char const *filename, unsigned long *image_data)
{
	FILE *file = fopen(filename, "rb");

	if (file)
	{
		struct tga_info info;

		tgaLoadHeader(file, &info);
		info.image_data = image_data;
		tgaLoadImageData(file, &info);
		fclose(file);
	}
}

void progress_bar_initialize(void)
{
	char map_directory[MAXIMUM_PROGRESS_BAR_PATH_LENGTH];
	char source_path[MAXIMUM_PROGRESS_BAR_PATH_LENGTH];
	char destination_path[MAXIMUM_PROGRESS_BAR_PATH_LENGTH];
	char destination_directory[MAXIMUM_PROGRESS_BAR_PATH_LENGTH];

	csstrcpy(map_directory, cache_files_map_directory());
	sprintf(source_path, "d%sloading.tga", map_directory + 1);
	sprintf(destination_path, "z%sloading.tga", map_directory + 1);
	sprintf(destination_directory, "z%s", map_directory + 1);
	destination_directory[csstrlen(destination_directory) - 1] = 0;
	CreateDirectoryA(destination_directory, NULL);
	CopyFileA(source_path, destination_path, TRUE);
}

void progress_bar_dispose(void)
{
}

void progress_bar_begin(boolean preserve_screen)
{
	clear_screen = !preserve_screen;
	progress_bar_active = TRUE;
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
}

void progress_bar_end(void)
{
	progress_bar_active = FALSE;
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
}

boolean progress_bar_is_active(void)
{
	return progress_bar_active;
}

void to_screen(real x, real y, real z, real *screen_x, real *screen_y)
{
	D3DXVECTOR4 point;
	D3DXVECTOR4 transformed;

	point.x = x;
	point.y = y;
	point.z = z;
	point.w = 1.0f;
	D3DXVec4Transform(&transformed, &point, &logo_projection_matrix);
	*screen_x = transformed.x * (1.0f / transformed.w);
	*screen_y = transformed.y * (1.0f / transformed.w);
}

void generate_gravy_rect(struct progress_bar_layer const *layer, struct progress_bar_rect *rect)
{
	to_screen(layer->x - layer->x_radius, layer->y - layer->y_radius, PROGRESS_BAR_PROJECTION_DEPTH - layer->z, &rect->x0, &rect->y0);
	to_screen(layer->x_radius + layer->x, layer->y + layer->y_radius, PROGRESS_BAR_PROJECTION_DEPTH - layer->z, &rect->x1, &rect->y1);

	match_assert(THIS_FILE, 898, rect->x0 < rect->x1);
	match_assert(THIS_FILE, 899, rect->y0 < rect->y1);
}

static void progress_bar_create_noise_texture(void)
{
}

static void this_is_awful(D3DBaseTexture *texture, D3DSurface const *surface)
{
	texture->Common = D3DCOMMON_TYPE_TEXTURE | 5;
	texture->Data = surface->Data;
	texture->Lock = 0;
	texture->Size = 0x271df27f;
	texture->Format = 0x11229;
}

static void do_convoluation_coords(real x, real y)
{
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD0, x - blur_offset, y + blur_offset);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD1, x - blur_offset, y - blur_offset);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD2, x + blur_offset, y - blur_offset);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD3, x + blur_offset, y + blur_offset);
}

static void draw_fade_layer(real x_shift, real y_shift, real alpha)
{
	real x0;
	real y0;
	real x1;
	real y1;

	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_DIFFUSE, 254.0f / 255.0f, 254.0f / 255.0f, 1.0f, alpha);

	do_convoluation_coords(3.0f, 0.0f);
	y0 = (1.0f - y_shift) * (1.0f / 128.0f) + 1.0f;
	x0 = (-1.0f - x_shift) * (1.0f / 128.0f) - 1.0f;
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, x0, y0, 0.5f, 1.0f);

	do_convoluation_coords(637.0f, 0.0f);
	x1 = (1.0f - x_shift) * (1.0f / 128.0f) + 1.0f;
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, x1, y0, 0.5f, 1.0f);

	do_convoluation_coords(637.0f, PROGRESS_BAR_SCREEN_HEIGHT);
	y1 = (-1.0f - y_shift) * (1.0f / 128.0f) - 1.0f;
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, x1, y1, 0.5f, 1.0f);

	do_convoluation_coords(3.0f, PROGRESS_BAR_SCREEN_HEIGHT);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, x0, y1, 0.5f, 1.0f);

	IDirect3DDevice8_End(global_d3d_device);
}

void progress_bar_enable(boolean enabled)
{
	progress_bar_enabled = enabled;
}

void SetRenderStateSmart(D3DRENDERSTATETYPE state, DWORD value)
{
	IDirect3DDevice8_SetRenderState(global_d3d_device, state, value);
}

void SetTextureStageStateSmart(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)
{
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, type, value);
}

static void progress_bar_load_logo_texture(D3DTexture **texture)
{
	D3DLOCKED_RECT locked_rect;
	D3DSURFACE_DESC description;
	char map_directory[MAXIMUM_PROGRESS_BAR_PATH_LENGTH];
	char path[MAXIMUM_PROGRESS_BAR_PATH_LENGTH];
	unsigned long *pixels;

	IDirect3DDevice8_CreateTexture(global_d3d_device, NEW_LOGO_WIDTH, NEW_LOGO_HEIGHT, 1, 0, D3DFMT_LIN_A8B8G8R8, 0, texture);
	IDirect3DTexture8_LockRect(*texture, 0, &locked_rect, NULL, 0);
	IDirect3DTexture8_GetLevelDesc(*texture, 0, &description);

	pixels = (unsigned long *)locked_rect.pBits;

	csstrcpy(map_directory, cache_files_map_directory());
	sprintf(path, "z%sloading.tga", map_directory + 1);
	tgaLoad(path, pixels);
}

static void progress_bar_create_mask_texture(void)
{
	D3DLOCKED_RECT locked_rect;
	unsigned long *pixel;
	long x;
	long y;

	IDirect3DDevice8_CreateTexture(global_d3d_device, MASK_TEXTURE_WIDTH, MASK_TEXTURE_HEIGHT, 1, 0, D3DFMT_LIN_A8B8G8R8, 0, &mask_texture);
	IDirect3DTexture8_LockRect(mask_texture, 0, &locked_rect, NULL, 0);
	pixel = (unsigned long *)locked_rect.pBits;

	for (y = 0; y < MASK_TEXTURE_HEIGHT; y++)
	{
		real u = y * (1.0f / 15.0f);
		real scale = (real)pow(sin(u * 3.1415f), 0.75);

		for (x = 0; x < MASK_TEXTURE_WIDTH; x++)
		{
			real s = x * (1.0f / 127.0f);
			real brightness;
			byte value;

			brightness = (real)sin(s * 3.1415f) * scale;
			brightness = brightness * (250.0f / 255.0f) + 5.0f / 255.0f;
			value = (byte)(brightness * 255.0f);

			*pixel++ = (((value << 8 | value) << 8 | value) << 8) | value;
		}
	}

	IDirect3DTexture8_UnlockRect(mask_texture, 0);
}

void gen_cloud_coord(real x, real y, real offset)
{
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD1, x * 32.0f + offset, y * 20.0f);
}

void gen_mask_coord(real x, real y, real t)
{
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD1, x - (t * 768.0f - 64.0f - 64.0f), y * (1.0f / 30.0f));
}

static void draw_layer_int(struct progress_bar_layer const *layer, real const *color, real alpha, real t)
{
	struct progress_bar_rect rect;
	real u = layer->width * 0.5f;
	real v = layer->height * 0.5f;

	generate_gravy_rect(layer, &rect);

	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_DIFFUSE, color[0], color[1], color[2], alpha);

	gen_mask_coord(0.0f, 0.0f, t);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD0, 0.0f, v);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, rect.x0, rect.y0, 0.5f, 1.0f);

	gen_mask_coord(PROGRESS_BAR_SCREEN_WIDTH, 0.0f, t);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD0, u, v);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, rect.x1, rect.y0, 0.5f, 1.0f);

	gen_mask_coord(PROGRESS_BAR_SCREEN_WIDTH, PROGRESS_BAR_SCREEN_HEIGHT, t);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD0, u, 0.0f);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, rect.x1, rect.y1, 0.5f, 1.0f);

	gen_mask_coord(0.0f, PROGRESS_BAR_SCREEN_HEIGHT, t);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, D3DVSDE_TEXCOORD0, 0.0f, 0.0f);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, D3DVSDE_VERTEX, rect.x0, rect.y1, 0.5f, 1.0f);

	IDirect3DDevice8_End(global_d3d_device);
}

static void draw_layer(real z, real alpha, real const *color, real t)
{
	struct progress_bar_layer layer;

	layer.width = PROGRESS_BAR_SCREEN_WIDTH;
	layer.height = PROGRESS_BAR_SCREEN_HEIGHT;
	layer.x = 0.0f;
	layer.y = 0.0f;
	layer.x_radius = (real)fabs(PROGRESS_BAR_SCREEN_WIDTH * 0.5);
	layer.y_radius = (real)fabs(PROGRESS_BAR_SCREEN_HEIGHT * 0.5);
	layer.z = z;
	draw_layer_int(&layer, color, alpha, t);
}

static void draw_initial_layer(real const *color, real t)
{
	draw_layer(0.0f, 1.0f, color, t);
}

static __forceinline void progress_bar_release_textures(void)
{
	if (logo_texture)
	{
		IDirect3DTexture8_Release(logo_texture);
		logo_texture = NULL;
	}

	if (mask_texture)
	{
		IDirect3DTexture8_Release(mask_texture);
		mask_texture = NULL;
	}

	if (logo_texture)
	{
		IDirect3DTexture8_Release(logo_texture);
		logo_texture = NULL;
	}
}

void progress_bar_eachframe(void)
{
	unsigned long time = GetTickCount();

	if (progress_bar_first_frame)
	{
		last_frame_time = GetTickCount();
		progress_bar_first_frame = FALSE;
		progress_bar_mode = PROGRESS_BAR_MODE_STARTED;
	}

	if (time - last_frame_time > 1000)
	{
		long sound_index;

		last_t = 0.0f;
		progress_bar_release_textures();

		for (sound_index = 0; sound_index < NUMBER_OF_PROGRESS_BAR_SOUNDS; sound_index++)
		{
			if (sound_buffers[sound_index])
			{
				IDirectSoundBuffer_Stop(sound_buffers[sound_index]);
				IDirectSoundBuffer_Release(sound_buffers[sound_index]);
				sound_buffers[sound_index] = NULL;
			}
		}
	}
}

static __forceinline void progress_bar_create_adpcm_format(word channel_count, unsigned long samples_per_second, XBOXADPCMWAVEFORMAT *format)
{
	format->wfx.wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
	format->wfx.wBitsPerSample = 4;
	format->wfx.nChannels = channel_count;
	format->wfx.nSamplesPerSec = samples_per_second;
	format->wfx.nBlockAlign = (word)(36 * channel_count);
	format->wfx.nAvgBytesPerSec = samples_per_second / 64 * format->wfx.nBlockAlign;
	format->wfx.cbSize = 2;
	format->wSamplesPerBlock = 64;
}

static __forceinline void progress_bar_set_render_states(void)
{
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_LIGHTING, FALSE);
}

static __forceinline void progress_bar_set_texture_stage(unsigned long stage, unsigned long address_mode)
{
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MIPFILTER, D3DTEXF_POINT);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_ADDRESSU, address_mode);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_ADDRESSV, address_mode);
}

static void progress_bar_make_stuff_ready(void)
{
	XBOXADPCMWAVEFORMAT format;
	DSBUFFERDESC description;
	long sound_index;

	D3DXMatrixIdentity(&world_matrix);
	D3DXMatrixIdentity(&view_matrix);
	D3DXMatrixOrthoLH(&projection_matrix, 2.0f, 2.0f, -1.0f, 2.0f);
	D3DXMatrixPerspectiveLH(&logo_projection_matrix, 0.64f, 0.48f, 1.0f, PROGRESS_BAR_PROJECTION_DEPTH);

	progress_bar_load_logo_texture(&logo_texture);
	progress_bar_create_mask_texture();
	progress_bar_create_noise_texture();

	progress_bar_set_render_states();
	IDirect3DDevice8_SetTexture(global_d3d_device, 0, (D3DBaseTexture *)logo_texture);
	progress_bar_set_texture_stage(0, D3DTADDRESS_CLAMP);

	csmemset(&blur_shader, 0, sizeof(blur_shader));
	blur_shader.PSCombinerCount = 3;
	blur_shader.PSTextureModes = 0x8421;
	blur_shader.PSRGBInputs[0] = 0x8a009a0;
	blur_shader.PSRGBOutputs[0] = 0xc00;
	blur_shader.PSRGBInputs[1] = 0xaa00ba0;
	blur_shader.PSRGBOutputs[1] = 0xd00;
	blur_shader.PSRGBInputs[2] = 0xca00da0;
	blur_shader.PSRGBOutputs[2] = 0xc00;
	blur_shader.PSAlphaInputs[0] = 0x14200000;
	blur_shader.PSAlphaOutputs[0] = 0xc0;
	blur_shader.PSFinalCombinerInputsABCD = 0xc;
	blur_shader.PSFinalCombinerInputsEFG = 0x1c00;

	csmemset(&regular_shader, 0, sizeof(regular_shader));
	regular_shader.PSTextureModes = 0x21;
	regular_shader.PSCombinerCount = 1;
	regular_shader.PSRGBInputs[0] = 0x8040000;
	regular_shader.PSRGBOutputs[0] = 0xc0;
	regular_shader.PSAlphaInputs[0] = 0x14190000;
	regular_shader.PSAlphaOutputs[0] = 0xc0;
	regular_shader.PSFinalCombinerInputsABCD = 0x200c0000;
	regular_shader.PSFinalCombinerInputsEFG = 0x1c00;

	progress_bar_create_adpcm_format(1, 22050, &format);

	csmemset(&description, 0, sizeof(description));
	description.dwSize = sizeof(description);
	description.dwFlags = DSBCAPS_LOCDEFER | DSBCAPS_CTRLPOSITIONNOTIFY;
	description.dwBufferBytes = 0;
	description.lpwfxFormat = (LPWAVEFORMATEX)&format;

	for (sound_index = 0; sound_index < NUMBER_OF_PROGRESS_BAR_SOUNDS; sound_index++)
	{
		if (FAILED(DirectSoundCreateBuffer(&description, &sound_buffers[sound_index])))
		{
			return;
		}

		IDirectSoundBuffer_SetBufferData(sound_buffers[sound_index], compressed_monk_tone, COMPRESSED_MONK_TONE_SIZE);
		IDirectSoundBuffer_SetLoopRegion(sound_buffers[sound_index], 0, COMPRESSED_MONK_TONE_SIZE);
		IDirectSoundBuffer_SetCurrentPosition(sound_buffers[sound_index], 0);
		IDirectSoundBuffer_SetVolume(sound_buffers[sound_index], -5000);
		IDirectSoundBuffer_Play(sound_buffers[sound_index], 0, 0, DSBPLAY_LOOPING);
	}

	IDirectSoundBuffer_SetPitch(sound_buffers[0], -4681);
	IDirectSoundBuffer_SetPitch(sound_buffers[1], -6386);
	IDirectSoundBuffer_SetPitch(sound_buffers[2], -3999);
	IDirectSoundBuffer_SetPitch(sound_buffers[3], -8773);

	if (clear_screen)
	{
		D3DSurface *depth_stencil_surface;
		D3DSurface *back_buffer;
		D3DSurface *front_buffer;

		clear_screen = FALSE;
		IDirect3DDevice8_GetDepthStencilSurface(global_d3d_device, &depth_stencil_surface);
		IDirect3DDevice8_GetBackBuffer(global_d3d_device, 0, 0, &back_buffer);
		IDirect3DDevice8_GetBackBuffer(global_d3d_device, -1, 0, &front_buffer);
		IDirect3DDevice8_SetRenderTarget(global_d3d_device, front_buffer, depth_stencil_surface);
		IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET, 0, 0.0f, 0);
		IDirect3DDevice8_SetRenderTarget(global_d3d_device, back_buffer, depth_stencil_surface);
	}
}

static void progress_bar_render(real progress)
{
	real sound_ranges[NUMBER_OF_PROGRESS_BAR_SOUNDS][2] =
	{
		{ 0.0f, 1.0f },
		{ 0.4f, 1.0f },
		{ 0.5f, 1.0f },
		{ 0.55f, 1.0f }
	};
	real sound_volumes[NUMBER_OF_PROGRESS_BAR_SOUNDS] = { 3500.0f, 4500.0f, 3500.0f, 4500.0f };
	real color[3];
	D3DSurface *front_buffer;
	D3DBaseTexture screen_texture;
	long sound_index;
	long stage;

	wobble_time += 0.01f;
	progress = (real)((sin(wobble_time) * 0.05 + progress - last_t) * 0.2 + last_t);

	if (progress > 1.0)
	{
		progress = 1.0f;
	}

	last_t = progress;
	color[0] = color[1] = color[2] = (real)pow(sin(progress * 3.14159), 0.9f);

	for (sound_index = 0; sound_index < NUMBER_OF_PROGRESS_BAR_SOUNDS; sound_index++)
	{
		real fraction;

		if (progress < sound_ranges[sound_index][0])
		{
			fraction = 0.0f;
		}
		else if (progress > sound_ranges[sound_index][1])
		{
			fraction = 0.0f;
		}
		else
		{
			fraction = (progress - sound_ranges[sound_index][0]) / (sound_ranges[sound_index][1] - sound_ranges[sound_index][0]);
		}

		if (sound_buffers[sound_index])
		{
			IDirectSoundBuffer_SetVolume(sound_buffers[sound_index], (long)((real)pow(sin(fraction * 3.1415), 0.3f) * sound_volumes[sound_index] - 5000.0f));
		}
	}

	current_time = GetTickCount();

	IDirect3DDevice8_GetTransform(global_d3d_device, D3DTS_WORLD, &saved_world_matrix);
	IDirect3DDevice8_GetTransform(global_d3d_device, D3DTS_VIEW, &saved_view_matrix);
	IDirect3DDevice8_GetTransform(global_d3d_device, D3DTS_PROJECTION, &saved_projection_matrix);
	IDirect3DDevice8_SetTransform(global_d3d_device, D3DTS_WORLD, &world_matrix);
	IDirect3DDevice8_SetTransform(global_d3d_device, D3DTS_VIEW, &view_matrix);
	IDirect3DDevice8_SetTransform(global_d3d_device, D3DTS_PROJECTION, &projection_matrix);

	progress_bar_set_render_states();
	progress_bar_set_texture_stage(0, D3DTADDRESS_CLAMP);
	progress_bar_set_texture_stage(1, D3DTADDRESS_WRAP);
	progress_bar_set_texture_stage(2, D3DTADDRESS_WRAP);

	IDirect3DDevice8_SetTexture(global_d3d_device, 0, (D3DBaseTexture *)logo_texture);
	IDirect3DDevice8_Clear(global_d3d_device, 0, NULL, D3DCLEAR_TARGET, 0, 1.0f, 0);
	IDirect3DDevice8_SetVertexShader(global_d3d_device, 0);
	IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, &blur_shader);
	IDirect3DDevice8_GetBackBuffer(global_d3d_device, -1, 0, &front_buffer);
	this_is_awful(&screen_texture, front_buffer);

	for (stage = 0; stage < 4; stage++)
	{
		progress_bar_set_texture_stage(stage, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTexture(global_d3d_device, stage, &screen_texture);
	}

	if (progress < 0.9f)
	{
		draw_fade_layer(0.0f, 0.0f, 0.9f);
	}
	else
	{
		draw_fade_layer(0.0f, 0.0f, 0.9f - (progress - 0.9f) * 9.0f);
	}

	IDirect3DDevice8_SetTexture(global_d3d_device, 0, (D3DBaseTexture *)logo_texture);
	IDirect3DDevice8_SetTexture(global_d3d_device, 1, (D3DBaseTexture *)mask_texture);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_BORDERCOLOR, 0x5050505);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	IDirect3DDevice8_SetPixelShaderProgram(global_d3d_device, &regular_shader);

	draw_initial_layer(color, progress);

	for (stage = 0; stage < 4; stage++)
	{
		IDirect3DDevice8_SetTexture(global_d3d_device, stage, NULL);
	}

	IDirect3DDevice8_SetTransform(global_d3d_device, D3DTS_WORLD, &saved_world_matrix);
	IDirect3DDevice8_SetTransform(global_d3d_device, D3DTS_VIEW, &saved_view_matrix);
	IDirect3DDevice8_SetTransform(global_d3d_device, D3DTS_PROJECTION, &saved_projection_matrix);
	IDirect3DDevice8_BlockUntilVerticalBlank(global_d3d_device);
}

void progress_bar_display(real progress)
{
	match_assert(THIS_FILE, 827, (progress>=0.f) && (progress<=1.f));

	if (progress_bar_active && progress > 0.0f)
	{
		if (!progress_bar_is_stuff_ready())
		{
			progress_bar_make_stuff_ready();
			start_progress = progress;
		}

		if (progress_bar_enabled)
		{
			progress_bar_render((progress - start_progress) / (1.0f - start_progress));
		}
	}
}
