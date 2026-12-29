/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "cutscene/cinematics.h"
#include "effects/player_effects.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_sounds.h"
#include "interface/hud_unit.h"
#include "interface/motion_sensor.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\hud_unit.c"

#ifndef DEBUG
#define verify_tag_reference(reference) ((reference)->index)
#endif

/* ---------- constants */

enum
{
	_hud_panel_health_dont_show_bit = 0,
	_hud_panel_health_blink_bit,
	_hud_panel_shield_dont_show_bit,
	_hud_panel_shield_blink_bit,
	_hud_panel_motion_sensor_dont_show_bit,
	_hud_panel_motion_sensor_blink_bit,
	NUMBER_OF_SCRIPTED_UNIT_PANELS
};

enum
{
	_hud_draw_flashing_bit = 0,
	_hud_draw_disabled_bit,
	_hud_draw_in_multiplayer_bit
};

enum
{
	_unit_hud_shield_recharging = 0,
	_unit_hud_shield_damage,
	_unit_hud_shield_low,
	_unit_hud_shield_empty,
	_unit_hud_health_low,
	_unit_hud_health_empty,
	_unit_hud_minor_damage,
	_unit_hud_major_damage
};

enum
{
	_auxilary_meter_integrated_light = 0,
	NUMBER_OF_UNIT_AUXILARY_METERS
};

enum
{
	_auxilary_overlay_team = 0
};

enum
{
	_auxilary_overlay_use_team_color_bit = 0
};

enum
{
	_hud_bottom_left = 2,
	_hud_center = 4
};

enum
{
	MAXIMUM_UNIT_HUDS = 18,
	NUMBER_OF_UNIT_HUD_SOUNDS = 12
};

/* ---------- types */

struct unit_hud_state
{
	real last_shield_vitality;
	real last_body_vitality;
	real fade_time;
	long last_shield_hit_time;
	long last_shield_flash_time;
	long last_health_flash_time;
	long last_motion_sensor_flash_time;
	long last_unit_index;
	word auxilary_active_type_flags;
	short auxilary_flash_time[NUMBER_OF_UNIT_AUXILARY_METERS];
	word sound_flags;
	long last_sound_handles[NUMBER_OF_UNIT_HUD_SOUNDS];
};

struct unit_hud_globals_definition
{
	struct unit_hud_state hud_states[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	unsigned long script_flags;
};

/* ---------- globals */

static struct unit_hud_globals_definition *unit_hud_globals;

/* ---------- code */

static void unit_hud_outline_mapper_tick(void)
{
	return;
}

static void unit_hud_shield_meter_mapper_tick(void)
{
	return;
}

void unit_hud_shield_meter_mapper_init(void)
{
	if (0)
	{
		unit_hud_outline_mapper_tick();
		unit_hud_shield_meter_mapper_tick();
	}

	return;
}

static void initialize_hud_state(struct unit_hud_state *hud_state)
{
	csmemset(hud_state->auxilary_flash_time, NONE, sizeof(hud_state->auxilary_flash_time));
	hud_state->last_shield_vitality = hud_state->last_body_vitality = -1.0f;
	hud_state->last_health_flash_time = NONE;
	hud_state->last_motion_sensor_flash_time = NONE;
	hud_state->fade_time = -1.0f;
	hud_state->last_unit_index = NONE;

	return;
}

static struct unit_hud_state *get_hud_state(short local_player_index)
{
	match_assert(THIS_FILE, 262, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	match_assert(THIS_FILE, 263, unit_hud_globals);

	return &unit_hud_globals->hud_states[local_player_index];
}

void hud_initialize_unit_interface(void)
{
	unit_hud_globals = (struct unit_hud_globals_definition *)game_state_malloc("hud unit interface", NULL, sizeof(*unit_hud_globals));
	match_assert(THIS_FILE, 272, unit_hud_globals);

	return;
}

void hud_initialize_unit_interface_for_new_map(void)
{
	short local_player_index;

	match_assert(THIS_FILE, 283, unit_hud_globals);
	csmemset(unit_hud_globals, 0, sizeof(*unit_hud_globals));

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct unit_hud_state *hud_state = get_hud_state(local_player_index);

		initialize_hud_state(hud_state);
		hud_state->sound_flags = 0;
		csmemset(hud_state->last_sound_handles, NONE, sizeof(hud_state->last_sound_handles));
	}

	return;
}

void hud_dispose_unit_interface_from_old_map(void)
{
	return;
}

void hud_dispose_unit_interface(void)
{
	return;
}

void scripted_hud_show_health(boolean show)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_health_dont_show_bit, !show);

	return;
}

void scripted_hud_blink_health(boolean blink)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_health_blink_bit, blink);

	return;
}

void scripted_hud_show_shield(boolean show)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_dont_show_bit, !show);

	return;
}

void scripted_hud_blink_shield(boolean blink)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_blink_bit, blink);

	return;
}

void scripted_hud_show_motion_sensor(boolean show)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_motion_sensor_dont_show_bit, !show);

	return;
}

void scripted_hud_blink_motion_sensor(boolean blink)
{
	SET_FLAG(unit_hud_globals->script_flags, _hud_panel_motion_sensor_blink_bit, blink);

	return;
}

void hud_play_unit_sounds(struct player_datum *player, boolean show_hud)
{
	struct unit_hud_state *hud_state = get_hud_state(player->local_player_index);
	long unit_index = player->unit_index;

	if (unit_index == NONE)
	{
		unit_index = hud_state->last_unit_index;
	}

	{
		struct unit_datum *unit = unit_try_and_get(unit_index);

		if (unit)
		{
			struct unit_definition *definition = unit_definition_get(unit->definition_index);
			long hud_index = unit_definition_get_active_hud_index(definition, local_player_count() > 1);

			if (hud_index != NONE)
			{
				struct unit_hud_interface_definition *unit_hud = (struct unit_hud_interface_definition *)tag_get(UNIT_HUD_INTERFACE_DEFINITION_TAG, hud_index);
				long flags = 0;

				if (!TEST_FLAG(unit->object.flags, _object_on_media_bit) && unit->object.body_vitality > 0.0f)
				{
					if (show_hud && !cinematic_in_progress())
					{
						if (hud_state->last_shield_vitality != -1.0f &&
							game_engine_has_shield(local_player_get_player_index(player->local_player_index)) &&
							!TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_dont_show_bit))
						{
							SET_FLAG(flags, _unit_hud_shield_recharging, TEST_FLAG(unit->object.damage_flags, _object_shield_charging_bit));
							SET_FLAG(flags, _unit_hud_shield_damage, hud_state->last_shield_vitality > unit->object.shield_vitality);
							SET_FLAG(flags, _unit_hud_shield_low, unit->object.shield_vitality < 0.25f && unit->object.shield_vitality > 0.0f);
							SET_FLAG(flags, _unit_hud_shield_empty, unit->object.shield_vitality == 0.0f);
						}
						if (!TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_health_dont_show_bit))
						{
							SET_FLAG(flags, _unit_hud_health_low, unit->object.body_vitality < 0.25f);
							SET_FLAG(flags, _unit_hud_health_empty, TEST_FLAG(unit->object.damage_flags, _object_dead_bit));
							SET_FLAG(flags, _unit_hud_minor_damage, hud_state->last_body_vitality > unit->object.body_vitality && hud_state->last_body_vitality - unit->object.body_vitality < 0.1875f);
							SET_FLAG(flags, _unit_hud_major_damage, hud_state->last_body_vitality - unit->object.body_vitality >= 0.1875f);
						}
					}
				}
				else
				{
					hud_state->last_unit_index = NONE;
				}

				hud_play_sound(player->local_player_index, flags, &unit_hud->warning_sounds, hud_state->last_sound_handles, &hud_state->sound_flags);
			}
		}
	}

	return;
}

void hud_fix_unit_data(short old_local_player_index, short new_local_player_index)
{
	match_assert(THIS_FILE, 427, old_local_player_index!=NONE);
	match_assert(THIS_FILE, 428, new_local_player_index!=NONE);

	*get_hud_state(new_local_player_index) = *get_hud_state(old_local_player_index);

	return;
}

static void hud_update_unit_local_player(short local_player_index)
{
	long unit_index;
	STACK_CHECK_DECLARE;

	STACK_CHECK_BEGIN();

	unit_index = local_player_get_player_index(local_player_index) == NONE ?
		NONE : player_get(local_player_get_player_index(local_player_index))->unit_index;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_hud_state *hud_state = get_hud_state(local_player_index);

		if (hud_state->last_body_vitality == -1.0f)
		{
			hud_state->last_body_vitality = unit->object.body_vitality;
		}
		if (hud_state->last_shield_vitality == -1.0f)
		{
			hud_state->last_shield_vitality = unit->object.shield_vitality;
		}

		if (hud_state->last_shield_vitality > unit->object.shield_vitality)
		{
			if (hud_state->fade_time < 0.0f || hud_state->fade_time > 1.0f)
			{
				hud_state->last_shield_hit_time = game_time_get();
			}
			if (game_time_get() - hud_state->last_shield_hit_time < 15)
			{
				hud_state->fade_time = 0.0f;
			}
			else
			{
				hud_state->last_shield_vitality = unit->object.shield_vitality;
				hud_state->fade_time += (game_time_get() - hud_state->last_shield_hit_time) * SECONDS_PER_TICK;
				hud_state->last_shield_hit_time = game_time_get();
			}
		}
		else if (hud_state->last_shield_vitality < unit->object.shield_vitality)
		{
			hud_state->last_shield_vitality = unit->object.shield_vitality;
			hud_state->fade_time = -1.0f;
			hud_state->last_shield_hit_time = game_time_get();
		}
		else
		{
			hud_state->last_shield_vitality = unit->object.shield_vitality;
			if (hud_state->fade_time > 0.0f)
			{
				hud_state->fade_time += (game_time_get() - hud_state->last_shield_hit_time) * SECONDS_PER_TICK;
			}
			hud_state->last_shield_hit_time = game_time_get();
		}
	}

	if (cinematic_in_progress())
	{
		long player_index = local_player_get_player_index(local_player_index);

		if (player_index != NONE)
		{
			hud_play_unit_sounds(player_get(player_index), hud_scripted_globals->show_hud);
		}
	}

	STACK_CHECK_END(THIS_FILE, 513);

	return;
}

void hud_render_damage_indicators(short local_player_index)
{
	if (local_player_index != NONE)
	{
		long unit_index = local_player_get_player_index(local_player_index) == NONE ?
			NONE : player_get(local_player_get_player_index(local_player_index))->unit_index;
		struct unit_datum *unit = unit_try_and_get(unit_index);

		if (unit)
		{
			struct hud_damage_indicators_definition *indicator_definition = &hud_globals->damage_indicators;
			real scale = hud_globals_get_scale(local_player_count() > 1);
			byte damage_indicators[4];
			short index;

			player_effect_get_damage_indicators(local_player_index, damage_indicators);
			for (index = 0; index < NUMBEROF(damage_indicators); index++)
			{
				if (damage_indicators[index] > 0 && damage_indicators[index] < 30)
				{
					real_point2d screen_position;
					real theta;

					switch (index)
					{
					case 0:
						screen_position.y = (real)(render.camera.window_bounds.y0 + indicator_definition->top_offset);
						screen_position.x = (real)((render.camera.viewport_bounds.x0 + render.camera.viewport_bounds.x1) / 2);
						theta = _pi;
						break;
					case 1:
						screen_position.x = (real)(render.camera.window_bounds.x0 + indicator_definition->left_offset);
						screen_position.y = (real)((render.camera.viewport_bounds.y0 + render.camera.viewport_bounds.y1) / 2);
						theta = 0.5f * _pi;
						break;
					case 2:
						screen_position.y = (real)(render.camera.window_bounds.y1 - indicator_definition->bottom_offset);
						screen_position.x = (real)((render.camera.viewport_bounds.x0 + render.camera.viewport_bounds.x1) / 2);
						theta = 0.0f;
						break;
					case 3:
						screen_position.x = (real)(render.camera.window_bounds.x1 - indicator_definition->right_offset);
						screen_position.y = (real)((render.camera.viewport_bounds.y0 + render.camera.viewport_bounds.y1) / 2);
						theta = 3.0f * 0.5f * _pi;
						break;
					default:
						match_unreachable(THIS_FILE, 1024);
						break;
					}

					screen_position.x -= render.camera.viewport_bounds.x0;
					screen_position.y -= render.camera.viewport_bounds.y0;

					{
						long bitmap_index = indicator_definition->indicator_bitmap.index;
						short sequence_index = local_player_count() > 1 ? indicator_definition->multiplayer_sequence_index : indicator_definition->sequence_index;
						struct bitmap_data const *bitmap = NULL;
						real_rectangle2d const *clip = NULL;

						hud_retrieve_bitmap_and_bounding_rect(bitmap_index, sequence_index, 0, &bitmap, &clip);
						if (bitmap && _texture_cache_bitmap_get_hardware_format((struct bitmap_data *)bitmap, FALSE, TRUE))
						{
							point2d corner;

							corner.x = (short)screen_position.x;
							corner.y = (short)screen_position.y;
							hud_draw_bitmap_direct(bitmap, _hud_center, &corner, clip, scale, theta, indicator_definition->color, FALSE);
						}
					}
				}
			}
		}
		else
		{
			player_effect_clear_damage_indicators(local_player_index);
		}
	}

	return;
}

void hud_tick_shield(long player_index, real amount)
{
	short local_player_index = player_get(player_index)->local_player_index;

	if (local_player_index != NONE)
	{
		get_hud_state(local_player_index)->last_shield_vitality -= amount;
	}

	return;
}

void hud_update_unit(void)
{
	short local_player_index;

	for (local_player_index = local_player_get_next(NONE);
		local_player_index != NONE;
		local_player_index = local_player_get_next(local_player_index))
	{
		hud_update_unit_local_player(local_player_index);
	}

	return;
}

void hud_render_unit_interface(struct player_datum *player)
{
	STACK_CHECK_DECLARE;

	STACK_CHECK_BEGIN();

	match_assert(THIS_FILE, 521, player->local_player_index==render.local_player_index);

	if (player->local_player_index == render.local_player_index && player->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(player->unit_index);
		struct unit_definition *definition = unit_definition_get(unit->definition_index);
		short local_player_index = player->local_player_index;
		long player_index = local_player_get_player_index(local_player_index);
		struct unit_hud_state *local_hud_state = get_hud_state(local_player_index);
		long unit_indices[MAXIMUM_UNIT_HUDS] = { player->unit_index };
		long unit_hud_indices[MAXIMUM_UNIT_HUDS] = { unit_definition_get_active_hud_index(definition, local_player_count() > 1) };
		long unit_count = 1;
		unsigned long auxilary_flags = 0;
		unsigned long aux_activated_when_disabled_flags = 0;
		real auxilary_values[NUMBER_OF_UNIT_AUXILARY_METERS];

		if (local_hud_state->last_unit_index == NONE)
		{
			initialize_hud_state(get_hud_state(player->local_player_index));
		}

		local_hud_state->last_unit_index = player->unit_index;

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			long parent_unit_index = unit->object.parent_object_index;
			struct unit_datum *parent_unit = unit_get(parent_unit_index);
			struct unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);
			struct unit_hud_state *hud_state = get_hud_state(local_player_index);
			long parent_hud_index = unit_definition_get_active_hud_index(parent_unit_definition, local_player_count() > 1);

			if (TEST_FLAG(seat->flags, _unit_seat_is_driver_bit))
			{
				long child_index;

				if (parent_hud_index != NONE)
				{
					unit_indices[unit_count] = parent_unit_index;
					unit_hud_indices[unit_count++] = parent_hud_index;
				}
				for (child_index = parent_unit->object.first_child_object_index; child_index != NONE && unit_count < NUMBEROF(unit_indices); )
				{
					struct object_datum *child_object = object_get(child_index);
					struct unit_datum *child = unit_try_and_get(child_index);

					if (child && child->object.parent_object_index == parent_unit_index && child->unit.parent_seat_index != NONE)
					{
						unit_indices[unit_count] = child_index;
						unit_hud_indices[unit_count] = unit_definition_get_seat_active_hud_index(parent_unit_definition, child->unit.parent_seat_index, local_player_count() > 1);
						unit_count++;
					}
					child_index = child_object->object.next_object_index;
				}
			}
		}

		SET_FLAG(auxilary_flags, _auxilary_meter_integrated_light, unit->unit.integrated_light_power == 1.0f);
		SET_FLAG(aux_activated_when_disabled_flags, _auxilary_meter_integrated_light,
			!TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit) && unit->unit.integrated_light_battery < 0.2f &&
			TEST_FLAG(unit->unit.control_flags, _unit_control_integrated_light_bit));
		auxilary_values[_auxilary_meter_integrated_light] = unit->unit.integrated_light_battery;

		while (unit_count--)
		{
			struct unit_datum *hud_unit = unit_try_and_get(unit_indices[unit_count]);

			if (hud_unit && unit_hud_indices[unit_count] != NONE)
			{
				struct unit_hud_interface_definition *unit_hud = (struct unit_hud_interface_definition *)tag_get(UNIT_HUD_INTERFACE_DEFINITION_TAG, unit_hud_indices[unit_count]);

				if (unit_hud->background.interface_bitmap.index != NONE)
				{
					short flags = 0;

					SET_FLAG(flags, _hud_draw_disabled_bit, TEST_FLAG(hud_unit->object.damage_flags, _object_dead_bit));
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, local_player_count() > 1);
					hud_draw_static_element(local_player_index, &unit_hud->absolute_placement, &unit_hud->background, flags, NONE);
				}

				if (game_engine_has_shield(player_index) && !TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_dont_show_bit))
				{
					short flags = 0;

					SET_FLAG(flags, _hud_draw_flashing_bit, hud_unit->object.shield_vitality < 0.25f || TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_shield_blink_bit));
					SET_FLAG(flags, _hud_draw_disabled_bit, TEST_FLAG(hud_unit->object.damage_flags, _object_dead_bit));
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, local_player_count() > 1);
					if (unit_count == 0)
					{
						if (TEST_FLAG(flags, _hud_draw_flashing_bit))
						{
							if (local_hud_state->last_shield_flash_time == NONE)
							{
								local_hud_state->last_shield_flash_time = game_time_get();
							}
						}
						else
						{
							local_hud_state->last_shield_flash_time = NONE;
						}
					}

					if (unit_hud->shield_meter.meter.meter_bitmap.index != NONE)
					{
						static long overcharge = 4;
						boolean multiplayer = game_engine_running();
						real last_shield_vitality = unit_count == 0 ? local_hud_state->last_shield_vitality : hud_unit->object.shield_vitality;
						short value_scale = unit_hud->shield_meter.meter.value_scale ? unit_hud->shield_meter.meter.value_scale : 255;
						struct meter_hud_element_definition overcharge_meter = unit_hud->shield_meter.meter;
						unsigned long color[5] = { 0, 0xFF0000, 0x00FF00, 0xFFFF00, 0x7F00FF };
						unsigned long *current_color = color;
						long overcharge_index;

						for (overcharge_index = 0; overcharge_index <= overcharge; overcharge_index++)
						{
							boolean is_base = overcharge_index == 0;
							real overcharge_base = (real)overcharge_index;
							real vitality = PIN(hud_unit->object.shield_vitality - overcharge_base, 0.0f, 1.0f);
							real last_vitality = PIN(last_shield_vitality - overcharge_base, 0.0f, 1.0f);
							boolean fading = last_vitality > vitality;

							if (!fading)
							{
								last_vitality = vitality;
							}

							if (vitality <= 0.0f && last_vitality <= 0.0f)
							{
								break;
							}

							overcharge_meter.min_color = *current_color;
							overcharge_meter.max_color = *current_color;
							hud_draw_meter(
								local_player_index,
								&unit_hud->absolute_placement,
								is_base ? &unit_hud->shield_meter.meter : &overcharge_meter,
								(byte)PIN(fast_ftol(value_scale * vitality), 0, 255),
								(byte)PIN(fast_ftol(value_scale * last_vitality), 0, 255),
								flags,
								fading ? local_hud_state->fade_time : -1.0f,
								vitality);
							current_color++;
						}
					}

					if (unit_hud->shield_meter.background.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(local_player_index, &unit_hud->absolute_placement, &unit_hud->shield_meter.background, flags, local_hud_state->last_shield_flash_time);
					}
				}

				if (!TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_health_dont_show_bit))
				{
					short flags = 0;

					SET_FLAG(flags, _hud_draw_flashing_bit, TEST_FLAG(hud_unit->object.damage_flags, _object_shield_depleted_bit) || TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_health_blink_bit));
					SET_FLAG(flags, _hud_draw_disabled_bit, TEST_FLAG(hud_unit->object.damage_flags, _object_dead_bit));
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, local_player_count() > 1);
					if (unit_count == 0)
					{
						if (TEST_FLAG(flags, _hud_draw_flashing_bit))
						{
							if (local_hud_state->last_health_flash_time == NONE)
							{
								local_hud_state->last_health_flash_time = game_time_get();
							}
						}
						else
						{
							local_hud_state->last_health_flash_time = NONE;
						}
					}

					if (unit_hud->health_meter.meter.meter_bitmap.index != NONE)
					{
						short value_scale = unit_hud->health_meter.meter.value_scale ? unit_hud->health_meter.meter.value_scale : 8;
						struct meter_hud_element_definition health_meter = unit_hud->health_meter.meter;

						if (hud_unit->object.body_vitality >= unit_hud->health_meter.health_extras.high_cutoff)
						{
							health_meter.min_color = health_meter.max_color;
						}
						else if (hud_unit->object.body_vitality <= unit_hud->health_meter.health_extras.low_cutoff)
						{
							health_meter.max_color = health_meter.min_color;
						}
						else
						{
							health_meter.min_color = health_meter.max_color = unit_hud->health_meter.health_extras.color;
						}

						hud_draw_meter(
							local_player_index,
							&unit_hud->absolute_placement,
							&health_meter,
							(byte)PIN(fast_ftol_C(value_scale * hud_unit->object.body_vitality), 0, 255),
							(byte)PIN(fast_ftol_C(value_scale * hud_unit->object.body_vitality), 0, 255),
							flags,
							-1.0f,
							hud_unit->object.body_vitality);
					}
					if (unit_hud->health_meter.background.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(local_player_index, &unit_hud->absolute_placement, &unit_hud->health_meter.background, flags, local_hud_state->last_health_flash_time);
					}
					local_hud_state->last_body_vitality = hud_unit->object.body_vitality;
				}

				if (unit_count == 0 && !TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_motion_sensor_dont_show_bit) && game_engine_hud_draw_motion_sensor(player_index))
				{
					struct hud_absolute_placement_definition absolute_placement;
					short flags = 0;

					absolute_placement.corner = _hud_bottom_left;
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, local_player_count() > 1);
					SET_FLAG(flags, _hud_draw_flashing_bit, TEST_FLAG(unit_hud_globals->script_flags, _hud_panel_motion_sensor_blink_bit));
					if (TEST_FLAG(flags, _hud_draw_flashing_bit))
					{
						if (local_hud_state->last_motion_sensor_flash_time == NONE)
						{
							local_hud_state->last_motion_sensor_flash_time = game_time_get();
						}
					}
					else
					{
						local_hud_state->last_motion_sensor_flash_time = NONE;
					}
					if (unit_hud->motion_sensor.background.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(local_player_index, &absolute_placement, &unit_hud->motion_sensor.background, flags, NONE);
					}
					if (unit_hud->motion_sensor.foreground.interface_bitmap.index != NONE)
					{
						hud_draw_static_element(local_player_index, &absolute_placement, &unit_hud->motion_sensor.foreground, flags, NONE);
					}
					{
						point2d corner;

						hud_calculate_point(local_player_index, &absolute_placement, &unit_hud->blip_placement, NULL, local_player_count() > 1, 0.0f, &corner);
						motion_sensor_draw_screen(local_player_index, local_player_count() > 1, &corner);
					}
				}

				{
					struct auxilary_panel_definition *panel = &unit_hud->auxilary_panel;
					word auxilary_overlay_flags = 0;
					short flags = 0;
					short index;

					SET_FLAG(auxilary_overlay_flags, _auxilary_overlay_team, game_engine_has_teams());
					SET_FLAG(flags, _hud_draw_in_multiplayer_bit, local_player_count() > 1);
					for (index = 0; index < panel->auxilary_overlays.count; index++)
					{
						struct auxilary_overlay_definition *overlay = TAG_BLOCK_GET_ELEMENT(&panel->auxilary_overlays, index, struct auxilary_overlay_definition);

						if (TEST_FLAG(auxilary_overlay_flags, overlay->type))
						{
							if (TEST_FLAG(overlay->flags, _auxilary_overlay_use_team_color_bit))
							{
								overlay->static_element.colors.color = real_rgb_color_to_pixel32(&hud_unit->object.base_change_colors[0]) | 0xFF000000;
							}
							hud_draw_static_element(local_player_index, &panel->absolute_placement, &overlay->static_element, flags, NONE);
						}
					}
				}

				{
					short index;

					for (index = 0; index < unit_hud->auxilary_meters.count; index++)
					{
						struct auxilary_meter_definition *meter = TAG_BLOCK_GET_ELEMENT(&unit_hud->auxilary_meters, index, struct auxilary_meter_definition);

						if (TEST_FLAG(local_hud_state->auxilary_active_type_flags, meter->type) && !TEST_FLAG(auxilary_flags, meter->type))
						{
							local_hud_state->auxilary_flash_time[meter->type] = NONE;
						}
						if (TEST_FLAG(auxilary_flags, meter->type))
						{
							long background_index = verify_tag_reference(&meter->panel.background.interface_bitmap);
							long meter_index = verify_tag_reference(&meter->panel.meter.meter_bitmap);
							short flags = 0;

							SET_FLAG(flags, _hud_draw_in_multiplayer_bit, local_player_count() > 1);
							SET_FLAG(flags, _hud_draw_flashing_bit, auxilary_values[meter->type] <= meter->panel.aux_extras.min_cutoff);
							local_hud_state->auxilary_flash_time[meter->type] += game_time_get_elapsed();
							local_hud_state->auxilary_flash_time[meter->type] %= 2 * get_flash_duration(&meter->panel.background.colors);
							if (background_index != NONE)
							{
								hud_draw_static_element(local_player_index, &unit_hud->absolute_placement, &meter->panel.background, flags, game_time_get() - local_hud_state->auxilary_flash_time[meter->type]);
							}
							if (meter_index != NONE)
							{
								real value_scale = meter->panel.meter.value_scale;

								hud_draw_meter(
									local_player_index,
									&unit_hud->absolute_placement,
									&meter->panel.meter,
									(byte)PIN(fast_ftol(value_scale * auxilary_values[meter->type]), 0, 255),
									(byte)PIN(fast_ftol(value_scale * auxilary_values[meter->type]), 0, 255),
									flags,
									-1.0f,
									auxilary_values[meter->type]);
							}
						}
						else if (TEST_FLAG(aux_activated_when_disabled_flags, meter->type) ||
							(local_hud_state->auxilary_flash_time[meter->type] != NONE && local_hud_state->auxilary_flash_time[meter->type] < get_flash_duration(&meter->panel.background.colors)))
						{
							long background_index = verify_tag_reference(&meter->panel.background.interface_bitmap);
							short flags = 0;

							SET_FLAG(flags, _hud_draw_in_multiplayer_bit, local_player_count() > 1);
							local_hud_state->auxilary_flash_time[meter->type] += game_time_get_elapsed();
							if (background_index != NONE)
							{
								SET_FLAG(flags, _hud_draw_flashing_bit, TRUE);
								hud_draw_static_element(local_player_index, &unit_hud->absolute_placement, &meter->panel.background, flags, game_time_get() - local_hud_state->auxilary_flash_time[meter->type]);
							}
						}
						else
						{
							local_hud_state->auxilary_flash_time[meter->type] = NONE;
						}
					}
				}

				local_hud_state->auxilary_active_type_flags = (word)auxilary_flags;
			}
		}
	}

	STACK_CHECK_END(THIS_FILE, 969);

	return;
}
