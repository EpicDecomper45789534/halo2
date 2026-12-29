/* ---------- headers */

#include "cseries/cseries.h"
#include "main/console.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/scenery.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\scenery.c"

/* ---------- macros */

#define scenery_get(index) ((struct scenery_datum *)object_get_and_verify_type((index), _object_mask_scenery))


/* ---------- globals */

static short scenery_unknown;

/* ---------- public code */

void scenery_initialize(
	void)
{
	return;
}

void scenery_initialize_for_new_map(
	void)
{
	scenery_unknown = 0;
}

void scenery_dispose_from_old_map(
	void)
{
	return;
}

void scenery_dispose(
	void)
{
	return;
}

void scenery_place(
	long scenery_index,
	struct scenario_scenery *scenario_scenery)
{
	object_add_scenario_permutation(scenery_index, &scenario_scenery->permutation);
}

boolean scenery_new(
	long scenery_index)
{
	struct scenery_datum *scenery = scenery_get(scenery_index);
	struct object_definition *definition = object_definition_get(scenery->definition_index);

	if (definition->object.animation_graph.index != NONE &&
		((struct animation_graph *)tag_get('antr', definition->object.animation_graph.index))->animations.count > 0)
	{
		short animation_index = animation_choose_random_permutation_internal(1, definition->object.animation_graph.index, 0);

		if (animation_index != NONE)
		{
			scenery->object.animation.animation_index = animation_index;
			scenery->object.animation.animation_graph_index = definition->object.animation_graph.index;
			SET_FLAG(scenery->object.flags, _object_animates_automatically_bit, TRUE);
		}
	}

	SET_FLAG(scenery->object.flags, _object_shadowless_bit, TRUE);

	return TRUE;
}

void scenery_delete(
	long scenery_index)
{
	return;
}

boolean scenery_update(
	long scenery_index)
{
	struct scenery_datum *scenery = scenery_get(scenery_index);

	if (TEST_FLAG(scenery->scenery.flags, _scenery_self_animated_bit))
	{
		switch (animation_update_internal(1, scenery->object.animation.animation_graph_index,
			(struct animation_state *)&scenery->object.animation.animation_index, NULL))
		{
		case 2:
			scenery->object.animation.frame_index--;
			break;
		}
	}

	return TRUE;
}

void scenery_animation_start(
	long scenery_index,
	long animation_graph_index,
	char const *animation_name)
{
	if (scenery_index != NONE && animation_graph_index != NONE)
	{
		struct scenery_datum *scenery = scenery_get(scenery_index);
		struct animation_graph *graph = (struct animation_graph *)tag_get('antr', animation_graph_index);
		short animation_index = animation_graph_get_animation_by_name(animation_graph_index, animation_name);

		if (animation_index != NONE)
		{
			SET_FLAG(scenery->scenery.flags, _scenery_self_animated_bit, TRUE);
			SET_FLAG(scenery->object.flags, _object_animates_automatically_bit, FALSE);
			scenery->object.animation.animation_graph_index = animation_graph_index;
			scenery->object.animation.animation_index = animation_index;
			scenery->object.animation.frame_index = 0;
		}
		else
		{
			console_warning("the animation '%s' doesn't exist in the graph '%s'", animation_name, tag_get_name(animation_graph_index));
		}
	}
}

short scenery_get_animation_time(
	long scenery_index)
{
	struct scenery_datum *scenery = scenery_get(scenery_index);

	if (TEST_FLAG(scenery->scenery.flags, _scenery_self_animated_bit))
	{
		struct animation_graph *graph = (struct animation_graph *)tag_get('antr', scenery->object.animation.animation_graph_index);
		struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, scenery->object.animation.animation_index, struct animation);

		return MAX(animation->frame_count - scenery->object.animation.frame_index - 2, 0);
	}

	return 0;
}

void scenery_disconnect_from_structure_bsp(
	void)
{
	struct object_iterator iterator;

	object_iterator_new(&iterator, _object_mask_scenery, 0);

	while (object_iterator_next(&iterator))
	{
		object_delete(iterator.index);
	}
}

void scenery_place_objects(
	boolean place)
{
	if (global_structure_bsp_index != NONE)
	{
		struct scenario *scenario = global_scenario_get();
		struct object_type_definition *definition = object_type_definition_get(_object_type_scenery);

		if (definition->placement_tag_block_offset != NONE && definition->palette_tag_block_offset != NONE)
		{
			long element_size;
			struct tag_block *datums = scenario_get_object_type_scenario_datums(scenario, _object_type_scenery, &element_size);
			struct tag_block *palette = scenario_get_object_type_scenario_palette(scenario, _object_type_scenery);

			if (!place)
			{
				match_assert(THIS_FILE, 214, place);
			}
			else
			{
				short datum_index;

				objects_memory_compact();

				for (datum_index = 0; datum_index < datums->count; datum_index++)
				{
					struct scenario_scenery *scenario_scenery = (struct scenario_scenery *)tag_block_get_element_with_size(datums, datum_index, element_size);

					if (TEST_FLAG(scenario_scenery->object.on_bsp_flags, global_structure_bsp_index))
					{
						object_new_from_scenario(&scenario_scenery->object, palette);
						objects_garbage_collection();
					}
				}
			}
		}
	}
}

void scenery_reconnect_to_structure_bsp(
	void)
{
	scenery_place_objects(TRUE);
}
