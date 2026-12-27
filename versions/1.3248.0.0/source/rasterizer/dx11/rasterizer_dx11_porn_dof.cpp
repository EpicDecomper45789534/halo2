#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "saved_games/game_state.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_porn_dof.cpp"

struct s_rasterizer_bloom_override
{
	bool enabled;
	bool reset;
	real blur_amount;
	real threshold;
	real brightness;
	real box_factor;
	real max_factor;
	bool silver_bullet;
	bool only;
	bool high_res;
	real brightness_alpha;
	real max_factor_alpha;
};

s_rasterizer_bloom_override *g_rasterizer_bloom_override;

void rasterizer_bloom_override_globals_reset(void)
{
	match_assert(THIS_FILE, 88, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->enabled= false;
	g_rasterizer_bloom_override->reset= false;
	g_rasterizer_bloom_override->blur_amount= -1.0f;
	g_rasterizer_bloom_override->threshold= -1.0f;
	g_rasterizer_bloom_override->brightness= -1.0f;
	g_rasterizer_bloom_override->box_factor= -1.0f;
	g_rasterizer_bloom_override->max_factor= -1.0f;
	g_rasterizer_bloom_override->silver_bullet= true;
	g_rasterizer_bloom_override->only= false;
	g_rasterizer_bloom_override->brightness_alpha= -1.0f;
	g_rasterizer_bloom_override->max_factor_alpha= -1.0f;
	g_rasterizer_bloom_override->high_res= false;
}

void rasterizer_bloom_override_globals_initialize(void)
{
	g_rasterizer_bloom_override= (s_rasterizer_bloom_override *)game_state_malloc("bloom globals", NULL, sizeof(s_rasterizer_bloom_override));
	rasterizer_bloom_override_globals_reset();
}

void rasterizer_bloom_override_globals_initialize_for_new_map(void)
{
	if (!g_rasterizer_bloom_override)
	{
		g_rasterizer_bloom_override= (s_rasterizer_bloom_override *)match_malloc(THIS_FILE, 116, sizeof(s_rasterizer_bloom_override));
	}

	rasterizer_bloom_override_globals_reset();
}

void rasterizer_bloom_override_enabled(bool enabled)
{
	match_assert(THIS_FILE, 125, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->enabled= enabled;
}

void rasterizer_bloom_override_reset(bool reset)
{
	match_assert(THIS_FILE, 132, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->reset= reset;
}

void rasterizer_bloom_override_blur_amount(real blur_amount)
{
	match_assert(THIS_FILE, 139, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->blur_amount= blur_amount;
}

void rasterizer_bloom_override_threshold(real threshold)
{
	match_assert(THIS_FILE, 146, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->threshold= threshold;
}

void rasterizer_bloom_override_brightness(real brightness)
{
	match_assert(THIS_FILE, 153, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->brightness= brightness;
}

void rasterizer_bloom_override_box_factor(real box_factor)
{
	match_assert(THIS_FILE, 160, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->box_factor= box_factor;
}

void rasterizer_bloom_override_max_factor(real max_factor)
{
	match_assert(THIS_FILE, 167, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->max_factor= max_factor;
}

void rasterizer_bloom_override_silver_bullet(bool silver_bullet)
{
	match_assert(THIS_FILE, 174, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->silver_bullet= silver_bullet;
}

void rasterizer_bloom_override_only(bool only)
{
	match_assert(THIS_FILE, 181, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->only= only;
}

void rasterizer_bloom_override_high_res(bool high_res)
{
	match_assert(THIS_FILE, 188, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->high_res= high_res;
}

void rasterizer_bloom_override_brightness_alpha(real brightness_alpha)
{
	match_assert(THIS_FILE, 195, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->brightness_alpha= brightness_alpha;
}

void rasterizer_bloom_override_max_factor_alpha(real max_factor_alpha)
{
	match_assert(THIS_FILE, 202, g_rasterizer_bloom_override);

	g_rasterizer_bloom_override->max_factor_alpha= max_factor_alpha;
}
