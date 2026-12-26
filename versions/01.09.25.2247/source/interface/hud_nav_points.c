/*
HUD_NAV_POINTS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "cseries/errors.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_nav_points.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#include <math.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\hud_nav_points.c"

enum
{
	MAXIMUM_ACTIVE_NAV_POINTS = 4
};

enum
{
	_nav_point_flag = 0,
	_nav_point_object,
	_nav_point_game_engine_flag
};

enum
{
	_waypoint_on_screen = 0,
	_waypoint_off_screen,
	_waypoint_occluded
};

/* ---------- types */

struct hud_nav_point_datum
{
	short nav_index;
	short type : 4;
	short screen_type : 4;
	real vertical_offset;
	long reference_index;
};

struct hud_nav_point_player_datum
{
	struct hud_nav_point_datum nav_points[MAXIMUM_ACTIVE_NAV_POINTS];
};

/* ---------- macros */

#define USER_GET_UNIT_INDEX(local_player_index) \
	(local_player_get_player_index(local_player_index) == NONE ? NONE : player_get(local_player_get_player_index(local_player_index))->unit_index)

/* ---------- prototypes */

struct hud_nav_point_player_datum *get_nav_point_datum(short local_player_index);
static void hud_activate_nav_point(short nav_index, long player_index, short type, long reference_index, real vertical_offset);
static void hud_activate_team_nav_point(short nav_index, short team_index, short type, long reference_index, real vertical_offset);
static void hud_activate_global_nav_point(short nav_index, short type, short reference_index, real vertical_offset);
static void hud_deactivate_nav_point(long player_index, short type, long reference_index);
static void hud_deactivate_team_nav_point(short team_index, short type, long reference_index);
short hud_get_nav_point_render_type(short local_player_index, real_point3d const *head, real_point3d const *position, long reference_object_index);
void custom_render_nav_point(short local_player_index, real_point3d const *position_pointer, short nav_index, short waypoint_type);
static void hud_update_nav_point_local_player(short local_player_index);

/* ---------- globals */

static struct hud_nav_point_player_datum *nav_point_data;

/* ---------- code */

short find_nav_point(char const *name)
{
	short nav_index = NONE;

	if (hud_globals)
	{
		short index;

		for (index = 0; index < hud_globals->waypoint.arrows.count; index++)
		{
			struct hud_waypoint_arrow *arrow = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoint.arrows, index, struct hud_waypoint_arrow);

			if (!_stricmp(name, arrow->name))
			{
				nav_index = index;
				break;
			}
		}
	}

	if (nav_index == NONE)
	{
		error(_error_silent, "could not find nav point");
	}

	return nav_index;
}

struct hud_nav_point_player_datum *get_nav_point_datum(short local_player_index)
{
	match_assert(THIS_FILE, 95, local_player_index>=0&&local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	match_assert(THIS_FILE, 96, nav_point_data);

	return &nav_point_data[local_player_index];
}

void hud_initialize_nav_points(void)
{
	nav_point_data = game_state_malloc("hud nav points", NULL, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS * sizeof(struct hud_nav_point_player_datum));
	match_assert(THIS_FILE, 106, nav_point_data);

	return;
}

void hud_initialize_nav_points_for_new_map(void)
{
	csmemset(nav_point_data, NONE, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS * sizeof(struct hud_nav_point_player_datum));

	return;
}

void hud_dispose_nav_points_from_old_map(void)
{
	return;
}

void hud_dispose_nav_points(void)
{
	return;
}

static void hud_activate_nav_point(short nav_index, long player_index, short type, long reference_index, real vertical_offset)
{
	if (player_index != NONE)
	{
		short local_player_index = player_get(player_index)->local_player_index;

		if (local_player_index >= 0 && local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS && reference_index != NONE && nav_index != NONE)
		{
			struct hud_nav_point_player_datum *nav_data = get_nav_point_datum(local_player_index);
			short free_index = NONE;
			short index;

			for (index = 0; index < MAXIMUM_ACTIVE_NAV_POINTS; index++)
			{
				struct hud_nav_point_datum *nav_point = &nav_data->nav_points[index];

				if (nav_point->type == type && nav_point->reference_index == reference_index)
				{
					nav_point->nav_index = nav_index;
					nav_point->vertical_offset = vertical_offset;
					return;
				}

				if (nav_point->type == NONE)
				{
					free_index = index;
				}
			}

			if (free_index != NONE)
			{
				struct hud_nav_point_datum *nav_point = &nav_data->nav_points[free_index];

				nav_point->type = type;
				nav_point->reference_index = reference_index;
				nav_point->nav_index = nav_index;
				nav_point->vertical_offset = vertical_offset;
			}
			else
			{
				error(_error_silent, "Could not add another nav point");
			}
		}
	}

	return;
}

void hud_activate_nav_point_with_game_engine_flag(short nav_index, long player_index, short flag_index, real vertical_offset)
{
	hud_activate_nav_point(nav_index, player_index, _nav_point_game_engine_flag, flag_index, vertical_offset);

	return;
}

void hud_activate_nav_point_with_flag(short nav_index, long player_index, short flag_index, real vertical_offset)
{
	hud_activate_nav_point(nav_index, player_index, _nav_point_flag, flag_index, vertical_offset);

	return;
}

void hud_activate_nav_point_with_object(short nav_index, long player_index, long object_index, real vertical_offset)
{
	hud_activate_nav_point(nav_index, player_index, _nav_point_object, object_index, vertical_offset);

	return;
}

static void hud_activate_team_nav_point(short nav_index, short team_index, short type, long reference_index, real vertical_offset)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->local_player_index != NONE && team_index == player->team_index)
		{
			hud_activate_nav_point(nav_index, iterator.index, type, reference_index, vertical_offset);
		}
	}

	return;
}

void hud_activate_team_nav_point_with_game_engine_flag(short nav_index, short team_index, short flag_index, real vertical_offset)
{
	hud_activate_team_nav_point(nav_index, team_index, _nav_point_game_engine_flag, flag_index, vertical_offset);

	return;
}

void hud_activate_team_nav_point_with_flag(short nav_index, short team_index, short flag_index, real vertical_offset)
{
	hud_activate_team_nav_point(nav_index, team_index, _nav_point_flag, flag_index, vertical_offset);

	return;
}

void hud_activate_team_nav_point_with_object(short nav_index, short team_index, long object_index, real vertical_offset)
{
	hud_activate_team_nav_point(nav_index, team_index, _nav_point_object, object_index, vertical_offset);

	return;
}

static void hud_activate_global_nav_point(short nav_index, short type, short reference_index, real vertical_offset)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->local_player_index != NONE)
		{
			hud_activate_nav_point(nav_index, iterator.index, type, reference_index, vertical_offset);
		}
	}

	return;
}

void hud_activate_global_nav_point_with_game_engine_flag(short nav_index, short flag_index, real vertical_offset)
{
	hud_activate_global_nav_point(nav_index, _nav_point_game_engine_flag, flag_index, vertical_offset);

	return;
}

static void hud_deactivate_nav_point(long player_index, short type, long reference_index)
{
	if (player_index != NONE)
	{
		short local_player_index = player_get(player_index)->local_player_index;

		if (local_player_index >= 0 && local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS && reference_index != NONE)
		{
			struct hud_nav_point_player_datum *nav_data = get_nav_point_datum(local_player_index);
			short index;

			for (index = 0; index < MAXIMUM_ACTIVE_NAV_POINTS; index++)
			{
				struct hud_nav_point_datum *nav_point = &nav_data->nav_points[index];

				if (nav_point->type == type && nav_point->reference_index == reference_index)
				{
					nav_point->type = NONE;
					nav_point->reference_index = NONE;
					nav_point->nav_index = NONE;
					break;
				}
			}
		}
	}

	return;
}

void hud_deactivate_nav_point_with_game_engine_flag(long player_index, short flag_index)
{
	hud_deactivate_nav_point(player_index, _nav_point_game_engine_flag, flag_index);

	return;
}

void hud_deactivate_nav_point_with_flag(long player_index, short flag_index)
{
	hud_deactivate_nav_point(player_index, _nav_point_flag, flag_index);

	return;
}

void hud_deactivate_nav_point_with_object(long player_index, long object_index)
{
	hud_deactivate_nav_point(player_index, _nav_point_object, object_index);

	return;
}

static void hud_deactivate_team_nav_point(short team_index, short type, long reference_index)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->local_player_index != NONE && team_index == player->team_index)
		{
			hud_deactivate_nav_point(iterator.index, type, reference_index);
		}
	}

	return;
}

void hud_deactivate_team_nav_point_with_flag(short team_index, short flag_index)
{
	hud_deactivate_team_nav_point(team_index, _nav_point_flag, flag_index);

	return;
}

void hud_deactivate_team_nav_point_with_object(short team_index, long object_index)
{
	hud_deactivate_team_nav_point(team_index, _nav_point_object, object_index);

	return;
}

void hud_unit_activate_nav_point_with_flag(short nav_index, long unit_index, short flag_index, real vertical_offset)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_activate_nav_point_with_flag(nav_index, player_index, flag_index, vertical_offset);
	}

	return;
}

void hud_unit_activate_nav_point_with_object(short nav_index, long unit_index, long object_index, real vertical_offset)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_activate_nav_point_with_object(nav_index, player_index, object_index, vertical_offset);
	}

	return;
}

void hud_unit_deactivate_nav_point_with_flag(long unit_index, short flag_index)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_deactivate_nav_point_with_flag(player_index, flag_index);
	}

	return;
}

void hud_unit_deactivate_nav_point_with_object(long unit_index, long object_index)
{
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE)
	{
		hud_deactivate_nav_point_with_object(player_index, object_index);
	}

	return;
}

short hud_get_nav_point_render_type(short local_player_index, real_point3d const *head, real_point3d const *position, long reference_object_index)
{
	short type;
	long unit_index;
	real_vector3d vector;
	struct collision_result collision;

	collision_log_begin_user(THIS_FILE, 510, _collision_user_ui);

	unit_index = USER_GET_UNIT_INDEX(local_player_index);
	vector_from_points3d(head, position, &vector);

	if (collision_test_vector(0xC2AD, head, &vector, unit_index, &collision) &&
		(collision.type != _collision_result_object || collision.object_index != reference_object_index))
	{
		type = _waypoint_occluded;
	}
	else
	{
		type = _waypoint_on_screen;
	}

	collision_log_end_user(THIS_FILE, 528);

	return type;
}

void custom_render_nav_point(short local_player_index, real_point3d const *position_pointer, short nav_index, short waypoint_type)
{
	STACK_CHECK_DECLARE;

	STACK_CHECK_BEGIN();

	{
		struct hud_waypoint_arrow *arrow = TAG_BLOCK_GET_ELEMENT(&hud_globals->waypoint.arrows, nav_index, struct hud_waypoint_arrow);
		real_point3d position = *position_pointer;
		real_point2d screen_position;
		real distance;
		real scale;

		{
			real_point3d camera_position;

			unit_get_camera_position(USER_GET_UNIT_INDEX(local_player_index), &camera_position);
			distance = distance3d(&camera_position, position_pointer);
		}

		if (distance > 15.0f)
		{
			scale = 0.5f;
		}
		else
		{
			scale = (real)pow(1.0f - distance * (1.0f / 15.0f), 0.7) + 0.5f;
		}

		matrix4x3_transform_point(&render.frustum.world_to_view, &position, &position);

		if (waypoint_type != _waypoint_off_screen && render_camera_view_to_screen(&render.camera, &render.frustum, &position, &screen_position))
		{
			screen_position.x -= (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 2 + render.camera.viewport_bounds.x0;
			screen_position.y -= (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / 2 + render.camera.viewport_bounds.y0;
		}
		else
		{
			screen_position.x = position.x;
			screen_position.y = -position.y;
			waypoint_type = _waypoint_off_screen;
		}

		{
			real w = ((render.camera.window_bounds.x1 - render.camera.window_bounds.x0) - (hud_globals->waypoint.right_offset + hud_globals->waypoint.left_offset)) * 0.5f;
			real h = ((render.camera.window_bounds.y1 - render.camera.window_bounds.y0) - (hud_globals->waypoint.bottom_offset + hud_globals->waypoint.top_offset)) * 0.5f;
			real hw = h * w;
			real xh = screen_position.x * h;
			real yw = screen_position.y * w;
			real theta = 0.0f;

			if (waypoint_type == _waypoint_off_screen || hw * hw <= xh * xh + yw * yw)
			{
				real factor = (real)sqrt(hw * hw / (xh * xh + yw * yw));

				waypoint_type = _waypoint_off_screen;
				screen_position.x *= factor;
				screen_position.y *= factor;

				if (!TEST_FLAG(arrow->flags, 0))
				{
					theta = (real)-atan2(screen_position.x, screen_position.y);
				}
			}

			screen_position.x += (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) / 2;
			screen_position.y += (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) / 2;

			match_assert(THIS_FILE, 615, waypoint_type!=NONE);

			{
				long tag_index = hud_globals->waypoint.arrow_bitmap.index;
				struct bitmap_data const *bitmap = NULL;
				real_rectangle2d const *clip = NULL;

				hud_retrieve_bitmap_and_bounding_rect(tag_index, arrow->sequence_indices[waypoint_type], 0, &bitmap, &clip);

				if (bitmap && _texture_cache_bitmap_get_hardware_format((struct bitmap_data *)bitmap, FALSE, TRUE))
				{
					point2d corner;
					byte alpha;
					real_rgb_color color;

					corner.x = (short)screen_position.x;
					corner.y = (short)screen_position.y;
					alpha = (byte)PIN(fast_ftol_C(arrow->opacity) * 255, 0, 255);
					pixel32_to_real_rgb_color(arrow->color, &color);
					color.red *= PIN(1.0f - arrow->fade, 0.0f, 1.0f);
					color.green *= PIN(1.0f - arrow->fade, 0.0f, 1.0f);
					color.blue *= PIN(1.0f - arrow->fade, 0.0f, 1.0f);
					hud_draw_bitmap_direct(bitmap, 4, &corner, clip, scale, theta, real_rgb_color_to_pixel32(&color) | (alpha << 24), FALSE);

					if (waypoint_type != _waypoint_off_screen)
					{
						struct hud_absolute_placement_definition placement;
						struct number_hud_element_definition numbers;
						real mod_value;

						distance *= 3.048f;
						csmemset(&placement, 0, sizeof(placement));
						csmemset(&numbers, 0, sizeof(numbers));
						placement.corner = 0;
						numbers.colors.color = real_rgb_color_to_pixel32(&color) | (alpha << 24);
						numbers.colors.flash_color = real_rgb_color_to_pixel32(&color) | (alpha << 24);
						numbers.digits = 3;
						numbers.fractional_digits = 1;
						numbers.number_flags = 5;
						numbers.placement.offset.x = (short)(corner.x + 0.33f * scale * (bitmap->width * (clip->x1 - clip->x0) * 0.5f));
						numbers.placement.offset.y = (short)(corner.y + 0.66f * scale * (bitmap->height * (clip->y1 - clip->y0) * 0.5f));
						numbers.placement.offset.x += render.camera.viewport_bounds.x0 - render.camera.window_bounds.x0;
						numbers.placement.offset.y += render.camera.viewport_bounds.y0 - render.camera.window_bounds.y0;

						mod_value = (real)pow(10.0, 4.0);

						hud_draw_numbers(local_player_index, &placement, &numbers, (short)fast_ftol_C(distance),
							(short)fast_ftol((real)fmod(fabs(mod_value * distance), mod_value)), 0, 0, 0.0f);
					}
				}
			}
		}
	}

	STACK_CHECK_END(THIS_FILE, 675);

	return;
}

void hud_render_nav_points(short local_player_index)
{
	if (local_player_index != NONE &&
		USER_GET_UNIT_INDEX(local_player_index) != NONE &&
		hud_globals->waypoint.arrow_bitmap.index != NONE)
	{
		struct hud_nav_point_player_datum *nav_data = get_nav_point_datum(local_player_index);
		short index;

		for (index = 0; index < MAXIMUM_ACTIVE_NAV_POINTS; index++)
		{
			struct hud_nav_point_datum *nav_point = &nav_data->nav_points[index];

			if (nav_point->nav_index != NONE && nav_point->reference_index != NONE && nav_point->type != NONE)
			{
				real_point3d position;
				real radius;

				switch (nav_point->type)
				{
				case _nav_point_flag:
					position = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, nav_point->reference_index, struct scenario_cutscene_flag)->position;
					break;
				case _nav_point_object:
					if (!object_try_and_get_and_verify_type(nav_point->reference_index, NONE))
					{
						continue;
					}

					object_get_bounding_sphere(nav_point->reference_index, &position, &radius);
					break;
				case _nav_point_game_engine_flag:
					position = game_engine_get_goal_position((short)nav_point->reference_index);
					break;
				default:
					match_unreachable(THIS_FILE, 725);
					break;
				}

				position.z += nav_point->vertical_offset;
				custom_render_nav_point(local_player_index, &position, nav_point->nav_index, nav_point->screen_type);
			}
			else
			{
				nav_point->type = NONE;
			}
		}
	}

	game_engine_render_nav_points(local_player_index);

	return;
}

static void hud_update_nav_point_local_player(short local_player_index)
{
	STACK_CHECK_DECLARE;

	STACK_CHECK_BEGIN();

	{
		struct hud_nav_point_player_datum *nav_data = get_nav_point_datum(local_player_index);
		long unit_index = USER_GET_UNIT_INDEX(local_player_index);
		short index;

		for (index = 0; index < MAXIMUM_ACTIVE_NAV_POINTS; index++)
		{
			struct hud_nav_point_datum *nav_point = &nav_data->nav_points[index];

			if (nav_point->nav_index != NONE && nav_point->reference_index != NONE && nav_point->type != NONE)
			{
				if (unit_index != NONE)
				{
					real_point3d head_position;
					real_point3d position;
					real radius;
					long reference_object_index = NONE;

					unit_get_head_position(unit_index, &head_position);

					switch (nav_point->type)
					{
					case _nav_point_flag:
						position = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, nav_point->reference_index, struct scenario_cutscene_flag)->position;
						break;
					case _nav_point_object:
						{
							struct object_datum *object = object_try_and_get(nav_point->reference_index);

							reference_object_index = nav_point->reference_index;

							if (!object || TEST_FLAG(object->object.damage_flags, 2))
							{
								nav_point->type = NONE;
								nav_point->reference_index = NONE;
								nav_point->nav_index = NONE;
								continue;
							}

							object_get_bounding_sphere(nav_point->reference_index, &position, &radius);
						}
						break;
					case _nav_point_game_engine_flag:
						position = game_engine_get_goal_position((short)nav_point->reference_index);
						break;
					}

					position.z += nav_point->vertical_offset;
					nav_point->screen_type = hud_get_nav_point_render_type(local_player_index, &head_position, &position, reference_object_index);
				}
			}
			else
			{
				nav_point->type = NONE;
			}
		}
	}

	STACK_CHECK_END(THIS_FILE, 496);

	return;
}

void hud_update_nav_points(void)
{
	short local_player_index;

	for (local_player_index = local_player_get_next(NONE); local_player_index != NONE; local_player_index = local_player_get_next(local_player_index))
	{
		hud_update_nav_point_local_player(local_player_index);
	}

	return;
}
