/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include <string.h>
#include "ai/ai.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/cheats.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "input/input.h"
#include "interface/hud_unit.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "objects/damage.h"
#include "objects/damage_resistances.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\damage.c"

enum
{
	_campaign_team_player = 1
};

enum
{
	_damage_area_of_effect_collision_flags =
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_objects_vehicles_bit) |
		FLAG(_collision_test_objects_scenery_bit) |
		FLAG(_collision_test_objects_machines_bit)
};

enum
{
	MAXIMUM_OBJECTS_DAMAGED_AT_ONCE = 16,
	MAXIMUM_OBJECTS_IN_AREA_OF_EFFECT = 64,
	NUMBER_OF_AREA_OF_EFFECT_CORE_RAYS = 4
};

enum
{
	_damage_effect_marker_normal = 0,
	_damage_effect_marker_incident,
	_damage_effect_marker_negative_incident,
	_damage_effect_marker_reflection,
	_damage_effect_marker_gravity,
	NUMBER_OF_DAMAGE_EFFECT_MARKERS
};

#define MAXIMUM_SHIELD_OVERCHARGE 3.0f
#define SHIELD_OVERCHARGE_RATE (1.0f / TICKS_PER_SECOND)
#define SHIELD_OVERCHARGE_DECAY_RATE ((MAXIMUM_SHIELD_OVERCHARGE - 1.0f) / (90 * TICKS_PER_SECOND))
#define DAMAGE_DECAY_RATE (0.5f / TICKS_PER_SECOND)
#define RECENT_DAMAGE_DECAY_DELAY (2 * TICKS_PER_SECOND)
#define DAMAGE_ACCELERATION_UPWARD_BIAS 0.45f

/* ---------- prototypes */

static void object_destroy_notify_children(long object_index);
static long get_player_index_from_object_or_parents(long object_index);
static void damage_effect_new_on_object(long definition_index, long object_index);
static void object_damage_shield(long object_index, struct damage_resistance const *damage_resistance, struct damage_material const *damage_material, struct damage_definition const *damage_definition, struct damage_data const *damage_data, unsigned long *being_damaged_flags, real *shield_damage_reference, real *total_damage_reference);
static void object_damage_aftermath(long object_index, struct damage_data *damage_data, unsigned long being_damaged_flags, real shield_damage, real body_damage, real body_damage_multiplier, short body_part);
static void damage_effect_new_at_location(long definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *direction, real_vector3d const *normal);
static void object_damage_body(long object_index, short region_index, short node_index, real_vector3d const *object_normal, struct damage_resistance const *damage_resistance, struct damage_material const *damage_material, struct damage_definition const *damage_definition, struct damage_data const *damage_data, unsigned long *being_damaged_flags, real *body_damage_reference, real *body_damage_multiplier_reference, real total_damage);
static void area_of_effect_cause_damage_to_object(struct damage_data *damage_data, long object_index, boolean damage_next_object);
static void object_permutation_shield_regions(long object_index, boolean intact);
static void object_destroy_region(long object_index, short region_index);

/* ---------- globals */

static struct damage_material default_damage_material;
static long debug_damage_object_index;

boolean debug_damage;

/* ---------- public code */

void damage_initialize(
	void)
{
	return;
}

void damage_dispose(
	void)
{
	return;
}

void damage_initialize_for_new_map(
	void)
{
	debug_damage_object_index = NONE;
}

void damage_dispose_from_old_map(
	void)
{
	return;
}

void damage_render_debug(
	void)
{
	return;
}

void object_initialize_vitality(
	long object_index,
	real *custom_body_vitality,
	real *custom_shield_vitality)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	real maximum_body_vitality = 0.0f;
	real maximum_shield_vitality = 0.0f;

	if (definition->object.collision_model.index != NONE)
	{
		struct damage_resistance *resistance = (struct damage_resistance *)tag_get('coll', definition->object.collision_model.index);

		if (resistance)
		{
			maximum_body_vitality = resistance->maximum_body_vitality;
			maximum_shield_vitality = resistance->maximum_shield_vitality;
		}
	}

	if (custom_body_vitality)
	{
		maximum_body_vitality = *custom_body_vitality;
	}

	if (custom_shield_vitality)
	{
		maximum_shield_vitality = *custom_shield_vitality;
	}

	object->object.maximum_shield_vitality = maximum_shield_vitality;
	object->object.maximum_body_vitality = maximum_body_vitality;
	object->object.body_vitality = maximum_body_vitality > 0.0f ? 1.0f : 0.0f;
	object->object.shield_vitality = maximum_shield_vitality > 0.0f ? 1.0f : 0.0f;
}

real object_get_maximum_body_vitality(
	long object_index,
	boolean ignore_difficulty)
{
	struct object_datum *object = object_get(object_index);
	real result = object->object.maximum_body_vitality;

	if (!ignore_difficulty)
	{
		result *= game_difficulty_get_team_value(1, object->object.owner_team_index);
	}

	return result;
}

real object_get_maximum_shield_vitality(
	long object_index,
	boolean ignore_difficulty)
{
	struct object_datum *object = object_get(object_index);
	real result = object->object.maximum_shield_vitality;

	if (!ignore_difficulty)
	{
		result *= game_difficulty_get_team_value(2, object->object.owner_team_index);
	}

	return result;
}

void damage_data_new(
	struct damage_data *damage_data,
	long definition_index)
{
	csmemset(damage_data, 0, sizeof(struct damage_data));

	damage_data->definition_index = definition_index;
	damage_data->material_type = NONE;
	damage_data->owner_player_index = NONE;
	damage_data->owner_object_index = NONE;
	damage_data->owner_team_index = NONE;
	damage_data->location.cluster_index = NONE;
	damage_data->scale = 1.0f;
	damage_data->multiplier = 1.0f;
}

boolean object_restore_body(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	boolean result = FALSE;

	if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit) && object->object.body_vitality < 1.0f)
	{
		object->object.body_vitality = 1.0f;
		result = TRUE;
	}

	return result;
}

boolean object_double_charge_shield(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	boolean result;

	if (object->object.shield_vitality <= 1.0f)
	{
		result = TRUE;
		SET_FLAG(object->object.damage_flags, _object_shield_over_charging_bit, TRUE);

		if (object->object.shield_vitality == 0.0f)
		{
			object->object.shield_vitality = 0.01f;
		}

		object->object.shield_stun_ticks = 0;
	}
	else
	{
		result = FALSE;
	}

	return result;
}

static void object_destroy_notify_children(
	long object_index)
{
	long child_object_index = object_get(object_index)->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		long next_object_index = object_get(child_object_index)->object.next_object_index;

		if (!object_type_handle_parent_destroyed(child_object_index))
		{
			object_destroy_notify_children(child_object_index);
		}

		child_object_index = next_object_index;
	}
}

static long get_player_index_from_object_or_parents(
	long object_index)
{
	long result = NONE;

	while (object_index != NONE)
	{
		if (object_try_and_get_and_verify_type(object_index, _object_mask_unit))
		{
			result = player_index_from_unit_index(object_index);
			break;
		}

		object_index = object_get(object_index)->object.parent_object_index;
	}

	return result;
}

void object_can_take_damage(
	long object_list_index)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		struct object_datum *object = object_get(object_index);

		SET_FLAG(object->object.damage_flags, _object_cannot_take_damage_bit, FALSE);
	}
}

void object_cannot_take_damage(
	long object_list_index)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		struct object_datum *object = object_get(object_index);

		SET_FLAG(object->object.damage_flags, _object_cannot_take_damage_bit, TRUE);
	}
}

void object_set_ranged_attack_inhibited(
	long object_index,
	boolean inhibited)
{
	if (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);

		SET_FLAG(object->object.damage_flags, _object_ranged_attack_inhibited_bit, inhibited);
	}
}

void object_set_melee_attack_inhibited(
	long object_index,
	boolean inhibited)
{
	if (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);

		SET_FLAG(object->object.damage_flags, _object_melee_attack_inhibited_bit, inhibited);
	}
}

static void damage_effect_new_on_object(
	long definition_index,
	long object_index)
{
	effect_new_from_object(definition_index, object_index, object_index, NONE, 0.0f, 0.0f, NULL, NULL);
}

static void object_permutation_shield_regions(
	long object_index,
	boolean intact)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	struct damage_resistance *resistance = (struct damage_resistance *)tag_get('coll', definition->object.collision_model.index);
	short region_index;

	for (region_index = 0; region_index < resistance->regions.count; region_index++)
	{
		struct damage_region *region = TAG_BLOCK_GET_ELEMENT(&resistance->regions, region_index, struct damage_region);

		if (TEST_FLAG(region->flags, 4) && region->permutations.count > 1)
		{
			object->object.region_permutations[region_index] = !intact;
		}
	}
}

real object_get_actual_body_vitality(
	long object_index,
	boolean ignore_difficulty)
{
	real result = object_get(object_index)->object.body_vitality;

	result *= object_get_maximum_body_vitality(object_index, ignore_difficulty);

	return result;
}

real object_get_actual_shield_vitality(
	long object_index,
	boolean ignore_difficulty)
{
	real result = object_get(object_index)->object.shield_vitality;

	result *= object_get_maximum_shield_vitality(object_index, ignore_difficulty);

	return result;
}

void object_deplete_shield(
	long object_index)
{
	struct object_datum *object = object_get(object_index);

	if (!TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
	{
		struct object_definition *definition = object_definition_get(object->definition_index);

		if (definition->object.collision_model.index != NONE)
		{
			struct damage_resistance *resistance = (struct damage_resistance *)tag_get('coll', definition->object.collision_model.index);

			damage_effect_new_on_object(resistance->shield_depleted_effect.index, object_index);
		}

		SET_FLAG(object->object.damage_flags, _object_shield_depleted_bit, TRUE);
		object->object.current_shield_damage = 0.0f;
		object_permutation_shield_regions(object_index, FALSE);
	}
}

static void object_damage_shield(
	long object_index,
	struct damage_resistance const *damage_resistance,
	struct damage_material const *damage_material,
	struct damage_definition const *damage_definition,
	struct damage_data const *damage_data,
	unsigned long *being_damaged_flags,
	real *shield_damage_reference,
	real *total_damage_reference)
{
	struct object_datum *object = object_get(object_index);
	real total_damage = *total_damage_reference;
	real shield_damage = total_damage;
	boolean no_damage = FALSE;
	boolean ignore_difficulty = FALSE;

	if (!game_engine_running() && damage_definition->category == _damage_category_falling && object->object.owner_team_index == _campaign_team_player)
	{
		ignore_difficulty = TRUE;
	}

	if (object->object.shield_vitality > 0.0f)
	{
		real maximum_shield_vitality = object_get_maximum_shield_vitality(object_index, ignore_difficulty);
		real one_over_maximum_shield_vitality = maximum_shield_vitality > 0.0f ? 1.0f / maximum_shield_vitality : 0.0f;

		if (!TEST_FLAG(*being_damaged_flags, _object_being_damaged_by_friendly_bit) ||
			!TEST_FLAG(damage_resistance->flags, _damage_resistance_always_shields_friendly_damage_bit))
		{
			shield_damage = (1.0f - damage_material->shield_leak_fraction) * total_damage;

			if (object->object.shield_vitality <= damage_resistance->shield_failure_threshold && damage_resistance->shield_failure_threshold > 0.0f)
			{
				real failure = transition_function_evaluate(damage_resistance->shield_failure_function, object->object.shield_vitality / damage_resistance->shield_failure_threshold);

				shield_damage *= (1.0f - damage_resistance->maximum_shield_failure) * failure + damage_resistance->maximum_shield_failure;
			}
		}

		if (TEST_FLAG(object->object.damage_flags, _object_shield_over_charging_bit))
		{
			shield_damage = total_damage;
			total_damage = 0.0f;
		}
		else
		{
			real material_shield_damage;
			real shield_vitality_damage;

			if (shield_damage < 0.0f)
			{
				shield_damage = 0.0f;
			}

			total_damage -= shield_damage;

			if (TEST_FLAG(*being_damaged_flags, _object_being_damaged_by_friendly_bit) && TEST_FLAG(*being_damaged_flags, _object_being_damaged_multiplied_by_difficulty_bit))
			{
				real difficulty_scale = game_difficulty_get_value(_game_difficulty_enemy_damage_scale);

				if (difficulty_scale > 0.0f)
				{
					shield_damage /= difficulty_scale;
				}
			}

			material_shield_damage = shield_damage * damage_material->shield_damage_multiplier;

			match_assert(THIS_FILE, 1550, damage_resistance->shield_material_type>=0 && damage_resistance->shield_material_type<NUMBER_OF_MATERIAL_TYPES);

			material_shield_damage *= damage_definition->material_modifiers[damage_resistance->shield_material_type];

			if (material_shield_damage < 0.0001f)
			{
				no_damage = TRUE;
			}

			shield_vitality_damage = one_over_maximum_shield_vitality * material_shield_damage;

			if (!(shield_vitality_damage > object->object.shield_vitality) && damage_definition->side_effect != _damage_side_effect_emp)
			{
				if (!TEST_FLAG(object->object.damage_flags, _object_cannot_take_damage_bit))
				{
					object->object.shield_vitality -= shield_vitality_damage;
				}

				if (!TEST_FLAG(object->object.damage_flags, _object_passed_shield_damage_threshold_bit) &&
					object->object.shield_vitality < damage_resistance->shield_damaged_effect_threshold)
				{
					damage_effect_new_on_object(damage_resistance->shield_damaged_effect.index, object_index);
					SET_FLAG(object->object.damage_flags, _object_passed_shield_damage_threshold_bit, TRUE);
				}
			}
			else
			{
				real excess_damage = material_shield_damage - maximum_shield_vitality * object->object.shield_vitality;

				if (excess_damage > 0.0f)
				{
					total_damage += excess_damage;
				}

				object->object.shield_vitality = 0.0f;

				if (!TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
				{
					object_deplete_shield(object_index);
					SET_FLAG(*being_damaged_flags, _object_being_damaged_shield_depleted_bit, TRUE);
				}
			}
		}

		if (!no_damage)
		{
			real normalized_damage = (*total_damage_reference - total_damage) * one_over_maximum_shield_vitality;

			object->object.shield_damage_decay_timer = 0;

			if (!TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
			{
				object->object.current_shield_damage = 1.0f;
			}

			object->object.recent_shield_damage += normalized_damage;

			if (object->object.current_shield_damage > 1.0f)
			{
				object->object.current_shield_damage = 1.0f;
			}

			if (object->object.recent_shield_damage > 1.0f)
			{
				object->object.recent_shield_damage = 1.0f;
			}
		}
	}
	else
	{
		shield_damage = 0.0f;
		object->object.shield_vitality = 0.0f;
	}

	if (shield_damage >= damage_resistance->minimum_shield_stun_damage || object->object.shield_vitality == 0.0f)
	{
		object->object.shield_stun_ticks = (short)(damage_resistance->shield_stun_time * TICKS_PER_SECOND);
	}

	*shield_damage_reference = shield_damage;
	*total_damage_reference = total_damage;
}

static void object_damage_aftermath(
	long object_index,
	struct damage_data *damage_data,
	unsigned long being_damaged_flags,
	real shield_damage,
	real body_damage,
	real body_damage_multiplier,
	short body_part)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	struct damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);

	if (definition->object.acceleration_scale > _real_epsilon)
	{
		real_vector3d acceleration;
		real_vector3d adjusted_direction = damage_data->direction;

		adjusted_direction.k += DAMAGE_ACCELERATION_UPWARD_BIAS;
		normalize3d(&adjusted_direction);
		scale_vector3d(&adjusted_direction, damage_effect_definition->damage.instantaneous_acceleration * definition->object.acceleration_scale / TICKS_PER_SECOND, &acceleration);

		switch (object->object.type)
		{
		case _object_type_projectile:
			projectile_accelerate(object_index, &acceleration);
			break;
		case _object_type_weapon:
		case _object_type_equipment:
		case _object_type_garbage:
			item_accelerate(object_index, &acceleration, damage_data->scale > 0.5f && TEST_FLAG(damage_effect_definition->damage.flags, _damage_detonates_explosives_bit));
			break;
		case _object_type_biped:
		case _object_type_vehicle:
			if (damage_effect_definition->damage.instantaneous_acceleration > _real_epsilon && !TEST_FLAG(((struct unit_datum *)object)->unit.flags, _unit_impervious_bit))
			{
				if (object->object.type == _object_type_biped)
				{
					biped_accelerate(object_index, &acceleration);
				}
				else if (object->object.type == _object_type_vehicle)
				{
					if (TEST_FLAG(damage_effect_definition->damage.flags, _damage_detonates_explosives_bit))
					{
						scale_vector3d(&acceleration, 2.0f, &acceleration);
					}

					vehicle_accelerate(object_index, &acceleration);
				}
			}
			break;
		}
	}

	if (game_engine_can_score() && !TEST_FLAG(damage_data->flags, _damage_no_statistics_bit))
	{
		game_statistics_record_damage(object_index, shield_damage + body_damage, damage_data->owner_player_index, damage_data->owner_object_index, damage_data->owner_team_index);

		if (TEST_FLAG(being_damaged_flags, _object_being_damaged_body_depleted_bit))
		{
			game_statistics_record_kill(object_index, damage_data->owner_player_index, damage_data->owner_object_index, damage_data->owner_team_index);
		}
	}
	else if (game_engine_can_score())
	{
		long player_index = player_index_from_unit_index(object_index);

		game_engine_player_killed(player_index, object_index, player_index, TRUE);
	}

	if (TEST_FLAG(_object_mask_unit, object->object.type))
	{
		unit_damage_aftermath(object_index, damage_data, being_damaged_flags, shield_damage, body_damage, body_damage_multiplier, body_part);
	}
}

static void damage_effect_new_at_location(
	long definition_index,
	long object_index,
	short node_index,
	real_point3d const *position,
	real_vector3d const *direction,
	real_vector3d const *normal)
{
	char const *effect_marker_names[NUMBER_OF_DAMAGE_EFFECT_MARKERS] =
	{
		"normal",
		"incident",
		"negative incident",
		"reflection",
		"gravity"
	};
	real_vector3d effect_vectors[NUMBER_OF_DAMAGE_EFFECT_MARKERS];
	real_point3d effect_points[NUMBER_OF_DAMAGE_EFFECT_MARKERS];
	real_vector3d approximate_incident;
	short marker_index;

	effect_vectors[_damage_effect_marker_gravity] = *global_down3d;
	approximate_incident = *direction;

	if (normalize3d(&approximate_incident) == 0.0f)
	{
		approximate_incident = *global_forward3d;
	}

	effect_vectors[_damage_effect_marker_negative_incident] = approximate_incident;
	scale_vector3d(&approximate_incident, -1.0f, &effect_vectors[_damage_effect_marker_incident]);

	if (normal == NULL)
	{
		real_point3d object_origin;
		real_vector3d approximate_normal;

		object_get_origin(object_index, &object_origin);
		vector_from_points3d(&object_origin, position, &approximate_normal);

		if (normalize3d(&approximate_normal) == 0.0f)
		{
			approximate_normal = object_get(object_index)->object.forward;
		}

		effect_vectors[_damage_effect_marker_normal] = approximate_normal;
		reflect_vector3d(&approximate_incident, &approximate_normal, &effect_vectors[_damage_effect_marker_reflection]);
	}
	else
	{
		effect_vectors[_damage_effect_marker_normal] = *normal;
		reflect_vector3d(&approximate_incident, normal, &effect_vectors[_damage_effect_marker_reflection]);
	}

	for (marker_index = 0; marker_index < NUMBER_OF_DAMAGE_EFFECT_MARKERS; marker_index++)
	{
		effect_points[marker_index] = *position;
	}

	if (object_index != NONE && node_index != NONE)
	{
		effect_new_attached_from_markers(definition_index, object_index, object_index, node_index, NUMBER_OF_DAMAGE_EFFECT_MARKERS, effect_marker_names, effect_points, effect_vectors, 1.0f, 0.0f, NULL, NULL);
	}
	else
	{
		effect_new_unattached_from_markers(definition_index, object_index, global_zero_vector3d, NUMBER_OF_DAMAGE_EFFECT_MARKERS, effect_marker_names, effect_points, effect_vectors, 1.0f, 0.0f, NULL, NULL, FALSE);
	}
}

void render_debug_object_damage(
	void)
{
	if (debug_damage)
	{
		char buffer[2048];
		rectangle2d bounds = render.camera.window_bounds;

		bounds.x0 += 320;

		if (debug_damage_object_index == NONE)
		{
			_snprintf(buffer, sizeof(buffer), "no object to debug|n(point and press space)");
		}
		else
		{
			struct object_datum *object = object_try_and_get(debug_damage_object_index);

			if (object)
			{
				_snprintf(buffer, sizeof(buffer), "%s|nbody %0.3f|n  current %0.3f|n  recent %0.3f|nshield %0.3f|n  current %0.3f|n  recent %0.3f|n",
					strrchr(tag_get_name(object->definition_index), '\\'),
					object->object.body_vitality,
					object->object.current_body_damage,
					object->object.recent_body_damage,
					object->object.shield_vitality,
					object->object.current_shield_damage,
					object->object.recent_shield_damage);
			}
			else
			{
				debug_damage_object_index = NONE;
			}
		}

		draw_string_set_format(NONE, 0, 0);
		draw_string_set_color(global_real_argb_white);
		rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer);

		if (input_key_is_down(0x48))
		{
			struct collision_result collision;
			real_vector3d vector;
			long unit_index = NONE;

			if (render.local_player_index != NONE)
			{
				unit_index = player_get(local_player_get_player_index(render.local_player_index))->unit_index;
			}

			scale_vector3d(&render.camera.forward, 50.0f, &vector);

			if (collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_objects_bit), &render.camera.position, &vector, unit_index, &collision))
			{
				match_assert(THIS_FILE, 1940, collision.type==_collision_result_object);
				debug_damage_object_index = collision.object_index;
			}
		}
	}
}

void object_deplete_body(
	long object_index)
{
	struct object_datum *object = object_get(object_index);

	if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
	{
		struct object_definition *definition;

		SET_FLAG(object->object.damage_flags, _object_dead_bit, TRUE);
		definition = object_definition_get(object->definition_index);

		if (definition->object.collision_model.index != NONE)
		{
			struct damage_resistance *resistance = (struct damage_resistance *)tag_get('coll', definition->object.collision_model.index);

			damage_effect_new_on_object(resistance->body_depleted_effect.index, object_index);
		}

		if (object->object.type == _object_type_vehicle)
		{
			long child_object_index = object->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				struct object_datum *child_object = object_get(child_object_index);

				if (child_object->object.type == _object_type_biped)
				{
					struct unit_datum *unit = (struct unit_datum *)child_object;

					if ((unit->unit.player_index == NONE || !cheat.deathless_player) && unit->unit.parent_seat_index != NONE)
					{
						unit_kill(child_object_index);
					}
				}

				child_object_index = child_object->object.next_object_index;
			}
		}

		object_deplete_shield(object_index);
	}
}

void object_destroy(
	long object_index)
{
	struct object_definition *definition = object_definition_get(object_get(object_index)->definition_index);

	object_deplete_body(object_index);

	if (definition->object.collision_model.index != NONE)
	{
		struct damage_resistance *resistance = (struct damage_resistance *)tag_get('coll', definition->object.collision_model.index);

		damage_effect_new_on_object(resistance->body_destroyed_effect.index, object_index);
	}

	object_destroy_notify_children(object_index);
	object_delete(object_index);
}

static void object_destroy_region(
	long object_index,
	short region_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (definition->object.collision_model.index != NONE)
	{
		struct damage_resistance *resistance = (struct damage_resistance *)tag_get('coll', definition->object.collision_model.index);

		match_assert(THIS_FILE, 1818, region_index>=0 && region_index<MAXIMUM_REGIONS_PER_OBJECT);

		if (!TEST_FLAG(object->object.regions_destroyed_flags, region_index))
		{
			struct damage_region *region = TAG_BLOCK_GET_ELEMENT(&resistance->regions, region_index, struct damage_region);

			damage_effect_new_on_object(region->destroyed_effect.index, object_index);
			object_permute_region(object_index, "~damaged", region_index, TRUE);

			if (TEST_FLAG(region->flags, 5))
			{
				SET_FLAG(object->object.damage_flags, _object_melee_attack_inhibited_bit, TRUE);
			}

			if (TEST_FLAG(region->flags, 6))
			{
				SET_FLAG(object->object.damage_flags, _object_ranged_attack_inhibited_bit, TRUE);
			}

			if (TEST_FLAG(region->flags, 7))
			{
				SET_FLAG(object->object.damage_flags, _object_walking_inhibited_bit, TRUE);
			}

			if (TEST_FLAG(region->flags, 8))
			{
				SET_FLAG(object->object.damage_flags, _object_cannot_hold_weapon_bit, TRUE);
			}

			if (TEST_FLAG(region->flags, 1))
			{
				object_deplete_body(object_index);
			}

			SET_FLAG(object->object.regions_destroyed_flags, region_index, TRUE);
			object_type_handle_region_destroyed(object_index, region_index, region->flags);
		}
	}
}

static void object_damage_body(
	long object_index,
	short region_index,
	short node_index,
	real_vector3d const *object_normal,
	struct damage_resistance const *damage_resistance,
	struct damage_material const *damage_material,
	struct damage_definition const *damage_definition,
	struct damage_data const *damage_data,
	unsigned long *being_damaged_flags,
	real *body_damage_reference,
	real *body_damage_multiplier_reference,
	real total_damage)
{
	struct object_datum *object = object_get(object_index);
	real body_damage = total_damage * damage_material->body_damage_multiplier;
	boolean ignore_difficulty = FALSE;
	real maximum_body_vitality;
	real one_over_maximum_body_vitality;
	real adjusted_body_damage;
	real body_vitality;

	if (TEST_FLAG(damage_resistance->flags, _damage_resistance_only_hurt_while_occupied_bit) &&
		object->object.type == _object_type_vehicle &&
		unit_get(object_index)->unit.driver_object_index == NONE)
	{
		body_damage = 0.0f;
	}

	if (!game_engine_running() && damage_definition->category == _damage_category_falling && object->object.owner_team_index == _campaign_team_player)
	{
		ignore_difficulty = TRUE;
	}

	maximum_body_vitality = object_get_maximum_body_vitality(object_index, ignore_difficulty);
	one_over_maximum_body_vitality = maximum_body_vitality > 0.0f ? 1.0f / maximum_body_vitality : 0.0f;

	adjusted_body_damage = body_damage;

	if (TEST_FLAG(*being_damaged_flags, _object_being_damaged_by_friendly_bit))
	{
		adjusted_body_damage = (1.0f - damage_resistance->friendly_damage_resistance) * body_damage;

		if (TEST_FLAG(*being_damaged_flags, _object_being_damaged_multiplied_by_difficulty_bit))
		{
			real difficulty_scale = game_difficulty_get_value(_game_difficulty_enemy_damage_scale);

			if (difficulty_scale > 0.0f)
			{
				adjusted_body_damage /= difficulty_scale;
			}
		}
	}

	adjusted_body_damage *= one_over_maximum_body_vitality;

	match_assert(THIS_FILE, 1295, damage_material->type>=0 && damage_material->type<NUMBER_OF_MATERIAL_TYPES);

	adjusted_body_damage *= damage_definition->material_modifiers[damage_material->type];

	if (!TEST_FLAG(object->object.damage_flags, _object_cannot_take_damage_bit))
	{
		if (body_damage > 0.0f && TEST_FLAG(damage_material->flags, _damage_material_head_bit))
		{
			if (TEST_FLAG(damage_definition->flags, _damage_can_cause_headshots_bit))
			{
				if (game_engine_running() || object->object.type != _object_type_biped || unit_get(object_index)->unit.player_index == NONE)
				{
					object->object.body_vitality = 0.0f;
					SET_FLAG(*being_damaged_flags, _object_being_damaged_killed_instantly_bit, TRUE);

					if (game_engine_running())
					{
						SET_FLAG(*being_damaged_flags, _object_being_damaged_force_hard_ping_bit, TRUE);
					}
				}
			}
			else if (TEST_FLAG(damage_definition->flags, _damage_can_cause_multiplayer_headshots_bit) && game_engine_running())
			{
				adjusted_body_damage *= 2.0f;

				if (adjusted_body_damage > object->object.body_vitality)
				{
					SET_FLAG(*being_damaged_flags, _object_being_damaged_force_hard_ping_bit, TRUE);
				}
			}
		}

		object->object.body_vitality -= adjusted_body_damage;
	}

	if (region_index != NONE && !TEST_FLAG(object->object.regions_destroyed_flags, region_index))
	{
		struct damage_region *region = TAG_BLOCK_GET_ELEMENT(&damage_resistance->regions, region_index, struct damage_region);

		object->object.region_damage[region_index] = (byte)(adjusted_body_damage * 255.0f + object->object.region_damage[region_index]);

		if (region->damage_threshold > 0.0f && object->object.region_damage[region_index] * (1.0f / 255.0f) > region->damage_threshold)
		{
			object_destroy_region(object_index, region_index);
			SET_FLAG(*being_damaged_flags, _object_being_damaged_region_destroyed_bit, TRUE);
		}
	}

	object->object.body_damage_decay_timer = 0;
	object->object.current_body_damage += adjusted_body_damage;
	object->object.recent_body_damage += adjusted_body_damage;

	if (object->object.current_body_damage > 1.0f)
	{
		object->object.current_body_damage = 1.0f;
	}

	if (object->object.recent_body_damage > 1.0f)
	{
		object->object.recent_body_damage = 1.0f;
	}

	if (cheat.deathless_player && object->object.body_vitality < 0.0f && TEST_FLAG(_object_mask_unit, object->object.type))
	{
		boolean contains_player = unit_get(object_index)->unit.player_index != NONE;

		if (!contains_player && object->object.type == _object_type_vehicle)
		{
			long child_object_index = object->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				struct object_datum *child_object = object_get(child_object_index);

				if (TEST_FLAG(_object_mask_unit, child_object->object.type) && ((struct unit_datum *)child_object)->unit.player_index != NONE)
				{
					contains_player = TRUE;
					break;
				}

				child_object_index = child_object->object.next_object_index;
			}
		}

		if (contains_player)
		{
			object->object.body_vitality = 0.0f;
		}
	}

	body_vitality = object_get_actual_body_vitality(object_index, FALSE);

	if (damage_resistance->body_destroyed_threshold < 0.0f && body_vitality < damage_resistance->body_destroyed_threshold)
	{
		object_destroy(object_index);
		*being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit) | FLAG(_object_being_damaged_body_destroyed_bit);
	}
	else if (body_vitality < 0.0f)
	{
		if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
		{
			short destroyed_region_index;

			for (destroyed_region_index = 0; destroyed_region_index < damage_resistance->regions.count; destroyed_region_index++)
			{
				struct damage_region *region = TAG_BLOCK_GET_ELEMENT(&damage_resistance->regions, destroyed_region_index, struct damage_region);

				if (TEST_FLAG(region->flags, 2))
				{
					object_destroy_region(object_index, destroyed_region_index);
				}
			}

			object_deplete_body(object_index);
			SET_FLAG(*being_damaged_flags, _object_being_damaged_body_depleted_bit, TRUE);
		}
	}
	else if (body_vitality < damage_resistance->body_damaged_effect_threshold && !TEST_FLAG(object->object.damage_flags, _object_passed_body_damage_threshold_bit))
	{
		damage_effect_new_on_object(damage_resistance->body_damaged_effect.index, object_index);
		SET_FLAG(object->object.damage_flags, _object_passed_body_damage_threshold_bit, TRUE);
	}

	if (TEST_FLAG(damage_data->flags, _damage_create_localized_effect_bit) && damage_resistance->localized_damage_effect.index != NONE)
	{
		damage_effect_new_at_location(damage_resistance->localized_damage_effect.index, object_index, node_index, &damage_data->epicenter, &damage_data->direction, object_normal);
	}

	if (TEST_FLAG(damage_data->flags, _damage_area_of_effect_bit) &&
		body_damage > damage_resistance->area_damage_effect_threshold &&
		damage_resistance->area_damage_effect.index != NONE &&
		damage_definition->category != _damage_category_flame)
	{
		damage_effect_new_on_object(damage_resistance->area_damage_effect.index, object_index);
	}

	*body_damage_reference = body_damage;
	*body_damage_multiplier_reference = damage_material->body_damage_multiplier;
}

void object_cause_damage(
	struct damage_data *damage_data,
	long object_index,
	short node_index,
	short region_index,
	short material_index,
	real_vector3d const *object_normal)
{
	struct damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);
	struct damage_definition *damage_definition = &damage_effect_definition->damage;
	boolean damage_adjusted_for_difficulty = FALSE;
	boolean allow_parent_body_damage_shielding = TRUE;
	real total_damage;

	match_assert(THIS_FILE, 824, region_index==NONE || (region_index>=0 && region_index<MAXIMUM_REGIONS_PER_OBJECT));

#ifdef DEBUG
	if (damage_data->owner_player_index != NONE)
	{
		debug_damage_object_index = object_index;
	}
#endif

	{
		real damage_maximum = real_random_range(damage_definition->damage_lower_bound, damage_definition->damage_upper_bound);

		total_damage = ((1.0f - damage_data->scale) * damage_definition->damage_minimum + damage_data->scale * damage_maximum) * damage_data->multiplier;
	}

	if (damage_data->owner_object_index != NONE)
	{
		struct unit_datum *owner_unit = unit_try_and_get(damage_data->owner_object_index);

		if (owner_unit)
		{
			long owner_actor_index;

			if (owner_unit->unit.gunner_object_index != NONE)
			{
				owner_unit = unit_get(owner_unit->unit.gunner_object_index);
			}

			owner_actor_index = owner_unit->unit.swarm_actor_index != NONE ? owner_unit->unit.swarm_actor_index : owner_unit->unit.actor_index;

			if (owner_actor_index != NONE)
			{
				ai_adjust_damage(owner_actor_index, damage_data, &total_damage);
			}
		}
	}

	if (game_engine_running())
	{
		total_damage *= game_engine_get_damage_multiplier(get_player_index_from_object_or_parents(damage_data->owner_object_index), get_player_index_from_object_or_parents(object_index));
	}
	else if (damage_data->owner_team_index != NONE && game_team_is_enemy(damage_data->owner_team_index, _campaign_team_player))
	{
		total_damage *= game_difficulty_get_value(_game_difficulty_enemy_damage_scale);
		damage_adjusted_for_difficulty = TRUE;
	}

	{
		short damaged_object_count = 0;
		long damaged_object_indices[MAXIMUM_OBJECTS_DAMAGED_AT_ONCE];
		boolean caused_damage = FALSE;

		if (!TEST_FLAG(damage_data->flags, _damage_area_of_effect_bit) && !TEST_FLAG(damage_data->flags, _damage_kill_instantly_bit))
		{
			long damaged_object_index;

			for (damaged_object_index = object_index; damaged_object_index != NONE; damaged_object_index = object_get(damaged_object_index)->object.parent_object_index)
			{
				match_assert(THIS_FILE, 894, damaged_object_count<sizeof(damaged_object_indices)/sizeof(long));
				damaged_object_indices[damaged_object_count++] = damaged_object_index;
			}
		}
		else
		{
			damaged_object_indices[damaged_object_count++] = object_index;
		}

		{
			struct object_datum *target_object = object_get(object_index);
			struct object_definition *target_definition = object_definition_get(target_object->definition_index);

			if (target_definition->object.collision_model.index != NONE)
			{
				struct collision_model *collision_model = (struct collision_model *)tag_get(COLLISION_MODEL_DEFINITION_TAG, target_definition->object.collision_model.index);

				allow_parent_body_damage_shielding = !TEST_FLAG(collision_model->resistance.flags, _damage_resistance_parent_never_takes_body_damage_for_us_bit);
			}

			if (target_object->object.umbrella_shield_object_index != NONE)
			{
				match_assert(THIS_FILE, 919, damaged_object_count<sizeof(damaged_object_indices)/sizeof(long));
				damaged_object_indices[damaged_object_count++] = target_object->object.umbrella_shield_object_index;
			}

			if (!TEST_FLAG(damage_data->flags, _damage_area_of_effect_bit) && target_object->object.type == _object_type_vehicle)
			{
				struct unit_datum *vehicle = unit_get(object_index);
				struct unit_definition *vehicle_definition = unit_definition_get(vehicle->definition_index);
				long child_index = vehicle->object.first_child_object_index;

				damage_data->multiplier = (1.0f - damage_definition->vehicle_passthrough_penalty) * vehicle_definition->unit.child_damage_fraction;

				while (child_index != NONE)
				{
					struct object_datum *child_object = object_get(child_index);

					match_assert(THIS_FILE, 939, damaged_object_count<sizeof(damaged_object_indices)/sizeof(long));

					if (child_object->object.type == _object_type_biped)
					{
						boolean should_damage = FALSE;

						if (unit_get(child_index)->unit.player_index == NONE)
						{
							if (child_index == vehicle->unit.driver_object_index)
							{
								SET_FLAG(damage_data->flags, _damage_bypasses_shields_bit, TRUE);
								should_damage = TRUE;
							}
						}
						else
						{
							SET_FLAG(damage_data->flags, _damage_bypasses_shields_bit, FALSE);
							should_damage = TRUE;
						}

						if (should_damage)
						{
							object_cause_damage(damage_data, child_index, NONE, NONE, NONE, NULL);
							SET_FLAG(damage_data->flags, _damage_bypasses_shields_bit, FALSE);
						}
					}

					child_index = child_object->object.next_object_index;
				}

				damage_data->multiplier = 1.0f;
			}
		}

		{
			short damaged_object_number;

			for (damaged_object_number = 0; damaged_object_number < damaged_object_count; damaged_object_number++)
			{
				struct unit_datum *unit = unit_try_and_get(damaged_object_indices[damaged_object_number]);

				if (unit)
				{
					if (unit->unit.player_index != NONE)
					{
						player_effect_start(unit->unit.player_index, damage_data, &damage_data->direction, damage_data->scale, total_damage);
					}
					else if (cheat.reflexive_damage_effects)
					{
						player_effect_start(local_player_get_player_index(0), damage_data, &damage_data->direction, damage_data->scale, total_damage);
					}
				}
			}
		}

		while (total_damage > 0.0f && damaged_object_count-- > 0)
		{
			long damaged_object_index = damaged_object_indices[damaged_object_count];
			struct object_datum *damaged_object = object_get(damaged_object_index);
			struct object_definition *damaged_object_definition = object_definition_get(damaged_object->definition_index);
			real shield_damage = 0.0f;
			real body_damage = 0.0f;
			real body_damage_multiplier = 0.0f;
			unsigned long being_damaged_flags = 0;
			short body_part = NONE;

			if (damaged_object_definition->object.collision_model.index != NONE)
			{
				struct collision_model *collision_model = (struct collision_model *)tag_get(COLLISION_MODEL_DEFINITION_TAG, damaged_object_definition->object.collision_model.index);
				boolean kill_instantly = TEST_FLAG(damage_data->flags, _damage_kill_instantly_bit);
				struct damage_resistance *damage_resistance = &collision_model->resistance;
				struct damage_material const *damage_material;

				if (node_index >= 0 && node_index < collision_model->nodes.count)
				{
					body_part = TAG_BLOCK_GET_ELEMENT(&collision_model->nodes, node_index, struct collision_node)->runtime_damage_part;
				}

				if (damage_adjusted_for_difficulty)
				{
					SET_FLAG(being_damaged_flags, _object_being_damaged_multiplied_by_difficulty_bit, TRUE);
				}

				if (damage_data->owner_team_index != NONE && !game_team_is_enemy(damaged_object->object.owner_team_index, damage_data->owner_team_index))
				{
					SET_FLAG(being_damaged_flags, _object_being_damaged_by_friendly_bit, TRUE);
				}

				if (damaged_object_count == 0 && material_index >= 0 && material_index < damage_resistance->materials.count)
				{
					damage_material = TAG_BLOCK_GET_ELEMENT(&damage_resistance->materials, material_index, struct damage_material);
				}
				else if (damage_resistance->indirect_damage_material_index >= 0 && damage_resistance->indirect_damage_material_index < damage_resistance->materials.count)
				{
					damage_material = TAG_BLOCK_GET_ELEMENT(&damage_resistance->materials, damage_resistance->indirect_damage_material_index, struct damage_material);
				}
				else
				{
					damage_material = &default_damage_material;
				}

				damage_data->material_type = damage_material->type;

				if (cheat.omnipotent && damage_data->owner_player_index != NONE)
				{
					kill_instantly = TRUE;
				}

				if (damage_definition->side_effect == _damage_side_effect_lethal_to_the_unsuspecting &&
					unit_unsuspecting(damaged_object_index, &damage_data->epicenter) &&
					!TEST_FLAG(damaged_object->object.damage_flags, _object_cannot_take_damage_bit))
				{
					kill_instantly = TRUE;
				}

				if (kill_instantly && !TEST_FLAG(damaged_object->object.damage_flags, _object_dead_bit))
				{
					damaged_object->object.body_vitality = 0.0f;
					object_deplete_body(damaged_object_index);
					being_damaged_flags |= FLAG(_object_being_damaged_body_depleted_bit) | FLAG(_object_being_damaged_killed_instantly_bit);
				}

				if (!TEST_FLAG(damage_data->flags, _damage_bypasses_shields_bit) &&
					!TEST_FLAG(damage_definition->flags, _damage_skips_shields_bit) &&
					damaged_object->object.maximum_shield_vitality > 0.0f &&
					(damaged_object_count == 0 || TEST_FLAG(damage_resistance->flags, _damage_resistance_takes_shield_damage_for_children_bit)))
				{
					object_damage_shield(damaged_object_index, damage_resistance, damage_material, damage_definition, damage_data, &being_damaged_flags, &shield_damage, &total_damage);
				}

				if ((damaged_object_count == 0 ||
					(allow_parent_body_damage_shielding && TEST_FLAG(damage_resistance->flags, _damage_resistance_takes_body_damage_for_children_bit))) &&
					!TEST_FLAG(damage_definition->flags, _damage_only_hurts_shields_bit))
				{
					if (TEST_FLAG(damage_resistance->flags, _damage_resistance_only_hurt_by_explosives_bit) && !TEST_FLAG(damage_definition->flags, _damage_detonates_explosives_bit))
					{
						total_damage = 0.0f;
					}

					object_damage_body(
						damaged_object_index,
						damaged_object_count == 0 ? region_index : NONE,
						damaged_object_count == 0 ? node_index : NONE,
						damaged_object_count == 0 ? object_normal : NULL,
						damage_resistance,
						damage_material,
						damage_definition,
						damage_data,
						&being_damaged_flags,
						&body_damage,
						&body_damage_multiplier,
						total_damage);
					damaged_object_count = 0;
				}

				if (!caused_damage && (shield_damage > _real_epsilon || body_damage > _real_epsilon))
				{
					if (shield_damage > body_damage)
					{
						damage_data->material_type = damage_resistance->shield_material_type;
						damage_data->material_effect_scale = damaged_object->object.shield_vitality;
					}
					else
					{
						damage_data->material_effect_scale = PIN(damaged_object->object.body_vitality, 0.0f, 1.0f);
					}

#ifdef DEBUG
					if (debug_damage && damaged_object_index == debug_damage_object_index)
					{
						console_printf(FALSE, "%s: \"%s\" \"%s\" k=%0.2f S[%3.2f] B[%3.2f]",
							strrchr(tag_get_name(damage_data->definition_index), '\\') + 1,
							material_get_name(damage_material->type),
							damage_material->name,
							damage_data->scale,
							shield_damage,
							body_damage);
					}
#endif

					caused_damage = TRUE;
				}
			}

			object_damage_aftermath(damaged_object_index, damage_data, being_damaged_flags, shield_damage, body_damage, body_damage_multiplier, body_part);

			if (TEST_FLAG(being_damaged_flags, _object_being_damaged_body_destroyed_bit))
			{
				object_delete(damaged_object_index);
			}
		}
	}
}

void object_damage_update(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (definition->object.collision_model.index != NONE)
	{
		struct damage_resistance *resistance = (struct damage_resistance *)tag_get('coll', definition->object.collision_model.index);

		if (resistance)
		{
			if (TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_no_statistics_bit) ||
				TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_bit) ||
				TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_silent_bit))
			{
				if (!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
				{
					struct game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, struct game_globals_falling_damage);

					if (falling_damage->falling_damage.index != NONE)
					{
						struct damage_data damage_data;

						damage_data_new(&damage_data, falling_damage->falling_damage.index);
						damage_data.scale = 1.0f;
						SET_FLAG(damage_data.flags, _damage_kill_instantly_bit, TRUE);

						if (TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_silent_bit))
						{
							SET_FLAG(damage_data.flags, _damage_silent_bit, TRUE);
						}

						if (TEST_FLAG(object->object.damage_flags, _object_die_act_of_god_no_statistics_bit))
						{
							SET_FLAG(damage_data.flags, _damage_no_statistics_bit, TRUE);
						}

						object_cause_damage(&damage_data, object_index, NONE, NONE, NONE, NULL);
					}
				}

				SET_FLAG(object->object.damage_flags, _object_die_act_of_god_bit, FALSE);
				SET_FLAG(object->object.damage_flags, _object_die_act_of_god_silent_bit, FALSE);
				SET_FLAG(object->object.damage_flags, _object_die_act_of_god_no_statistics_bit, FALSE);
			}

			SET_FLAG(object->object.damage_flags, _object_shield_charging_bit, FALSE);

			if (object->object.maximum_shield_vitality > 0.0f && !TEST_FLAG(object->object.damage_flags, _object_dead_bit))
			{
				if (TEST_FLAG(object->object.damage_flags, _object_shield_over_charging_bit))
				{
					object->object.shield_vitality += SHIELD_OVERCHARGE_RATE;

					if (object->object.shield_vitality >= MAXIMUM_SHIELD_OVERCHARGE)
					{
						object->object.shield_vitality = MAXIMUM_SHIELD_OVERCHARGE;
						SET_FLAG(object->object.damage_flags, _object_shield_over_charging_bit, FALSE);
					}
					else
					{
						SET_FLAG(object->object.damage_flags, _object_shield_charging_bit, TRUE);
					}
				}
				else if (object->object.shield_vitality > 1.0f && game_engine_running())
				{
					long player_index = player_index_from_unit_index(object_index);
					real max_deplete_amount = object->object.shield_vitality - 1.0f;

					if (SHIELD_OVERCHARGE_DECAY_RATE > max_deplete_amount)
					{
						object->object.shield_vitality = 1.0f;
						hud_tick_shield(player_index, max_deplete_amount);
					}
					else
					{
						object->object.shield_vitality -= SHIELD_OVERCHARGE_DECAY_RATE;
						hud_tick_shield(player_index, SHIELD_OVERCHARGE_DECAY_RATE);
					}
				}
				else if (object->object.shield_vitality < 1.0f)
				{
					if (object->object.shield_stun_ticks == 0)
					{
						real recharge_amount = resistance->runtime_shield_recharge_velocity;

						recharge_amount *= game_difficulty_get_team_value(_game_difficulty_enemy_recharge_scale, object->object.owner_team_index);

						if (TEST_FLAG(object->object.damage_flags, _object_shield_depleted_bit))
						{
							damage_effect_new_on_object(resistance->shield_recharging_effect.index, object_index);
							SET_FLAG(object->object.damage_flags, _object_shield_depleted_bit, FALSE);
							object_permutation_shield_regions(object_index, TRUE);
						}

						SET_FLAG(object->object.damage_flags, _object_shield_charging_bit, TRUE);
						object->object.shield_vitality += recharge_amount;

						if (object->object.shield_vitality > 1.0f)
						{
							object->object.shield_vitality = 1.0f;
							SET_FLAG(object->object.damage_flags, _object_shield_charging_bit, FALSE);
						}
					}
					else
					{
						object->object.shield_stun_ticks -= 1;
					}
				}
			}

			if (object->object.body_damage_decay_timer != NONE)
			{
				object->object.body_damage_decay_timer++;

				if (object->object.body_damage_decay_timer >= 0)
				{
					object->object.current_body_damage -= DAMAGE_DECAY_RATE;
				}

				if (object->object.body_damage_decay_timer >= RECENT_DAMAGE_DECAY_DELAY)
				{
					object->object.recent_body_damage -= DAMAGE_DECAY_RATE;
				}

				object->object.current_body_damage = MAX(0.0f, object->object.current_body_damage);
				object->object.recent_body_damage = MAX(0.0f, object->object.recent_body_damage);

				if (object->object.current_body_damage == 0.0f && object->object.recent_body_damage == 0.0f)
				{
					object->object.body_damage_decay_timer = NONE;
				}
			}

			if (object->object.shield_damage_decay_timer != NONE)
			{
				object->object.shield_damage_decay_timer++;

				if (object->object.shield_damage_decay_timer >= 0)
				{
					object->object.current_shield_damage -= DAMAGE_DECAY_RATE;
				}

				if (object->object.shield_damage_decay_timer >= RECENT_DAMAGE_DECAY_DELAY)
				{
					object->object.recent_shield_damage -= DAMAGE_DECAY_RATE;
				}

				object->object.current_shield_damage = MAX(0.0f, object->object.current_shield_damage);
				object->object.recent_shield_damage = MAX(0.0f, object->object.recent_shield_damage);

				if (object->object.current_shield_damage == 0.0f && object->object.recent_shield_damage == 0.0f)
				{
					object->object.shield_damage_decay_timer = NONE;
				}
			}
		}
	}
}

static void area_of_effect_cause_damage_to_object(
	struct damage_data *damage_data,
	long object_index,
	boolean damage_next_object)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	struct damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);
	boolean damage_object = !TEST_FLAG(object->object.flags, _object_hidden_bit);
	boolean did_damage = FALSE;
	boolean infection_form = FALSE;
	boolean obstructed;

	collision_log_begin_user(THIS_FILE, 601, _collision_user_area_damage);

	if (damage_object && TEST_FLAG(_object_mask_unit, object->object.type) && damage_effect_definition->damage.area_of_effect_core_radius > _real_epsilon)
	{
		real_vector3d core_axis;
		real_vector3d x_axis;
		real_vector3d y_axis;
		short core_index;

		obstructed = TRUE;
		vector_from_points3d(&damage_data->epicenter, &object->object.bounding_sphere_center, &core_axis);
		normalize3d(perpendicular3d(&core_axis, &x_axis));
		normalize3d(cross_product3d(&core_axis, &x_axis, &y_axis));

		for (core_index = 0; core_index < NUMBER_OF_AREA_OF_EFFECT_CORE_RAYS; core_index++)
		{
			real_vector3d offset;
			real_point3d offset_point;
			struct collision_result collision;

			switch (core_index)
			{
			case 0:
				scale_vector3d(&x_axis, damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 1:
				scale_vector3d(&x_axis, -damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 2:
				scale_vector3d(&y_axis, damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			case 3:
				scale_vector3d(&y_axis, -damage_effect_definition->damage.area_of_effect_core_radius, &offset);
				break;
			}

			collision_test_vector(_damage_area_of_effect_collision_flags, &damage_data->epicenter, &offset, object_get_ultimate_parent(object_index), &collision);
			offset_point = collision.point;
			if (!collision_test_line(_damage_area_of_effect_collision_flags, &offset_point, &object->object.bounding_sphere_center, object_get_ultimate_parent(object_index), &collision))
			{
				obstructed = FALSE;
			}
		}
	}
	else
	{
		struct collision_result collision;

		obstructed = collision_test_line(_damage_area_of_effect_collision_flags, &damage_data->epicenter, &object->object.bounding_sphere_center, object_get_ultimate_parent(object_index), &collision);
	}

	if (obstructed)
	{
		damage_object = FALSE;
	}

	collision_log_end_user(THIS_FILE, 660);

	if (TEST_FLAG(damage_effect_definition->damage.flags, _damage_does_not_hurt_owner_bit) && object_index == damage_data->owner_object_index)
	{
		damage_object = FALSE;
	}

	if (TEST_FLAG(damage_effect_definition->damage.flags, _damage_does_not_hurt_friends_bit) &&
		!game_team_is_enemy(object->object.owner_team_index, damage_data->owner_team_index))
	{
		damage_object = FALSE;
	}

	if (damage_object && TEST_FLAG(damage_effect_definition->damage.flags, _damage_infection_form_pop_bit))
	{
		damage_object = FALSE;

		if (TEST_FLAG(_object_mask_unit, object->object.type))
		{
			struct unit_definition *unit_definition = unit_definition_get(object->definition_index);

			if (TEST_FLAG(unit_definition->unit.flags, _unit_is_inconsequential_bit) && object_index != damage_data->owner_object_index)
			{
				real toughness = game_difficulty_get_value(_game_difficulty_infection_form_toughness);

				damage_object = TRUE;

				if ((toughness > 0.0f || TEST_FLAG(damage_effect_definition->damage.flags, _damage_does_not_hurt_infection_forms_bit)) &&
					TEST_FLAG(damage_data->flags, _damage_damaged_one_object_bit))
				{
					damage_object = FALSE;
				}

				if (toughness > 0.0f && real_random() < toughness / 4.0f)
				{
					damage_object = FALSE;
				}

				infection_form = TRUE;
			}
		}
	}

	SET_FLAG(damage_data->flags, _damage_area_of_effect_bit, TRUE);

	if (damage_object)
	{
		real distance;
		real scale;
		real falloff_range;

		vector_from_points3d(&damage_data->epicenter, &object->object.bounding_sphere_center, &damage_data->direction);
		distance = normalize3d(&damage_data->direction);
		falloff_range = damage_effect_definition->cutoff_radius - damage_effect_definition->falloff_radius;
		scale = falloff_range > 0.0f ? 1.0f - (distance - damage_effect_definition->falloff_radius) / falloff_range : 1.0f;
		scale = PIN(scale, 0.0f, 1.0f);

		if (!TEST_FLAG(damage_effect_definition->flags, 0))
		{
			damage_data->scale = scale;
		}

		if (scale > 0.0f)
		{
			object_cause_damage(damage_data, object_index, NONE, NONE, NONE, NULL);
			did_damage = TRUE;
		}

		if (definition->object.collision_model.index != NONE)
		{
			struct damage_resistance *resistance = (struct damage_resistance *)tag_get('coll', definition->object.collision_model.index);

			if (TEST_FLAG(resistance->flags, _damage_resistance_children_take_area_damage_bit) && object->object.first_child_object_index != NONE)
			{
				area_of_effect_cause_damage_to_object(damage_data, object->object.first_child_object_index, TRUE);
			}
		}
	}

	if (infection_form && (!damage_object || did_damage))
	{
		SET_FLAG(damage_data->flags, _damage_damaged_one_object_bit, TRUE);
	}

	if (damage_next_object && object->object.next_object_index != NONE)
	{
		area_of_effect_cause_damage_to_object(damage_data, object->object.next_object_index, TRUE);
	}
}

void area_of_effect_cause_damage(
	struct damage_data *damage_data,
	long unlucky_object_index)
{
	long object_indices[MAXIMUM_OBJECTS_IN_AREA_OF_EFFECT];
	short object_count;
	short i;
	struct damage_effect_definition *damage_effect_definition = damage_effect_definition_get(damage_data->definition_index);

	object_count = objects_in_sphere(0, 0, &damage_data->location, &damage_data->origin, damage_effect_definition->cutoff_radius, object_indices, MAXIMUM_OBJECTS_IN_AREA_OF_EFFECT);

	for (i = 0; i < object_count; i++)
	{
		area_of_effect_cause_damage_to_object(damage_data, object_indices[i], FALSE);
	}

	breakable_surface_damage_area_of_effect(damage_data);
}
