#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "data_mining/data_mining.h"
#include "effects/lens_flare_definitions.h"
#include "game/players.h"
#include "memory/static_arrays.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_occlusion.h"
#include "render/render.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#ifdef DEBUG
#define k_rasterizer_occlusion_maximum_warnings 1
#else
#define k_rasterizer_occlusion_maximum_warnings 16
#endif

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_occlusion.cpp"

#define RASTERIZER_OCCLUSION_ENABLED 1

enum
{
	k_rasterizer_occlusion_player_window_index_bits= 2,
	k_rasterizer_occlusion_attachment_type_bits= 3,
	k_rasterizer_occlusion_attachment_index_bits= 12,
	k_rasterizer_occlusion_attachment_subindex_bits= 6,
	k_rasterizer_occlusion_index_bits= 9,

	k_rasterizer_occlusion_index_none= (1<<k_rasterizer_occlusion_index_bits) - 1,
	k_maximum_rasterizer_occlusions= k_rasterizer_occlusion_index_none,

	k_rasterizer_occlusion_user_data_size= 24,

	k_rasterizer_occlusion_d3d_visibility_test_frame_count= 6,
	k_rasterizer_occlusion_d3d_visibility_test_latency= 2,
	k_rasterizer_maximum_d3d_visibility_test_indices= 0x4000,

	k_rasterizer_occlusion_warning_frame_interval= 120
};

/* These belong to lens flares, which fade. */
enum
{
	k_rasterizer_occlusion_fading_attachment_types= FLAG(_rasterizer_occlusion_attachment_type_object) |
		FLAG(_rasterizer_occlusion_attachment_type_effect) |
		FLAG(_rasterizer_occlusion_attachment_type_light) |
		FLAG(_rasterizer_occlusion_attachment_type_sky)
};

/* ---------- types */

struct s_rasterizer_occlusion_warning_throttle
{
	long warnings_left;
	long last_warning_frame_index;
};

struct IDirect3DQuery9;
struct s_rasterizer_occlusion
{
	unsigned long first_person:1;
	unsigned long player_window_index:k_rasterizer_occlusion_player_window_index_bits;
	unsigned long type:k_rasterizer_occlusion_attachment_type_bits;
	unsigned long index:k_rasterizer_occlusion_attachment_index_bits;
	unsigned long subindex:k_rasterizer_occlusion_attachment_subindex_bits;
	unsigned long persistent_occlusion:8;

	unsigned long in_use_flag:1;
	unsigned long valid_for_this_frame_flag:1;
	unsigned long user_data_size:5;
	unsigned long child_occlusion_index:k_rasterizer_occlusion_index_bits;

	unsigned long total_pixel_count;
	byte user_data[k_rasterizer_occlusion_user_data_size];
	IDirect3DQuery9 *d3d_queries[k_rasterizer_occlusion_d3d_visibility_test_frame_count];
	real_point3d center;
	real radius;
	long first_submission_frame_index;
	long last_submission_frame_index;
	long visibility_test_frame_index;
	long visibility_result_frame_index;
	unsigned long visible_pixel_count;
	long unknown60; /* 0x60 */
};

struct s_rasterizer_occlusion_globals
{
	bool enabled;
	bool visibility_tests_enabled;
	bool d3d_queries_unavailable; /* the collision model of the world stands in for them */
	s_rasterizer_occlusion occlusions[k_maximum_rasterizer_occlusions];
	long occlusion_count;
	c_static_flags<k_maximum_rasterizer_occlusions> d3d_visibility_test_flags[k_rasterizer_occlusion_d3d_visibility_test_frame_count];
	long frame_index_at_last_frame_begin;
	long frame_index_at_last_update[MAXIMUM_PLAYER_WINDOWS];
	long player_window_index;
};

/* ---------- prototypes */

static void rasterizer_occlusion_clear_at_index(long occlusion_index);

/* ---------- globals */

s_rasterizer_occlusion_globals g_rasterizer_occlusion_globals;

static real const k_persistent_occlusion_scale= 256.0f;
static real const k_persistent_occlusion_scale_inverse= 1.0f/(k_persistent_occlusion_scale - 1.0f);

/* 70, 1 and 110 degrees, which nothing reads; the names are made up. */
static real const k_degree= 0.0174532925f;
static real const k_occlusion_angle0= 70.0f*k_degree;
static real const k_occlusion_angle1= 1.0f*k_degree;
static real const k_occlusion_angle2= 110.0f*k_degree;

/* ---------- public code */

/* what is drawn where there are no occlusion queries: all of the pixels, or none when something is in front of the center */

void rasterizer_occlusion_initialize_for_new_map(
	void);

void rasterizer_occlusion_dispose_from_old_map(
	void);

void rasterizer_occlusion_update_visibility_test_results(
	void);

void rasterizer_occlusion_iterate(
	long player_window_index,
	unsigned long attachment_type_mask,
	long *occlusion_indices,
	long occlusion_index_count,
	bool submit_visibility_tests,
	long (*callback_func)(void const *occlusion_data, void *user_data));

long rasterizer_occlusion_get_attachment_type(
	void const *occlusion_data)
{
	s_rasterizer_occlusion const *occlusion= (s_rasterizer_occlusion const *)occlusion_data;

	match_assert(THIS_FILE, 991, occlusion_data);

	return occlusion->type;
}

/* ---------- private code */
