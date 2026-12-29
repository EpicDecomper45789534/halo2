/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/xbox_texture_cache.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_draw.h"
#include "interface/hud_weapon.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <math.h>
#include <string.h>

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\hud_weapon.c"

#ifndef DEBUG
#define verify_tag_reference(reference) ((reference)->index)
#endif

/* ---------- constants */

enum
{
	_hud_show_crosshair_bit = 0
};

enum
{
	_hud_draw_flashing_bit = 0,
	_hud_draw_disabled_bit,
	_hud_draw_in_multiplayer_bit
};

enum
{
	_weapon_overlay_on_flashing_bit = 0,
	_weapon_overlay_on_empty_bit,
	_weapon_overlay_on_reload_bit,
	_weapon_overlay_on_default_bit,
	_weapon_overlay_on_always_bit
};

enum
{
	_grenade_overlay_on_flashing_bit = 0,
	_grenade_overlay_on_empty_bit,
	_grenade_overlay_on_default_bit,
	_grenade_overlay_on_always_bit
};

enum
{
	_weapon_state_total_ammo = 0,
	_weapon_state_loaded_ammo,
	_weapon_state_heat,
	_weapon_state_age,
	_weapon_state_secondary_total_ammo,
	_weapon_state_secondary_loaded_ammo,
	_weapon_state_distance_to_target,
	_weapon_state_elevation_to_target,
	NUMBER_OF_WEAPON_HUD_STATES
};

enum
{
	_crosshair_state_aim = 0,
	_crosshair_state_zoom,
	_crosshair_state_charge,
	_crosshair_state_flash_ammo,
	_crosshair_state_flash_heat,
	_crosshair_state_flash_total_ammo,
	_crosshair_state_flash_total_battery,
	_crosshair_state_reload,
	_crosshair_state_fired_with_no_ammo,
	_crosshair_state_threw_with_no_grenade,
	_crosshair_state_flash_ammo_none_for_reload,
	_crosshair_state_flash_secondary_ammo,
	_crosshair_state_flash_secondary_total_ammo,
	_crosshair_state_secondary_reload,
	_crosshair_state_fired_secondary_with_no_ammo,
	_crosshair_state_flash_secondary_ammo_none_for_reload,
	_crosshair_state_primary_trigger_ready,
	_crosshair_state_secondary_trigger_ready,
	_crosshair_state_flash_fired_battery_depleted,
	NUMBER_OF_CROSSHAIR_STATES
};

enum
{
	_hud_use_on_any_map_type = 0,
	_hud_use_on_solo_map,
	_hud_use_on_multiplayer_map
};

enum
{
	_hud_crosshair_flashes_bit = 0,
	_hud_crosshair_not_a_sprite_bit,
	_hud_crosshair_not_on_default_zoom_bit,
	_hud_crosshair_hide_outside_area_bit = 4,
	_hud_crosshair_one_zoom_level_bit,
	_hud_crosshair_only_on_default_zoom_bit,
	_hud_crosshair_runtime_invalid_bit
};

enum
{
	_hud_use_parent_flash_parameters_bit = 0,
	_hud_element_runtime_invalid_bit = 0,
	_hud_dont_scale_size_bit = 1,
	_weapon_number_divide_by_clip_size_bit = 0
};

enum
{
	_hud_center = 4,
	MAXIMUM_WEAPON_HUD_DEPTH = 16,
	NO_TARGET_NUMBER_BITS = 0xFFC00000
};

/* ---------- types */

union weapon_hud_number
{
	real value;
	unsigned long bits;
};

struct weapon_hud_state
{
	long last_weapon_flash_time[NUMBER_OF_WEAPON_HUD_STATES];
	long last_weapon_index;
	long last_grenade_flash_time;
};

struct crosshair_hud_state
{
	long states[NUMBER_OF_CROSSHAIR_STATES];
	unsigned long render_flags;
};

struct weapon_hud_globals_definition
{
	struct weapon_hud_state hud_states[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	struct crosshair_hud_state crosshair_states[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	unsigned long script_flags;
};

/* ---------- prototypes */

__inline char const *strip_path_name(char const *name);
static void render_weapon_hud(long hud_index, short local_player_index, struct weapon_definition const *weapon_definition,
	struct weapon_interface_state const *weapon_state, short const *new_state_flags, short const *new_overlay_flags, short const *new_numbers);

/* ---------- globals */

static struct weapon_hud_globals_definition *weapon_hud_globals;

/* ---------- code */

static struct weapon_hud_state *get_hud_state(short local_player_index)
{
	match_assert(THIS_FILE, 417, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	match_assert(THIS_FILE, 418, weapon_hud_globals);

	return &weapon_hud_globals->hud_states[local_player_index];
}

static struct crosshair_hud_state *get_crosshair_state(short local_player_index)
{
	match_assert(THIS_FILE, 426, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	match_assert(THIS_FILE, 427, weapon_hud_globals);

	return &weapon_hud_globals->crosshair_states[local_player_index];
}

void hud_initialize_weapon_interface(void)
{
	weapon_hud_globals = (struct weapon_hud_globals_definition *)game_state_malloc("hud weapon interface", NULL, sizeof(*weapon_hud_globals));
	match_assert(THIS_FILE, 107, weapon_hud_globals);

	return;
}

void hud_initialize_weapon_interface_for_new_map(void)
{
	match_assert(THIS_FILE, 115, weapon_hud_globals);
	csmemset(weapon_hud_globals, NONE, sizeof(*weapon_hud_globals));

	return;
}

void hud_dispose_weapon_interface_from_old_map(void)
{
	return;
}

void hud_dispose_weapon_interface(void)
{
	return;
}

void scripted_hud_show_crosshair(boolean show)
{
	SET_FLAG(weapon_hud_globals->script_flags, _hud_show_crosshair_bit, show);

	return;
}

static void play_weapon_hud_sounds(long hud_index, short local_player_index, struct weapon_interface_state const *weapon_state)
{
	if (hud_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(local_player_get_player_index(local_player_index) == NONE ?
			NONE : player_get(local_player_get_player_index(local_player_index))->unit_index);
	}

	return;
}

static void render_grenade_hud(short local_player_index, long unit_index)
{
	STACK_CHECK_DECLARE;
	STACK_CHECK_BEGIN();

	{
		long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
		struct unit_datum *unit = unit_get(unit_index);
		struct unit_definition *definition = unit_definition_get(unit->definition_index);

		if (!weapon_prevents_grenade_throwing(weapon_index) && unit->unit.current_grenade_index != NONE)
		{
			long parent_index = unit->object.parent_object_index;
			struct unit_datum *parent = unit_try_and_get(parent_index);

			if (!parent || (parent->unit.driver_object_index != unit_index && parent->unit.gunner_object_index != unit_index))
			{
				short grenade_type = unit_get_current_grenade_type(unit_index);

				if (grenade_type != NONE)
				{
					long hud_index = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, grenade_type, struct game_globals_grenade)->hud_interface.index;
					struct weapon_hud_state *hud_state = get_hud_state(local_player_index);

					if (hud_index != NONE)
					{
						struct grenade_hud_interface_definition *grenade_hud = (struct grenade_hud_interface_definition *)tag_get(GRENADE_HUD_INTERFACE_DEFINITION_TAG, hud_index);
						short draw_flags = 0;

						SET_FLAG(draw_flags, _hud_draw_flashing_bit, unit->unit.grenade_counts[unit->unit.current_grenade_index] <= grenade_hud->grenade_count_panel.flash_cutoff);
						SET_FLAG(draw_flags, _hud_draw_disabled_bit, !unit->unit.grenade_counts[unit->unit.current_grenade_index]);
						SET_FLAG(draw_flags, _hud_draw_in_multiplayer_bit, local_player_count() > 1);

						if (TEST_FLAG(draw_flags, _hud_draw_flashing_bit))
						{
							if (hud_state->last_grenade_flash_time == NONE)
							{
								hud_state->last_grenade_flash_time = game_time_get();
							}
						}
						else
						{
							hud_state->last_grenade_flash_time = NONE;
						}

						if (grenade_hud->background.interface_bitmap.index != NONE)
						{
							hud_draw_static_element(local_player_index, &grenade_hud->absolute_placement, &grenade_hud->background, draw_flags, hud_state->last_grenade_flash_time);
						}
						if (grenade_hud->grenade_count_panel.background.interface_bitmap.index != NONE)
						{
							hud_draw_static_element(local_player_index, &grenade_hud->absolute_placement, &grenade_hud->grenade_count_panel.background, draw_flags, hud_state->last_grenade_flash_time);
						}
						if (grenade_hud->grenade_count_panel.numbers.digits)
						{
							hud_draw_numbers(local_player_index, &grenade_hud->absolute_placement, &grenade_hud->grenade_count_panel.numbers,
								unit_get_grenade_count(unit_index, unit_get_current_grenade_type(unit_index)), NONE, draw_flags,
								hud_state->last_grenade_flash_time, 0.0f);
						}
						if (grenade_hud->overlays.bitmap.index != NONE)
						{
							short overlay_flags = 0;

							SET_FLAG(overlay_flags, _grenade_overlay_on_flashing_bit, unit->unit.grenade_counts[unit->unit.current_grenade_index] <= grenade_hud->grenade_count_panel.flash_cutoff);
							SET_FLAG(overlay_flags, _grenade_overlay_on_empty_bit, !unit->unit.grenade_counts[unit->unit.current_grenade_index]);
							SET_FLAG(overlay_flags, _grenade_overlay_on_default_bit, !overlay_flags);
							SET_FLAG(overlay_flags, _grenade_overlay_on_always_bit, TRUE);
							hud_draw_weapon_overlays(local_player_index, &grenade_hud->absolute_placement, &grenade_hud->overlays,
								overlay_flags, hud_state->last_grenade_flash_time, draw_flags, local_player_count() > 1);
						}
					}
				}
			}
		}
	}

	STACK_CHECK_END(THIS_FILE, 930);

	return;
}

__inline char const *strip_path_name(char const *name)
{
	char const *slash = strrchr(name, '\\');

	return slash ? slash + 1 : name;
}

static void crosshairs_draw(struct player_datum *player, long weapon_index, long hud_index, struct weapon_interface_state const *weapon_state)
{
	STACK_CHECK_DECLARE;
	STACK_CHECK_BEGIN();

	if (TEST_FLAG(weapon_hud_globals->script_flags, _hud_show_crosshair_bit) && hud_index != NONE)
	{
		long unit_index = player->unit_index;
		struct crosshair_hud_state *crosshair = get_crosshair_state(player->local_player_index);
		struct weapon_hud_interface_definition *weapon_hud = (struct weapon_hud_interface_definition *)tag_get(WEAPON_HUD_INTERFACE_DEFINITION_TAG, hud_index);
		struct scenario *scenario = global_scenario_get();
		short map_flags = 0;

		SET_FLAG(map_flags, _hud_use_on_any_map_type, scenario->type != _scenario_type_main_menu);
		SET_FLAG(map_flags, _hud_use_on_solo_map, local_player_count() == 1);
		SET_FLAG(map_flags, _hud_use_on_multiplayer_map, local_player_count() > 1);

		if (unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(unit_index);
			struct weapon_datum *weapon = weapon_index != NONE ? weapon_get(weapon_index) : NULL;
			struct weapon_definition *weapon_definition = weapon_index != NONE ? weapon_definition_get(weapon->definition_index) : NULL;
			struct weapon_hud_interface_definition *weapon_hud_hierarchy[MAXIMUM_WEAPON_HUD_DEPTH] = { weapon_hud };
#ifdef DEBUG
			long weapon_hud_indices[MAXIMUM_WEAPON_HUD_DEPTH] = { hud_index };
#endif
			unsigned long render_flags = crosshair->render_flags;
			short hierarchy_count = 1;
			short hierarchy_index;

			while (hierarchy_count < MAXIMUM_WEAPON_HUD_DEPTH && weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index != NONE)
			{
#ifdef DEBUG
				weapon_hud_indices[hierarchy_count] = weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index;
#endif
				weapon_hud_hierarchy[hierarchy_count] = (struct weapon_hud_interface_definition *)tag_get(WEAPON_HUD_INTERFACE_DEFINITION_TAG, weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index);
				hierarchy_count++;
			}
			if (hierarchy_count == MAXIMUM_WEAPON_HUD_DEPTH)
			{
				error(_error_silent, "too many levels in current weapon hud hierarchy");
			}

			for (hierarchy_index = 0; hierarchy_index < hierarchy_count; hierarchy_index++)
			{
				struct weapon_hud_interface_definition *weapon_hud_interface = weapon_hud_hierarchy[hierarchy_index];
				struct hud_absolute_placement_definition absolute_placement = { _hud_center };
				boolean splitscreen = local_player_count() > 1;
				short crosshair_index;

				for (crosshair_index = 0; crosshair_index < weapon_hud_interface->crosshairs.count; crosshair_index++)
				{
					struct weapon_hud_crosshairs_element *crosshair_element = TAG_BLOCK_GET_ELEMENT(&weapon_hud_interface->crosshairs, crosshair_index, struct weapon_hud_crosshairs_element);
					short state_type = crosshair_element->crosshair_type;

					if (TEST_FLAG(render_flags, state_type) && TEST_FLAG(map_flags, (byte)crosshair_element->use_on_map_type))
					{
						long *state = &crosshair->states[crosshair_element->crosshair_type];
						short item_index;

						for (item_index = 0; item_index < crosshair_element->crosshairs.items.count; item_index++)
						{
							struct weapon_hud_crosshair_item *item = TAG_BLOCK_GET_ELEMENT(&crosshair_element->crosshairs.items, item_index, struct weapon_hud_crosshair_item);

							if (!TEST_FLAG(item->flags, _hud_crosshair_runtime_invalid_bit) &&
								(!TEST_FLAG(item->flags, _hud_crosshair_not_on_default_zoom_bit) || crosshair->states[_crosshair_state_zoom] > 0) &&
								(!TEST_FLAG(item->flags, _hud_crosshair_only_on_default_zoom_bit) || !crosshair->states[_crosshair_state_zoom]))
							{
								unsigned long color;
								real scale = local_player_count() > 1 && !TEST_FLAG(item->placement.multiplayer_scaling_flags, _hud_dont_scale_size_bit) ? 0.5f : 1.0f;
								struct bitmap_group_sequence *sequence = !TEST_FLAG(item->flags, _hud_crosshair_not_a_sprite_bit) ?
									TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(verify_tag_reference(&crosshair_element->crosshairs.bitmap))->sequences, item->sequence_index, struct bitmap_group_sequence) : NULL;
								boolean keep_flashing;
								short frame_index = 0;

								switch (state_type)
								{
								case _crosshair_state_aim:
									if (TEST_FLAG(item->flags, _hud_crosshair_flashes_bit))
									{
										frame_index = 0;
										if (*state > 0)
										{
											color = get_flash_color(&item->colors, 0);
										}
										else
										{
											color = item->colors.color;
										}
									}
									else
									{
										frame_index = (short)*state;
										color = item->colors.color;
									}
									break;

								case _crosshair_state_zoom:
									if (TEST_FLAG(item->flags, _hud_crosshair_one_zoom_level_bit))
									{
										if (!*state)
										{
											continue;
										}
										frame_index = 0;
									}
									else
									{
										frame_index = (short)(*state - TEST_FLAG(item->flags, _hud_crosshair_not_on_default_zoom_bit));
									}

									if (TEST_FLAG(item->flags, _hud_crosshair_flashes_bit) && crosshair->states[_crosshair_state_aim] > 0)
									{
										color = get_flash_color(&item->colors, 0);
									}
									else
									{
										color = item->colors.color;
									}
									break;

								case _crosshair_state_fired_with_no_ammo:
								case _crosshair_state_threw_with_no_grenade:
								case _crosshair_state_fired_secondary_with_no_ammo:
								case _crosshair_state_flash_fired_battery_depleted:
									if (state_type == _crosshair_state_flash_fired_battery_depleted)
									{
										keep_flashing = weapon_state->age == 0.0f && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit);
									}
									else if (state_type == _crosshair_state_fired_with_no_ammo)
									{
										keep_flashing = !weapon_state->magazines[0].rounds_loaded && !weapon_state->magazines[0].rounds_remaining && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit);
									}
									else if (state_type == _crosshair_state_threw_with_no_grenade)
									{
										boolean no_grenades = TRUE;
										short grenade_index;

										for (grenade_index = 0; grenade_index < NUMBEROF(unit->unit.grenade_counts); grenade_index++)
										{
											no_grenades = no_grenades && !unit->unit.grenade_counts[grenade_index];
										}

										keep_flashing = no_grenades && !unit->unit.grenade_throw_state && TEST_FLAG(unit->unit.control_flags, _unit_control_throw_grenade_bit);
									}

									if (!(keep_flashing || game_time_get() - *state < get_flash_duration(&item->colors)) || *state == NONE)
									{
										*state = NONE;
										continue;
									}

								case _crosshair_state_charge:
								case _crosshair_state_flash_ammo:
								case _crosshair_state_flash_heat:
								case _crosshair_state_flash_total_ammo:
								case _crosshair_state_flash_total_battery:
								case _crosshair_state_reload:
								case _crosshair_state_flash_ammo_none_for_reload:
								case _crosshair_state_flash_secondary_ammo:
								case _crosshair_state_flash_secondary_total_ammo:
								case _crosshair_state_secondary_reload:
								case _crosshair_state_flash_secondary_ammo_none_for_reload:
								case _crosshair_state_primary_trigger_ready:
								case _crosshair_state_secondary_trigger_ready:
									if (item->frame_rate > 0)
									{
										frame_index = (short)((game_time_get() - *state) / item->frame_rate / TICKS_PER_SECOND % sequence->sprites.count);
									}
									else
									{
										frame_index = 0;
									}

									if (TEST_FLAG(item->flags, _hud_crosshair_flashes_bit) && *state != NONE)
									{
										color = get_flash_color(&item->colors, *state);
									}
									else
									{
										color = item->colors.color;
									}
									break;

								default:
									match_vassert(THIS_FILE, 1173, FALSE, NULL);
									break;
								}

								match_vassert(THIS_FILE, 1176, frame_index != NONE, csprintf(temporary, "frame index NONE when drawing crosshair %d, element %d, for weapon interface '%s'", crosshair_index, item_index, strip_path_name(tag_get_name(weapon_hud_indices[hierarchy_index]))));

								{
									struct bitmap_group *bitmap_group = bitmap_group_get(verify_tag_reference(&crosshair_element->crosshairs.bitmap));
									struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps,
										sequence ? TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index, struct bitmap_group_sprite)->bitmap_index : item->sequence_index,
										struct bitmap_data);

									if (_texture_cache_bitmap_get_hardware_format(bitmap, FALSE, TRUE))
									{
										if (TEST_FLAG(item->flags, _hud_crosshair_hide_outside_area_bit))
										{
											real x_scale = 1.0f;
											real y_scale = 1.0f;
											boolean is_interface_bitmap = bitmap_group->type == _bitmap_group_type_interface_bitmaps;
											real_rectangle2d clip;

											if (sequence)
											{
												clip = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index, struct bitmap_group_sprite)->bounds;
											}
											else
											{
												clip.x0 = 0.0f;
												clip.x1 = (real)(is_interface_bitmap ? bitmap->width : 1);
												clip.y0 = 0.0f;
												clip.y1 = (real)(is_interface_bitmap ? bitmap->height : 1);
												x_scale = (real)(is_interface_bitmap ? 1.0 : 1.0f / bitmap->width * 1.25);
												y_scale = (real)(is_interface_bitmap ? 1.0 : 1.0f / bitmap->height * 1.25);
											}

											{
												real inverse_scale = 1.0f / scale;
												real width_adjust = (bitmap->width - (render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0) * inverse_scale) * x_scale * -0.5f;
												real height_adjust = (bitmap->height - (render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0) * inverse_scale) * y_scale * -0.5f;

												clip.x0 -= width_adjust;
												clip.x1 += width_adjust;
												clip.y0 -= height_adjust;
												clip.y1 += height_adjust;
											}

											hud_draw_bitmap(bitmap, &absolute_placement, &item->placement, &clip, scale, 0.0f, color, splitscreen, is_interface_bitmap, TRUE);
										}
										else
										{
											hud_draw_bitmap(bitmap, &absolute_placement, &item->placement,
												sequence ? &TAG_BLOCK_GET_ELEMENT(&sequence->sprites, frame_index, struct bitmap_group_sprite)->bounds : NULL,
												scale, 0.0f, color, splitscreen, bitmap_group->type == _bitmap_group_type_interface_bitmaps, TRUE);
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	STACK_CHECK_END(THIS_FILE, 1250);

	return;
}

void hud_fix_weapon_data(short old_local_player_index, short new_local_player_index)
{
	match_assert(THIS_FILE, 137, old_local_player_index!=NONE);
	match_assert(THIS_FILE, 138, new_local_player_index!=NONE);

	*get_hud_state(new_local_player_index) = *get_hud_state(old_local_player_index);
	*get_crosshair_state(new_local_player_index) = *get_crosshair_state(old_local_player_index);

	return;
}

static void hud_update_weapon_local_player(short local_player_index, long weapon_index, long hud_index, struct weapon_interface_state const *weapon_state)
{
	STACK_CHECK_DECLARE;
	STACK_CHECK_BEGIN();

	{
		struct player_datum *player = player_get(local_player_get_player_index(local_player_index));
		long unit_index = player->unit_index;
		struct unit_datum *unit = unit_try_and_get(unit_index);

		if (unit)
		{
			struct crosshair_hud_state *crosshair = get_crosshair_state(player->local_player_index);
			struct weapon_hud_interface_definition *weapon_hud = (struct weapon_hud_interface_definition *)tag_get(WEAPON_HUD_INTERFACE_DEFINITION_TAG, hud_index);
			struct weapon_definition *weapon_definition = weapon_index != NONE ?
				weapon_definition_get(weapon_get(weapon_index)->definition_index) : NULL;
			struct weapon_hud_interface_definition *weapon_hud_hierarchy[MAXIMUM_WEAPON_HUD_DEPTH] = { weapon_hud };
#ifdef DEBUG
			long weapon_hud_indices[MAXIMUM_WEAPON_HUD_DEPTH] = { hud_index };
#endif
			unsigned long valid_type_flags = weapon_hud_hierarchy[0]->valid_crosshair_types_flags;
			unsigned long render_flags = 0;
			short hierarchy_count = 1;
			short state_index;

			if (weapon_index != get_hud_state(local_player_index)->last_weapon_index && weapon_index == NONE)
			{
				csmemset(crosshair, 0, sizeof(*crosshair));
			}

			while (hierarchy_count < MAXIMUM_WEAPON_HUD_DEPTH && weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index != NONE)
			{
#ifdef DEBUG
				weapon_hud_indices[hierarchy_count] = weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index;
#endif
				weapon_hud_hierarchy[hierarchy_count] = (struct weapon_hud_interface_definition *)tag_get(WEAPON_HUD_INTERFACE_DEFINITION_TAG, weapon_hud_hierarchy[hierarchy_count - 1]->parent_hud.index);
				valid_type_flags |= weapon_hud_hierarchy[hierarchy_count]->valid_crosshair_types_flags;
				hierarchy_count++;
			}
			if (hierarchy_count == MAXIMUM_WEAPON_HUD_DEPTH)
			{
				error(_error_silent, "too many levels in current weapon hud hierarchy");
			}

			for (state_index = 0; state_index < NUMBER_OF_CROSSHAIR_STATES; state_index++)
			{
				if (TEST_FLAG(valid_type_flags, state_index))
				{
					long *state = &crosshair->states[state_index];
					short value;

					switch (state_index)
					{
					case _crosshair_state_primary_trigger_ready:
						value = weapon_state->magazines[0].can_fire;
						break;

					case _crosshair_state_secondary_trigger_ready:
						value = weapon_state->magazines[1].can_fire;
						break;

					case _crosshair_state_aim:
						value = weapon_index != NONE && player_control_get_autoaim_level(player->local_player_index) == 1.0f;
						break;

					case _crosshair_state_zoom:
						value = player_control_get_zoom_level(player->local_player_index) != NONE ?
							player_control_get_zoom_level(player->local_player_index) + 2 : 1;
						break;

					case _crosshair_state_reload:
						value = weapon_state->magazines[0].reloading;
						break;

					case _crosshair_state_flash_ammo:
						value = (weapon_state->magazines[0].rounds_remaining || weapon_state->magazines[0].rounds_loaded) && weapon_state->magazines[0].rounds_remaining && weapon_state->magazines[0].rounds_loaded <= weapon_hud->flash_cutoffs.loaded_ammo;
						break;

					case _crosshair_state_flash_heat:
						value = weapon_state->heat * 100.0f >= weapon_hud->flash_cutoffs.heat;
						break;

					case _crosshair_state_flash_total_ammo:
						value = weapon_state->magazines[0].rounds_remaining <= weapon_hud->flash_cutoffs.total_ammo && !weapon_state->magazines[0].reloading;
						break;

					case _crosshair_state_flash_total_battery:
						value = weapon_state->age < 1.0f && (1.0f - weapon_state->age) * 100.0f <= weapon_hud->flash_cutoffs.age;
						break;

					case _crosshair_state_flash_fired_battery_depleted:
						value = (weapon_state->age == 1.0f && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit)) || *state != NONE;
						break;

					case _crosshair_state_fired_with_no_ammo:
						value = (!weapon_state->magazines[0].rounds_loaded && !weapon_state->magazines[0].rounds_remaining && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit)) || *state != NONE;
						break;

					case _crosshair_state_threw_with_no_grenade:
					{
						boolean no_grenades = TRUE;
						short grenade_index;

						for (grenade_index = 0; grenade_index < NUMBEROF(unit->unit.grenade_counts); grenade_index++)
						{
							no_grenades = no_grenades && !unit->unit.grenade_counts[grenade_index];
						}

						value = (no_grenades && !unit->unit.grenade_throw_state && TEST_FLAG(unit->unit.control_flags, _unit_control_throw_grenade_bit)) || *state != NONE;
						break;
					}

					case _crosshair_state_flash_ammo_none_for_reload:
						value = (weapon_state->magazines[0].rounds_remaining || weapon_state->magazines[0].rounds_loaded) && !weapon_state->magazines[0].rounds_remaining && weapon_state->magazines[0].rounds_loaded <= weapon_hud->flash_cutoffs.loaded_ammo;
						break;

					case _crosshair_state_flash_secondary_ammo:
						value = (weapon_state->magazines[1].rounds_remaining || weapon_state->magazines[1].rounds_loaded) && weapon_state->magazines[1].rounds_remaining && weapon_state->magazines[1].rounds_loaded <= weapon_hud->flash_cutoffs.loaded_ammo;
						break;

					case _crosshair_state_flash_secondary_total_ammo:
						value = weapon_state->magazines[1].rounds_remaining <= weapon_hud->flash_cutoffs.total_ammo && !weapon_state->magazines[1].reloading;
						break;

					case _crosshair_state_secondary_reload:
						value = weapon_state->magazines[1].reloading;
						break;

					case _crosshair_state_fired_secondary_with_no_ammo:
						value = (!weapon_state->magazines[1].rounds_loaded && !weapon_state->magazines[1].rounds_remaining && TEST_FLAG(unit->unit.control_flags, _unit_control_weapon_primary_trigger_bit)) || *state != NONE;
						break;

					case _crosshair_state_charge:
						value = FALSE;
						break;

					case _crosshair_state_flash_secondary_ammo_none_for_reload:
						value = (weapon_state->magazines[1].rounds_remaining || weapon_state->magazines[1].rounds_loaded) && !weapon_state->magazines[1].rounds_remaining && weapon_state->magazines[1].rounds_loaded <= weapon_hud->flash_cutoffs.loaded_ammo;
						break;

					default:
						match_unreachable(THIS_FILE, 353);
						break;
					}

					SET_FLAG(render_flags, state_index, value > 0 || state_index == _crosshair_state_aim);

					switch (state_index)
					{
					case _crosshair_state_aim:
						*state = value;
						break;

					case _crosshair_state_zoom:
						*state = value - 1;
						break;

					case _crosshair_state_charge:
					case _crosshair_state_flash_ammo:
					case _crosshair_state_flash_heat:
					case _crosshair_state_flash_total_ammo:
					case _crosshair_state_flash_total_battery:
					case _crosshair_state_reload:
					case _crosshair_state_fired_with_no_ammo:
					case _crosshair_state_threw_with_no_grenade:
					case _crosshair_state_flash_ammo_none_for_reload:
					case _crosshair_state_flash_secondary_ammo:
					case _crosshair_state_flash_secondary_total_ammo:
					case _crosshair_state_secondary_reload:
					case _crosshair_state_fired_secondary_with_no_ammo:
					case _crosshair_state_flash_secondary_ammo_none_for_reload:
					case _crosshair_state_primary_trigger_ready:
					case _crosshair_state_secondary_trigger_ready:
					case _crosshair_state_flash_fired_battery_depleted:
						if (!value)
						{
							*state = NONE;
						}
						else if (*state == NONE)
						{
							*state = game_time_get();
						}
						break;

					default:
						match_unreachable(THIS_FILE, 394);
						break;
					}
				}
			}

			crosshair->render_flags = render_flags;
		}
	}

	STACK_CHECK_END(THIS_FILE, 414);

	return;
}

static void render_weapon_hud(long hud_index, short local_player_index, struct weapon_definition const *weapon_definition,
	struct weapon_interface_state const *weapon_state, short const *new_state_flags, short const *new_overlay_flags, short const *new_numbers)
{
	STACK_CHECK_DECLARE;
	STACK_CHECK_BEGIN();

	{
		struct weapon_hud_interface_definition *weapon_hud = (struct weapon_hud_interface_definition *)tag_get(WEAPON_HUD_INTERFACE_DEFINITION_TAG, hud_index);
		struct weapon_hud_state *local_hud_state = get_hud_state(local_player_index);
		short state_flags[NUMBER_OF_WEAPON_HUD_STATES] = { 0 };
		short overlay_flags[NUMBER_OF_WEAPON_HUD_STATES] = { 0 };
		short numbers[NUMBER_OF_WEAPON_HUD_STATES] = { 0 };
		union weapon_hud_number numbers_real[NUMBER_OF_WEAPON_HUD_STATES] = { 0.0f };
		short state_index;

		if (TEST_FLAG(weapon_hud->flash_cutoffs.flags, _hud_use_parent_flash_parameters_bit) && new_state_flags && new_overlay_flags && new_numbers)
		{
			csmemcpy(state_flags, new_state_flags, sizeof(state_flags));
			csmemcpy(overlay_flags, new_overlay_flags, sizeof(overlay_flags));
			csmemcpy(numbers, new_numbers, sizeof(numbers));
		}
		else
		{
			SET_FLAG(state_flags[_weapon_state_total_ammo], _hud_draw_flashing_bit, weapon_state->magazines[0].rounds_remaining <= weapon_hud->flash_cutoffs.total_ammo);
			SET_FLAG(state_flags[_weapon_state_total_ammo], _hud_draw_disabled_bit, !weapon_state->magazines[0].rounds_remaining);
			SET_FLAG(state_flags[_weapon_state_total_ammo], _hud_draw_in_multiplayer_bit, local_player_count() > 1);
			SET_FLAG(state_flags[_weapon_state_loaded_ammo], _hud_draw_flashing_bit, weapon_state->magazines[0].rounds_loaded <= weapon_hud->flash_cutoffs.loaded_ammo && !weapon_state->magazines[0].reloading);
			SET_FLAG(state_flags[_weapon_state_loaded_ammo], _hud_draw_disabled_bit, FALSE);
			SET_FLAG(state_flags[_weapon_state_loaded_ammo], _hud_draw_in_multiplayer_bit, local_player_count() > 1);
			SET_FLAG(state_flags[_weapon_state_heat], _hud_draw_flashing_bit, weapon_state->heat * 100.0f >= weapon_hud->flash_cutoffs.heat);
			SET_FLAG(state_flags[_weapon_state_heat], _hud_draw_disabled_bit, FALSE);
			SET_FLAG(state_flags[_weapon_state_heat], _hud_draw_in_multiplayer_bit, local_player_count() > 1);
			SET_FLAG(state_flags[_weapon_state_age], _hud_draw_flashing_bit, (1.0f - weapon_state->age) * 100.0f <= weapon_hud->flash_cutoffs.age);
			SET_FLAG(state_flags[_weapon_state_age], _hud_draw_disabled_bit, !(100 - PIN(fast_ftol_C(weapon_state->age * 100.0f), 0, 100)));
			SET_FLAG(state_flags[_weapon_state_age], _hud_draw_in_multiplayer_bit, local_player_count() > 1);
			SET_FLAG(state_flags[_weapon_state_secondary_total_ammo], _hud_draw_flashing_bit, weapon_state->magazines[1].rounds_remaining <= weapon_hud->flash_cutoffs.total_ammo);
			SET_FLAG(state_flags[_weapon_state_secondary_total_ammo], _hud_draw_disabled_bit, !weapon_state->magazines[1].rounds_remaining);
			SET_FLAG(state_flags[_weapon_state_secondary_total_ammo], _hud_draw_in_multiplayer_bit, local_player_count() > 1);
			SET_FLAG(state_flags[_weapon_state_secondary_loaded_ammo], _hud_draw_flashing_bit, weapon_state->magazines[1].rounds_loaded <= weapon_hud->flash_cutoffs.loaded_ammo && !weapon_state->magazines[1].reloading);
			SET_FLAG(state_flags[_weapon_state_secondary_loaded_ammo], _hud_draw_disabled_bit, FALSE);
			SET_FLAG(state_flags[_weapon_state_secondary_loaded_ammo], _hud_draw_in_multiplayer_bit, local_player_count() > 1);

			for (state_index = 0; state_index < NUMBER_OF_WEAPON_HUD_STATES; state_index++)
			{
				if (TEST_FLAG(state_flags[state_index], _hud_draw_flashing_bit))
				{
					if (local_hud_state->last_weapon_flash_time[state_index] == NONE)
					{
						local_hud_state->last_weapon_flash_time[state_index] = game_time_get();
					}
				}
				else
				{
					local_hud_state->last_weapon_flash_time[state_index] = NONE;
				}
			}

			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_flashing_bit, weapon_state->magazines[0].rounds_remaining <= weapon_hud->flash_cutoffs.total_ammo && !weapon_state->magazines[0].reloading);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_reload_bit, weapon_state->magazines[0].reloading);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_empty_bit, !weapon_state->magazines[0].rounds_remaining);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_default_bit, !overlay_flags[_weapon_state_total_ammo]);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_always_bit, TRUE);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_flashing_bit, weapon_state->magazines[0].rounds_loaded <= weapon_hud->flash_cutoffs.loaded_ammo);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_reload_bit, weapon_state->magazines[0].reloading);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_empty_bit, !weapon_state->magazines[0].rounds_loaded);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_default_bit, !overlay_flags[_weapon_state_loaded_ammo]);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_always_bit, TRUE);
			SET_FLAG(overlay_flags[_weapon_state_heat], _weapon_overlay_on_flashing_bit, weapon_state->heat * 100.0f >= weapon_hud->flash_cutoffs.heat);
			SET_FLAG(overlay_flags[_weapon_state_heat], _weapon_overlay_on_reload_bit, weapon_state->overheated);
			SET_FLAG(overlay_flags[_weapon_state_heat], _weapon_overlay_on_empty_bit, !(100 - PIN(fast_ftol_C(weapon_state->age * 100.0f), 0, 100)));
			SET_FLAG(overlay_flags[_weapon_state_heat], _weapon_overlay_on_default_bit, !overlay_flags[_weapon_state_heat]);
			SET_FLAG(overlay_flags[_weapon_state_heat], _weapon_overlay_on_always_bit, TRUE);
			SET_FLAG(overlay_flags[_weapon_state_age], _weapon_overlay_on_flashing_bit, (1.0f - weapon_state->age) * 100.0f <= weapon_hud->flash_cutoffs.age);
			SET_FLAG(overlay_flags[_weapon_state_age], _weapon_overlay_on_reload_bit, weapon_state->overheated);
			SET_FLAG(overlay_flags[_weapon_state_age], _weapon_overlay_on_empty_bit, !(100 - PIN(fast_ftol_C(weapon_state->age * 100.0f), 0, 100)));
			SET_FLAG(overlay_flags[_weapon_state_age], _weapon_overlay_on_default_bit, !overlay_flags[_weapon_state_age]);
			SET_FLAG(overlay_flags[_weapon_state_age], _weapon_overlay_on_always_bit, TRUE);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_flashing_bit, weapon_state->magazines[1].rounds_remaining <= weapon_hud->flash_cutoffs.total_ammo && !weapon_state->magazines[1].reloading);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_reload_bit, weapon_state->magazines[1].reloading);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_empty_bit, !weapon_state->magazines[1].rounds_remaining);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_default_bit, !overlay_flags[_weapon_state_total_ammo]);
			SET_FLAG(overlay_flags[_weapon_state_total_ammo], _weapon_overlay_on_always_bit, TRUE);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_flashing_bit, weapon_state->magazines[1].rounds_loaded <= weapon_hud->flash_cutoffs.loaded_ammo);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_reload_bit, weapon_state->magazines[1].reloading);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_empty_bit, !weapon_state->magazines[1].rounds_loaded);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_default_bit, !overlay_flags[_weapon_state_loaded_ammo]);
			SET_FLAG(overlay_flags[_weapon_state_loaded_ammo], _weapon_overlay_on_always_bit, TRUE);

			numbers[_weapon_state_total_ammo] = weapon_state->magazines[0].rounds_remaining;
			numbers[_weapon_state_loaded_ammo] = weapon_state->magazines[0].rounds_loaded;
			numbers[_weapon_state_heat] = (short)(weapon_state->heat * 255.0f);
			numbers[_weapon_state_age] = (short)((1.0f - weapon_state->age) * 100.0f);
			numbers[_weapon_state_secondary_total_ammo] = weapon_state->magazines[1].rounds_remaining;
			numbers[_weapon_state_secondary_loaded_ammo] = weapon_state->magazines[1].rounds_loaded;

			{
				long target_object_index = player_control_get_target_object_index(local_player_index);
				real_point3d position;
				real_point3d target_position;

				if (player_control_get_autoaim_level(local_player_index) == 1.0f && target_object_index != NONE)
				{
					unit_get_camera_position(local_player_get_player_index(local_player_index) == NONE ?
						NONE : player_get(local_player_get_player_index(local_player_index))->unit_index, &position);
					object_get_origin(target_object_index, &target_position);
					numbers_real[_weapon_state_distance_to_target].value = distance3d(&target_position, &position) * 3.048f;
					numbers_real[_weapon_state_elevation_to_target].value = (target_position.z - position.z) * 3.048f;
				}
				else
				{
					numbers_real[_weapon_state_distance_to_target].bits = NO_TARGET_NUMBER_BITS;
					numbers_real[_weapon_state_elevation_to_target].bits = NO_TARGET_NUMBER_BITS;
				}
			}
		}

		if (weapon_hud->parent_hud.index != NONE)
		{
			render_weapon_hud(weapon_hud->parent_hud.index, local_player_index, weapon_definition, weapon_state, state_flags, overlay_flags, numbers);
		}

		{
			struct scenario *scenario = global_scenario_get();
			short map_flags = 0;
			short index;

			SET_FLAG(map_flags, _hud_use_on_any_map_type, scenario->type != _scenario_type_main_menu);
			SET_FLAG(map_flags, _hud_use_on_solo_map, local_player_count() == 1);
			SET_FLAG(map_flags, _hud_use_on_multiplayer_map, local_player_count() > 1);

			for (index = 0; index < weapon_hud->statics.count; index++)
			{
				struct weapon_hud_static_element *element = TAG_BLOCK_GET_ELEMENT(&weapon_hud->statics, index, struct weapon_hud_static_element);

				if (!TEST_FLAG(element->header.runtime_flags, _hud_element_runtime_invalid_bit) && TEST_FLAG(map_flags, (byte)element->header.use_on_map_type))
				{
					hud_draw_static_element(local_player_index, &weapon_hud->absolute_placement, &element->static_element,
						state_flags[element->header.state_type], local_hud_state->last_weapon_flash_time[element->header.state_type]);
				}
			}

			for (index = 0; index < weapon_hud->meters.count; index++)
			{
				struct weapon_hud_meter_element *element = TAG_BLOCK_GET_ELEMENT(&weapon_hud->meters, index, struct weapon_hud_meter_element);

				if (!TEST_FLAG(element->header.runtime_flags, _hud_element_runtime_invalid_bit) && TEST_FLAG(map_flags, (byte)element->header.use_on_map_type))
				{
					hud_draw_meter(local_player_index, &weapon_hud->absolute_placement, &element->meter_element,
						(byte)numbers[element->header.state_type], (byte)numbers[element->header.state_type],
						state_flags[element->header.state_type],
						(real)local_hud_state->last_weapon_flash_time[element->header.state_type], 0.0f);
				}
			}

			for (index = 0; index < weapon_hud->numbers.count; index++)
			{
				struct weapon_hud_number_element *element = TAG_BLOCK_GET_ELEMENT(&weapon_hud->numbers, index, struct weapon_hud_number_element);

				if (!TEST_FLAG(element->header.runtime_flags, _hud_element_runtime_invalid_bit) && TEST_FLAG(map_flags, (byte)element->header.use_on_map_type))
				{
					short divisor = 1;

					if (TEST_FLAG(element->weapon_flags, _weapon_number_divide_by_clip_size_bit))
					{
						divisor = TAG_BLOCK_GET_ELEMENT(&weapon_definition->weapon.magazines, 0, struct weapon_magazine_definition)->rounds_loaded_maximum;
					}

					if (element->number_element.fractional_digits)
					{
						if (numbers_real[element->header.state_type].bits != NO_TARGET_NUMBER_BITS)
						{
							real mod_value = (real)pow(10, 4);

							hud_draw_numbers(local_player_index, &weapon_hud->absolute_placement, &element->number_element,
								(short)fast_ftol_C(numbers_real[element->header.state_type].value / divisor),
								(short)fast_ftol((real)fmod(fabs(mod_value * numbers_real[element->header.state_type].value), mod_value)),
								state_flags[element->header.state_type],
								local_hud_state->last_weapon_flash_time[element->header.state_type], 0.0f);
						}
					}
					else
					{
						hud_draw_numbers(local_player_index, &weapon_hud->absolute_placement, &element->number_element,
							(short)(numbers[element->header.state_type] / divisor), NONE,
							state_flags[element->header.state_type],
							local_hud_state->last_weapon_flash_time[element->header.state_type], 0.0f);
					}
				}
			}

			for (index = 0; index < weapon_hud->overlays.count; index++)
			{
				struct weapon_hud_overlays_element *element = TAG_BLOCK_GET_ELEMENT(&weapon_hud->overlays, index, struct weapon_hud_overlays_element);

				if (!TEST_FLAG(element->runtime_flags, _hud_element_runtime_invalid_bit) && TEST_FLAG(map_flags, (byte)element->use_on_map_type))
				{
					hud_draw_weapon_overlays(local_player_index, &weapon_hud->absolute_placement, &element->overlays,
						overlay_flags[element->state_type], local_hud_state->last_weapon_flash_time[element->state_type],
						state_flags[element->state_type], local_player_count() > 1);
				}
			}
		}
	}

	STACK_CHECK_END(THIS_FILE, 776);

	return;
}

void hud_update_weapon(void)
{
	STACK_CHECK_DECLARE;
	short local_player_index;

	STACK_CHECK_BEGIN();

	for (local_player_index = local_player_get_next(NONE);
		local_player_index != NONE;
		local_player_index = local_player_get_next(local_player_index))
	{
		long unit_index = local_player_get_player_index(local_player_index) == NONE ?
			NONE : player_get(local_player_get_player_index(local_player_index))->unit_index;

		if (unit_index != NONE)
		{
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
			boolean not_gunner = FALSE;

			if (weapon_index == NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);

				if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
				{
					struct unit_datum *parent = unit_get(unit->object.parent_object_index);
					struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(parent->definition_index)->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

					if (TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit))
					{
						weapon_index = unit_inventory_get_weapon(unit->object.parent_object_index, unit_get(unit->object.parent_object_index)->unit.current_weapon_index);
					}
					else
					{
						not_gunner = TRUE;
					}
				}
			}

			if (weapon_index != NONE)
			{
				struct weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);
				struct weapon_interface_state weapon_state;

				weapon_build_weapon_interface_state(weapon_index, &weapon_state);
				if (weapon_definition->weapon.interface_definition.hud_interface.index != NONE)
				{
					hud_update_weapon_local_player(local_player_index, weapon_index,
						weapon_definition->weapon.interface_definition.hud_interface.index, &weapon_state);
				}
			}
			else if (!not_gunner && unit_get_weapon_count(unit_index) == 0)
			{
				struct weapon_interface_state weapon_state = { 0.0f };

				hud_update_weapon_local_player(local_player_index, NONE, hud_globals->defaults.default_weapon_hud.index, &weapon_state);
			}

			get_hud_state(local_player_index)->last_weapon_index = weapon_index;
		}
	}

	STACK_CHECK_END(THIS_FILE, 212);

	return;
}

void hud_render_weapon_interface(struct player_datum *player)
{
	long weapon_index = unit_inventory_get_weapon(player->unit_index, unit_get(player->unit_index)->unit.current_weapon_index);
	boolean not_gunner = FALSE;

	if (weapon_index == NONE)
	{
		struct unit_datum *unit = unit_get(player->unit_index);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			struct unit_datum *parent = unit_get(unit->object.parent_object_index);
			struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(parent->definition_index)->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

			if (TEST_FLAG(seat->flags, _unit_seat_is_gunner_bit))
			{
				weapon_index = unit_inventory_get_weapon(unit->object.parent_object_index, unit_get(unit->object.parent_object_index)->unit.current_weapon_index);
			}
			else
			{
				not_gunner = TRUE;
			}
		}
	}

	match_assert(THIS_FILE, 459, player->local_player_index==render.local_player_index);

	if (weapon_index != NONE)
	{
		struct weapon_definition *weapon_definition = weapon_definition_get(weapon_get(weapon_index)->definition_index);
		struct weapon_interface_state weapon_state;

		weapon_build_weapon_interface_state(weapon_index, &weapon_state);
		if (weapon_definition->weapon.interface_definition.hud_interface.index != NONE)
		{
			long hud_index = weapon_definition->weapon.interface_definition.hud_interface.index;

			crosshairs_draw(player, weapon_index, hud_index, &weapon_state);
			render_weapon_hud(hud_index, player->local_player_index, weapon_definition, &weapon_state, NULL, NULL, NULL);
			play_weapon_hud_sounds(hud_index, player->local_player_index, &weapon_state);
		}
	}
	else if (!not_gunner && unit_get_weapon_count(player->unit_index) == 0)
	{
		struct weapon_interface_state weapon_state = { 0.0f };

		crosshairs_draw(player, NONE, hud_globals->defaults.default_weapon_hud.index, &weapon_state);
	}

	render_grenade_hud(player->local_player_index, player->unit_index);

	if (player->local_player_index != NONE)
	{
		get_hud_state(player->local_player_index)->last_weapon_index = weapon_index;
	}

	return;
}
