#include "mcc/vista.h"

/* the original has no iterator debugging: no call of _Debug_pointer, and predicates that cannot compare the other way round */
#define _HAS_ITERATOR_DEBUGGING 0

/* ---------- headers */

#include "cache/cache_files.h"
#ifdef TAG_BUILD
#include "editor/editor_stubs.h"
#endif
#include "cseries/cseries.h"
#include "architect/h2alang/h2alang.h"
#include "cseries/progress.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/players.h"
#include "math/color_math.h"
#ifdef TAG_BUILD
#include "math/random_math.h"
#endif
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#ifdef TAG_BUILD
#include "memory/wrapped_arrays.h"
#endif
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "scenario/scenario_constants.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\object_placement.cpp"

enum
{
	k_maximum_scenario_object_datum_count = 5176
};

enum
{
	k_campaign_objects_use_player_appearance = false
};

enum
{
	_object_mask_has_permutation = _object_mask_unit | _object_mask_weapon | FLAG(_object_type_scenery) | _object_mask_crate,
	_object_mask_bsp_policy_always_placed = _object_mask_unit | _object_mask_item | _object_mask_crate | _object_mask_creature,
	_object_mask_persistent_state_always = _object_mask_bsp_policy_always_placed | _object_mask_machine | _object_mask_control,
	_object_mask_can_have_persistent_state = FLAG(_object_type_scenery)
};

/* scenario_object_can_be_placed_in_active_bsp */
enum
{
	_scenario_object_placement_include_not_automatically_placed_bit = 0
};

/* ---------- macros */

#define MAKE_BSP_INDEX_KEY(low, high) (((low) & 0xFFFF) | (((high) << 16) & 0xFFFF0000))

/* ---------- types */

struct s_object_placement_globals
{
	short placed_structure_bsp_index;
};

#ifdef TAG_BUILD
/* where the scenario places the object with this identifier */
struct s_scenario_object_lookup
{
	c_object_identifier object_identifier;
	long scenario_datum_index;
	long name_index;
	s_scenario_object *scenario_object;
	bool reconnected;
};
#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
static bool scenario_object_lookup_sort(s_scenario_object_lookup const *a, s_scenario_object_lookup const *b);
static bool scenario_object_lookup_compare(s_scenario_object_lookup const &lookup, c_object_identifier const &object_identifier);
static void object_placement_reconnect_to_map_internal(void);
void havok_shapes_clear_mopp_object_index_array();
#endif

s_scenario_object *find_scenario_object(e_object_type object_type, long scenario_datum_index);
bool object_inside_bsp_transition(long object_index, long bsp_index_key);
bool scenario_object_managed_by_script(s_scenario_object const *scenario_object);

bool scenario_object_is_placed_globally(s_scenario_object const *scenario_object);
bool scenario_object_has_persistent_state(s_scenario_object const *scenario_object);

/* ---------- globals */

s_object_placement_globals *object_placement_globals;

static long const g_maximum_scenario_object_datum_counts[NUMBER_OF_OBJECT_TYPES] =
{
	128,
	256,
	128,
	256,
	0,
	0,
	2000,
	400,
	100,
	500,
	256,
	1024,
	128
};

#ifdef TAG_BUILD
/* objects of the structure whose position is locked in the editor are made anew when the scenario changes; a guess, nobody sets it */
bool object_placement_recreate_locked_objects;
#endif

/* ---------- code */

void object_placement_initialize(void)
{
	object_placement_globals = (s_object_placement_globals *)game_state_malloc("object placement globals", NULL, sizeof(s_object_placement_globals));
	match_malloc_assert(THIS_FILE, 101, object_placement_globals);
}

void object_placement_initialize_for_new_map(void)
{
	object_placement_globals->placed_structure_bsp_index = NONE;
}

void object_placement_initialize_for_new_structure_bsp(void)
{
	match_assert(THIS_FILE, 131, global_structure_bsp_index==object_placement_globals->placed_structure_bsp_index);

#ifdef TAG_BUILD
	progress_new(c_string_resource(0x139f).c_str());
	havok_shapes_clear_mopp_object_index_array();
	object_placement_reconnect_to_map_internal();
#else
	progress_new("placing objects on bsp");
#endif

	if (!cinematic_in_progress() || !cinematic_suppressing_bsp_object_creation())
	{
		object_placement_create_bsp_objects();
	}
	progress_done();
}

void object_placement_reset_from_teleport(long object_index)
{
	object_datum *object = object_get(object_index);

#ifdef DEBUG
	{
		s_scenario_object *scenario_object = object->object.object_identifier.is_scenario_object()
			? find_scenario_object(object->object.object_identifier.get_type(), object->object.scenario_datum_index)
			: NULL;

		match_assert(THIS_FILE, 263, !object->object.object_identifier.is_scenario_object() || scenario_object!=NULL);
	}
#endif

	bool object_was_in_limbo = object->object.flags.test(_object_in_limbo_bit);
	bool object_should_reconnect = object->object.flags.test(_object_reconnect_to_map_bit);

	if (object_was_in_limbo && object_should_reconnect)
	{
		object_set_in_limbo(object_index, false);
		object->object.flags.set(_object_reconnect_to_map_bit, false);
		object->object.structure_bsp_index = (char)global_structure_bsp_index_get();
	}
}

s_scenario_object *find_scenario_object(e_object_type object_type, long scenario_datum_index)
{
	s_scenario_object *scenario_object = NULL;
	object_type_definition *definition = object_type_definition_get(object_type);

	if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
	{
		long scenario_datum_element_size;
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(global_scenario_get(), object_type, &scenario_datum_element_size);

		if (IN_RANGE(scenario_datum_index, 0, scenario_datums->count - 1))
		{
			scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);
		}
	}

	return scenario_object;
}

long object_placement_bsp_index_key_from_bsp_indices(long first_bsp_index, long second_bsp_index)
{
	long min_bsp_index = MIN(first_bsp_index, second_bsp_index);
	long max_bsp_index = MAX(first_bsp_index, second_bsp_index);

	return MAKE_BSP_INDEX_KEY(min_bsp_index, max_bsp_index);
}

bool object_inside_bsp_transition(long object_index, long bsp_index_key);

/* The operands are the wrong way round for std::upper_bound. */

void object_placement_create_bsp_objects(void);

tag_block *scenario_get_object_type_scenario_datums(scenario *scenario, e_object_type object_type, long *size)
{
	long placement_tag_block_element_size;
	long placement_tag_block_offset;

	object_type_get_placement_tag_block(object_type, &placement_tag_block_offset, &placement_tag_block_element_size);
	match_assert(THIS_FILE, 1100, placement_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 1101, placement_tag_block_offset>=0 && placement_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));

	if (size != NULL)
	{
		*size = placement_tag_block_element_size;
	}

	return (tag_block *)((byte *)scenario + placement_tag_block_offset);
}

tag_block *scenario_get_object_type_scenario_palette(scenario *scenario, e_object_type object_type)
{
	long palette_tag_block_offset = object_type_get_palette_tag_block_offset(object_type);

	match_assert(THIS_FILE, 1114, palette_tag_block_offset!=NONE);
	match_assert(THIS_FILE, 1115, palette_tag_block_offset>=0 && palette_tag_block_offset<=sizeof(struct scenario)+sizeof(struct tag_block));
	match_assert(THIS_FILE, 1117, scenario);

	return (tag_block *)((byte *)scenario + palette_tag_block_offset);
}

scenario_object_palette_entry *scenario_object_get_palette_entry(scenario *scenario, s_scenario_object const *scenario_object)
{
	match_assert(THIS_FILE, 1126, scenario_object);

	scenario_object_palette_entry *palette_entry = NULL;

	if (scenario_object->header.palette_entry_index != NONE)
	{
		long palette_index = scenario_object->header.palette_entry_index;
		e_object_type object_type = scenario_object->object.object_identifier.get_type();

		if (IN_RANGE(object_type, 0, NUMBER_OF_OBJECT_TYPES - 1))
		{
			object_type_definition *type_definition = object_type_definition_get(object_type);

			if (type_definition->palette_tag_block_offset != NONE)
			{
				tag_block *palette = scenario_get_object_type_scenario_palette(scenario, object_type);

				if (IN_RANGE(palette_index, 0, palette->count - 1))
				{
					palette_entry = TAG_BLOCK_GET_ELEMENT(palette, palette_index, scenario_object_palette_entry);
				}
			}
		}
	}

	return palette_entry;
}

object_definition *scenario_object_get_object_definition(scenario *scenario, s_scenario_object const *scenario_object)
{
	object_definition *object_definition = NULL;
	scenario_object_palette_entry *palette_entry = scenario_object_get_palette_entry(scenario, scenario_object);

	if (palette_entry != NULL && palette_entry->reference.index != NONE)
	{
		object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, palette_entry->reference.index);
	}

	return object_definition;
}

bool scenario_object_is_placed_globally(s_scenario_object const *scenario_object)
{
	bool object_is_placed_at_startup = !scenario_object->object.placement_flags.test(_scenario_object_placement_not_automatic_bit);
	bool object_is_persistent = scenario_object_has_persistent_state(scenario_object);
	bool global_placement = scenario_object_managed_by_script(scenario_object)
		|| get_runtime_object_placement_policy(scenario_object) != _object_bsp_placement_policy_only_on_origin_bsp;

	return object_is_placed_at_startup && (object_is_persistent || global_placement);
}

e_object_bsp_placement_policy get_runtime_object_placement_policy(s_scenario_object const *scenario_object);

#ifdef TAG_BUILD

static bool scenario_object_lookup_sort(s_scenario_object_lookup const *a, s_scenario_object_lookup const *b)
{
	return csmemcmp(&b->object_identifier, &a->object_identifier, sizeof(c_object_identifier)) < 0;
}

static bool scenario_object_lookup_compare(s_scenario_object_lookup const &lookup, c_object_identifier const &object_identifier)
{
	return csmemcmp(&lookup.object_identifier, &object_identifier, sizeof(c_object_identifier)) < 0;
}

/* The editor has moved, added or deleted elements of the placements of a type of object. */

/* The same for the names of the objects. */

static void object_placement_reconnect_to_map_internal(void)
{
	scenario *scenario = global_scenario_get();
	long max_scenario_object_datum_count = 0;
	c_static_stack<s_scenario_object_lookup, k_maximum_scenario_object_datum_count> object_id_key_list;
	c_static_flags<k_maximum_scenario_object_datum_count> connected_object_id_keys(k_maximum_scenario_object_datum_count, 0);

	for (e_object_type object_type = _object_type_biped; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
	{
		object_type_definition *definition = object_type_definition_get(object_type);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long scenario_datum_element_size;
			tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
			long scenario_datum_index;

			max_scenario_object_datum_count += scenario_datums->definition->maximum_element_count;

			for (scenario_datum_index = 0; scenario_datum_index < scenario_datums->count; scenario_datum_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, scenario_datum_index, scenario_datum_element_size);
				s_scenario_object_lookup key = { scenario_object->object.object_identifier, scenario_datum_index, scenario_object->header.name_index, scenario_object, false };

				object_id_key_list.push_back(key);
			}
		}
	}

	match_assert(THIS_FILE, 1469, max_scenario_object_datum_count==k_maximum_scenario_object_datum_count);

	qsort_elements(object_id_key_list.get_elements(), object_id_key_list.count(), sizeof(s_scenario_object_lookup), (sort_elements_compare_function)scenario_object_lookup_sort, NULL);
	s_scenario_object_lookup *lookups = object_id_key_list.get_elements();
	s_scenario_object_lookup *lookups_end = &lookups[object_id_key_list.count()];

	{
		c_object_iterator<object_datum> iterator;

		iterator.begin(0, 0);

		while (iterator.next())
		{
			object_datum *object = iterator.get_datum();
			if (object->object.object_identifier.is_scenario_object())
			{
				bool reconnected = false;
				s_scenario_object_lookup *key;

				match_assert(THIS_FILE, 1487, object->object.scenario_datum_index!=NONE);

				key = std::lower_bound(lookups, lookups_end, object->object.object_identifier, scenario_object_lookup_compare);
				match_assert(THIS_FILE, 1489, key);

				if (key != lookups_end)
				{
					scenario_object_palette_entry *palette_entry = scenario_object_get_palette_entry(scenario, key->scenario_object);
					bool recreate = object_placement_recreate_locked_objects
						&& key->scenario_object->object.placement_flags.test(_scenario_object_placement_editor_lock_position_and_rotation_bit)
						&& object->object.object_identifier.get_source() == _object_source_structure_object;

					if (key->object_identifier.is_equal(&object->object.object_identifier)
						&& !recreate
						&& palette_entry
						&& palette_entry->reference.index == object->definition_index)
					{
						object->object.scenario_datum_index = (short)key->scenario_datum_index;
						object->object.name_index = (short)key->name_index;
						connected_object_id_keys.set(key - lookups, true);
						reconnected = true;
					}
				}

				if (!reconnected)
				{
					object->object.scenario_datum_index = NONE;
					object->object.object_identifier.clear_for_deletion();
					object_delete_immediately(iterator.get_index());
				}
			}
		}
	}

	if (game_in_editor())
	{
		long lookup_index;

		for (lookup_index = 0; lookup_index < object_id_key_list.count(); lookup_index++)
		{
			s_scenario_object_lookup *lookup = object_id_key_list.get(lookup_index);

			if (!connected_object_id_keys.test(lookup_index))
			{
				e_object_type object_type = lookup->object_identifier.get_type();
				object_type_definition *definition = object_type_definition_get(object_type);

				if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
				{
					long scenario_datum_element_size;
					tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_type, &scenario_datum_element_size);
					tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);
					s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, lookup->scenario_datum_index, scenario_datum_element_size);
					bool place = scenario_object_is_placed_globally(scenario_object);

					if (place)
					{
						object_new_from_scenario(object_type, lookup->scenario_datum_index, scenario_object, scenario_palette, true);
						connected_object_id_keys.set(lookup_index, true);
					}
				}
			}
		}
	}
}

/* Makes the object like its placement in the scenario; creates or deletes it if it has to. */

#endif // TAG_BUILD
