/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include "math/color_math.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "bitmaps/bitmap_utilities.h"
#include "cache/predicted_resources.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "effects/contrails.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "effects/particle_systems.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/memory_pool.h"
#include "models/model_animations.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "objects/damage.h"
#include "objects/object_deleted_procs.h"
#include "objects/object_lights.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "physics/collision_bsp.h"
#include "physics/collision_usage.h"
#include "physics/physics_definitions.h"
#include "physics/collisions.h"
#include "devices/device_machines.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/physics.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\objects.c"

enum
{
	MAXIMUM_OBJECT_NAMES_PER_SCENARIO = 512
};

enum
{
	MAXIMUM_DUMPS = 1024
};

enum
{
	_objects_search_collideable_bit = 0,
	_objects_search_noncollideable_bit
};

/* ---------- types */

struct object_globals
{
	boolean initial_placement;
	boolean object_marker_initialized;
	boolean force_garbage_collection;
	short active_garbage_object_count;
	long first_garbage_object_index;
	unsigned long last_active_cluster_bits[16];
	unsigned long active_cluster_bits[16];
	long last_garbage_warn_time;
	short pvs_activation_type;
	union
	{
		long object_index;
		short cluster_index;
	} pvs_activation;
};

/* ---------- garbage collection */

#define GARBAGE_COLLECTION_WORKING_MEMORY_SIZE (4 * 1024)

struct garbage_collection_procedure
{
	void (*prepare)(void *working_memory, word working_memory_size);
	boolean (*release)(char *result_description, boolean *more_to_release, void *working_memory, word working_memory_size);
};

/* ---------- prototypes */

static long object_header_new(struct data_array *data, short size, long desired_index);
static void object_header_delete(struct data_array *data, long index);
static void object_postprocess_node_matrices(long object_index);
static void object_choose_random_change_colors(long object_index, real_rgb_color const *change_colors);
static short object_find_region_permutations_available_with_variant(struct model_region *region, short variant_number, short *permutation_indices);
static short object_determine_variant_number(long object_index, struct model *model);
static void object_add_to_list(long *first_object_reference, long object_index);
static void object_remove_from_list(long *first_object_reference, long object_index);
static void object_compute_change_colors(long object_index);
static void object_compute_function_values(long object_index);
static void attachments_new(long object_index);
static void object_connect_lights(long object_index, boolean disconnect, boolean reconnect);
static void object_name_list_allocate(void);
static void object_name_list_free(void);
static void object_name_list_clear(void);
static void object_name_list_new(long object_index, short name_index);
static void object_name_list_delete(long object_index);
static long object_name_list_lookup(short name_index);
static long recursive_object_adder(long object_index, boolean (*add_object_function)(long, void *), void *custom_data, long object_count, long maximum_object_count, long *object_indices);
static boolean object_select_random_region_permutations_by_variant(long object_index, struct model *model, short variant_number);
static void object_choose_random_region_permutations(long object_index);
static void object_create_attachments(long object_index);
static void object_delete_initial_recursive(long object_index, boolean delete_siblings);
static void attachments_delete(long object_index);
static boolean object_update(long object_index);
static void object_delete_attachments(long object_index);
static void object_delete_recursive(long object_index, boolean delete_siblings);

/* ---------- globals */

static struct garbage_collection_procedure const garbage_collection_procedures[] =
{
	{ NULL, (boolean (*)(char *, boolean *, void *, word))ai_release_inactive_swarms },
	{ ai_find_inactive_encounters, ai_release_inactive_encounters },
	{ NULL, NULL }
};

struct data_array *object_header_data;
struct cluster_partition collideable_object_cluster_partition;
struct cluster_partition noncollideable_object_cluster_partition;
long global_object_marker;
boolean debug_object_garbage_collection;
boolean debug_objects_bounding_spheres = TRUE;
boolean debug_objects_collision_models = TRUE;
boolean debug_objects_position_velocity = FALSE;
extern boolean debug_objects_root_node;
extern boolean debug_objects_names;
extern boolean debug_objects_physics;
extern boolean debug_objects_pathfinding_spheres;

static struct object_globals *object_globals;
static struct memory_pool *object_memory_pool;
static long *object_name_list;

/* ---------- public code */

long cluster_get_first_noncollideable_object(
	long *reference_index,
	short cluster_index)
{
	return cluster_partition_get_first_datum(&noncollideable_object_cluster_partition, reference_index, cluster_index);
}

long cluster_get_next_noncollideable_object(
	long *reference_index)
{
	return cluster_partition_get_next_datum(&noncollideable_object_cluster_partition, reference_index);
}

long cluster_get_first_collideable_object(
	long *reference_index,
	short cluster_index)
{
	return cluster_partition_get_first_datum(&collideable_object_cluster_partition, reference_index, cluster_index);
}

long cluster_get_next_collideable_object(
	long *reference_index)
{
	return cluster_partition_get_next_datum(&collideable_object_cluster_partition, reference_index);
}

short object_get_next_cluster(
	struct object_cluster_iterator *iterator,
	long object_index)
{
	match_assert(THIS_FILE, 1049, iterator->cluster_partition==&collideable_object_cluster_partition || iterator->cluster_partition==&noncollideable_object_cluster_partition);

	return cluster_partition_get_next_cluster(iterator->cluster_partition, &iterator->reference_index);
}

void *object_try_and_get_and_verify_type(
	long object_index,
	unsigned long valid_type_flags)
{
	struct object_header_datum *object_header = (struct object_header_datum *)datum_try_and_get(object_header_data, object_index);
	void *result = NULL;

	if (object_header && TEST_FLAG(valid_type_flags, object_header->type))
	{
		result = object_header->datum;
	}

	return result;
}

#ifdef DEBUG
void *object_get_and_verify_type(
	long object_index,
	unsigned long valid_type_flags)
{
	struct object_datum *object = object_header_get(object_index)->datum;

	match_vassert(THIS_FILE, 1690, TEST_FLAG(valid_type_flags, object->object.type), csprintf(temporary,
		"got an object type we didn't expect (expected one of 0x%08x but got #%d).", valid_type_flags, object->object.type));

	return object;
}
#endif

void object_iterator_new(
	struct object_iterator *iterator,
	unsigned long type_flags,
	byte flags)
{
#ifdef DEBUG
	data_verify(object_header_data);
#endif
	iterator->signature = 0x86868686;
	iterator->type_flags = type_flags;
	iterator->flags = flags;
	iterator->absolute_index = 0;
	iterator->index = NONE;
}

void *object_iterator_next(
	struct object_iterator *iterator)
{
	struct object_header_datum *object_header;
	short absolute_index;
	short count;
	void *result = NULL;

	match_vassert(THIS_FILE, 1720, iterator->signature==0x86868686, "uninitialized iterator passed to object_iterator_next()");
#ifdef DEBUG
	data_verify(object_header_data);
#endif

	absolute_index = iterator->absolute_index;
	object_header = (struct object_header_datum *)object_header_data->data + absolute_index;
	count = object_header_data->count;

	while (absolute_index < count)
	{
		long index = BUILD_DATUM_INDEX(object_header->identifier, absolute_index);

		absolute_index++;

		if (!DATUM_IS_FREE(object_header) &&
			(object_header->flags & iterator->flags) == iterator->flags &&
			TEST_FLAG(iterator->type_flags, object_header->type))
		{
			iterator->index = index;
			result = object_header->datum;
			break;
		}

		object_header++;
	}

	iterator->absolute_index = absolute_index;

	return result;
}

long object_get_ultimate_parent(
	long object_index)
{
	long result = NONE;

	while (object_index != NONE)
	{
		result = object_index;
		object_index = object_get(object_index)->object.parent_object_index;
	}

	return result;
}

void object_add_scenario_permutation(
	long object_index,
	struct scenario_object_permutation *permutation)
{
	return;
}

void object_set_object_index_for_name_index(
	short name_index,
	long object_index)
{
	if (name_index >= 0 && name_index < global_scenario_get()->object_names.count)
	{
		object_name_list[name_index] = object_index;
	}
}

void objects_fix_for_deleted_object(
	long deleted_object_index)
{
	struct object_iterator iterator;
	struct object_datum *object;

	object_iterator_new(&iterator, _object_mask_all, 0);

	while ((object = (struct object_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (object->object.umbrella_shield_object_index == deleted_object_index)
		{
			object->object.umbrella_shield_object_index = NONE;
		}

		object_type_handle_deleted_object(iterator.index, deleted_object_index);
	}
}

void object_set_garbage(
	long object_index,
	boolean garbage)
{
	struct object_datum *object = object_get(object_index);
	struct object_datum *garbage_object;
	long garbage_object_index;

#ifdef DEBUG
	for (garbage_object_index = object_globals->first_garbage_object_index;
		garbage_object_index != NONE;
		garbage_object_index = garbage_object->object.next_garbage_object_index)
	{
		garbage_object = object_get(garbage_object_index);
		match_assert(THIS_FILE, 1952, TEST_FLAG(garbage_object->object.flags, _object_garbage_bit));
	}
#endif

	if (garbage)
	{
		if (!TEST_FLAG(object->object.flags, _object_garbage_bit) && !TEST_FLAG(object->object.flags, _object_cannot_be_garbage_bit))
		{
			object->object.next_garbage_object_index = object_globals->first_garbage_object_index;
			object_globals->first_garbage_object_index = object_index;
			SET_FLAG(object->object.flags, _object_garbage_bit, TRUE);
		}
	}
	else if (TEST_FLAG(object->object.flags, _object_garbage_bit))
	{
		long *reference = &object_globals->first_garbage_object_index;

		while (*reference != object_index)
		{
			reference = &object_get(*reference)->object.next_garbage_object_index;
		}

		*reference = object->object.next_garbage_object_index;
		object->object.next_garbage_object_index = NONE;
		SET_FLAG(object->object.flags, _object_garbage_bit, FALSE);
	}

#ifdef DEBUG
	for (garbage_object_index = object_globals->first_garbage_object_index;
		garbage_object_index != NONE;
		garbage_object_index = garbage_object->object.next_garbage_object_index)
	{
		garbage_object = object_get(garbage_object_index);
		match_assert(THIS_FILE, 2006, TEST_FLAG(garbage_object->object.flags, _object_garbage_bit));
	}
#endif
}

void garbage_collect_now(
	void)
{
	object_globals->force_garbage_collection = TRUE;
}

void objects_information_get(
	struct objects_information *information)
{
	struct object_header_datum *object_header;
	short absolute_index;

	csmemset(information, 0, sizeof(struct objects_information));

	object_header = (struct object_header_datum *)object_header_data->data;

	for (absolute_index = 0; absolute_index < object_header_data->count; absolute_index++, object_header++)
	{
		if (!DATUM_IS_FREE(object_header))
		{
			information->object_count++;

			if (TEST_FLAG(object_header->flags, _object_header_active_bit))
			{
				information->active_object_count++;
			}
		}
	}

	information->used_memory = 1.0f - memory_pool_get_contiguous_free_size(object_memory_pool) * (1.0f / MEG);
}

void object_pvs_set_object(
	long object_index)
{
	if (object_index == NONE)
	{
		object_globals->pvs_activation_type = 0;
	}
	else
	{
		object_globals->pvs_activation_type = 1;
		object_globals->pvs_activation.object_index = object_index;
	}
}

void object_pvs_set_camera_point(
	short camera_point_index)
{
	if (camera_point_index == NONE)
	{
		object_globals->pvs_activation_type = 0;
	}
	else
	{
		struct scenario_cutscene_camera_point *camera_point = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_camera_points, camera_point_index, struct scenario_cutscene_camera_point);
		struct location location;

		scenario_location_from_point(&location, &camera_point->position);

		if (location.cluster_index == NONE)
		{
#ifdef DEBUG
			error(2, "object_pvs_set_camera_point: camera point %s is outside the map", camera_point->name);
#endif
			object_globals->pvs_activation_type = 0;
		}
		else
		{
			object_globals->pvs_activation_type = 2;
			object_globals->pvs_activation.cluster_index = location.cluster_index;
		}
	}
}

void object_pvs_clear(
	void)
{
	object_globals->pvs_activation_type = 0;
}

short objects_get_activating_cluster_index(
	void)
{
	short result = NONE;

	switch (object_globals->pvs_activation_type)
	{
	case 1:
		if (object_try_and_get(object_globals->pvs_activation.object_index))
		{
			struct object_datum *parent_object = object_get(object_get_ultimate_parent(object_globals->pvs_activation.object_index));

			if (TEST_FLAG(parent_object->object.flags, _object_connected_to_map_bit) && parent_object->object.location.cluster_index != NONE)
			{
				match_assert(THIS_FILE, 2279, parent_object->object.location.cluster_index>=0 && parent_object->object.location.cluster_index<global_structure_bsp_get()->clusters.count);
				result = parent_object->object.location.cluster_index;
			}
		}
		else
		{
			object_globals->pvs_activation_type = 0;
		}
		break;

	case 2:
		result = object_globals->pvs_activation.cluster_index;
		break;
	}

	return result;
}

void object_definition_predict(
	long definition_index)
{
	if (definition_index != NONE)
	{
		predicted_resources_precache(&object_definition_get(definition_index)->object.predicted_resources);
	}
}

void object_predict(
	long object_index)
{
	while (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);

		object_definition_predict(object->definition_index);
		object_predict(object->object.first_child_object_index);
		object_index = object->object.next_object_index;
	}
}

void object_beautify(
	long object_index,
	boolean beautiful)
{
	if (object_index != NONE)
	{
		SET_FLAG(object_get(object_index)->object.flags, _object_cinematic_lod_bit, beautiful);
	}
}

static long object_header_new(
	struct data_array *data,
	short size,
	long desired_index)
{
	long index = desired_index == NONE ? datum_new(data) : datum_new_at_index(data, desired_index);

	if (index != NONE)
	{
		struct object_header_datum *object_header = DATUM_GET(data, index, struct object_header_datum);

		if (memory_pool_block_allocate(object_memory_pool, (void **)&object_header->datum, size))
		{
			object_header->data_size = size;
			csmemset(object_header->datum, 0, size);
		}
		else
		{
			datum_delete(data, index);
			index = NONE;
		}
	}

	return index;
}

static void object_header_delete(
	struct data_array *data,
	long index)
{
	struct object_header_datum *object_header = DATUM_GET(data, index, struct object_header_datum);

	if (object_header->datum)
	{
		memory_pool_block_free(object_memory_pool, (void **)&object_header->datum);
	}

	datum_delete(data, index);
	object_header->datum = NULL;
	object_header->flags = 0;
}

#ifdef DEBUG
void *object_header_block_get(
	long object_index,
	struct object_header_block_reference *reference)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	byte *object = (byte *)object_get(object_index);

	match_assert(THIS_FILE, 2443, reference->offset>0);
	match_assert(THIS_FILE, 2444, reference->offset+reference->size<=object_header->data_size);

	return object + reference->offset;
}
#endif

boolean object_header_block_allocate(
	long object_index,
	short block_reference_offset,
	short size)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	boolean success = FALSE;

	match_assert(THIS_FILE, 2459, size>=0);
	match_assert(THIS_FILE, 2460, object_header->data_size+size<=SHORT_MAX);
	match_assert(THIS_FILE, 2462, block_reference_offset>=0);
	match_assert(THIS_FILE, 2463, block_reference_offset+sizeof(struct object_header_block_reference)<=object_header->data_size);

	if (memory_pool_block_reallocate(object_memory_pool, (void **)&object_header->datum, object_header->data_size + size))
	{
		unsigned short offset = object_header->data_size;
		struct object_header_block_reference *reference;

		object_header->data_size += size;
		reference = (struct object_header_block_reference *)((byte *)object_get(object_index) + block_reference_offset);
		reference->offset = offset;
		reference->size = size;
		csmemset((byte *)object_header->datum + (short)offset, 0, size);
		success = TRUE;
	}

	return success;
}

static void object_postprocess_node_matrices(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (definition->object.model.index != NONE && definition->object.animation_graph.index != NONE)
	{
		object_type_postprocess_node_matrices(object_index, (real_matrix4x3 *)object_header_block_get(object_index, &object->object.node_matrices));
	}
}

static void object_choose_random_change_colors(
	long object_index,
	real_rgb_color const *change_colors)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	short change_color_index;

	for (change_color_index = 0; change_color_index < NUMBER_OF_OBJECT_CHANGE_COLORS; change_color_index++)
	{
		real_rgb_color const *change_color_source = &change_colors[change_color_index];
		real_rgb_color *base_change_color = &object->object.base_change_colors[change_color_index];
		real_rgb_color *outgoing_change_color = &object->object.outgoing_change_colors[change_color_index];

		*base_change_color = *change_color_source;

		if (change_color_index < definition->object.change_colors.count)
		{
			struct object_change_color_definition *change_color = TAG_BLOCK_GET_ELEMENT(&definition->object.change_colors, change_color_index, struct object_change_color_definition);
			real random = (real)fmod(fabs((object->object.position.z * 744.12415f + object->object.position.x * 315.89313f + object->object.position.y * 587.12946f) +
				change_color_index * 431.12894f), 1.0);
			short permutation_index;

			for (permutation_index = 0; permutation_index < change_color->permutations.count; permutation_index++)
			{
				struct object_change_color_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&change_color->permutations, permutation_index, struct object_change_color_permutation);

				if (random <= permutation->weight)
				{
					rgb_colors_interpolate(base_change_color, 1, &permutation->color_lower_bound, &permutation->color_upper_bound,
						(real)fmod(fabs(object->object.position.y) + change_color_index * 0.71211f, 1.0));
					break;
				}
			}
		}

		outgoing_change_color->red = PIN(base_change_color->red, 0.0f, 1.0f);
		outgoing_change_color->green = PIN(base_change_color->green, 0.0f, 1.0f);
		outgoing_change_color->blue = PIN(base_change_color->blue, 0.0f, 1.0f);
	}
}

static short object_find_region_permutations_available_with_variant(
	struct model_region *region,
	short variant_number,
	short *permutation_indices)
{
	short count = 0;
	short permutation_index;

	for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
	{
		struct model_region_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, struct model_region_permutation);

		if (!TEST_FLAG(permutation->flags, 0) &&
			(permutation->variant_number == variant_number || (variant_number == NONE && permutation->variant_number < 100)))
		{
			permutation_indices[count++] = permutation_index;
		}
	}

	return count;
}

static short object_determine_variant_number(
	long object_index,
	struct model *model)
{
	struct object_datum *object = object_get(object_index);
	short variant_number = 0;
	short region_index;

	for (region_index = 0; region_index < model->regions.count && variant_number == 0; region_index++)
	{
		struct model_region *region = TAG_BLOCK_GET_ELEMENT(&model->regions, region_index, struct model_region);
		long permutation_index = object->object.region_permutations[region_index];

		if (permutation_index < region->permutations.count)
		{
			variant_number = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, struct model_region_permutation)->variant_number;
		}
	}

	return variant_number;
}

static void object_add_to_list(
	long *first_object_reference,
	long object_index)
{
	object_get(object_index)->object.next_object_index = *first_object_reference;
	*first_object_reference = object_index;
}

static void object_remove_from_list(
	long *first_object_reference,
	long object_index)
{
	while (*first_object_reference != NONE)
	{
		struct object_datum *object = object_get(*first_object_reference);

		if (*first_object_reference == object_index)
		{
			*first_object_reference = object->object.next_object_index;
			object->object.next_object_index = NONE;
			break;
		}

		first_object_reference = &object->object.next_object_index;
		match_assert(THIS_FILE, 3179, *first_object_reference!=NONE);
	}
}

static __inline real object_get_function_reference_value(
	struct object_datum const *object,
	short function_reference)
{
	return function_reference >= NUMBER_OF_INCOMING_OBJECT_FUNCTIONS + 1 ?
		object->object.outgoing_function_values[function_reference - 1 - NUMBER_OF_INCOMING_OBJECT_FUNCTIONS] :
		object->object.incoming_function_values[function_reference - 1];
}

static void object_compute_change_colors(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	short change_color_index;

	if (TEST_FLAG(definition->object.runtime_flags, _object_runtime_scaled_change_colors_bit))
	{
		for (change_color_index = 0; change_color_index < definition->object.change_colors.count; change_color_index++)
		{
			struct object_change_color_definition *change_color = TAG_BLOCK_GET_ELEMENT(&definition->object.change_colors, change_color_index, struct object_change_color_definition);

			if (change_color->scaled_by)
			{
				real value = object_get_function_reference_value(object, change_color->scaled_by);

				rgb_colors_interpolate(&object->object.outgoing_change_colors[change_color_index], change_color->scale_flags,
					&change_color->color_lower_bound, &change_color->color_upper_bound, value);
			}

			if (change_color->darken_by)
			{
				real value = object_get_function_reference_value(object, change_color->darken_by);

				object->object.outgoing_change_colors[change_color_index].red *= value;
				object->object.outgoing_change_colors[change_color_index].green *= value;
				object->object.outgoing_change_colors[change_color_index].blue *= value;
			}

			object->object.outgoing_change_colors[change_color_index].red = PIN(object->object.outgoing_change_colors[change_color_index].red, 0.0f, 1.0f);
			object->object.outgoing_change_colors[change_color_index].green = PIN(object->object.outgoing_change_colors[change_color_index].green, 0.0f, 1.0f);
			object->object.outgoing_change_colors[change_color_index].blue = PIN(object->object.outgoing_change_colors[change_color_index].blue, 0.0f, 1.0f);
		}
	}
}

static void object_compute_function_values(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	real time = (game_time_get() + DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index) * 57) * (1.0f / 30.0f);
	short function_index;

	for (function_index = 0; function_index < definition->object.functions.count; function_index++)
	{
		struct object_function_definition *function = TAG_BLOCK_GET_ELEMENT(&definition->object.functions, function_index, struct object_function_definition);
		boolean active = TRUE;
		real period = function->runtime_one_over_period;
		real value;

		if (function->scale_period_by_function_index)
		{
			real scale = object_get_function_reference_value(object, function->scale_period_by_function_index);

			if (scale > 0.0f)
			{
				period /= scale;
			}
		}

		value = periodic_function_evaluate(function->function_type, period * time);

		if (function->scale_function_by_function_index)
		{
			value *= object_get_function_reference_value(object, function->scale_function_by_function_index);
		}

		if (TEST_FLAG(function->flags, _object_function_invert_bit))
		{
			value = 1.0f - value;
		}

		if (function->wobble_magnitude != 0.0f)
		{
			value += (periodic_function_evaluate(function->wobble_function_type, time * function->wobble_period) - 0.5f) * function->wobble_magnitude * 2.0f;
		}

		if (function->square_wave_threshold != 0.0f)
		{
			value = value > function->square_wave_threshold ? 1.0f : 0.0f;
		}

		if (function->step_count > 1)
		{
			value = (real)floor(function->step_count * value) * function->runtime_reciprocal_step_count;
		}

		if (function->runtime_reciprocal_sawtooth_count > 0.0f)
		{
			value = (real)fmod(value, function->runtime_reciprocal_sawtooth_count);
		}

		if (function->add_function_index)
		{
			value += object_get_function_reference_value(object, function->add_function_index);

			if (value > 1.0f)
			{
				value = 1.0f;
			}
		}

		if (function->scale_result_by_function_index)
		{
			value *= object_get_function_reference_value(object, function->scale_result_by_function_index);
		}

		value = transition_function_evaluate(function->map_result_to_transition_function, value);

		if (function->scale_by > 0.0f)
		{
			value *= function->scale_by;
		}

		if (function->bounds_mode == _object_function_scale_to_fit_bounds)
		{
			value = (function->upper_bound - function->lower_bound) * value + function->lower_bound;

			if (function->lower_bound + 0.0001f >= value)
			{
				active = TEST_FLAG(function->flags, _object_function_always_active_bit);
			}
		}
		else
		{
			if (function->lower_bound + 0.0001f >= value)
			{
				value = function->lower_bound;
				active = TEST_FLAG(function->flags, _object_function_always_active_bit);
			}

			if (value > function->upper_bound)
			{
				value = function->upper_bound;
			}

			if (function->bounds_mode == _object_function_clip_to_bounds_and_normalize)
			{
				value = (value - function->lower_bound) * function->runtime_reciprocal_bounds_range;
			}
		}

		if (function->turn_off_with_function_index != NONE && !TEST_FLAG(object->object.functions_active_flags, function->turn_off_with_function_index))
		{
			active = FALSE;
		}

		if (TEST_FLAG(function->flags, _object_function_additive_bit))
		{
			value = (real)fmod(value + object->object.outgoing_function_values[function_index], 1.0);
		}

		object->object.outgoing_function_values[function_index] = value;
		SET_FLAG(object->object.functions_active_flags, function_index, active);
	}
}

void object_scripting_set_collideable(
	long object_index,
	boolean collideable)
{
	if (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);

		SET_FLAG(object->object.flags, _object_no_collisions_bit, !collideable);
	}
}

void object_marker_begin(
	void)
{
	match_assert(THIS_FILE, 3503, !object_globals->object_marker_initialized);

	global_object_marker++;
	object_globals->object_marker_initialized = TRUE;
}

void object_marker_end(
	void)
{
	match_assert(THIS_FILE, 3514, object_globals->object_marker_initialized);

	object_globals->object_marker_initialized = FALSE;
}

boolean object_unmarked_function(
	long object_index)
{
	struct object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 3526, object_globals->object_marker_initialized);

	if (object->object.magic_number != global_object_marker)
	{
		return TRUE;
	}

	return FALSE;
}

boolean object_mark_function(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	match_assert(THIS_FILE, 3543, object_globals->object_marker_initialized);

	if (object->object.magic_number != global_object_marker)
	{
		object->object.magic_number = global_object_marker;
		return TRUE;
	}

	return FALSE;
}

static void attachments_new(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	short attachment_index;

	for (attachment_index = 0; attachment_index < definition->object.attachments.count; attachment_index++)
	{
		struct object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&definition->object.attachments, attachment_index, struct object_attachment_definition);
		short type = NONE;
		long index = NONE;

		if (attachment->type.index != NONE)
		{
			switch (attachment->type.group_tag)
			{
			case 'ligh':
				type = _object_attachment_type_light;
				break;
			case 'lsnd':
				type = _object_attachment_type_looping_sound;
				break;
			case 'effe':
				type = _object_attachment_type_effect;
				break;
			case 'cont':
				type = _object_attachment_type_contrail;
				break;
			case 'pctl':
				type = _object_attachment_type_particle_system;
				break;
			}
		}

		switch (type)
		{
		case _object_attachment_type_light:
			index = light_new(attachment->type.index, object_index, attachment_index,
				(word)attachment->primary_scale_function_reference - 1, (word)attachment->change_color_reference - 1);

			if (index != NONE)
			{
				SET_FLAG(object->object.flags, _object_has_attached_lights_bit, TRUE);
			}
			break;

		case _object_attachment_type_looping_sound:
			index = game_looping_sound_new(object_index, attachment->type.index, attachment->marker_name,
				(word)attachment->primary_scale_function_reference - 1);

			if (index != NONE)
			{
				SET_FLAG(object->object.flags, _object_has_attached_looping_sounds_bit, TRUE);
			}
			break;

		case _object_attachment_type_effect:
			index = effect_new_looping(attachment->type.index, object_index, attachment->primary_scale_function_reference - 1,
				(word)attachment->secondary_scale_function_reference - 1, (word)attachment->change_color_reference - 1);
			break;

		case _object_attachment_type_contrail:
			index = contrail_new(attachment->type.index, object_index, attachment_index);
			break;

		case _object_attachment_type_particle_system:
			index = particle_system_new_attached(attachment->type.index, object_index, attachment_index);
			break;
		}

		object->object.attachment_types[attachment_index] = (char)type;
		object->object.attachment_indices[attachment_index] = index;
	}
}

static void object_connect_lights(
	long object_index,
	boolean disconnect,
	boolean reconnect)
{
	struct object_datum *object = object_get(object_index);

	if (TEST_FLAG(object->object.flags, _object_has_attached_lights_bit))
	{
		struct object_definition *definition = object_definition_get(object->definition_index);
		short attachment_index;

		for (attachment_index = 0; attachment_index < definition->object.attachments.count; attachment_index++)
		{
			if (object->object.attachment_types[attachment_index] == _object_attachment_type_light &&
				object->object.attachment_indices[attachment_index] != NONE)
			{
				if (disconnect)
				{
					light_disconnect_from_map(object->object.attachment_indices[attachment_index]);
				}

				if (reconnect)
				{
					light_reconnect_to_map(object->object.attachment_indices[attachment_index]);
				}
			}
		}
	}
}

static void object_name_list_allocate(
	void)
{
	object_name_list = (long *)game_state_malloc("object name list", NULL, MAXIMUM_OBJECT_NAMES_PER_SCENARIO * sizeof(long));
	match_assert(THIS_FILE, 4072, object_name_list);
}

static void object_name_list_free(
	void)
{
	return;
}

static void object_name_list_clear(
	void)
{
	csmemset(object_name_list, NONE, MAXIMUM_OBJECT_NAMES_PER_SCENARIO * sizeof(long));
}

static void object_name_list_new(
	long object_index,
	short name_index)
{
	struct object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4099, name_index>=0 && name_index<MAXIMUM_OBJECT_NAMES_PER_SCENARIO);

	if (object_name_list[name_index] == NONE)
	{
		object_name_list[name_index] = object_index;
		object->object.name_index = name_index;
	}
	else
	{
		error(2, "an object with the name '%s' already exists!",
			TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, name_index, struct scenario_object_name)->name);
	}
}

static void object_name_list_delete(
	long object_index)
{
	struct object_datum *object = object_get(object_index);

	if (object->object.name_index != NONE)
	{
		struct scenario *scenario = global_scenario_get();
		short name_index;

		object->object.name_index = NONE;

		for (name_index = 0; name_index < scenario->object_names.count; name_index++)
		{
			if (object_name_list[name_index] == object_index)
			{
				object_name_list[name_index] = NONE;
			}
		}
	}
}

static long object_name_list_lookup(
	short name_index)
{
	if (name_index >= 0 && name_index < MAXIMUM_OBJECT_NAMES_PER_SCENARIO)
	{
		return object_name_list[name_index];
	}

	return NONE;
}

void objects_place(
	void)
{
	object_globals->initial_placement = TRUE;
	object_types_place_all(global_scenario_get());
	object_globals->initial_placement = FALSE;
}

static long recursive_object_adder(
	long object_index,
	boolean (*add_object_function)(long, void *),
	void *custom_data,
	long object_count,
	long maximum_object_count,
	long *object_indices)
{
	struct object_datum *object = object_get(object_index);

	if (object_count < maximum_object_count)
	{
		if (!add_object_function || add_object_function(object_index, custom_data))
		{
			object_indices[object_count++] = object_index;
		}

		if (object->object.first_child_object_index != NONE)
		{
			object_count = recursive_object_adder(object->object.first_child_object_index, add_object_function, custom_data, object_count, maximum_object_count, object_indices);
		}

		if (object->object.next_object_index != NONE)
		{
			object_count = recursive_object_adder(object->object.next_object_index, add_object_function, custom_data, object_count, maximum_object_count, object_indices);
		}
	}

	return object_count;
}

long find_objects_from_point_vector(
	real_point3d const *position,
	real_vector3d const *direction,
	boolean (*add_object_function)(long, void *),
	void *custom_data,
	long maximum_object_count,
	long *object_indices)
{
	long object_count = 0;

	if (scenario_leaf_index_from_point(position) != NONE)
	{
		short cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, scenario_leaf_index_from_point(position) & LONG_MAX, struct structure_leaf)->cluster_index;

		if (cluster_index != NONE)
		{
			unsigned long *cluster_pvs;
			short cluster_long_count;
			short cluster_long_index;

			object_marker_begin();
			cluster_pvs = structure_bsp_get_cluster_pvs(global_structure_bsp_get(), cluster_index);
			cluster_long_count = BIT_VECTOR_SIZE_IN_LONGS(global_structure_bsp_get()->clusters.count);

			for (cluster_long_index = 0; cluster_long_index < cluster_long_count; cluster_long_index++)
			{
				if (cluster_pvs[cluster_long_index])
				{
					short first_cluster_index = cluster_long_index << LONG_BITS_BITS;
					short last_cluster_index = first_cluster_index + LONG_BITS > global_structure_bsp_get()->clusters.count ?
						(short)global_structure_bsp_get()->clusters.count : first_cluster_index + LONG_BITS;
					short other_cluster_index;

					for (other_cluster_index = first_cluster_index; other_cluster_index < last_cluster_index; other_cluster_index++)
					{
						if (BIT_VECTOR_TEST_FLAG(cluster_pvs, other_cluster_index))
						{
							long reference_index;
							long object_index;

							for (object_index = cluster_get_first_collideable_object(&reference_index, other_cluster_index);
								object_index != NONE;
								object_index = cluster_get_next_collideable_object(&reference_index))
							{
								if (object_mark_function(object_index))
								{
									object_count = recursive_object_adder(object_index, add_object_function, custom_data, object_count, maximum_object_count, object_indices);
								}
							}
						}
					}
				}
			}

			object_marker_end();
		}
	}

	return object_count;
}

struct object_dump
{
	long definition_index;
	short object_type;
	short maximum_size;
	long total_size;
	short count;
	short active_count;
	short garbage_count;
	short dead_count;
	short outside_count;
	short at_rest_count;
};

static int __cdecl sort_dumps(
	void const *a,
	void const *b)
{
	long size_a = ((struct object_dump const *)a)->total_size;
	long size_b = ((struct object_dump const *)b)->total_size;

	return size_a < size_b ? 1 : size_a > size_b ? -1 : 0;
}

static void object_add_to_dump(
	struct object_dump *dump,
	long object_index)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_get(object_index);
	struct object_datum *parent;
	long parent_object_index;

	if (object_header->data_size > dump->maximum_size)
	{
		dump->maximum_size = object_header->data_size;
	}

	dump->total_size += object_header->data_size;
	dump->count++;

	if (TEST_FLAG(object_header->flags, _object_header_active_bit))
	{
		dump->active_count++;
	}

	if (TEST_FLAG(object->object.flags, _object_garbage_bit))
	{
		dump->garbage_count++;
	}

	if (TEST_FLAG(object->object.damage_flags, _object_dead_bit))
	{
		dump->dead_count++;
	}

	if (TEST_FLAG(object->object.flags, _object_at_rest_bit))
	{
		dump->at_rest_count++;
	}

	parent_object_index = object_get_ultimate_parent(object_index);
	parent = object_get(parent_object_index);

	if (TEST_FLAG(parent->object.flags, _object_outside_of_map_bit) || parent->object.location.cluster_index == NONE)
	{
		dump->outside_count++;
	}
}

static void object_dump_write(
	struct object_dump const *dump,
	FILE *file)
{
	char const *name = "unknown";

	if (dump->definition_index != NONE)
	{
		name = tag_get_name(dump->definition_index);
	}
	else if (dump->object_type != NONE)
	{
		name = object_type_get_name(dump->object_type);
	}

	fprintf(file, "% 6d (% 6d) [% 7d/% 7d/% 7d/% 7d] % 7d % 7d %s\r\n",
		dump->count, dump->active_count, dump->garbage_count, dump->dead_count, dump->outside_count, dump->at_rest_count,
		dump->maximum_size, dump->total_size, name);
}

void objects_dump_memory(
	void)
{
	struct object_dump dumps[MAXIMUM_DUMPS];
	struct object_dump type_dumps[NUMBER_OF_OBJECT_TYPES];
	struct object_iterator iterator;
	struct object_datum *object;
	short dump_count = 0;
	short overflow_count = 0;
	short type;
	FILE *file;
	struct objects_information information;

	csmemset(dumps, 0, sizeof(dumps));
	csmemset(type_dumps, 0, sizeof(type_dumps));

	for (type = 0; type < NUMBER_OF_OBJECT_TYPES; type++)
	{
		type_dumps[type].object_type = type;
		type_dumps[type].definition_index = NONE;
	}

	object_iterator_new(&iterator, _object_mask_all, 0);

	while ((object = (struct object_datum *)object_iterator_next(&iterator)) != NULL)
	{
		struct object_header_datum *object_header;
		short dump_index = NONE;
		short index;

		for (index = 0; index < dump_count; index++)
		{
			if (dumps[index].definition_index == object->definition_index)
			{
				dump_index = index;
				break;
			}
		}

		if (dump_index == NONE)
		{
			if (dump_count < MAXIMUM_DUMPS)
			{
				dump_index = dump_count++;
				dumps[dump_index].object_type = NONE;
				dumps[dump_index].definition_index = object->definition_index;
			}
			else
			{
				overflow_count++;
			}
		}

		object_header = object_header_get(iterator.index);

		if (dump_index != NONE)
		{
			object_add_to_dump(&dumps[dump_index], iterator.index);
		}

		match_vassert(THIS_FILE, 4905, (object_header->type >= 0) && (object_header->type < NUMBER_OF_OBJECT_TYPES), "(header->type >= 0) && (header->type < NUMBER_OF_OBJECT_TYPES)");

		object_add_to_dump(&type_dumps[object_header->type], iterator.index);
	}

	qsort(dumps, dump_count, sizeof(struct object_dump), sort_dumps);
	qsort(type_dumps, NUMBER_OF_OBJECT_TYPES, sizeof(struct object_dump), sort_dumps);

	file = fopen("d:\\object_memory.txt", "a+b");

	if (file)
	{
		objects_information_get(&information);
		fprintf(file, "#%d objects (#%d active) using %3.2f%% of available memory\n\n",
			information.object_count, information.active_object_count, information.used_memory * 100.0f);

		fprintf(file, "OBJECTS BY TYPE\n");
		fprintf(file, "number (active) [garbage/   dead/outside/at-rest] maxsize totsize\n");

		for (type = 0; type < NUMBER_OF_OBJECT_TYPES; type++)
		{
			object_dump_write(&type_dumps[type], file);
		}

		fprintf(file, "\n");
		fprintf(file, "OBJECTS BY DEFINITION\n");
		fprintf(file, "number (active) [garbage/   dead/outside/at-rest] maxsize totsize\n");

		for (type = 0; type < dump_count; type++)
		{
			object_dump_write(&dumps[type], file);
		}

		fprintf(file, "\n");

		if (overflow_count > 0)
		{
			fprintf(file, "WARNING: overflowed MAXIMUM_DUMPS (%d), this dump does not include %d objects that would not fit!\n",
				MAXIMUM_DUMPS, overflow_count);
		}

		fprintf(file, "\n");
		fclose(file);
	}
}

void objects_initialize(
	void)
{
	damage_initialize();
	widgets_initialize();
	object_types_initialize();
	lights_initialize();

	if (!game_in_editor())
	{
		object_header_data = game_state_data_new("object", MAXIMUM_OBJECTS_PER_MAP, sizeof(struct object_header_datum));
		object_memory_pool = game_state_memory_pool_new("objects", MEG);
	}
	else
	{
		object_header_data = data_new("object", 0x2800, sizeof(struct object_header_datum));
		object_memory_pool = memory_pool_new("objects", 5 * MEG);
	}

	match_assert(THIS_FILE, 216, object_header_data && object_memory_pool);

	object_globals = (struct object_globals *)game_state_malloc("object globals", NULL, sizeof(struct object_globals));
	match_assert(THIS_FILE, 219, object_globals);

	object_name_list_allocate();
	cluster_partition_new(&collideable_object_cluster_partition, "collideable object");
	cluster_partition_new(&noncollideable_object_cluster_partition, "noncollideable object");
}

void objects_initialize_for_new_map(
	void)
{
	damage_initialize_for_new_map();
	widgets_initialize_for_new_map();
	object_types_initialize_for_new_map();
	lights_initialize_for_new_map();
	data_make_valid(object_header_data);
	object_name_list_clear();
	cluster_partition_make_valid(&collideable_object_cluster_partition);
	cluster_partition_make_valid(&noncollideable_object_cluster_partition);

	csmemset(object_globals->last_active_cluster_bits, 0, sizeof(object_globals->last_active_cluster_bits));
	csmemset(object_globals->active_cluster_bits, 0, sizeof(object_globals->active_cluster_bits));
	object_globals->pvs_activation_type = 0;
	object_globals->object_marker_initialized = FALSE;
	global_object_marker = 0;
	object_globals->first_garbage_object_index = NONE;
	object_globals->active_garbage_object_count = 0;
	object_globals->last_garbage_warn_time = 0;
}

void objects_dispose_from_old_map(
	void)
{
	damage_dispose_from_old_map();
	widgets_dispose_from_old_map();
	object_types_dispose_from_old_map();
	lights_dispose_from_old_map();

	if (object_header_data->valid)
	{
		long object_index;

		for (object_index = data_next_index(object_header_data, NONE);
			object_index != NONE;
			object_index = data_next_index(object_header_data, object_index))
		{
			object_header_delete(object_header_data, object_index);
		}

		data_make_invalid(object_header_data);
	}

	cluster_partition_make_invalid(&collideable_object_cluster_partition);
	cluster_partition_make_invalid(&noncollideable_object_cluster_partition);
}

void objects_dispose(
	void)
{
	widgets_dispose();
	object_types_dispose();
	lights_dispose();
	object_name_list_free();

	if (!game_in_editor())
	{
		if (object_header_data)
		{
			object_header_data = NULL;
		}
	}
	else
	{
		data_dispose(object_header_data);
	}

	if (object_memory_pool)
	{
		object_memory_pool = NULL;
	}

	cluster_partition_delete(&collideable_object_cluster_partition);
	cluster_partition_delete(&noncollideable_object_cluster_partition);
}

void object_activate(
	long object_index)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_get(object_index);

	if (!TEST_FLAG(object_header->flags, _object_header_active_bit) &&
		!TEST_FLAG(object->object.flags, _object_cannot_be_activated_bit) &&
		object->object.parent_object_index == NONE)
	{
		SET_FLAG(object_header->flags, _object_header_active_bit, TRUE);
	}
}

void object_deactivate(
	long object_index)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_get(object_index);

	if (TEST_FLAG(object_header->flags, _object_header_active_bit))
	{
		SET_FLAG(object_header->flags, _object_header_active_bit, FALSE);
	}
}

void object_reset(
	long object_index)
{
	struct object_datum *object = object_get(object_index);

	object->object.translational_velocity = *global_zero_vector3d;
	object->object.angular_velocity = *global_zero_vector3d;
	SET_FLAG(object->object.flags, _object_at_rest_bit, FALSE);
	object_type_reset(object_index);
}

void object_placement_data_new(
	struct object_placement_data *data,
	long definition_index,
	long owner_object_index)
{
	struct object_datum *owner_object;
	short change_color_index;

	csmemset(data, 0, sizeof(struct object_placement_data));

	data->definition_index = definition_index;
	data->flags = 0;
	data->forward = *global_forward3d;
	data->up = *global_up3d;
	data->variant_number = 0;

	owner_object = object_try_and_get(owner_object_index);

	if (owner_object)
	{
		data->owner_object_index = owner_object_index;
		data->owner_player_index = owner_object->object.owner_player_index;
		data->owner_team_index = owner_object->object.owner_team_index;
	}
	else
	{
		data->owner_object_index = NONE;
		data->owner_player_index = NONE;
		data->owner_team_index = NONE;
	}

	for (change_color_index = 0; change_color_index < NUMBER_OF_OBJECT_CHANGE_COLORS; change_color_index++)
	{
		data->change_colors[change_color_index] = *global_real_rgb_white;
	}
}

void object_disconnect_from_map(
	long object_index)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_header->datum;

	match_assert(THIS_FILE, 957, DATUM_INDEX_TO_IDENTIFIER(object_index));
	match_assert(THIS_FILE, 958, TEST_FLAG(object->object.flags, _object_connected_to_map_bit));

	if (object->object.parent_object_index != NONE)
	{
		object_remove_from_list(&object_get(object->object.parent_object_index)->object.first_child_object_index, object_index);
	}
	else
	{
		cluster_partition_disconnect(TEST_FLAG(object_get(object_index)->object.flags, _object_has_collision_model_bit) ?
				&collideable_object_cluster_partition : &noncollideable_object_cluster_partition,
			object_index, &object->object.first_cluster_reference_index);

		if (TEST_FLAG(object_header->flags, _object_header_automatically_deactivate_bit))
		{
			object_deactivate(object_index);
		}
	}

	SET_FLAG(object->object.flags, _object_connected_to_map_bit, FALSE);
	SET_FLAG(object_header->flags, _object_header_connected_to_map_bit, FALSE);
}

short object_get_first_cluster(
	struct object_cluster_iterator *iterator,
	long object_index)
{
	long parent_object_index = object_get_ultimate_parent(object_index);

	iterator->cluster_partition = TEST_FLAG(object_get(parent_object_index)->object.flags, _object_has_collision_model_bit) ?
		&collideable_object_cluster_partition : &noncollideable_object_cluster_partition;

	return cluster_partition_get_first_cluster(iterator->cluster_partition, &iterator->reference_index,
		object_get(parent_object_index)->object.first_cluster_reference_index);
}

real_matrix4x3 *object_get_node_matrices(
	long object_index)
{
	return (real_matrix4x3 *)object_header_block_get(object_index, &object_get(object_index)->object.node_matrices);
}

char const *object_get_attachment_marker_name(
	long object_index,
	short attachment_index)
{
	struct object_definition *definition = object_definition_get(object_get(object_index)->definition_index);
	if (attachment_index >= 0 && attachment_index < definition->object.attachments.count)
	{
		return TAG_BLOCK_GET_ELEMENT(&definition->object.attachments, attachment_index, struct object_attachment_definition)->marker_name;
	}

	return NULL;
}

boolean object_has_node(
	long object_index,
	short node_index)
{
	struct object_definition *definition = object_definition_get(object_get(object_index)->definition_index);
	boolean result = FALSE;

	if (definition->object.model.index == NONE)
	{
		if (node_index == 0)
		{
			result = TRUE;
		}
	}
	else
	{
		struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);

		if (node_index >= 0 && node_index < model->nodes.count)
		{
			result = TRUE;
		}
	}

	return result;
}

void object_set_automatic_deactivation(
	long object_index,
	boolean automatic_deactivation)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_get(object_index);

	SET_FLAG(object_header->flags, _object_header_automatically_deactivate_bit, automatic_deactivation);
	if (automatic_deactivation)
	{

		if (object->object.parent_object_index == NONE && object->object.location.cluster_index == NONE)
		{
			object_deactivate(object_index);
		}
	}
	else
	{
				if (!TEST_FLAG(object_header->flags, _object_header_active_bit))
		{
			object_activate(object_index);
		}
	}
}

void object_set_visibility(
	long object_index,
	boolean visible)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (definition->object.model.index != NONE)
	{
		if (TEST_FLAG(object->object.flags, _object_hidden_bit) && visible)
		{
			object_connect_lights(object_index, FALSE, TRUE);
		}
		else if (!TEST_FLAG(object->object.flags, _object_hidden_bit) && !visible)
		{
			object_connect_lights(object_index, TRUE, FALSE);
		}
	}

	if (!visible || definition->object.model.index != NONE)
	{
		struct object_header_datum *object_header = object_header_get(object_index);

		SET_FLAG(object->object.flags, _object_hidden_bit, !visible);
		SET_FLAG(object_header->flags, _object_header_collideable_bit, visible);
	}
}

void object_get_velocities(
	long object_index,
	real_vector3d *translational_velocity,
	real_vector3d *angular_velocity)
{
	struct object_datum *object = object_get(object_index);

	while (object->object.parent_object_index != NONE)
	{
		object = object_get(object->object.parent_object_index);
	}

	if (translational_velocity)
	{
		*translational_velocity = object->object.translational_velocity;
	}

	if (angular_velocity)
	{
		*angular_velocity = object->object.angular_velocity;
	}
}

struct location *object_get_location(
	long object_index,
	struct location *location)
{
	*location = object_get(object_get_ultimate_parent(object_index))->object.location;

	return location;
}

void object_start_interpolation(
	long object_index,
	short frame_count)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
	short node_count = (short)model->nodes.count;

	match_assert(THIS_FILE, 1523, !TEST_FLAG(_object_mask_cannot_interpolate, object->object.type));

	csmemcpy(object_header_block_get(object_index, &object->object.original_node_orientations),
		object_header_block_get(object_index, &object->object.node_orientations),
		node_count * sizeof(real_orientation));

	if (frame_count >= object->object.animation.interpolation_frame_count - object->object.animation.interpolation_frame_index)
	{
		object->object.animation.interpolation_frame_index = 0;
		object->object.animation.interpolation_frame_count = frame_count;
	}
}

void object_offset_interpolation(
	long object_index,
	real_vector3d const *offset)
{
	struct object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1546, !TEST_FLAG(_object_mask_cannot_interpolate, object->object.type));

	if (object->object.animation.interpolation_frame_count)
	{
		real_orientation *orientation = (real_orientation *)object_header_block_get(object_index, &object->object.original_node_orientations);

		orientation->translation.x += offset->i;
		orientation->translation.y += offset->j;
		orientation->translation.z += offset->k;
	}
}

void object_permute_region(
	long object_index,
	char const *permutation_name,
	short region_index,
	boolean permute)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (definition->object.model.index != NONE)
	{
		struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
		short model_region_index;

		for (model_region_index = 0; model_region_index < model->regions.count; model_region_index++)
		{
			if (region_index == NONE || region_index == model_region_index)
			{
				struct model_region *region = TAG_BLOCK_GET_ELEMENT(&model->regions, model_region_index, struct model_region);
				short permutation_index;

				for (permutation_index = 0; permutation_index < region->permutations.count; permutation_index++)
				{
					struct model_region_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, struct model_region_permutation);

					if (!stricmp(permutation->name, permutation_name))
					{
						object->object.region_permutations[model_region_index] = permute ? permutation_index : 0;
						break;
					}
				}
			}
		}
	}
}

boolean object_get_function_value(
	long object_index,
	short function_index,
	real *value_reference)
{
	struct object_datum *object = object_get(object_index);
	boolean result;

	if (function_index == NONE)
	{
		*value_reference = 1.0f;
		result = TRUE;
	}
	else
	{
		match_assert(THIS_FILE, 1654, function_index>=0 && function_index<NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS);

		*value_reference = object->object.outgoing_function_values[function_index];
		result = (boolean)TEST_FLAG(object->object.functions_active_flags, function_index);
	}

	return result;
}

short objects_in_clusters_by_indices(
	unsigned long class_flags,
	short cluster_count,
	short const *cluster_indices,
	short maximum_object_count,
	long *object_indices)
{
	short object_count = 0;
	short cluster_list_index;

	if (!class_flags)
	{
		class_flags = NONE;
	}

	object_marker_begin();

	for (cluster_list_index = 0; cluster_list_index < cluster_count; cluster_list_index++)
	{
		short cluster_index = cluster_indices[cluster_list_index];
		long reference_index;
		long object_index;

		if (TEST_FLAG(class_flags, _object_class_collideable))
		{
			for (object_index = cluster_get_first_collideable_object(&reference_index, cluster_index);
				object_index != NONE;
				object_index = cluster_get_next_collideable_object(&reference_index))
			{
				if (object_mark_function(object_index))
				{
					if (object_count >= maximum_object_count)
					{
						object_marker_end();
						return object_count;
					}

					object_indices[object_count++] = object_index;
				}
			}
		}

		if (TEST_FLAG(class_flags, _object_class_noncollideable))
		{
			long noncollideable_reference_index;

			for (object_index = cluster_get_first_noncollideable_object(&noncollideable_reference_index, cluster_index);
				object_index != NONE;
				object_index = cluster_get_next_noncollideable_object(&noncollideable_reference_index))
			{
				if (object_mark_function(object_index))
				{
					if (object_count >= maximum_object_count)
					{
						object_marker_end();
						return object_count;
					}

					object_indices[object_count++] = object_index;
				}
			}
		}
	}

	object_marker_end();

	return object_count;
}

long object_index_from_name_index(
	short name_index)
{
	return object_name_list_lookup(name_index);
}

void objects_disconnect_from_structure_bsp(
	void)
{
	struct object_iterator iterator;
	struct object_datum *object;

	object_iterator_new(&iterator, _object_mask_all, 0);

	while ((object = (struct object_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (TEST_FLAG(object->object.flags, _object_connected_to_map_bit) && object->object.parent_object_index == NONE)
		{
			object_disconnect_from_map(iterator.index);
			SET_FLAG(object->object.flags, _object_connected_to_map_bit, TRUE);
		}

		object_type_disconnect_from_structure_bsp(iterator.index);
	}
}

boolean object_visible_to_any_player(
	long object_index)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_get(object_index);
	boolean result = FALSE;

	if (TEST_FLAG(object_header->flags, _object_header_active_bit) &&
		TEST_FLAG(object->object.flags, _object_connected_to_map_bit) &&
		!TEST_FLAG(object->object.flags, _object_outside_of_map_bit))
	{
		unsigned long *combined_pvs = players_get_combined_pvs();
		struct object_cluster_iterator cluster_iterator;
		short cluster_index;

		for (cluster_index = object_get_first_cluster(&cluster_iterator, object_index);
			cluster_index != NONE && !BIT_VECTOR_TEST_FLAG(combined_pvs, cluster_index);
			cluster_index = object_get_next_cluster(&cluster_iterator, object_index))
		{
		}

		if (cluster_index != NONE)
		{
			real maximum_distance = object->object.bounding_sphere_radius;
			long player_index;

			maximum_distance = maximum_distance * maximum_distance;

			for (player_index = data_next_index(player_data, NONE);
				player_index != NONE;
				player_index = data_next_index(player_data, player_index))
			{
				struct player_datum *player = player_get(player_index);

				if (player->unit_index != NONE)
				{
					real_point3d head_position;
					real_vector3d to_object;
					struct unit_datum *unit;

					unit_get_head_position(player->unit_index, &head_position);

					if (distance_squared3d(&head_position, &object->object.bounding_sphere_center) < maximum_distance)
					{
						result = TRUE;
						break;
					}

					unit = unit_get(player->unit_index);
					vector_from_points3d(&head_position, &object->object.bounding_sphere_center, &to_object);

					if (cosine((real)arctangent(object->object.bounding_sphere_radius, normalize3d(&to_object)) + _pi / 4) < dot_product3d(&to_object, &unit->unit.desired_aiming_vector))
					{
						result = TRUE;
						break;
					}
				}
			}
		}
	}

	return result;
}

void object_pvs_activate(
	long object_index)
{
	object_pvs_set_object(object_index);
}

static boolean object_select_random_region_permutations_by_variant(
	long object_index,
	struct model *model,
	short variant_number)
{
	struct object_datum *object = object_get(object_index);
	boolean result = TRUE;
	short region_index;

	for (region_index = 0; region_index < model->regions.count; region_index++)
	{
		struct model_region *region = TAG_BLOCK_GET_ELEMENT(&model->regions, region_index, struct model_region);
		short permutation_indices[32];
		short count = object_find_region_permutations_available_with_variant(region, variant_number, permutation_indices);

		if (!count && variant_number != NONE)
		{
			count = object_find_region_permutations_available_with_variant(region, 0, permutation_indices);
		}

		if (!count)
		{
			object->object.region_permutations[region_index] = 0;
			result = FALSE;
		}
		else
		{
			short index = count == 1 ? 0 : seed_random_range(get_global_random_seed_address(), 0, count);

			object->object.region_permutations[region_index] = (byte)permutation_indices[index];
		}
	}

	return result;
}

static void object_choose_random_region_permutations(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (definition->object.model.index != NONE)
	{
		struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);

		if (object->object.variant_number <= 0 ||
			!object_select_random_region_permutations_by_variant(object_index, model, object->object.variant_number))
		{
			object_select_random_region_permutations_by_variant(object_index, model, NONE);
			object->object.variant_number = object_determine_variant_number(object_index, model);

			if (object->object.variant_number > 0)
			{
				object_select_random_region_permutations_by_variant(object_index, model, object->object.variant_number);
			}
		}
	}
}

static void object_create_attachments(
	long object_index)
{
	struct object_definition *definition = object_definition_get(object_get(object_index)->definition_index);

	widgets_new(object_index);
	attachments_new(object_index);
}

void objects_scripting_set_scale(
	long object_index,
	real scale,
	short interpolation_frame_count)
{
	if (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);

		object->object.scale = scale;

		if (!TEST_FLAG(_object_mask_cannot_interpolate, object->object.type))
		{
			object_start_interpolation(object_index, interpolation_frame_count);
		}
	}
}

static void object_delete_initial_recursive(
	long object_index,
	boolean delete_siblings)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_get(object_index);

#ifdef DEBUG
	if (game_engine_running() && object->object.type == _object_type_weapon)
	{
		match_assert(THIS_FILE, 829, !(weapon_is_flag(object_index)));
	}
#endif

	if (object->object.first_child_object_index != NONE)
	{
		object_delete_initial_recursive(object->object.first_child_object_index, TRUE);
	}

	if (delete_siblings && object->object.next_object_index != NONE)
	{
		object_delete_initial_recursive(object->object.next_object_index, TRUE);
	}

	SET_FLAG(object_header->flags, _object_header_being_deleted_bit, TRUE);
	object_set_visibility(object_index, FALSE);
	object_name_list_delete(object_index);
}

void object_delete(
	long object_index)
{
	object_delete_initial_recursive(object_index, FALSE);
}

void object_reconnect_to_map(
	long object_index,
	struct location const *location)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_header->datum;

	match_assert(THIS_FILE, 879, DATUM_INDEX_TO_IDENTIFIER(object_index));
	match_assert(THIS_FILE, 880, !TEST_FLAG(object->object.flags, _object_connected_to_map_bit));

	if (object->object.parent_object_index != NONE)
	{
		object_add_to_list(&object_get(object->object.parent_object_index)->object.first_child_object_index, object_index);
		SET_FLAG(object_header->flags, _object_header_child_bit, TRUE);
		object->object.location.cluster_index = NONE;
	}
	else
	{
		struct location new_location;

		if (!location)
		{
			scenario_location_from_point(&new_location, &object->object.bounding_sphere_center);
			location = &new_location;

			if (new_location.cluster_index == NONE)
			{
				scenario_location_from_point(&new_location, &object->object.position);
			}
		}

		if (location->cluster_index != NONE)
		{
			object->object.location = *location;
			object_header->cluster_index = object->object.location.cluster_index;
			SET_FLAG(object->object.flags, _object_outside_of_map_bit, FALSE);
		}
		else
		{
			SET_FLAG(object->object.flags, _object_outside_of_map_bit, TRUE);
		}

		SET_FLAG(object_header->flags, _object_header_child_bit, FALSE);

		cluster_partition_reconnect(TEST_FLAG(object_get(object_index)->object.flags, _object_has_collision_model_bit) ?
				&collideable_object_cluster_partition : &noncollideable_object_cluster_partition,
			object_index, &object->object.first_cluster_reference_index, &object->object.bounding_sphere_center,
			object->object.bounding_sphere_radius, &object->object.location);

		if (TEST_FLAG(object_header->flags, _object_header_automatically_deactivate_bit))
		{
			if (object_header->cluster_index != NONE && BIT_VECTOR_TEST_FLAG(players_get_combined_pvs(), object_header->cluster_index))
			{
				object_activate(object_index);
			}
			else if (TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit))
			{
				object_delete_initial_recursive(object_index, FALSE);
			}
		}
	}

	SET_FLAG(object->object.flags, _object_connected_to_map_bit, TRUE);
	SET_FLAG(object_header->flags, _object_header_connected_to_map_bit, TRUE);
}

real_matrix4x3 *object_get_node_matrix(
	long object_index,
	short node_index)
{
	match_assert(THIS_FILE, 1060, object_has_node(object_index, node_index));

	return (real_matrix4x3 *)object_header_block_get(object_index, &object_get(object_index)->object.node_matrices) + node_index;
}

short object_get_marker_by_name(
	long object_index,
	char const *name,
	struct object_marker *markers,
	short maximum_marker_count)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	short marker_count = model_get_marker_by_name(definition->object.model.index, name, object->object.region_permutations, NULL, NONE,
		object_get_node_matrices(object_index), (boolean)TEST_FLAG(object->object.flags, _object_mirrored_bit), markers, maximum_marker_count);

	if (!marker_count)
	{
		match_assert(THIS_FILE, 1113, maximum_marker_count>0);

		markers->node_index = 0;
		matrix4x3_identity(&markers->node_matrix);
		markers->matrix = *object_get_node_matrix(object_index, 0);

		if (TEST_FLAG(object->object.flags, _object_mirrored_bit))
		{
			negate_vector3d(&markers->matrix.left, &markers->matrix.left);
		}

		if (!name || !*name)
		{
			marker_count = 1;
		}
	}

	return marker_count;
}

void object_align_marker_to_matrix(
	struct object_datum *object,
	struct object_marker const *child_marker,
	real_matrix4x3 const *destination_matrix)
{
	real_matrix4x3 matrix;
	real_matrix4x3 marker_matrix;

	match_assert(THIS_FILE, 1173, object);
	match_assert(THIS_FILE, 1174, child_marker);
	match_assert(THIS_FILE, 1175, destination_matrix);
	match_assert(THIS_FILE, 1177, valid_real_matrix4x3(destination_matrix));

	matrix4x3_from_point_and_vectors(&matrix, &object->object.position, &object->object.forward, &object->object.up);
	matrix4x3_inverse(&matrix, &marker_matrix);
	matrix4x3_multiply(&marker_matrix, &child_marker->matrix, &marker_matrix);
	matrix4x3_inverse(&marker_matrix, &marker_matrix);
	matrix4x3_multiply(destination_matrix, &marker_matrix, &matrix);

	object->object.position = matrix.position;
	object->object.forward = matrix.forward;
	cross_product3d(&matrix.forward, &matrix.up, &matrix.left);
	cross_product3d(&matrix.left, &matrix.forward, &object->object.up);
	normalize3d(&object->object.forward);
	normalize3d(&object->object.up);
}

void object_detach(
	long child_object_index)
{
	struct object_datum *object = object_get(child_object_index);
	struct object_datum *parent_object = object_get(object->object.parent_object_index);
	real_matrix4x3 *parent_node_matrix;
	real_matrix4x3 translation;
	real_matrix4x3 rotation;
	real_matrix4x3 matrix;

	object_disconnect_from_map(child_object_index);

	parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);
	matrix4x3_translation(&translation, &object->object.position);
	matrix4x3_rotation_from_vectors(&rotation, &object->object.forward, &object->object.up);
	matrix4x3_multiply(parent_node_matrix, &translation, &matrix);
	matrix4x3_multiply(&matrix, &rotation, &matrix);
	matrix4x3_to_point_and_vectors(&matrix, &object->object.position, &object->object.forward, &object->object.up);

	object->object.translational_velocity = parent_object->object.translational_velocity;
	object->object.angular_velocity = parent_object->object.angular_velocity;
	object->object.parent_node_index = NONE;
	object->object.parent_object_index = NONE;

	object_reconnect_to_map(child_object_index, NULL);
	object_activate(child_object_index);
}

real_point3d *object_get_origin(
	long object_index,
	real_point3d *origin)
{
	struct object_datum *object = object_get(object_index);

	if (object->object.parent_object_index == NONE)
	{
		*origin = object->object.position;
	}
	else
	{
		real_matrix4x3 *node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		matrix4x3_transform_point(node_matrix, &object->object.position, origin);
	}

	return origin;
}

void object_get_orientation(
	long object_index,
	real_vector3d *forward,
	real_vector3d *up)
{
	struct object_datum *object = object_get(object_index);

	if (object->object.parent_object_index == NONE)
	{
		if (forward)
		{
			*forward = object->object.forward;
		}

		if (up)
		{
			*up = object->object.up;
		}
	}
	else
	{
		real_matrix4x3 *node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		if (forward)
		{
			matrix4x3_transform_normal(node_matrix, &object->object.forward, forward);
		}

		if (up)
		{
			matrix4x3_transform_normal(node_matrix, &object->object.up, up);
		}
	}

	if (forward && up)
	{
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 1462, forward, up);
	}
}

real_matrix4x3 *object_get_world_matrix(
	long object_index,
	real_matrix4x3 *matrix)
{
	struct object_datum *object = object_get(object_index);

	matrix4x3_from_point_and_vectors(matrix, &object->object.position, &object->object.forward, &object->object.up);

	if (object->object.parent_object_index != NONE)
	{
		real_matrix4x3 *node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		matrix4x3_multiply(node_matrix, matrix, matrix);
	}

	return matrix;
}

void object_inverse_kinematics(
	long hand_object_index,
	char const *hand_marker_name,
	long grip_object_index,
	char const *grip_marker_name,
	real_matrix4x3 *node_matrices)
{
	struct object_definition *definition = object_definition_get(object_get(hand_object_index)->definition_index);
	struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
	struct object_marker hand_marker;
	struct object_marker grip_marker;

	if (object_get_marker_by_name(hand_object_index, hand_marker_name, &hand_marker, 1) &&
		object_get_marker_by_name(grip_object_index, grip_marker_name, &grip_marker, 1))
	{
		short hand_node_index = hand_marker.node_index;
		short elbow_node_index = TAG_BLOCK_GET_ELEMENT(&model->nodes, hand_node_index, struct model_node)->parent_node_index;

		if (elbow_node_index != NONE)
		{
			short shoulder_node_index = TAG_BLOCK_GET_ELEMENT(&model->nodes, elbow_node_index, struct model_node)->parent_node_index;

			if (shoulder_node_index != NONE)
			{
				real_matrix4x3 matrix;

				matrix4x3_inverse(&hand_marker.node_matrix, &matrix);
				matrix4x3_multiply(&grip_marker.matrix, &matrix, &matrix);
				inverse_kinematics_adjust_matrices(&matrix, &node_matrices[shoulder_node_index],
					&node_matrices[elbow_node_index], &node_matrices[hand_node_index]);
			}
		}
	}
}

short objects_in_sphere(
	unsigned long class_flags,
	unsigned long type_flags,
	struct location const *location,
	real_point3d const *center,
	real radius,
	long *object_indices,
	short maximum_count)
{
	short cluster_indices[512];
	long candidate_indices[MAXIMUM_OBJECTS_PER_MAP];
	short cluster_count;
	short candidate_count;
	short candidate_index;
	short result = 0;

	match_assert(THIS_FILE, 1779, location);
	match_assert(THIS_FILE, 1780, center);
	match_assert(THIS_FILE, 1781, object_indices);

	if (!type_flags)
	{
		type_flags = NONE;
	}

	cluster_count = structure_clusters_in_sphere(location->cluster_index, center, radius, 512, cluster_indices);
	candidate_count = objects_in_clusters_by_indices(class_flags, cluster_count, cluster_indices, MAXIMUM_OBJECTS_PER_MAP, candidate_indices);

	for (candidate_index = 0; candidate_index < candidate_count; candidate_index++)
	{
		if (result >= maximum_count)
		{
			break;
		}
		else
		{
			long object_index = candidate_indices[candidate_index];
			struct object_datum *object = object_get(object_index);

			if (TEST_FLAG(type_flags, object->object.type))
			{
				real maximum_distance = object->object.bounding_sphere_radius;

				maximum_distance += radius;

				if (distance_squared3d(center, &object->object.bounding_sphere_center) <= maximum_distance * maximum_distance)
				{
					object_indices[result++] = object_index;
				}
			}
		}
	}

	return result;
}

void objects_reconnect_to_structure_bsp(
	void)
{
	struct object_iterator iterator;
	struct object_datum *object;

	object_iterator_new(&iterator, _object_mask_all, 0);

	while ((object = (struct object_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (TEST_FLAG(object->object.flags, _object_connected_to_map_bit) && object->object.parent_object_index == NONE)
		{
			struct location location;

			SET_FLAG(object->object.flags, _object_connected_to_map_bit, FALSE);
			object->object.location.cluster_index = NONE;
			object_header_get(iterator.index)->cluster_index = NONE;

			scenario_location_from_point(&location, &object->object.bounding_sphere_center);

			if (location.cluster_index == NONE)
			{
				struct collision_bsp_test_sphere_result result;

				collision_bsp_test_sphere(global_collision_bsp_get(), 0, NULL, &object->object.bounding_sphere_center,
					object->object.bounding_sphere_radius, &result);

				if (result.leaf_count)
				{
					location.leaf_index = result.leaf_indices[0];

					if (location.leaf_index == NONE)
					{
						location.cluster_index = NONE;
					}
					else
					{
						location.cluster_index = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, location.leaf_index & LONG_MAX, struct structure_leaf)->cluster_index;
					}
				}
				else
				{
					scenario_location_from_point(&location, &object->object.position);
				}
			}

			object_reconnect_to_map(iterator.index, &location);
		}
	}
}

void objects_paparazzi(
	void)
{
	struct object_iterator iterator;
	struct object_datum *object;

	object_iterator_new(&iterator, _object_mask_all, 0);

	while ((object = (struct object_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (TEST_FLAG(object->object.flags, _object_cinematic_lod_bit))
		{
			object_delete_initial_recursive(iterator.index, FALSE);
		}
	}
}

void object_export_function_values(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		short mode = definition->object.function_modes[function_index];
		real *value_reference = &object->object.incoming_function_values[function_index];

		if (mode)
		{
			real value = 0.0f;

			switch (mode)
			{
			case _object_function_recent_body_damage:
				value = object->object.current_body_damage;
				break;

			case _object_function_recent_shield_damage:
				value = object->object.current_shield_damage;
				break;

			case _object_function_body_vitality:
				value = object->object.body_vitality;
				break;

			case _object_function_shield_vitality:
				value = object->object.shield_vitality;

				if (value > 1.0f)
				{
					value = 1.0f;
				}
				break;

			case _object_function_random_constant:
				if (*value_reference == 1.0f)
				{
					value = real_seed_random(get_global_random_seed_address());
				}
				break;

			case _object_function_alive:
				value = TEST_FLAG(object->object.damage_flags, _object_dead_bit) ? 0.0f : 1.0f;
				break;

			case _object_function_compass:
			{
				real_matrix4x3 *matrix = object_get_node_matrix(object_index, 0);

				if (fabs(matrix->forward.k) < 0.995f)
				{
					value = signed_angular_difference(global_scenario_get()->local_north, (real)atan2(matrix->forward.i, matrix->forward.j))
						* (1.0f / (2.0f * _pi)) + 0.5f;

					if (value < 0.0f)
					{
						value = 0.0f;
					}
					else if (value > 1.0f)
					{
						value = 1.0f;
					}
				}
				else
				{
					value = *value_reference;
				}
				break;
			}

			default:
			{
				short region_index = mode - _object_function_first_region_damage;

				match_assert(THIS_FILE, 2630, region_index>=0 && region_index<MAXIMUM_REGIONS_PER_OBJECT);
				value = object->object.region_damage[region_index] * (1.0f / UNSIGNED_CHAR_MAX);
				break;
			}
			}

			*value_reference = value;
		}
	}
}

void object_compute_node_matrices(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	real_matrix4x3 *node_matrices = (real_matrix4x3 *)object_header_block_get(object_index, &object->object.node_matrices);
	real_orientation *node_orientations;
	real_orientation cannot_interpolate_node_orientations_storage[MAXIMUM_NODES_PER_MODEL];

	if (TEST_FLAG(_object_mask_cannot_interpolate, object->object.type))
	{
		node_orientations = cannot_interpolate_node_orientations_storage;
	}
	else
	{
		node_orientations = (real_orientation *)object_header_block_get(object_index, &object->object.node_orientations);
	}

	if (definition->object.model.index != NONE)
	{
		struct object_type_definition *type_definition = object_type_definition_get(object->object.type);
		struct model *model = (struct model *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
		real_matrix4x3 *parent_node_matrix = object->object.parent_object_index == NONE ? NULL :
			object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);
		boolean world_relative = FALSE;

		if (object->object.animation.animation_graph_index != NONE && object->object.animation.animation_index != NONE)
		{
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, object->object.animation.animation_graph_index);
			struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, object->object.animation.animation_index, struct animation);
			short frame_index;

			if (TEST_FLAG(object->object.flags, _object_animates_automatically_bit) && animation->frame_count > 0)
			{
				frame_index = (short)((object_index + game_time_get()) % (unsigned long)animation->frame_count);
				match_assert(THIS_FILE, 2704, frame_index>=0);
			}
			else
			{
				frame_index = object->object.animation.frame_index;
			}

			animation_get_node_orientations(model, animation, frame_index, node_orientations);
			world_relative = (boolean)((animation->flags >> _animation_world_relative_bit) & 1);
		}
		else
		{
			model_get_node_orientations(model, node_orientations);
		}

		if (definition->object.animation_graph.index != NONE)
		{
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->object.animation_graph.index);
			short overlay_index;

			for (overlay_index = 0; overlay_index < animation_graph->object_overlays.count; overlay_index++)
			{
				struct animation_graph_object_overlay *overlay = TAG_BLOCK_GET_ELEMENT(&animation_graph->object_overlays, overlay_index, struct animation_graph_object_overlay);

				if (overlay->animation_index != NONE && overlay->function_index < definition->object.functions.count)
				{
					struct object_function_definition *function = TAG_BLOCK_GET_ELEMENT(&definition->object.functions, overlay->function_index, struct object_function_definition);
					struct animation *animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, overlay->animation_index, struct animation);
					real value = object->object.outgoing_function_values[overlay->function_index];

					if (overlay->mode == 0)
					{
						value *= TEST_FLAG(function->flags, _object_function_additive_bit) ? animation->frame_count : animation->frame_count - 1;
						overlay_animation_apply_continuous(animation, value, node_orientations);
					}
					else if (overlay->mode == 1)
					{
						overlay_animation_apply_scaled(animation,
							(short)((object_index + game_time_get()) % (unsigned long)animation->frame_count),
							value, node_orientations);
					}
				}
			}
		}

		if (object->object.scale > 0.0f)
		{
			node_orientations[0].scale *= object->object.scale;
			node_orientations[0].translation.x *= object->object.scale;
			node_orientations[0].translation.y *= object->object.scale;
			node_orientations[0].translation.z *= object->object.scale;
		}

		if (definition->object.animation_graph.index != NONE)
		{
			object_type_preprocess_node_orientations(object_index, node_orientations);
		}

		if (object->object.animation.interpolation_frame_count > 0)
		{
			match_assert(THIS_FILE, 2777, !TEST_FLAG(_object_mask_cannot_interpolate, object->object.type));

			interpolate_node_orientations((short)model->nodes.count,
				(real_orientation *)object_header_block_get(object_index, &object->object.original_node_orientations),
				node_orientations,
				object->object.animation.interpolation_frame_index,
				object->object.animation.interpolation_frame_count);
		}

		if (!world_relative)
		{
			match_vassert(THIS_FILE, 2786, valid_real_point3d(&object->object.position),
				csprintf(temporary, "%s had a bad position before compute_node_matrices (%f,%f,%f)",
					tag_get_name(object->definition_index),
					object->object.position.x,
					object->object.position.y,
					object->object.position.z));
			match_vassert(THIS_FILE, 2787, valid_real_vector3d_axes2(&object->object.forward, &object->object.up),
				csprintf(temporary, "%s had a bad forward and up before compute_node_matrices (%f,%f,%f)x(%f,%f,%f)",
					tag_get_name(object->definition_index),
					object->object.forward.i,
					object->object.forward.j,
					object->object.forward.k,
					object->object.up.i,
					object->object.up.j,
					object->object.up.k));
		}

		{
			short node_queue[MAXIMUM_NODES_PER_MODEL];
			short read_index = 0;
			short write_index = 1;

			node_queue[0] = 0;

			do
			{
				short node_index = node_queue[read_index++];
				struct model_node *node = TAG_BLOCK_GET_ELEMENT(&model->nodes, node_index, struct model_node);

				if (node_index == 0)
				{
					real_matrix4x3 node_matrix;

					matrix4x3_from_orientation(&node_matrix, node_orientations);

					if (!world_relative)
					{
						real_matrix4x3 object_translation_matrix;
						real_matrix4x3 object_rotation_matrix;

						matrix4x3_translation(&object_translation_matrix, &object->object.position);
						matrix4x3_rotation_from_vectors(&object_rotation_matrix, &object->object.forward, &object->object.up);

						if (TEST_FLAG(object->object.flags, _object_mirrored_bit))
						{
							object_rotation_matrix.left.i = -object_rotation_matrix.left.i;
							object_rotation_matrix.left.j = -object_rotation_matrix.left.j;
							object_rotation_matrix.left.k = -object_rotation_matrix.left.k;
						}

						if (definition->object.physics.index != NONE)
						{
							struct physics_definition *physics = physics_definition_get(definition->object.physics.index);
							real_point3d center;
							real_matrix4x3 center_matrix;

							set_real_point3d(&center, -physics->center_of_mass.x, -physics->center_of_mass.y, -physics->center_of_mass.z);
							matrix4x3_translation(&center_matrix, &center);
							matrix4x3_multiply(&object_rotation_matrix, &center_matrix, &object_rotation_matrix);
						}

						{
							real_matrix4x3 offset_matrix;

							matrix4x3_translation(&offset_matrix, &definition->object.origin_offset);
							matrix4x3_multiply(&object_rotation_matrix, &offset_matrix, &object_rotation_matrix);
						}

						if (parent_node_matrix)
						{
							real_matrix4x3 parent_node_matrix_no_scale_no_mirror;

							if (parent_node_matrix->scale != 1.0f)
							{
								object_translation_matrix.position.x *= parent_node_matrix->scale;
								object_translation_matrix.position.y *= parent_node_matrix->scale;
								object_translation_matrix.position.z *= parent_node_matrix->scale;

								parent_node_matrix_no_scale_no_mirror = *parent_node_matrix;
								parent_node_matrix = &parent_node_matrix_no_scale_no_mirror;
								parent_node_matrix->scale = 1.0f;
							}

							if (TEST_FLAG(object_get(object->object.parent_object_index)->object.flags, _object_mirrored_bit))
							{
								if (parent_node_matrix != &parent_node_matrix_no_scale_no_mirror)
								{
									parent_node_matrix_no_scale_no_mirror = *parent_node_matrix;
									parent_node_matrix = &parent_node_matrix_no_scale_no_mirror;
								}

								negate_vector3d(&parent_node_matrix->left, &parent_node_matrix->left);
							}

							match_assert_valid_real_matrix4x3_named(THIS_FILE, 2871, parent_node_matrix,
								csprintf(temporary, "%s as parent node of %s",
									tag_get_name(object_get(object->object.parent_object_index)->definition_index),
									tag_get_name(object->definition_index)));

							matrix4x3_multiply(parent_node_matrix, &object_translation_matrix, node_matrices);
							matrix4x3_multiply(node_matrices, &object_rotation_matrix, node_matrices);
							matrix4x3_multiply(node_matrices, &node_matrix, node_matrices);
						}
						else
						{
							matrix4x3_multiply(&object_translation_matrix, &object_rotation_matrix, node_matrices);
							matrix4x3_multiply(node_matrices, &node_matrix, node_matrices);
						}
					}
					else
					{
						*node_matrices = node_matrix;
					}

#ifdef DEBUG
					if (!valid_real_matrix4x3(node_matrices))
					{
						error(2, "object_compute_node_matrices FAILURE on root node of %s", tag_get_name(object->definition_index));
						error(2, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f",
							object->object.position.x,
							object->object.position.y,
							object->object.position.z,
							object->object.forward.i,
							object->object.forward.j,
							object->object.forward.k,
							object->object.up.i,
							object->object.up.j,
							object->object.up.k);

						if (definition->object.physics.index != NONE)
						{
							struct physics_definition *physics = physics_definition_get(definition->object.physics.index);

							error(2, "  center-of-mass translation %f %f %f", -physics->center_of_mass.x, -physics->center_of_mass.y, -physics->center_of_mass.z);
						}

						error(2, "  origin-offset %f %f %f", definition->object.origin_offset.x, definition->object.origin_offset.y, definition->object.origin_offset.z);

						if (parent_node_matrix)
						{
							error(2, "  parent-node matrix fwd  %f %f %f", parent_node_matrix->forward.i, parent_node_matrix->forward.j, parent_node_matrix->forward.k);
							error(2, "                     left %f %f %f", parent_node_matrix->left.i, parent_node_matrix->left.j, parent_node_matrix->left.k);
							error(2, "                     up   %f %f %f", parent_node_matrix->up.i, parent_node_matrix->up.j, parent_node_matrix->up.k);
							error(2, "                     posn %f %f %f", parent_node_matrix->position.x, parent_node_matrix->position.y, parent_node_matrix->position.z);
							error(2, "                     scale (jason's ugly secret) %f", parent_node_matrix->scale);
						}
						else
						{
							error(2, "  no parent node");
						}

						error(2, "");
						error(2, "computed matrix fwd  %f %f %f", node_matrices->forward.i, node_matrices->forward.j, node_matrices->forward.k);
						error(2, "                left %f %f %f", node_matrices->left.i, node_matrices->left.j, node_matrices->left.k);
						error(2, "                up   %f %f %f", node_matrices->up.i, node_matrices->up.j, node_matrices->up.k);
						error(2, "                posn %f %f %f", node_matrices->position.x, node_matrices->position.y, node_matrices->position.z);
						error(2, "                scale %f", node_matrices->scale);

						match_assert_valid_real_matrix4x3_named(THIS_FILE, 2921, node_matrices, "object_compute_node_matrices root node matrix");
					}

					match_assert_valid_real_matrix4x3_named(THIS_FILE, 2935, node_matrices, tag_get_name(object->definition_index));
#endif
				}
				else
				{
					real_matrix4x3 *node_matrix = &node_matrices[node_index];

					matrix4x3_from_orientation(node_matrix, &node_orientations[node_index]);
					match_assert(THIS_FILE, 2929, node->parent_node_index!=NONE);
					matrix4x3_multiply(&node_matrices[node->parent_node_index], node_matrix, node_matrix);
				}

				if (node->next_sibling_node_index != NONE)
				{
					node_queue[write_index++] = node->next_sibling_node_index;
				}

				if (node->first_child_node_index != NONE)
				{
					node_queue[write_index++] = node->first_child_node_index;
				}
			}
			while (read_index != write_index);
		}
	}
	else
	{
		node_matrices->scale = 1.0f;
		node_matrices->forward = object->object.forward;
		node_matrices->up = object->object.up;
		cross_product3d(&node_matrices->up, &node_matrices->forward, &node_matrices->left);
		node_matrices->position = object->object.position;
	}

	matrix4x3_transform_point(node_matrices, &definition->object.bounding_offset, &object->object.bounding_sphere_center);
	object->object.bounding_sphere_radius = definition->object.bounding_radius;

	if (object->object.scale > 0.0f)
	{
		object->object.bounding_sphere_radius *= object->object.scale;
	}
}

void objects_scripting_detach(
	long parent_object_index,
	long child_object_index)
{
	if (parent_object_index != NONE && child_object_index != NONE &&
		object_get(child_object_index)->object.parent_object_index == parent_object_index)
	{
		object_detach(child_object_index);
	}
}

void object_render_debug(
	long object_index)
{
#ifdef DEBUG
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (debug_objects_root_node)
	{
		render_debug_matrix(TRUE, object_get_node_matrix(object_index, 0), 0.3f);
	}

	if (debug_objects_names && object->object.name_index != NONE)
	{
		struct scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, object->object.name_index, struct scenario_object_name);
		real_point3d origin;

		object_get_origin(object_index, &origin);
		render_debug_string_at_point(FALSE, &origin, name->name, global_real_argb_purple);
	}

	if (debug_objects_position_velocity)
	{
		char const *name = strrchr(definition->object.model.name, '\\');
		real_matrix4x3 world_matrix;
		real_vector3d velocity;

		object_get_world_matrix(object_index, &world_matrix);
		object_get_velocities(object_index, &velocity, NULL);

		if (name)
		{
			name++;
		}
		else
		{
			name = definition->object.model.name;
		}

		render_debug_string_at_point(FALSE, &world_matrix.position, name, global_real_argb_orange);
		render_debug_matrix(TRUE, &world_matrix, object->object.bounding_sphere_radius);
		render_debug_vector(TRUE, &world_matrix.position, &velocity, 1.0f, global_real_argb_yellow);
	}

	if (debug_objects_bounding_spheres &&
		(definition->object.model.index != NONE || definition->object.collision_model.index != NONE))
	{
		real_argb_color const *color = global_real_argb_black;

		if (object->object.bounding_sphere_radius <= 0.0f)
		{
			color = global_real_argb_red;
		}
		else if (TEST_FLAG(object_header_get(object_index)->flags, _object_header_active_bit))
		{
			color = global_real_argb_yellow;
		}

		render_debug_sphere(TRUE, &object->object.bounding_sphere_center,
			object->object.bounding_sphere_radius > 0.0f ? object->object.bounding_sphere_radius : 1.0f, color);
	}

	if (debug_objects_collision_models)
	{
		struct collision_model_instance instance;

		if (collision_model_instance_new(&instance, object_index))
		{
			render_debug_collision_model(&instance);
		}
	}

	if (debug_objects_physics)
	{
		struct physics_instance instance;

		if (physics_instance_new(&instance, object_index))
		{
			render_debug_physics(&instance);
		}
	}

	if (debug_objects_pathfinding_spheres &&
		!TEST_FLAG(object->object.flags, _object_hidden_bit) &&
		!TEST_FLAG(object->object.damage_flags, _object_dead_bit) &&
		(object->object.type != _object_type_machine ||
			(TEST_FLAG(((struct machine_definition *)definition)->machine.flags, _machine_is_pathfinding_obstacle_bit) &&
				(!TEST_FLAG(((struct machine_definition *)definition)->machine.flags, _machine_is_not_pathfinding_obstacle_when_open_bit) ||
					((struct machine_datum *)object)->device.position != 1.0f))) &&
		definition->object.collision_model.index != NONE)
	{
		struct collision_model *collision_model = (struct collision_model *)tag_get(COLLISION_MODEL_DEFINITION_TAG, definition->object.collision_model.index);
		real_matrix4x3 world_matrix;
		short sphere_index;

		object_get_world_matrix(object_index, &world_matrix);

		for (sphere_index = 0; sphere_index < collision_model->pathfinding_spheres.count; sphere_index++)
		{
			struct collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, struct collision_model_pathfinding_sphere);
			real_point3d center;

			matrix4x3_transform_point(sphere->node_index != NONE ? object_get_node_matrix(object_index, sphere->node_index) : &world_matrix, &sphere->center, &center);

			render_debug_sphere(TRUE, &center, sphere->radius, global_real_argb_blue);
		}

		if (collision_model->pathfinding_box.x0 < collision_model->pathfinding_box.x1 &&
			collision_model->pathfinding_box.y0 < collision_model->pathfinding_box.y1 &&
			collision_model->pathfinding_box.z0 < collision_model->pathfinding_box.z1)
		{
			real_point3d points[2][2][2];
			short i, j, k;

			for (i = 0; i < 2; i++)
			{
				for (j = 0; j < 2; j++)
				{
					for (k = 0; k < 2; k++)
					{
						points[i][j][k].x = (&collision_model->pathfinding_box.x0)[i];
						points[i][j][k].y = (&collision_model->pathfinding_box.y0)[j];
						points[i][j][k].z = (&collision_model->pathfinding_box.z0)[k];
						matrix4x3_transform_point(&world_matrix, &points[i][j][k], &points[i][j][k]);
					}
				}
			}

			for (i = 0; i < 2; i++)
			{
				for (j = 0; j < 2; j++)
				{
					for (k = 0; k < 2; k++)
					{
						if (i == 0)
						{
							render_debug_line(TRUE, &points[0][j][k], &points[1][j][k], global_real_argb_blue);
						}

						if (j == 0)
						{
							render_debug_line(TRUE, &points[i][0][k], &points[i][1][k], global_real_argb_blue);
						}

						if (k == 0)
						{
							render_debug_line(TRUE, &points[i][j][0], &points[i][j][1], global_real_argb_blue);
						}
					}
				}
			}
		}
	}
#endif
}

static void attachments_delete(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	short attachment_index;

	for (attachment_index = 0; attachment_index < definition->object.attachments.count; attachment_index++)
	{
		char type = object->object.attachment_types[attachment_index];

		if (type != NONE && object->object.attachment_indices[attachment_index] != NONE)
		{
			switch (type)
			{
			case _object_attachment_type_light:
				light_delete(object->object.attachment_indices[attachment_index]);
				break;

			case _object_attachment_type_looping_sound:
				game_looping_sound_delete(object->object.attachment_indices[attachment_index]);
				break;

			case _object_attachment_type_effect:
				effect_delete(object->object.attachment_indices[attachment_index]);
				break;

			case _object_attachment_type_contrail:
				object_compute_node_matrices(object_index);
				contrail_owner_collision(object->object.attachment_indices[attachment_index], TRUE, FALSE);
				break;

			case _object_attachment_type_particle_system:
				particle_system_orphan(object->object.attachment_indices[attachment_index]);
				break;
			}
		}
	}
}

void object_set_position(
	long object_index,
	real_point3d const *position,
	real_vector3d const *forward,
	real_vector3d const *up)
{
	struct object_datum *object = object_get(object_index);

	object_disconnect_from_map(object_index);

	if (position)
	{
		object->object.position = *position;
	}

	if (forward)
	{
		object->object.forward = *forward;

		if (up)
		{
			object->object.up = *up;
		}
		else
		{
			real_vector3d left;

			left.i = forward->j;
			left.j = -forward->i;
			left.k = 0.0f;

			if (normalize3d(&left) == 0.0f)
			{
				left.i = 1.0f;
				left.k = 0.0f;
				left.j = 0.0f;
			}

			cross_product3d(&left, forward, &object->object.up);
		}
	}

	object_compute_node_matrices(object_index);
	object_reconnect_to_map(object_index, NULL);
}

void object_translate(
	long object_index,
	real_point3d const *new_position,
	struct location const *new_location)
{
	struct object_datum *object = object_get(object_index);

	match_assert_valid_real_point3d(THIS_FILE, 562, new_position);

	object_disconnect_from_map(object_index);
	object->object.position = *new_position;
	object_reconnect_to_map(object_index, new_location);
}

long object_new(
	struct object_placement_data *data)
{
	long definition_index = data->definition_index;
	long object_index = NONE;

	match_assert_valid_real_point3d(THIS_FILE, 618, &data->position);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 619, &data->forward, &data->up);
	match_assert_valid_real_vector3d(THIS_FILE, 620, &data->angular_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 621, &data->translational_velocity);

	if (game_engine_running())
	{
		if (definition_index != NONE)
		{
			definition_index = game_engine_remap_object_definition(definition_index);
		}
	}

	if (definition_index != NONE)
	{
		struct object_definition *definition = object_definition_get(definition_index);

		object_index = object_header_new(object_header_data,
			object_type_definition_get(definition->object.type)->game_datum_size, NONE);

		if (object_index != NONE)
		{
			struct object_header_datum *object_header = object_header_get(object_index);
			struct object_datum *object = object_get(object_index);
			boolean success = TRUE;
			boolean deleted_when_deactivated;
			short node_count;

			SET_FLAG(object_header->flags, _object_header_being_created_bit, TRUE);
			SET_FLAG(object_header->flags, _object_header_automatically_deactivate_bit, TRUE);
			object_header->type = (byte)definition->object.type;

			object->definition_index = definition_index;
			object->object.type = definition->object.type;

			object_type_adjust_placement(object_index, data);

			object->object.position = data->position;
			object->object.forward = data->forward;
			object->object.up = data->up;
			object->object.translational_velocity = data->translational_velocity;
			object->object.angular_velocity = data->angular_velocity;

			point_from_line3d(&object->object.position, &object->object.up, data->height, &object->object.position);

			SET_FLAG(object->object.flags, _object_mirrored_bit, TEST_FLAG(data->flags, _new_object_mirrored_bit));

			object->object.location.cluster_index = NONE;
			object_header->cluster_index = NONE;
			object->object.magic_number = global_object_marker - 1;
			object->object.umbrella_shield_object_index = NONE;
			object->object.first_cluster_reference_index = NONE;
			object->object.animation.animation_index = NONE;
			object->object.animation.animation_graph_index = definition->object.animation_graph.index;
			object->object.cached_render_state_index = NONE;
			object->object.parent_object_index = NONE;
			object->object.next_object_index = NONE;
			object->object.first_child_object_index = NONE;
			object->object.name_index = NONE;
			object->object.shield_damage_decay_timer = NONE;
			object->object.body_damage_decay_timer = NONE;

			if (TEST_FLAG(definition->object.flags, _object_does_not_cast_shadow_bit))
			{
				SET_FLAG(object->object.flags, _object_shadowless_bit, TRUE);
			}

			SET_FLAG(object->object.flags, _object_has_collision_model_bit, definition->object.collision_model.index != NONE);

			object_set_visibility(object_index, definition->object.model.index != NONE);

			object->object.owner_team_index = data->owner_team_index;
			object->object.owner_player_index = data->owner_player_index;
			object->object.owner_object_index = data->owner_object_index;
			object->object.variant_number = data->variant_number;
			object->object.forced_shader_permutation_index = definition->object.forced_shader_permutation_index;

			node_count = definition->object.model.index == NONE ? 1 :
				(short)((struct model *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index))->nodes.count;

			if (!object_header_block_allocate(object_index, offsetof(struct object_datum, object.node_matrices), node_count * sizeof(real_matrix4x3)))
			{
				success = FALSE;
			}
			else if (!TEST_FLAG(_object_mask_cannot_interpolate, definition->object.type))
			{
				if (!object_header_block_allocate(object_index, offsetof(struct object_datum, object.node_orientations), node_count * sizeof(real_orientation)) ||
					!object_header_block_allocate(object_index, offsetof(struct object_datum, object.original_node_orientations), node_count * sizeof(real_orientation)))
				{
					success = FALSE;
				}
			}

			object = object_get(object_index);

			if (success && object_type_new(object_index))
			{
				deleted_when_deactivated = TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit);

				if (deleted_when_deactivated && TEST_FLAG(data->flags, _new_object_never_automatically_delete_bit))
				{
					SET_FLAG(object->object.flags, _object_deleted_when_deactivated_bit, FALSE);
				}

				object_choose_random_change_colors(object_index, data->change_colors);
				object_choose_random_region_permutations(object_index);
				object_initialize_vitality(object_index, NULL, NULL);
				object_compute_node_matrices(object_index);
				object_reconnect_to_map(object_index, NULL);
				object_postprocess_node_matrices(object_index);
				object_type_export_function_values(object_index);
				object_compute_function_values(object_index);
				object_compute_change_colors(object_index);
				object_create_attachments(object_index);

				SET_FLAG(object->object.flags, _object_deleted_when_deactivated_bit, deleted_when_deactivated);

				if (!TEST_FLAG(object_header->flags, _object_header_active_bit) &&
					TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit) &&
					(!TEST_FLAG(data->flags, _new_object_never_automatically_delete_bit) || object->object.location.cluster_index != NONE))
				{
					object_delete(object_index);
				}

				if (definition->object.creation_effect.index != NONE)
				{
					effect_new_from_object(definition->object.creation_effect.index, object_index, object_index, NONE, 0.0f, 0.0f, NULL, NULL);
				}
			}
			else
			{
				object_type_delete(object_index);
				object_header_delete(object_header_data, object_index);
				object_index = NONE;
			}
		}

		if (object_index == NONE)
		{
			console_printf(FALSE, "OUT OF OBJECTS: cannot create %s", tag_name_strip_path(tag_get_name(definition_index)));
		}
	}

	return object_index;
}

long object_new_from_scenario(
	struct scenario_object_datum *scenario_object,
	struct tag_block *palette)
{
	long object_index = NONE;

	if (scenario_object->palette_entry_index != NONE &&
		(!object_globals->initial_placement || !TEST_FLAG(scenario_object->placement_flags, _scenario_object_placement_not_automatic_bit)) &&
		(scenario_object->name_index == NONE || object_name_list_lookup(scenario_object->name_index) == NONE))
	{
		struct scenario_object_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(palette, scenario_object->palette_entry_index, struct scenario_object_palette_entry);

		if (palette_entry->reference.index != NONE)
		{
			struct object_placement_data data;

			object_placement_data_new(&data, palette_entry->reference.index, NONE);
			data.position = scenario_object->position;
			vectors3d_from_euler_angles3d(&data.forward, &data.up, &scenario_object->rotation);
			data.variant_number = scenario_object->variant_number;
			object_index = object_new(&data);

			if (object_index != NONE)
			{
				object_type_place(object_index, scenario_object);

				if (scenario_object->name_index != NONE)
				{
					object_name_list_new(object_index, scenario_object->name_index);
				}
			}
		}
	}

	return object_index;
}

long object_new_by_name(
	short name_index)
{
	struct scenario *scenario = global_scenario_get();
	struct scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, name_index, struct scenario_object_name);
	long element_size;
	struct tag_block *datums = scenario_get_object_type_scenario_datums(scenario, name->runtime_object_type, &element_size);
	struct tag_block *palette = scenario_get_object_type_scenario_palette(scenario, name->runtime_object_type);
	struct scenario_object_datum *datum = (struct scenario_object_datum *)tag_block_get_element_with_size(datums, name->runtime_scenario_datum_index, element_size);

	return object_new_from_scenario(datum, palette);
}

void object_attach_to_node(
	long parent_object_index,
	long child_object_index,
	short parent_node_index)
{
	boolean result = TRUE;
	long ancestor_object_index = parent_object_index;

	while (ancestor_object_index != NONE)
	{
		struct object_datum *ancestor_object = object_get(ancestor_object_index);

		if (ancestor_object_index == child_object_index)
		{
			result = FALSE;
			break;
		}

		ancestor_object_index = ancestor_object->object.parent_object_index;
	}

	match_vassert(THIS_FILE, 1225, result, "cannot attach an object to one of its children");

	if (result)
	{
		struct object_datum *child_object = object_get(child_object_index);
		struct object_datum *parent_object = object_get(parent_object_index);
		boolean connected_to_map = TEST_FLAG(child_object->object.flags, _object_connected_to_map_bit);
		real_matrix4x3 matrix;
		struct object_header_datum *object_header;

		match_assert(THIS_FILE, 1235, object_has_node(parent_object_index, parent_node_index));

		if (connected_to_map)
		{
			object_disconnect_from_map(child_object_index);
		}

		matrix4x3_inverse(object_get_node_matrix(parent_object_index, parent_node_index), &matrix);
		matrix4x3_transform_point(&matrix, &child_object->object.position, &child_object->object.position);
		matrix4x3_transform_normal(&matrix, &child_object->object.forward, &child_object->object.forward);
		matrix4x3_transform_normal(&matrix, &child_object->object.up, &child_object->object.up);

		child_object->object.parent_object_index = parent_object_index;
		child_object->object.parent_node_index = (char)parent_node_index;

		if (connected_to_map)
		{
			object_reconnect_to_map(child_object_index, NULL);
		}

		object_deactivate(child_object_index);
		object_header = object_header_get(child_object_index);
		SET_FLAG(object_header->flags, _object_header_do_not_update_bit, TRUE);
		object_compute_node_matrices(child_object_index);
	}
}

boolean object_force_inside_bsp(
	long object_index,
	real_point3d const *known_good_point)
{
	struct object_datum *object = object_get(object_index);
	boolean result = FALSE;
	struct collision_result collision;
	real_vector3d vector;

	collision_log_begin_user(THIS_FILE, 2365, _collision_user_objects);

	vector_from_points3d(known_good_point, &object->object.position, &vector);

	if (collision_test_vector(0x1000e9, known_good_point, &vector, NONE, &collision) ||
		(object->object.location.cluster_index == NONE && collision.location.cluster_index != NONE))
	{
		object_translate(object_index, &collision.point, &collision.location);
		object_compute_node_matrices(object_index);
		result = TRUE;
	}

	collision_log_end_user(THIS_FILE, 2387);

	return result;
}

static boolean object_update(
	long object_index)
{
	struct object_header_datum *object_header = object_header_get(object_index);
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (!TEST_FLAG(object_header->flags, _object_header_do_not_update_bit))
	{
		if (TEST_FLAG(object->object.flags, _object_garbage_bit))
		{
			object_globals->active_garbage_object_count++;
		}

		if (object->object.animation.interpolation_frame_count)
		{
			match_assert(THIS_FILE, 2508, !TEST_FLAG(_object_mask_cannot_interpolate, object->object.type));

			if (++object->object.animation.interpolation_frame_index >= object->object.animation.interpolation_frame_count)
			{
				object->object.animation.interpolation_frame_count = 0;
			}
		}

		object_type_update(object_index);

		if (definition->object.collision_model.index != NONE)
		{
			object_damage_update(object_index);
		}

		object_type_export_function_values(object_index);

		if (!TEST_FLAG(object->object.flags, _object_cinematic_collision_bit))
		{
			object_compute_node_matrices(object_index);
		}

		object_compute_function_values(object_index);
		object_compute_change_colors(object_index);

		if (TEST_FLAG(object->object.flags, _object_dynamic_lighting_recompute_bit))
		{
			if (!TEST_FLAG(object->object.flags, _object_hidden_bit) ||
				object_definition_get(object->definition_index)->object.model.index == NONE)
			{
				object_connect_lights(object_index, TRUE, TRUE);
			}
		}

		if (object->object.first_child_object_index != NONE)
		{
			object_update(object->object.first_child_object_index);
		}

		if (object->object.parent_object_index != NONE && object->object.next_object_index != NONE)
		{
			object_update(object->object.next_object_index);
		}

		object_postprocess_node_matrices(object_index);
	}

	return TRUE;
}

void object_compute_node_matrices_recursive(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	long child_object_index;

	object_compute_node_matrices(object_index);

	for (child_object_index = object->object.first_child_object_index;
		child_object_index != NONE; )
	{
		struct object_datum *child_object = object_get(child_object_index);

		object_compute_node_matrices_recursive(child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

static void object_delete_attachments(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	struct object_type_definition *type_definition = object_type_definition_get(object->object.type);

	widgets_delete(object_index);
	attachments_delete(object_index);
}

void object_attach_to_marker(
	long parent_object_index,
	char const *parent_marker_name,
	long child_object_index,
	char const *child_marker_name)
{
	struct object_datum *child_object = object_get(child_object_index);
	struct object_marker child_marker;
	struct object_marker parent_marker;

	object_get_marker_by_name(parent_object_index, parent_marker_name, &parent_marker, 1);
	object_get_marker_by_name(child_object_index, child_marker_name, &child_marker, 1);
	object_disconnect_from_map(child_object_index);

	if (child_marker_name && *child_marker_name)
	{
		object_align_marker_to_matrix(child_object, &child_marker, &parent_marker.matrix);
	}
	else
	{
		real_matrix4x3 matrix;

		matrix4x3_inverse(&child_marker.node_matrix, &matrix);
		matrix4x3_transform_point(&matrix, &parent_marker.matrix.position, &child_object->object.position);
		matrix4x3_transform_normal(&matrix, &parent_marker.matrix.forward, &child_object->object.forward);
		matrix4x3_transform_normal(&matrix, &parent_marker.matrix.up, &child_object->object.up);
	}

	object_reconnect_to_map(child_object_index, NULL);
	object_attach_to_node(parent_object_index, child_object_index, parent_marker.node_index);
}

static void object_delete_recursive(
	long object_index,
	boolean delete_siblings)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (TEST_FLAG(object->object.flags, _object_garbage_bit))
	{
		object_set_garbage(object_index, FALSE);
	}

	object_deleted_procs_call(object_index);

	if (object->object.first_child_object_index != NONE)
	{
		object_delete_recursive(object->object.first_child_object_index, TRUE);
	}

	if (delete_siblings && object->object.next_object_index != NONE)
	{
		object_delete_recursive(object->object.next_object_index, TRUE);
	}

	object_deactivate(object_index);
	object_delete_attachments(object_index);

	if (TEST_FLAG(object->object.flags, _object_connected_to_map_bit))
	{
		object_disconnect_from_map(object_index);
	}

	object_type_delete(object_index);
	object_header_delete(object_header_data, object_index);
}

void objects_scripting_attach(
	long parent_object_index,
	char const *parent_marker_name,
	long child_object_index,
	char const *child_marker_name)
{
	if (parent_object_index != NONE && child_object_index != NONE &&
		object_get(child_object_index)->object.parent_object_index == NONE)
	{
		object_attach_to_marker(parent_object_index, parent_marker_name, child_object_index, child_marker_name);
	}
}

void object_delete_immediately(
	long object_index)
{
	object_delete_initial_recursive(object_index, FALSE);
	object_delete_recursive(object_index, FALSE);
}

void objects_garbage_collection(
	void)
{
	short urgency = NONE;

	if (object_globals->force_garbage_collection)
	{
		urgency = 0;
	}
	else
	{
		if (memory_pool_get_contiguous_free_size(object_memory_pool) <= 0xCCCC)
		{
			memory_pool_compact(object_memory_pool);

			if (memory_pool_get_contiguous_free_size(object_memory_pool) <= 0x19999)
			{
				urgency = 2;
			}
		}
		else if (MAXIMUM_OBJECTS_PER_MAP - object_header_data->actual_count <= 102)
		{
			urgency = 2;
		}
		else if (object_globals->active_garbage_object_count >= 50)
		{
			urgency = 1;
		}
	}

	if (urgency != NONE)
	{
		long garbage_object_indices[MAXIMUM_OBJECTS_PER_MAP];
		short garbage_object_count = 0;
		boolean finished = FALSE;
		long object_index;

#ifdef DEBUG
		if (debug_object_garbage_collection)
		{
			console_printf(FALSE, "#%d objects using 0x%x bytes (0x%x contiguous free)",
				object_header_data->actual_count, MEG - memory_pool_get_free_size(object_memory_pool), memory_pool_get_contiguous_free_size(object_memory_pool));
		}
#endif

		for (object_index = object_globals->first_garbage_object_index; object_index != NONE; )
		{
			struct object_datum *object = object_get(object_index);

			match_assert(THIS_FILE, 4289, garbage_object_count<MAXIMUM_OBJECTS_PER_MAP);
			garbage_object_indices[garbage_object_count++] = object_index;
			object_index = object->object.next_garbage_object_index;
		}

		for (;;)
		{
			boolean visible_only;
			struct object_header_datum *object_header;

			switch (urgency)
			{
			case 0:
				finished = FALSE;
				break;

			case 1:
				finished = object_globals->active_garbage_object_count <= 30;
				break;

			case 2:
				finished = memory_pool_get_free_size(object_memory_pool) >= 0x19999 &&
					MAXIMUM_OBJECTS_PER_MAP - object_header_data->count >= 204;
				break;

			default:
				match_halt(THIS_FILE, 4314);
				break;
			}

			if (finished || !garbage_object_count)
			{
				break;
			}

			object_index = garbage_object_indices[--garbage_object_count];
			object_header = object_header_get(object_index);
			visible_only = TRUE;

			if (urgency == 1)
			{
				visible_only = TEST_FLAG(object_header->flags, _object_header_active_bit);
			}

			if (!object_visible_to_any_player(object_index) && visible_only)
			{
				struct object_datum *object = object_get(object_index);

#ifdef DEBUG
				if (TEST_FLAG(_object_mask_unit, object->object.type) && !TEST_FLAG(object->object.damage_flags, _object_dead_bit))
				{
					error(2, "WARNING: garbage collecting a living unit (%s)",
						ai_debug_describe_actor(NONE, object_index, TRUE, temporary, 256));
				}
#endif

				if (TEST_FLAG(object_header->flags, _object_header_active_bit))
				{
					object_globals->active_garbage_object_count--;
				}

				object_set_garbage(object_index, FALSE);
				object_delete_immediately(object_index);
			}
		}

		memory_pool_compact(object_memory_pool);

#ifdef DEBUG
		if (debug_object_garbage_collection)
		{
			console_printf(FALSE, "compacted to #%d with 0x%x contiguous bytes free",
				object_header_data->actual_count, memory_pool_get_contiguous_free_size(object_memory_pool));
		}
#endif

		if (!finished)
		{
			char working_memory[GARBAGE_COLLECTION_WORKING_MEMORY_SIZE];
			char result_description[512];
			struct garbage_collection_procedure const *procedure = garbage_collection_procedures;
			boolean prepared = FALSE;
			boolean more_to_release = FALSE;
			boolean time_to_warn = object_globals->last_garbage_warn_time == NONE || object_globals->last_garbage_warn_time + 150 < game_time_get();
			boolean warned = FALSE;

			for (;;)
			{
				char status[512];
				boolean warn = FALSE;
				boolean critical = FALSE;

				if (urgency == 2)
				{
					long contiguous_free_size = memory_pool_get_contiguous_free_size(object_memory_pool);
					long free_slots = MAXIMUM_OBJECTS_PER_MAP - object_header_data->count;

					if (contiguous_free_size <= 0x6666)
					{
						critical = TRUE;
						warn = TRUE;
						sprintf(status, "%4.2f%% memory free", (real)(contiguous_free_size * 100.0f) * (1.0f / MEG));
					}
					else if (free_slots <= 51)
					{
						critical = TRUE;
						warn = TRUE;
						sprintf(status, "%d slots free", free_slots);
					}
					else if (contiguous_free_size <= 0xCCCC)
					{
						warn = TRUE;
						sprintf(status, "%4.2f%% memory free", (real)(contiguous_free_size * 100.0f) * (1.0f / MEG));
					}
					else if (free_slots <= 102)
					{
						warn = TRUE;
						sprintf(status, "%d slots free", free_slots);
					}
					else
					{
						sprintf(status, "%4.2f%% memory free", (real)(contiguous_free_size * 100.0f) * (1.0f / MEG));
					}
				}

				if (critical || more_to_release)
				{
					char message[512];

					sprintf(message, "garbage collection %scritical (%s)", !critical ? "not " : more_to_release ? "still " : "", status);
					console_printf(FALSE, "%s", message);
					error(3, "%s", message);
					warned = TRUE;

					if (critical && procedure->release)
					{
						boolean freed = FALSE;

						while (procedure->release && !freed)
						{
							more_to_release = FALSE;
							if (!prepared && procedure->prepare)
							{
								procedure->prepare(working_memory, sizeof(working_memory));
								prepared = TRUE;
							}

							freed = procedure->release(result_description, &more_to_release, working_memory, sizeof(working_memory));
							if (freed)
							{
								char removal_message[512];

								sprintf(removal_message, "removing objects: %s", result_description);
								console_printf(FALSE, "%s", removal_message);
								error(3, "%s", removal_message);
							}

							if (!more_to_release)
							{
								procedure++;
								prepared = FALSE;
							}
						}

						if (freed)
						{
							more_to_release = TRUE;
							memory_pool_compact(object_memory_pool);
							continue;
						}
					}
				}
				else if (warn && time_to_warn)
				{
					error(2, "garbage collection warning (%s)", status);
					warned = TRUE;
				}

				break;
			}

			if (warned)
			{
				object_globals->last_garbage_warn_time = game_time_get();
			}
		}
	}

	object_globals->force_garbage_collection = FALSE;
}

void objects_update(
	void)
{
	boolean double_speed = TEST_FLAG(game_time_get(), 0) && game_players_are_double_speed();

	profile_function_enter(objects_update);
	{
		unsigned long *last_cluster_bits;
		unsigned long *cluster_bits;
		short cluster_count;
		long cluster_bytes;
		struct object_header_datum *object_header;
		short absolute_index;

		object_globals->active_garbage_object_count = 0;
		last_cluster_bits = object_globals->last_active_cluster_bits;
		cluster_bits = object_globals->active_cluster_bits;
		cluster_count = (short)global_structure_bsp_get()->clusters.count;
		cluster_bytes = BIT_VECTOR_SIZE_IN_BYTES(cluster_count);

		csmemcpy(last_cluster_bits, cluster_bits, cluster_bytes);
		csmemcpy(cluster_bits, players_get_combined_pvs(), cluster_bytes);

		if (csmemcmp(last_cluster_bits, cluster_bits, cluster_bytes))
		{
			object_header = (struct object_header_datum *)object_header_data->data;

			for (absolute_index = 0; absolute_index < object_header_data->count; absolute_index++, object_header++)
			{
				if (!DATUM_IS_FREE(object_header) &&
					TEST_FLAG(object_header->flags, _object_header_automatically_deactivate_bit) &&
					TEST_FLAG(object_header->flags, _object_header_connected_to_map_bit))
				{
					if (TEST_FLAG(object_header->flags, _object_header_active_bit))
					{
						match_assert(THIS_FILE, 369, object_header->cluster_index!=NONE);

						if (!BIT_VECTOR_TEST_FLAG(cluster_bits, object_header->cluster_index))
						{
							if (TEST_FLAG(object_header->datum->object.flags, _object_deleted_when_deactivated_bit))
							{
								object_delete_initial_recursive(absolute_index, FALSE);
							}
							else
							{
								object_deactivate(absolute_index);
							}
						}
					}
					else if (!TEST_FLAG(object_header->flags, _object_header_child_bit) &&
						object_header->cluster_index != NONE &&
						BIT_VECTOR_TEST_FLAG(cluster_bits, object_header->cluster_index))
					{
						object_activate(absolute_index);
					}
				}
			}

			structure_decals_update(last_cluster_bits, cluster_bits, cluster_count);
		}

		object_header = (struct object_header_datum *)object_header_data->data;

		for (absolute_index = 0; absolute_index < object_header_data->count; absolute_index++, object_header++)
		{
			if (!DATUM_IS_FREE(object_header) &&
				TEST_FLAG(object_header->flags, _object_header_active_bit) &&
				!TEST_FLAG(object_header->flags, _object_header_being_created_bit))
			{
				long object_index = BUILD_DATUM_INDEX(object_header->identifier, absolute_index);

				match_assert(THIS_FILE, 416, object_get(object_index)->object.parent_object_index==NONE);
				match_assert(THIS_FILE, 417, object_get(object_index)->object.next_object_index==NONE);

				if (!double_speed ||
					(TEST_FLAG(_object_mask_unit, object_header->type) && unit_get(object_index)->unit.player_index != NONE))
				{
					object_update(object_index);
				}
			}
		}

		object_header = (struct object_header_datum *)object_header_data->data;

		for (absolute_index = 0; absolute_index < object_header_data->count; absolute_index++, object_header++)
		{
			if (!DATUM_IS_FREE(object_header))
			{
				SET_FLAG(object_header->flags, _object_header_do_not_update_bit, FALSE);

				if (TEST_FLAG(object_header->flags, _object_header_being_created_bit))
				{
					SET_FLAG(object_header->flags, _object_header_being_created_bit, FALSE);
					object_update(BUILD_DATUM_INDEX(object_header->identifier, absolute_index));
				}

				if (TEST_FLAG(object_header->flags, _object_header_being_deleted_bit))
				{
					object_delete_recursive(BUILD_DATUM_INDEX(object_header->identifier, absolute_index), FALSE);
				}
			}
		}

		objects_garbage_collection();
	}
	profile_function_exit(objects_update);
}

void objects_memory_compact(
	void)
{
	objects_garbage_collection();
	memory_pool_compact(object_memory_pool);
}
