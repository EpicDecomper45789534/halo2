#include "mcc/vista.h"

/*
MOTION_SENSOR.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/motion_sensor.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/voice_xbox.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "rasterizer/xbox/rasterizer_xbox_motion_sensor.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\motion_sensor.cpp"

enum
{
	MAX_SENSOR_HISTORY = 10,
	MAX_CUSTOM_BLIPS = 16,
	MAX_BLIPS_ON_SCREEN = 16
};

enum
{
	_blip_type_none = 0,
	_blip_type_self,
	_blip_type_friend,
	_blip_type_enemy,
	_blip_type_vehicle_friend,
	_blip_type_vehicle_enemy,
	_blip_type_custom,
	_blip_type_friend_talking,
	_blip_type_enemy_talking,
	NUMBER_OF_BLIP_TYPES
};

static real const k_motion_sensor_update_period = 0.5f;

/* ---------- types */

struct tiny_point2d
{
	char x;
	char y;
};

struct motion_sensor_blip
{
	tiny_point2d pt;
	char type;
	char size;
};

struct motion_sensor_datum
{
	motion_sensor_blip blips[MAX_BLIPS_ON_SCREEN];
	long num_blips_active;
};

class motion_sensor_player_datum
{
public:
	void verify();
	bool can_add_player();
	void add_player(long object_index);
	void remove_players();
	void remove_entry(long entry_index);
	void remove_non_players();
	bool can_add_non_player();
	void add_non_player_object(long object_index);

	motion_sensor_datum sensor_data[MAX_SENSOR_HISTORY];
	long m_tracked_indices[MAX_BLIPS_ON_SCREEN];
	long m_player_count;
	long m_non_player_count;
};

struct motion_sensor_globals_definition
{
	motion_sensor_player_datum motion_sensors[k_number_of_users];
	long sensor_active_index;
	long update_timer;
};

/* ---------- prototypes */

static motion_sensor_player_datum *get_motion_sensor_data(long user_index);
static void render_motion_sensor(long user_index, bool in_multiplayer, point2d const *pt);
static void tiny_point2d_get(tiny_point2d *tiny_position, real_point2d *position);
static void render_blip(char blip_size_type, char blip_type, real_point2d const *point, real fade, real radius);
static real blip_size_get(char size_type);
static void blip_begin(short num_blips, real_point2d const *reference, bool in_multiplayer, long user_index);

/* ---------- globals */

real_rgb_color const blip_colors[NUMBER_OF_BLIP_TYPES] =
{
	{ 0.0f, 0.0f, 0.0f },
	{ 1.0f, 0.5f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 1.0f, 1.0f, 0.0f },
	{ 1.0f, 0.0f, 0.0f },
	{ 0.5f, 0.5f, 1.0f },
	{ 1.0f, 1.0f, 0.3f },
	{ 1.0f, 0.3f, 0.3f },
};

static real sweep_theta = 0.0f;
bool debug_motion_sensor_draw_all_units = false;
static motion_sensor_globals_definition *motion_sensor_globals = NULL;

/* ---------- code */

inline void motion_sensor_player_datum::verify()
{
	for (long entry_index = 0; entry_index < m_player_count + m_non_player_count; entry_index++)
	{
		match_assert(THIS_FILE, 119, m_tracked_indices[entry_index]!=0 && m_tracked_indices[entry_index]!=NONE);
	}
}

static void render_blip(
	char blip_size_type,
	char blip_type,
	real_point2d const *point,
	real fade,
	real radius)
{
	real_rgb_color const *color = &blip_colors[blip_type];
	real relative_scale = 1.0f;
	real scale = blip_size_get(blip_size_type);

	match_assert(THIS_FILE, 666, _blip_type_none != blip_type);

	if (blip_type == _blip_type_custom)
	{
		real angle = game_ticks_to_seconds((real)game_time_get()) * _pi;

		relative_scale = ((real)sin(angle) + 1.0f) / 30.0f + 1.0f;
	}

	rasterizer_hud_motion_sensor_blip_draw(point, fade, relative_scale * radius + scale, color, blip_type == _blip_type_custom ? 1 : 0);
}

void motion_sensor_draw_screen(
	long user_index,
	bool in_multiplayer, /* on a split screen */
	point2d const *pt)
{
	match_assert(THIS_FILE, 710, pt);

	if (user_index != NONE)
	{
		render_motion_sensor(user_index, in_multiplayer, pt);
	}
}

void motion_sensor_invalidate(
	long user_index)
{
	motion_sensor_player_datum *sensor;
	long history_index;

	match_assert(THIS_FILE, 723, user_index>=0 && user_index<k_number_of_users);

	motion_sensor_globals->update_timer = 0;

	sensor = get_motion_sensor_data(user_index);
	sensor->m_non_player_count = 0;
	sensor->m_player_count = 0;

	for (history_index = 0; history_index < MAX_SENSOR_HISTORY; history_index++)
	{
		sensor->sensor_data[history_index].num_blips_active = 0;
	}
}

static motion_sensor_player_datum *get_motion_sensor_data(
	long user_index)
{
	match_assert(THIS_FILE, 279, motion_sensor_globals);
	match_assert(THIS_FILE, 280, user_index>=0 && user_index<k_number_of_users);

	return &motion_sensor_globals->motion_sensors[user_index];
}

static real blip_size_get(
	char size_type)
{
	static real sizes[NUMBER_OF_HUD_BLIP_TYPES] = { 0.0f, -0.75f, 1.0f };
	real size = sizes[size_type];

	return size;
}

void motion_sensor_initialize(
	void)
{
	motion_sensor_globals = (motion_sensor_globals_definition *)game_state_malloc("motion sensor (radar)", "sensor data", sizeof(motion_sensor_globals_definition));
	match_assert(THIS_FILE, 304, motion_sensor_globals);
}

static void render_motion_sensor(
	long user_index,
	bool in_multiplayer,
	point2d const *pt)
{
	short perspective = (short)director_get_perspective(user_index);
	real_point2d corner;

	corner.x = (real)(pt->x + render.camera.viewport_bounds.x0);
	corner.y = (real)(pt->y + render.camera.viewport_bounds.y0);

	if (perspective != _director_perspective_neutral && perspective != _director_perspective_scripted)
	{
		motion_sensor_player_datum *sensor_player = get_motion_sensor_data(user_index);
		long history_index;

		blip_begin(0, &corner, in_multiplayer, user_index);

		for (history_index = 0; history_index < MAX_SENSOR_HISTORY; history_index++)
		{
			long blip_index;
			long index = (motion_sensor_globals->sensor_active_index + history_index) % MAX_SENSOR_HISTORY;
			motion_sensor_datum *sensor = &sensor_player->sensor_data[index];
			real radius = ((real)(MAX_SENSOR_HISTORY - history_index)) / (real)MAX_SENSOR_HISTORY;
			real fade = radius * radius;

			radius = (real)(pow(1.0f - radius, 3.5f) * 7.0f + 1.0f);

			for (blip_index = 0; blip_index < sensor->num_blips_active; blip_index++)
			{
				motion_sensor_blip *blip = &sensor->blips[blip_index];

				if (blip->type != _blip_type_none)
				{
					real_point2d blip_position;

					tiny_point2d_get(&blip->pt, &blip_position);
					render_blip(blip->size, blip->type, &blip_position, fade, radius);
				}
			}
		}

		rasterizer_hud_motion_sensor_blip_end(&corner, sweep_theta);
	}
}

static void tiny_point2d_get(
	tiny_point2d *tiny_position,
	real_point2d *position)
{
	position->x = (real)tiny_position->x;
	position->y = (real)tiny_position->y;
}

static void blip_begin(
	short num_blips,
	real_point2d const *reference,
	bool in_multiplayer,
	long user_index)
{
	rasterizer_hud_motion_sensor_blip_begin();
}
