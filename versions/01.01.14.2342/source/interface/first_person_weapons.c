/*
FIRST_PERSON_WEAPONS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/predicted_resources.h"
#include "camera/director.h"
#include "cseries/errors.h"
#include "effects/effects.h"
#include "effects/particles.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\first_person_weapons.c"

#define FIRST_PERSON_WEAPON_FIRING_PUSH_BACK_VELOCITY 0.05f

enum
{
	_first_person_weapon_state_idle = 0,
	_first_person_weapon_state_overheating,
	_first_person_weapon_state_overheating_again,
	_first_person_weapon_state_overheated,
	_first_person_weapon_state_overcharged,
	_first_person_weapon_state_posing,
	_first_person_weapon_state_fire_1,
	_first_person_weapon_state_fire_2,
	_first_person_weapon_state_misfire_1,
	_first_person_weapon_state_misfire_2,
	_first_person_weapon_state_melee,
	_first_person_weapon_state_light_on,
	_first_person_weapon_state_light_off,
	_first_person_weapon_state_reload_empty,
	_first_person_weapon_state_reload_full,
	_first_person_weapon_state_enter,
	_first_person_weapon_state_exit_empty,
	_first_person_weapon_state_exit_full,
	_first_person_weapon_state_put_away,
	_first_person_weapon_state_ready,
	_first_person_weapon_state_throw_grenade,
	_first_person_weapon_state_throw_overheated,
	_first_person_weapon_state_o_h_exit,
	_first_person_weapon_state_o_h_s_enter,
	NUMBER_OF_FIRST_PERSON_WEAPON_STATES
};

enum
{
	_first_person_animation_idle = 0,
	_first_person_animation_posing,
	_first_person_animation_fire_1,
	_first_person_animation_moving,
	_first_person_animation_overlays,
	_first_person_animation_light_off,
	_first_person_animation_light_on,
	_first_person_animation_reload_empty,
	_first_person_animation_reload_full,
	_first_person_animation_overheated,
	_first_person_animation_ready,
	_first_person_animation_put_away,
	_first_person_animation_overcharged,
	_first_person_animation_melee,
	_first_person_animation_fire_2,
	_first_person_animation_overcharged_jitter,
	_first_person_animation_throw_grenade,
	_first_person_animation_ammunition,
	_first_person_animation_misfire_1,
	_first_person_animation_misfire_2,
	_first_person_animation_throw_overheated,
	_first_person_animation_overheating,
	_first_person_animation_overheating_again,
	_first_person_animation_enter,
	_first_person_animation_exit_empty,
	_first_person_animation_exit_full,
	_first_person_animation_o_h_exit,
	_first_person_animation_o_h_s_enter,
	NUMBER_OF_FIRST_PERSON_ANIMATIONS
};

enum
{
	_first_person_overlay_frame_moving_front = 0,
	_first_person_overlay_frame_moving_back,
	_first_person_overlay_frame_moving_left,
	_first_person_overlay_frame_moving_right,
	_first_person_overlay_frame_turning_up,
	_first_person_overlay_frame_turning_down,
	_first_person_overlay_frame_turning_left,
	_first_person_overlay_frame_turning_right,
	_first_person_overlay_frame_firing_push_back,
	NUMBER_OF_FIRST_PERSON_WEAPON_OVERLAY_FRAMES
};

enum
{
	_weapon_type_shotgun = 1,
	_weapon_type_needler,
	_weapon_type_plasma_pistol
};

enum
{
	_shotgun_reload_type_first_round = 0,
	_shotgun_reload_type_last_round,
	_shotgun_reload_type_first_and_last_round
};

enum
{
	_weapon_overheated_bit = 0,
	_weapon_overheated_exit_bit
};

enum
{
	FIRST_PERSON_WEAPON_FIRING_INTERPOLATION_FRAMES = 3,
	FIRST_PERSON_WEAPON_INTERPOLATION_FRAMES = 6,
	FIRST_PERSON_WEAPON_RELOAD_SETTLE_TICKS = 44,
	FIRST_PERSON_WEAPON_PREDICTION_TICKS = 30
};

/* ---------- types */

struct animation_state_continuous
{
	short index;
	real frame_index;
};

struct first_person_weapon
{
	boolean visible;
	long unit_index;
	long weapon_index;
	short state;
	short ticks_until_pose;
	short ticks_idle;
	short ticks_until_predict;
	short overlay_animation_index;
	struct animation_state state_animation;
	struct animation_state moving_animation;
	struct animation_state_continuous overcharged_jitter_animation;
	real firing_push_back;
	real firing_push_back_velocity;
	real_vector2d position;
	real_vector2d position_velocity;
	real_vector2d turning;
	real_vector2d turning_velocity;
	boolean rendered;
	real_vector3d render_forward;
	real_euler_angles2d render_facing;
	real_euler_angles2d last_render_facing;
	real_point3d render_position;
	real_point3d last_render_position;
	short interpolation_frame_index;
	short interpolation_frame_count;
	real_orientation node_orientations[MAXIMUM_NODES_PER_MODEL];
	real_orientation original_node_orientations[MAXIMUM_NODES_PER_MODEL];
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_MODEL];
	boolean weapon_node_remapping_table_valid;
	short weapon_node_remapping_table[MAXIMUM_NODES_PER_MODEL];
	boolean hands_node_remapping_table_valid;
	short hands_node_remapping_table[MAXIMUM_NODES_PER_MODEL];
	boolean shotgun_empty;
	short shotgun_shells_to_reload;
	short shotgun_reload_type;
	long current_sound_index;
	short current_sound_state;
};

/* ---------- prototypes */

static long first_person_weapon_state_from_weapon_message(short message_type);
static long first_person_animation_type_from_weapon_state(short state);
static void weapon_play_first_person_weapon_sound(long weapon_index, short message_type);
static struct first_person_weapon *first_person_weapon_get(short local_player_index);
static void first_person_weapon_set_visibility(short local_player_index, boolean visible);
static void model_remap_node_matrices_to_match_animation_graph(long model_index, real_matrix4x3 *model_node_matrices, long animation_graph_index, real_matrix4x3 const *animation_graph_node_matrices, short const *node_remapping_table);
static boolean model_build_remapping_table_for_animation_graph(long model_index, long animation_graph_index, short *node_remapping_table);
static short first_person_weapon_index_from_weapon_index(long weapon_index);
static short first_person_weapon_index_from_unit_index(long unit_index);
static void first_person_weapon_predict(short local_player_index);
static void first_person_weapon_start_interpolation(short local_player_index, short frame_count);
static void first_person_weapon_build_node_matrices(short local_player_index);
static void first_person_weapon_set_state(short local_player_index, short state, boolean reset_sounds);
static void first_person_weapon_switch_weapons(short local_player_index);
static void first_person_weapon_new_unit(short local_player_index, long unit_index);
static void first_person_weapon_message(short local_player_index, short message_type);
static void first_person_weapon_next_state(short local_player_index);
static void first_person_weapon_update(short local_player_index);

/* ---------- globals */

static struct first_person_weapon *first_person_weapons;

/* ---------- public code */

short animation_update_render_only(long animation_graph_index, struct animation_state *state, long *triggered_sound_index)
{
	return animation_update_internal(animation_update_kind_render_only, animation_graph_index, state, triggered_sound_index);
}

void first_person_weapons_initialize(void)
{
	first_person_weapons = (struct first_person_weapon *)game_state_malloc("first person weapons", NULL, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS * sizeof(struct first_person_weapon));
	match_assert(THIS_FILE, 240, first_person_weapons);
}

void first_person_weapons_dispose(void)
{
}

void first_person_weapons_initialize_for_new_map(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		csmemset(&first_person_weapons[local_player_index], 0, sizeof(struct first_person_weapon));
		first_person_weapons[local_player_index].unit_index = NONE;
		first_person_weapons[local_player_index].current_sound_index = NONE;
		first_person_weapons[local_player_index].current_sound_state = NONE;
	}
}

void first_person_weapons_dispose_from_old_map(void)
{
}

void first_person_weapon_draw(void)
{
	if (render.local_player_index != NONE)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(render.local_player_index);

		if (local_player_get_player_index(render.local_player_index) != NONE)
		{
			long unit_index = player_get(local_player_get_player_index(render.local_player_index))->unit_index;

			if (unit_index != NONE &&
				first_person_weapon->visible &&
				first_person_weapon->unit_index != NONE &&
				first_person_weapon->weapon_index != NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);
				struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
				struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

				if (definition->weapon.interface_definition.first_person_animations.index != NONE)
				{
					struct game_globals_first_person_interface *first_person_interface = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->first_person_interface, 0, struct game_globals_first_person_interface);
					struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);
					struct render_lighting *lighting = object_get_cached_render_lighting(unit_index, REAL_MAX);
					struct render_model_effect effect;
					real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_MODEL];

					effect.modifier_shader = NULL;

					if (TEST_FLAG(unit->unit.flags, 4) || unit->unit.active_camouflage > 0.0f)
					{
						effect.type = 1;
						effect.intensity = unit->unit.active_camouflage;
						effect.parameter = unit->unit.active_camouflage_super_amount;
						effect.source_object_index = unit_index;
						effect.source_object_centroid = render.camera.position;
					}
					else
					{
						effect.type = 0;
					}

					if (first_person_weapon->weapon_node_remapping_table_valid && definition->weapon.interface_definition.first_person_model.index != NONE)
					{
						model_remap_node_matrices_to_match_animation_graph(definition->weapon.interface_definition.first_person_model.index,
							node_matrices,
							definition->weapon.interface_definition.first_person_animations.index,
							first_person_weapon->node_matrices,
							first_person_weapon->weapon_node_remapping_table);
						render_model(definition->weapon.interface_definition.first_person_model.index, 0, node_matrices, 0,
							weapon->object.outgoing_change_colors, weapon->object.outgoing_function_values, lighting, &render.camera.position, 0,
							&effect, first_person_weapon->weapon_index, 0, FLAG(3));
					}

					if (first_person_weapon->hands_node_remapping_table_valid && first_person_interface->hands.index != NONE)
					{
						model_remap_node_matrices_to_match_animation_graph(first_person_interface->hands.index,
							node_matrices,
							definition->weapon.interface_definition.first_person_animations.index,
							first_person_weapon->node_matrices,
							first_person_weapon->hands_node_remapping_table);
						render_model(first_person_interface->hands.index, 0, node_matrices, 0,
							unit->object.outgoing_change_colors, unit->object.outgoing_function_values, lighting, &render.camera.position, 0,
							&effect, first_person_weapon->weapon_index, 0, FLAG(3));
					}
				}
			}
		}
	}
}

long first_person_weapon_get_local_index(long weapon_index)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);

		if (first_person_weapon->weapon_index == weapon_index && first_person_weapon->visible)
		{
			break;
		}
	}

	return local_player_index == MAXIMUM_NUMBER_OF_LOCAL_PLAYERS ? NONE : local_player_index;
}

short first_person_weapon_get_marker_by_name(long weapon_index, char const *name, struct object_marker *markers, short maximum_marker_count)
{
	short marker_count = 0;
	struct weapon_datum *weapon = weapon_try_and_get(weapon_index);

	if (weapon)
	{
		short local_player_index = first_person_weapon_index_from_weapon_index(weapon_index);

		if (local_player_index != NONE && director_get_perspective(local_player_index) == _director_perspective_first_person)
		{
			struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);
			struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

			if (first_person_weapon->weapon_node_remapping_table_valid &&
				definition->weapon.interface_definition.first_person_model.index != NONE &&
				definition->weapon.interface_definition.first_person_animations.index != NONE)
			{
				marker_count = model_get_marker_by_name(definition->weapon.interface_definition.first_person_model.index,
					name,
					NULL,
					first_person_weapon->weapon_node_remapping_table,
					(short)((struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index))->nodes.count,
					first_person_weapon->node_matrices,
					FALSE,
					markers,
					maximum_marker_count);
			}
		}
	}

	return marker_count;
}

void first_person_weapon_center_flashlight(long unit_index, real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	short local_player_index = first_person_weapon_index_from_unit_index(unit_index);

	if (local_player_index != NONE)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);

		if (first_person_weapon->visible)
		{
			struct object_marker marker;

			if (first_person_weapon_get_marker_by_name(first_person_weapon->weapon_index, "flashlight", &marker, 1) > 0)
			{
				point_from_line3d(&marker.matrix.position, &marker.matrix.forward, -0.5f, position);
				*forward = marker.matrix.forward;
				*up = marker.matrix.up;
			}
		}
	}
}

boolean first_person_weapon_adjust_light(long weapon_index, char const *marker_name, real_point3d *position, real_vector3d *forward, real_vector3d *up)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct unit_datum *unit = unit_get(weapon->object.parent_object_index);
	boolean adjusted = FALSE;

	if (unit->unit.player_index != NONE)
	{
		struct player_datum *player = player_get(unit->unit.player_index);

		if (player->local_player_index != NONE && player->local_player_index == render.local_player_index)
		{
			if (first_person_weapon_get(player->local_player_index)->visible)
			{
				struct object_marker marker;

				if (first_person_weapon_get_marker_by_name(weapon_index, marker_name, &marker, 1) > 0)
				{
					*position = marker.matrix.position;
					*forward = marker.matrix.forward;
					*up = marker.matrix.up;
					adjusted = TRUE;
				}
			}
		}
	}

	return adjusted;
}

real_matrix4x3 *first_person_weapon_get_node_matrix(short local_player_index, short node_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);
	struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);

	match_assert(THIS_FILE, 718, node_index>=0 && node_index<animation_graph->nodes.count);

	return &first_person_weapon->node_matrices[node_index];
}

void first_person_weapon_render_update(void)
{
	if (render.local_player_index != NONE)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(render.local_player_index);

		if (first_person_weapon->unit_index != NONE && first_person_weapon->weapon_index != NONE)
		{
			boolean visible = director_get_perspective(render.local_player_index) == _director_perspective_first_person &&
				player_control_get_zoom_level(render.local_player_index) == NONE;

			first_person_weapon_set_visibility(render.local_player_index, visible);

			if (first_person_weapon->visible)
			{
				first_person_weapon_build_node_matrices(render.local_player_index);
			}
		}
	}
}

short first_person_weapon_get_marker_by_name_render(long weapon_index, char const *name, struct object_marker *markers, short maximum_marker_count)
{
	if (render.local_player_index == first_person_weapon_index_from_weapon_index(weapon_index))
	{
		return first_person_weapon_get_marker_by_name(weapon_index, name, markers, maximum_marker_count);
	}

	return 0;
}

void first_person_weapon_message_from_unit(long unit_index, short message_type)
{
	short local_player_index = first_person_weapon_index_from_unit_index(unit_index);

	first_person_weapon_message(local_player_index, message_type);

	if (local_player_index == NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->unit.current_weapon_index != NONE)
		{
			weapon_play_first_person_weapon_sound(unit->unit.current_weapon_index, message_type);
		}
	}
}

void first_person_weapon_message_from_weapon(long weapon_index, short message_type)
{
	short local_player_index = first_person_weapon_index_from_weapon_index(weapon_index);

	first_person_weapon_message(local_player_index, message_type);

	if (local_player_index == NONE)
	{
		weapon_play_first_person_weapon_sound(weapon_index, message_type);
	}
}

void first_person_weapons_update(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		long player_index = local_player_get_player_index(local_player_index);

		if (player_index != NONE)
		{
			struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);
			struct player_datum *player = player_get(player_index);

			if (first_person_weapon->unit_index != player->unit_index)
			{
				first_person_weapon_new_unit(local_player_index, player->unit_index);
			}

			if (first_person_weapon->weapon_index == NONE)
			{
				first_person_weapon_switch_weapons(local_player_index);
			}

			first_person_weapon_update(local_player_index);
		}
	}
}

/* ---------- private code */

static __forceinline short first_person_animation_get_index(struct animation_graph_first_person_weapon_animations *animations, short animation_type)
{
	return animation_type >= 0 && animation_type < animations->animations.count ?
		((short *)animations->animations.address)[animation_type] : NONE;
}

static __forceinline struct animation_graph_first_person_weapon_animations *first_person_animations_get(struct animation_graph *animation_graph)
{
	return animation_graph->first_person_weapon_animations.count == 0 ? NULL :
		TAG_BLOCK_GET_ELEMENT(&animation_graph->first_person_weapon_animations, 0, struct animation_graph_first_person_weapon_animations);
}

static __forceinline short animation_graph_find_node(struct animation_graph *animation_graph, char const *name)
{
	short node_index;

	for (node_index = 0; node_index < animation_graph->nodes.count; node_index++)
	{
		if (!csstrcmp(name, TAG_BLOCK_GET_ELEMENT(&animation_graph->nodes, node_index, struct animation_graph_node)->name))
		{
			return node_index;
		}
	}

	return NONE;
}

static long first_person_weapon_state_from_weapon_message(short message_type)
{
	switch (message_type)
	{
	case _first_person_weapon_message_primary_fire:
		return _first_person_weapon_state_fire_1;
	case _first_person_weapon_message_secondary_fire:
		return _first_person_weapon_state_fire_2;
	case _first_person_weapon_message_primary_misfire:
		return _first_person_weapon_state_misfire_1;
	case _first_person_weapon_message_secondary_misfire:
		return _first_person_weapon_state_misfire_2;
	case _first_person_weapon_message_melee:
		return _first_person_weapon_state_melee;
	case _first_person_weapon_message_light_on:
		return _first_person_weapon_state_light_on;
	case _first_person_weapon_message_light_off:
		return _first_person_weapon_state_light_off;
	case _first_person_weapon_message_reload_while_empty:
		return _first_person_weapon_state_reload_empty;
	case _first_person_weapon_message_reload_while_full:
		return _first_person_weapon_state_reload_full;
	case _first_person_weapon_message_put_away:
		return _first_person_weapon_state_put_away;
	case _first_person_weapon_message_ready:
		return _first_person_weapon_state_ready;
	case _first_person_weapon_message_charged:
		return _first_person_weapon_state_overcharged;
	case _first_person_weapon_message_overheating:
		return _first_person_weapon_state_overheating;
	case _first_person_weapon_message_throw_grenade:
		return _first_person_weapon_state_throw_grenade;
	case _first_person_weapon_message_overheating_super_recoil:
		return _first_person_weapon_state_o_h_s_enter;
	default:
		return NONE;
	}
}

static long first_person_animation_type_from_weapon_state(short state)
{
	switch (state)
	{
	case _first_person_weapon_state_idle:
		return _first_person_animation_idle;
	case _first_person_weapon_state_overheated:
		return _first_person_animation_overheated;
	case _first_person_weapon_state_overcharged:
		return _first_person_animation_overcharged;
	case _first_person_weapon_state_posing:
		return _first_person_animation_posing;
	case _first_person_weapon_state_fire_1:
		return _first_person_animation_fire_1;
	case _first_person_weapon_state_fire_2:
		return _first_person_animation_fire_2;
	case _first_person_weapon_state_misfire_1:
		return _first_person_animation_misfire_1;
	case _first_person_weapon_state_misfire_2:
		return _first_person_animation_misfire_2;
	case _first_person_weapon_state_melee:
		return _first_person_animation_melee;
	case _first_person_weapon_state_light_on:
		return _first_person_animation_light_off;
	case _first_person_weapon_state_light_off:
		return _first_person_animation_light_on;
	case _first_person_weapon_state_reload_empty:
		return _first_person_animation_reload_empty;
	case _first_person_weapon_state_reload_full:
		return _first_person_animation_reload_full;
	case _first_person_weapon_state_put_away:
		return _first_person_animation_put_away;
	case _first_person_weapon_state_ready:
		return _first_person_animation_ready;
	case _first_person_weapon_state_throw_grenade:
		return _first_person_animation_throw_grenade;
	case _first_person_weapon_state_throw_overheated:
		return _first_person_animation_throw_overheated;
	case _first_person_weapon_state_overheating:
		return _first_person_animation_overheating;
	case _first_person_weapon_state_overheating_again:
		return _first_person_animation_overheating_again;
	case _first_person_weapon_state_enter:
		return _first_person_animation_enter;
	case _first_person_weapon_state_exit_empty:
		return _first_person_animation_exit_empty;
	case _first_person_weapon_state_exit_full:
		return _first_person_animation_exit_full;
	case _first_person_weapon_state_o_h_exit:
		return _first_person_animation_o_h_exit;
	case _first_person_weapon_state_o_h_s_enter:
		return _first_person_animation_o_h_s_enter;
	default:
		return NONE;
	}
}

static void weapon_play_first_person_weapon_sound(long weapon_index, short message_type)
{
	if (weapon_index != NONE && message_type != NONE && weapon_try_and_get(weapon_index))
	{
		struct weapon_datum *weapon = weapon_get(weapon_index);
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

		if (definition->weapon.interface_definition.first_person_animations.index != NONE)
		{
			short state = first_person_weapon_state_from_weapon_message(message_type);

			if (state != NONE)
			{
				short animation_type = first_person_animation_type_from_weapon_state(state);

				if (animation_type != NONE)
				{
					struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);
					short animation_index = first_person_animation_get_index(first_person_animations_get(animation_graph), animation_type);

					if (animation_index != NONE)
					{
						struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

						if (animation->sound_index != NONE)
						{
							long sound_definition_index = TAG_BLOCK_GET_ELEMENT(&animation_graph->sound_references, animation->sound_index, struct animation_graph_sound_reference)->sound.index;

							if (sound_definition_index != NONE)
							{
								object_impulse_sound_new(weapon_index, sound_definition_index, NONE, global_origin3d, global_forward3d, 1.0f);
							}
						}
					}
				}
			}
		}
	}
}

static struct first_person_weapon *first_person_weapon_get(short local_player_index)
{
	match_assert(THIS_FILE, 1433, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	return &first_person_weapons[local_player_index];
}

static void first_person_weapon_set_visibility(short local_player_index, boolean visible)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);

	if (visible != first_person_weapon->visible)
	{
		if (visible)
		{
			match_assert(THIS_FILE, 1555, first_person_weapon->weapon_index!=NONE);
			effects_start_on_first_person_weapon(local_player_index, first_person_weapon->weapon_index);
		}
		else
		{
			effects_stop_on_first_person_weapon(local_player_index);
			particles_stop_on_first_person_weapon(local_player_index);
		}

		first_person_weapon->visible = visible;
	}
}

static void model_remap_node_matrices_to_match_animation_graph(long model_index, real_matrix4x3 *model_node_matrices, long animation_graph_index, real_matrix4x3 const *animation_graph_node_matrices, short const *node_remapping_table)
{
	struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, model_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, animation_graph_index);
	short node_index;

	for (node_index = 0; node_index < model->nodes.count; node_index++)
	{
		short animation_graph_node_index = node_remapping_table[node_index];

		match_assert(THIS_FILE, 1587, animation_graph_node_index>=0 && animation_graph_node_index<animation_graph->nodes.count);

		model_node_matrices[node_index] = animation_graph_node_matrices[animation_graph_node_index];
	}
}

static boolean model_build_remapping_table_for_animation_graph(long model_index, long animation_graph_index, short *node_remapping_table)
{
	struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, model_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, animation_graph_index);
	boolean success = TRUE;
	short node_index;
	struct tag_block *nodes = &model->nodes;

	for (node_index = 0; node_index < nodes->count; node_index++)
	{
		struct model_node *node = TAG_BLOCK_GET_ELEMENT(nodes, node_index, struct model_node);
		short found_index = animation_graph_find_node(animation_graph, node->name);

		if (found_index != NONE)
		{
			node_remapping_table[node_index] = found_index;
		}
		else
		{
			success = FALSE;
		}
	}

	return success;
}

static short first_person_weapon_index_from_weapon_index(long weapon_index)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		long player_index = local_player_get_player_index(local_player_index);

		if (player_index != NONE)
		{
			long unit_index = player_get(player_index)->unit_index;

			if (unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);

				if (unit->unit.current_weapon_index != NONE && weapon_index == unit->unit.weapon_object_indices[unit->unit.current_weapon_index])
				{
					return local_player_index;
				}
			}
		}
	}

	return NONE;
}

static short first_person_weapon_index_from_unit_index(long unit_index)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		long player_index = local_player_get_player_index(local_player_index);

		if (player_index != NONE && player_get(player_index)->unit_index == unit_index)
		{
			return local_player_index;
		}
	}

	return NONE;
}

static void first_person_weapon_predict(short local_player_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);

	if (first_person_weapon->weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

		predicted_resources_precache(&definition->weapon.predicted_resources);
	}

	first_person_weapon->ticks_until_predict = FIRST_PERSON_WEAPON_PREDICTION_TICKS;
}

static void first_person_weapon_start_interpolation(short local_player_index, short frame_count)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);
	struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);

	csmemcpy(first_person_weapon->original_node_orientations, first_person_weapon->node_orientations, animation_graph->nodes.count * sizeof(real_orientation));

	if (frame_count >= first_person_weapon->interpolation_frame_count - first_person_weapon->interpolation_frame_index)
	{
		first_person_weapon->interpolation_frame_index = 0;
		first_person_weapon->interpolation_frame_count = frame_count;
	}
}

static void first_person_weapon_build_node_matrices(short local_player_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);

	if (!first_person_weapon->rendered)
	{
		euler_angles2d_from_vector3d(&first_person_weapon->render_facing, &render.camera.forward);
		first_person_weapon->render_position = render.camera.position;
	}

	first_person_weapon->last_render_facing = first_person_weapon->render_facing;
	first_person_weapon->last_render_position = first_person_weapon->render_position;
	euler_angles2d_from_vector3d(&first_person_weapon->render_facing, &render.camera.forward);
	first_person_weapon->render_position = render.camera.position;
	first_person_weapon->render_forward = render.camera.forward;
	first_person_weapon->rendered = TRUE;

	if (first_person_weapon->weapon_index != NONE && !weapon_try_and_get(first_person_weapon->weapon_index))
	{
		error(_error_log, "local player %d, weapon (0x%x), deleted unexpectedly", local_player_index, first_person_weapon->weapon_index);
		first_person_weapon->weapon_index = NONE;
	}

	if (first_person_weapon->weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
		struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, definition->weapon.interface_definition.first_person_model.index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);
		struct animation_graph_first_person_weapon_animations *animations = first_person_animations_get(animation_graph);

		if (animations)
		{
			short animation_index;

			if (first_person_weapon->state_animation.index != NONE)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, first_person_weapon->state_animation.index, struct animation);

				animation_get_node_orientations(NULL,
					animation,
					first_person_weapon->state_animation.frame_index,
					first_person_weapon->node_orientations);
			}
			else
			{
				match_halt(THIS_FILE, 1294);
				model_get_node_orientations(model, first_person_weapon->node_orientations);
			}

			animation_index = first_person_animation_get_index(animations, _first_person_animation_ammunition);

			if (animation_index != NONE)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

				if (definition->weapon.weapon_type == _weapon_type_needler &&
					(first_person_weapons->state == _first_person_weapon_state_reload_empty || first_person_weapons->state == _first_person_weapon_state_reload_full))
				{
					short rounds_loaded = weapon->weapon.magazines[0].rounds_loaded;
					short ticks = weapon->weapon.magazines[0].original_time - weapon->weapon.magazines[0].state_timer;

					if (ticks >= FIRST_PERSON_WEAPON_RELOAD_SETTLE_TICKS)
					{
						struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, 0, struct weapon_magazine_definition);
						real fraction = MIN((ticks - FIRST_PERSON_WEAPON_RELOAD_SETTLE_TICKS) * 0.2f, 1.0f);
						short new_rounds_loaded = MIN(weapon->weapon.magazines[0].rounds_total, magazine_definition->rounds_loaded_maximum);

						rounds_loaded += (short)((new_rounds_loaded - rounds_loaded) * fraction);
					}

					overlay_animation_apply(animation, rounds_loaded, first_person_weapon->node_orientations);
				}
				else if (weapon->weapon.magazines[0].rounds_loaded < animation->frame_count)
				{
					overlay_animation_apply(animation, (word)weapon->weapon.magazines[0].rounds_loaded, first_person_weapon->node_orientations);
				}
			}

			if (first_person_weapon->moving_animation.index != NONE)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, first_person_weapon->moving_animation.index, struct animation);

				overlay_animation_apply(animation,
					first_person_weapon->moving_animation.frame_index,
					first_person_weapon->node_orientations);
			}

			if (first_person_weapon->overcharged_jitter_animation.index != NONE)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, first_person_weapon->overcharged_jitter_animation.index, struct animation);

				overlay_animation_apply_continuous_scaled(animation,
					first_person_weapon->overcharged_jitter_animation.frame_index,
					weapon->weapon.overcharged + 0.5f,
					first_person_weapon->node_orientations);
			}

			animation_index = first_person_animation_get_index(animations, _first_person_animation_overlays);

			if (animation_index != NONE)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

				if (animation->frame_count >= NUMBER_OF_FIRST_PERSON_WEAPON_OVERLAY_FRAMES)
				{
					if (first_person_weapon->position.i > 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_moving_front, first_person_weapon->position.i, first_person_weapon->node_orientations);
					}
					else if (first_person_weapon->position.i < 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_moving_back, -first_person_weapon->position.i, first_person_weapon->node_orientations);
					}

					if (first_person_weapon->position.j > 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_moving_right, first_person_weapon->position.j, first_person_weapon->node_orientations);
					}
					else if (first_person_weapon->position.j < 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_moving_left, -first_person_weapon->position.j, first_person_weapon->node_orientations);
					}

					if (first_person_weapon->turning.i > 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_turning_up, first_person_weapon->turning.i, first_person_weapon->node_orientations);
					}
					else if (first_person_weapon->turning.i < 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_turning_down, -first_person_weapon->turning.i, first_person_weapon->node_orientations);
					}

					if (first_person_weapon->turning.j > 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_turning_right, first_person_weapon->turning.j, first_person_weapon->node_orientations);
					}
					else if (first_person_weapon->turning.j < 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_turning_left, -first_person_weapon->turning.j, first_person_weapon->node_orientations);
					}

					if (first_person_weapon->firing_push_back > 0.0f)
					{
						overlay_animation_apply_scaled(animation, _first_person_overlay_frame_firing_push_back, first_person_weapon->firing_push_back, first_person_weapon->node_orientations);
					}
				}
			}

			if (first_person_weapon->interpolation_frame_count > 0)
			{
				interpolate_node_orientations((word)animation_graph->nodes.count,
					first_person_weapon->original_node_orientations,
					first_person_weapon->node_orientations,
					first_person_weapon->interpolation_frame_index,
					first_person_weapon->interpolation_frame_count);
			}
		}

		animation_graph_node_matrices_from_orientations(definition->weapon.interface_definition.first_person_animations.index,
			first_person_weapon->node_matrices,
			first_person_weapon->node_orientations,
			&render.camera.position,
			&render.camera.forward,
			&render.camera.up);
	}
}

static void first_person_weapon_set_state(short local_player_index, short state, boolean reset_sounds)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);

	if (first_person_weapon->weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);

		if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
		{
			switch (state)
			{
			case _first_person_weapon_state_throw_grenade:
				state = _first_person_weapon_state_throw_overheated;
				break;
			case _first_person_weapon_state_ready:
				state = _first_person_weapon_state_overheating_again;
				break;
			}
		}
	}

	switch (state)
	{
	case _first_person_weapon_state_ready:
		if (first_person_weapon->state == _first_person_weapon_state_ready)
		{
			state = NONE;
		}
		break;

	case _first_person_weapon_state_light_on:
	case _first_person_weapon_state_light_off:
		if (first_person_weapon->state != _first_person_weapon_state_idle && first_person_weapon->state != _first_person_weapon_state_posing)
		{
			state = NONE;
		}
		break;

	case _first_person_weapon_state_fire_1:
	case _first_person_weapon_state_fire_2:
	case _first_person_weapon_state_misfire_1:
	case _first_person_weapon_state_misfire_2:
		if (first_person_weapon->state != _first_person_weapon_state_idle &&
			first_person_weapon->state != _first_person_weapon_state_posing &&
			first_person_weapon->state != _first_person_weapon_state_fire_1 &&
			first_person_weapon->state != _first_person_weapon_state_overcharged &&
			first_person_weapon->state != _first_person_weapon_state_enter &&
			first_person_weapon->state != _first_person_weapon_state_o_h_exit &&
			first_person_weapon->state != _first_person_weapon_state_exit_empty &&
			first_person_weapon->state != _first_person_weapon_state_exit_full &&
			first_person_weapon->state != _first_person_weapon_state_reload_empty &&
			first_person_weapon->state != _first_person_weapon_state_reload_full)
		{
			state = NONE;
		}
		break;
	}

	if (state != NONE && first_person_weapon->weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
		short animation_type;
		short interpolation_frames;

		if (definition->weapon.weapon_type == _weapon_type_plasma_pistol && state == _first_person_weapon_state_overheated && !TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
		{
			state = _first_person_weapon_state_idle;
		}

		animation_type = first_person_animation_type_from_weapon_state(state);

		if (definition->weapon.weapon_type == _weapon_type_shotgun && first_person_weapon->state == _first_person_weapon_state_exit_empty)
		{
			interpolation_frames = 0;
		}
		else
		{
			switch (state)
			{
			case _first_person_weapon_state_melee:
			case _first_person_weapon_state_ready:
			case _first_person_weapon_state_overheated:
				interpolation_frames = 0;
				break;
			case _first_person_weapon_state_fire_1:
			case _first_person_weapon_state_fire_2:
			case _first_person_weapon_state_misfire_1:
			case _first_person_weapon_state_misfire_2:
				interpolation_frames = FIRST_PERSON_WEAPON_FIRING_INTERPOLATION_FRAMES;
				break;
			default:
				interpolation_frames = FIRST_PERSON_WEAPON_INTERPOLATION_FRAMES;
				break;
			}
		}

		if (first_person_weapon->unit_index != NONE && first_person_weapon->weapon_index != NONE)
		{
			struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
			struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);
			struct animation_graph_first_person_weapon_animations *animations = first_person_animations_get(animation_graph);

			if (animations)
			{
				short animation_index = first_person_animation_get_index(animations, animation_type);

				if (animation_index != NONE)
				{
					if (reset_sounds && first_person_weapon->current_sound_index != NONE && first_person_weapon->current_sound_state != _first_person_weapon_state_overheating)
					{
						sound_stop_impulse(first_person_weapon->current_sound_index);
						first_person_weapon->current_sound_index = NONE;
						first_person_weapon->current_sound_state = NONE;
					}

					if (interpolation_frames > 0)
					{
						first_person_weapon_start_interpolation(local_player_index, interpolation_frames);
					}

					first_person_weapon->state = state;
					first_person_weapon->state_animation.index = animation_index;
					first_person_weapon->state_animation.frame_index = 0;
				}
			}
		}
	}
}

static void first_person_weapon_switch_weapons(short local_player_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);
	boolean was_visible = first_person_weapon->visible;

	first_person_weapon->weapon_index = NONE;

	if (was_visible)
	{
		first_person_weapon_set_visibility(local_player_index, FALSE);
	}

	if (first_person_weapon->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(first_person_weapon->unit_index);
		long weapon_index = unit_inventory_get_weapon(first_person_weapon->unit_index, unit->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			struct weapon_datum *weapon = weapon_get(weapon_index);
			struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

			if (definition->weapon.interface_definition.first_person_model.index != NONE && definition->weapon.interface_definition.first_person_animations.index != NONE)
			{
				struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);
				struct animation_graph_first_person_weapon_animations *animations = first_person_animations_get(animation_graph);

				if (animations)
				{
					short animation_index;
					struct game_globals_first_person_interface *first_person_interface;

					first_person_weapon->overlay_animation_index = NONE;
					animation_index = first_person_animation_get_index(animations, _first_person_animation_overlays);

					if (animation_index != NONE &&
						TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation)->frame_count >= NUMBER_OF_FIRST_PERSON_WEAPON_OVERLAY_FRAMES)
					{
						first_person_weapon->overlay_animation_index = animation_index;
					}

					first_person_interface = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->first_person_interface, 0, struct game_globals_first_person_interface);

					if (first_person_interface->hands.index != NONE)
					{
						first_person_weapon->hands_node_remapping_table_valid = model_build_remapping_table_for_animation_graph(first_person_interface->hands.index,
							definition->weapon.interface_definition.first_person_animations.index,
							first_person_weapon->hands_node_remapping_table);
					}

					first_person_weapon->weapon_node_remapping_table_valid = model_build_remapping_table_for_animation_graph(definition->weapon.interface_definition.first_person_model.index,
						definition->weapon.interface_definition.first_person_animations.index,
						first_person_weapon->weapon_node_remapping_table);

					if (first_person_weapon->weapon_node_remapping_table_valid && first_person_weapon->hands_node_remapping_table_valid)
					{
						first_person_weapon->weapon_index = weapon_index;
						first_person_weapon->state = NONE;
						first_person_weapon->state_animation.index = NONE;
						first_person_weapon->moving_animation.index = NONE;
						first_person_weapon->overcharged_jitter_animation.index = NONE;
						first_person_weapon->firing_push_back = 0.0f;
						first_person_weapon->firing_push_back_velocity = 0.0f;
						first_person_weapon->ticks_idle = 0;
						first_person_weapon->current_sound_index = NONE;
						first_person_weapon->current_sound_state = NONE;
						first_person_weapon_set_state(local_player_index, _first_person_weapon_state_idle, TRUE);
						first_person_weapon->interpolation_frame_count = 0;

						if (was_visible)
						{
							first_person_weapon_set_visibility(local_player_index, TRUE);
						}
					}
				}
			}
		}
	}

	first_person_weapon_predict(local_player_index);
}

static void first_person_weapon_new_unit(short local_player_index, long unit_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);

	first_person_weapon->rendered = FALSE;
	first_person_weapon->unit_index = unit_index;
	first_person_weapon_switch_weapons(local_player_index);
}

static void first_person_weapon_message(short local_player_index, short message_type)
{
	if (local_player_index != NONE)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);
		short new_state = NONE;

		switch (message_type)
		{
		case _first_person_weapon_message_drop:
			first_person_weapon->weapon_index = NONE;
			break;
		case _first_person_weapon_message_ready:
			first_person_weapon_switch_weapons(local_player_index);
			break;
		case _first_person_weapon_message_primary_fire:
			first_person_weapon->firing_push_back_velocity += FIRST_PERSON_WEAPON_FIRING_PUSH_BACK_VELOCITY;
			break;
		case _first_person_weapon_message_reload_while_empty:
		case _first_person_weapon_message_reload_while_full:
			player_control_unzoom(first_person_weapon->unit_index);
			break;
		}

		if (first_person_weapon->weapon_index != NONE)
		{
			struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);

			if (weapon->definition_index != NONE)
			{
				struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

				switch (definition->weapon.weapon_type)
				{
				case _weapon_type_shotgun:
					if (message_type == _first_person_weapon_message_reload_while_empty || message_type == _first_person_weapon_message_reload_while_full)
					{
						struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, 0, struct weapon_magazine_definition);
						short rounds_loaded = weapon->weapon.magazines[0].rounds_loaded;
						short rounds_total = weapon->weapon.magazines[0].rounds_total;

						if (first_person_weapon->state != _first_person_weapon_state_enter &&
							first_person_weapon->state != _first_person_weapon_state_o_h_exit &&
							first_person_weapon->state != _first_person_weapon_state_exit_empty &&
							first_person_weapon->state != _first_person_weapon_state_exit_full &&
							first_person_weapon->state != _first_person_weapon_state_reload_empty &&
							first_person_weapon->state != _first_person_weapon_state_reload_full &&
							!weapon->weapon.magazines[0].state)
						{
							first_person_weapon->shotgun_shells_to_reload = MIN(magazine_definition->rounds_loaded_maximum - rounds_loaded, rounds_total);
							first_person_weapon->shotgun_empty = rounds_loaded == 0;
							first_person_weapon->shotgun_reload_type = first_person_weapon->shotgun_shells_to_reload == 1 ? _shotgun_reload_type_first_and_last_round : _shotgun_reload_type_first_round;
						}
						else if (MIN(magazine_definition->rounds_loaded_maximum - rounds_loaded, rounds_total) == 1)
						{
							first_person_weapon->shotgun_reload_type = _shotgun_reload_type_last_round;
						}
						else
						{
							first_person_weapon->shotgun_reload_type = NONE;
						}

						switch (first_person_weapon->shotgun_reload_type)
						{
						case _shotgun_reload_type_first_round:
						case _shotgun_reload_type_first_and_last_round:
							new_state = _first_person_weapon_state_enter;
							break;
						case NONE:
							new_state = _first_person_weapon_state_reload_empty;
							break;
						}
					}
					break;
				}
			}
		}

		if (new_state == NONE)
		{
			new_state = first_person_weapon_state_from_weapon_message(message_type);
		}

		if (new_state != NONE)
		{
			first_person_weapon_set_state(local_player_index, new_state, TRUE);
		}

		switch (message_type)
		{
		case _first_person_weapon_message_ready:
			first_person_weapon->interpolation_frame_count = 0;
			break;
		}
	}
}

static void first_person_weapon_next_state(short local_player_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);
	short new_state = NONE;

	switch (first_person_weapon->state)
	{
	case _first_person_weapon_state_idle:
	case _first_person_weapon_state_posing:
	case _first_person_weapon_state_fire_1:
	case _first_person_weapon_state_fire_2:
	case _first_person_weapon_state_misfire_1:
	case _first_person_weapon_state_misfire_2:
	case _first_person_weapon_state_melee:
	case _first_person_weapon_state_light_on:
	case _first_person_weapon_state_light_off:
	case _first_person_weapon_state_ready:
	case _first_person_weapon_state_throw_grenade:
	case _first_person_weapon_state_o_h_exit:
		new_state = _first_person_weapon_state_idle;
		break;

	case _first_person_weapon_state_overheating:
	case _first_person_weapon_state_overheating_again:
	case _first_person_weapon_state_throw_overheated:
	case _first_person_weapon_state_o_h_s_enter:
		new_state = _first_person_weapon_state_overheated;
		break;

	case _first_person_weapon_state_put_away:
		first_person_weapon->state_animation.frame_index--;
		break;

	case _first_person_weapon_state_enter:
		{
			struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
			struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

			if (definition->weapon.weapon_type == _weapon_type_shotgun && first_person_weapon->shotgun_reload_type == _shotgun_reload_type_first_and_last_round)
			{
				new_state = first_person_weapon->shotgun_empty ? _first_person_weapon_state_exit_empty : _first_person_weapon_state_exit_full;
			}
			else
			{
				new_state = _first_person_weapon_state_idle;
			}
		}
		break;

	case _first_person_weapon_state_reload_empty:
	case _first_person_weapon_state_reload_full:
		{
			struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
			struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

			if (definition->weapon.weapon_type == _weapon_type_shotgun)
			{
				if (first_person_weapon->shotgun_reload_type != _shotgun_reload_type_first_round && first_person_weapon->shotgun_reload_type != NONE)
				{
					match_assert(THIS_FILE, 799, first_person_weapon->shotgun_reload_type == _shotgun_reload_type_first_and_last_round || first_person_weapon->shotgun_reload_type == _shotgun_reload_type_last_round);
					new_state = first_person_weapon->shotgun_empty ? _first_person_weapon_state_exit_empty : _first_person_weapon_state_exit_full;
				}
				else
				{
					new_state = _first_person_weapon_state_idle;
				}
			}
			else
			{
				new_state = _first_person_weapon_state_idle;
			}
		}
		break;

	case _first_person_weapon_state_exit_empty:
	case _first_person_weapon_state_exit_full:
		new_state = _first_person_weapon_state_idle;
		break;
	}

	if (new_state != NONE)
	{
		first_person_weapon_set_state(local_player_index, new_state, FALSE);
	}
}

static void first_person_weapon_update(short local_player_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(local_player_index);

	if (first_person_weapon->weapon_index != NONE && !weapon_try_and_get(first_person_weapon->weapon_index))
	{
		error(_error_log, "local player %d, weapon (0x%x), deleted unexpectedly", local_player_index, first_person_weapon->weapon_index);
		first_person_weapon->weapon_index = NONE;
	}

	if (first_person_weapon->unit_index != NONE && first_person_weapon->weapon_index != NONE)
	{
		struct unit_datum *unit = unit_get(first_person_weapon->unit_index);
		struct weapon_datum *weapon = weapon_get(first_person_weapon->weapon_index);
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
		struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, definition->weapon.interface_definition.first_person_model.index);
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);

		if (first_person_weapon->state == _first_person_weapon_state_overheated || first_person_weapon->state == _first_person_weapon_state_overheating)
		{
			if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_exit_bit))
			{
				first_person_weapon_set_state(local_player_index, _first_person_weapon_state_o_h_exit, TRUE);
			}

			if (!TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
			{
				first_person_weapon_set_state(local_player_index, _first_person_weapon_state_idle, TRUE);
			}
		}

		{
			long sound_definition_index;
			short animation_result = animation_update_render_only(definition->weapon.interface_definition.first_person_animations.index,
				&first_person_weapon->state_animation, &sound_definition_index);

			if (animation_result == _animation_key_frame)
			{
			}
			else if (animation_result == _animation_will_restart_on_next_frame)
			{
				first_person_weapon_next_state(local_player_index);
			}

			if (sound_definition_index != NONE && director_get_perspective(local_player_index) == _director_perspective_first_person)
			{
				first_person_weapon->current_sound_index = object_impulse_sound_new(first_person_weapon->weapon_index, sound_definition_index, NONE, global_origin3d, global_forward3d, 1.0f);
				first_person_weapon->current_sound_state = first_person_weapon->state;
			}
		}

		{
			boolean moving = magnitude3d(&unit->unit.throttle) > 0.1f;

			if (unit_flying_through_air(first_person_weapon->unit_index))
			{
				moving = FALSE;
			}

			if (first_person_weapon->moving_animation.index != NONE)
			{
				animation_update_render_only(definition->weapon.interface_definition.first_person_animations.index, &first_person_weapon->moving_animation, NULL);

				if (!moving)
				{
					if (first_person_weapon->state == _first_person_weapon_state_idle)
					{
						first_person_weapon_start_interpolation(local_player_index, FIRST_PERSON_WEAPON_INTERPOLATION_FRAMES);
					}

					first_person_weapon->moving_animation.index = NONE;
				}
			}
			else if (moving)
			{
				struct animation_graph_first_person_weapon_animations *animations = first_person_animations_get(animation_graph);

				first_person_weapon->moving_animation.frame_index = 0;
				first_person_weapon->moving_animation.index = first_person_animation_get_index(animations, _first_person_animation_moving);
			}
		}

		if (first_person_weapon->overcharged_jitter_animation.index == NONE)
		{
			if (first_person_weapon->state == _first_person_weapon_state_overcharged)
			{
				struct animation_graph_first_person_weapon_animations *animations = first_person_animations_get(animation_graph);

				first_person_weapon->overcharged_jitter_animation.frame_index = 0.0f;
				first_person_weapon->overcharged_jitter_animation.index = first_person_animation_get_index(animations, _first_person_animation_overcharged_jitter);
			}
		}
		else if (first_person_weapon->state == _first_person_weapon_state_overcharged)
		{
			struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, first_person_weapon->overcharged_jitter_animation.index, struct animation);

			first_person_weapon->overcharged_jitter_animation.frame_index = (real)fmod(
				(weapon->weapon.overcharged + 1.0f) * 2.0f + first_person_weapon->overcharged_jitter_animation.frame_index,
				animation->frame_count);
		}
		else
		{
			first_person_weapon->overcharged_jitter_animation.index = NONE;
		}

		if (first_person_weapon->rendered)
		{
			real const maximum_acceleration = 0.08f;
			real const maximum_velocity = 0.5f;

			accelerate_to_position(&first_person_weapon->position.i, &first_person_weapon->position_velocity.i, unit->unit.throttle.i, maximum_acceleration, maximum_velocity, -1.0f, 1.0f, FALSE);
			accelerate_to_position(&first_person_weapon->position.j, &first_person_weapon->position_velocity.j, unit->unit.throttle.j, maximum_acceleration, maximum_velocity, -1.0f, 1.0f, FALSE);

			{
				real const scale = 30.0f;
				real const maximum_acceleration = 0.03f;
				real const maximum_velocity = 0.2f;
				real_vector2d turning;

				turning.i = signed_angular_difference(first_person_weapon->last_render_facing.yaw, first_person_weapon->render_facing.yaw) * scale;
				turning.j = signed_angular_difference(first_person_weapon->last_render_facing.pitch, first_person_weapon->render_facing.pitch) * -scale;
				turning.i = PIN(turning.i, -1.0f, 1.0f);
				turning.j = PIN(turning.j, -1.0f, 1.0f);
				accelerate_to_position(&first_person_weapon->turning.i, &first_person_weapon->turning_velocity.i, turning.i, maximum_acceleration, maximum_velocity, -1.0f, 1.0f, FALSE);
				accelerate_to_position(&first_person_weapon->turning.j, &first_person_weapon->turning_velocity.j, turning.j, maximum_acceleration, maximum_velocity, -1.0f, 1.0f, FALSE);
			}
		}

		accelerate_to_position(&first_person_weapon->firing_push_back, &first_person_weapon->firing_push_back_velocity, 0.0f, 0.01f, 0.2f, 0.0f, 1.0f, FALSE);

		if (first_person_weapon->firing_push_back == 1.0f)
		{
			first_person_weapon->firing_push_back_velocity = 0.0f;
		}

		if (first_person_weapon->interpolation_frame_count > 0 && ++first_person_weapon->interpolation_frame_index >= first_person_weapon->interpolation_frame_count)
		{
			first_person_weapon->interpolation_frame_count = 0;
		}

		if (player_control_get_autoaim_level(local_player_index) == 0.0f &&
			player_control_get_zoom_level(local_player_index) == NONE &&
			first_person_weapon->firing_push_back == 0.0f &&
			first_person_weapon->position.i == 0.0f &&
			first_person_weapon->position.j == 0.0f &&
			first_person_weapon->turning.i == 0.0f &&
			first_person_weapon->turning.j == 0.0f)
		{
			if (first_person_weapon->state == _first_person_weapon_state_idle)
			{
				struct game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information);

				if (!first_person_weapon->ticks_until_pose)
				{
					first_person_weapon->ticks_until_pose = (short)(real_local_random_range(
						player_information->first_person_idle_time_lower_bound,
						player_information->first_person_idle_time_upper_bound) * TICKS_PER_SECOND);
				}

				if (++first_person_weapon->ticks_idle > first_person_weapon->ticks_until_pose)
				{
					first_person_weapon->ticks_until_pose = 0;

					if (real_local_random() >= player_information->first_person_idle_skip_fraction)
					{
						first_person_weapon_set_state(local_player_index, _first_person_weapon_state_posing, TRUE);
					}
				}
			}
			else
			{
				first_person_weapon->ticks_idle = 0;
			}
		}
		else
		{
			first_person_weapon->ticks_idle = 0;

			if (first_person_weapon->state == _first_person_weapon_state_posing)
			{
				first_person_weapon_set_state(local_player_index, _first_person_weapon_state_idle, TRUE);
			}
		}
	}

	if (--first_person_weapon->ticks_until_predict <= 0)
	{
		first_person_weapon_predict(local_player_index);
	}
}
