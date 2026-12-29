/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/widgets/antenna.h"
#include "objects/widgets/flags.h"
#include "objects/widgets/glow.h"
#include "objects/widgets/light_volumes.h"
#include "objects/widgets/lightning.h"
#include "objects/widgets/widget_types.h"
#include "objects/widgets/widgets.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\objects\\widgets\\widgets.c"

enum
{
	MAXIMUM_WIDGETS_PER_MAP = 64
};

/* ---------- types */

struct widget_datum
{
	short identifier;
	short type;
	long type_datum_index;
	long next_widget_index;
};

/* ---------- globals */

struct data_array *widget_data;

struct widget_type_definition widget_type_definitions[NUMBER_OF_WIDGET_TYPES] =
{
	{ 'flag', TRUE, flags_initialize, flags_initialize_for_new_map, flags_dispose_from_old_map, flags_dispose, flag_new, flag_delete, flags_update, flag_render },
	{ 'ant!', FALSE, antennas_initialize, antennas_initialize_for_new_map, antennas_dispose_from_old_map, antennas_dispose, antenna_new, antenna_delete, antennas_update, antenna_render },
	{ 'glw!', FALSE, glow_initialize, glow_initialize_for_new_map, glow_dispose_from_old_map, glow_dispose, glow_new, glow_delete, NULL, glow_submit },
	{ 'mgs2', FALSE, light_volumes_initialize, light_volumes_initialize_for_new_map, light_volumes_dispose_from_old_map, light_volumes_dispose, light_volume_new, light_volume_delete, NULL, light_volume_submit },
	{ 'elec', FALSE, lightnings_initialize, lightnings_initialize_for_new_map, lightnings_dispose_from_old_map, lightnings_dispose, lightning_new, lightning_delete, NULL, lightning_submit }
};

/* ---------- public code */

short tag_group_to_widget_type(
	unsigned long group_tag)
{
	short result = NONE;
	short type;

	for (type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		if (widget_type_definitions[type].group_tag == group_tag)
		{
			result = type;
			break;
		}
	}

	return result;
}

void widgets_initialize(
	void)
{
	short type;

	widget_data = game_state_data_new("widget", MAXIMUM_WIDGETS_PER_MAP, sizeof(struct widget_datum));
	match_assert(THIS_FILE, 46, widget_data);

	for (type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		struct widget_type_definition *type_definition = widget_type_definition_get(type);

		match_assert(THIS_FILE, 55, type_definition->group_tag);

		if (type_definition->initialize)
		{
			type_definition->initialize();
		}
	}
}

void widgets_initialize_for_new_map(
	void)
{
	short type;

	data_make_valid(widget_data);

	for (type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		struct widget_type_definition *type_definition = widget_type_definition_get(type);

		if (type_definition->initialize_for_new_map)
		{
			type_definition->initialize_for_new_map();
		}
	}
}

void widgets_dispose_from_old_map(
	void)
{
	short type;

	for (type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		struct widget_type_definition *type_definition = widget_type_definition_get(type);

		if (type_definition->dispose_from_old_map)
		{
			type_definition->dispose_from_old_map();
		}
	}

	data_make_invalid(widget_data);
}

void widgets_dispose(
	void)
{
	short type;

	for (type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		struct widget_type_definition *type_definition = widget_type_definition_get(type);

		if (type_definition->dispose)
		{
			type_definition->dispose();
		}
	}
}

void widgets_new(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	short index;

	object->object.first_widget_index = NONE;

	for (index = 0; index < definition->object.widgets.count; index++)
	{
		struct object_definition_widget *definition_widget = TAG_BLOCK_GET_ELEMENT(&definition->object.widgets, index, struct object_definition_widget);
		short type = tag_group_to_widget_type(definition_widget->type.group_tag);

		if (type != NONE && definition_widget->type.index != NONE)
		{
			struct widget_type_definition *type_definition = widget_type_definition_get(type);
			long widget_index = datum_new(widget_data);

			if (widget_index != NONE)
			{
				struct widget_datum *widget = DATUM_GET(widget_data, widget_index, struct widget_datum);

				widget->type = type;

				if (type_definition->new_proc)
				{
					widget->type_datum_index = type_definition->new_proc(definition_widget->type.index);

					if (widget->type_datum_index != NONE)
					{
						widget->next_widget_index = object->object.first_widget_index;
						object->object.first_widget_index = widget_index;
					}
					else
					{
						datum_delete(widget_data, widget_index);
					}
				}
				else
				{
					widget->next_widget_index = object->object.first_widget_index;
					object->object.first_widget_index = widget_index;
					widget->type_datum_index = NONE;
				}
			}
		}
	}
}

void widgets_delete(
	long object_index)
{
	struct object_datum *object = object_get(object_index);
	long widget_index = object->object.first_widget_index;

	while (widget_index != NONE)
	{
		struct widget_datum *widget = DATUM_GET(widget_data, widget_index, struct widget_datum);
		struct widget_type_definition *type_definition = widget_type_definition_get(widget->type);
		long next_widget_index = widget->next_widget_index;

		if (widget->type_datum_index != NONE)
		{
			match_assert(THIS_FILE, 190, type_definition->delete_proc);
			type_definition->delete_proc(widget->type_datum_index);
		}

		datum_delete(widget_data, widget_index);
		widget_index = next_widget_index;
	}

	object->object.first_widget_index = NONE;
}

boolean widgets_need_lighting(
	long widget_index)
{
	boolean result = FALSE;

	while (widget_index != NONE)
	{
		struct widget_datum *widget = DATUM_GET(widget_data, widget_index, struct widget_datum);
		struct widget_type_definition *type_definition = widget_type_definition_get(widget->type);

		if (type_definition->needs_lighting)
		{
			result = TRUE;
			break;
		}

		widget_index = widget->next_widget_index;
	}

	return result;
}

void widgets_render(
	long object_index,
	struct render_lighting const *lighting,
	struct render_animation const *animation)
{
	struct object_datum *object = object_get(object_index);
	long widget_index = object->object.first_widget_index;

	while (widget_index != NONE)
	{
		struct widget_datum *widget = DATUM_GET(widget_data, widget_index, struct widget_datum);
		struct widget_type_definition *type_definition = widget_type_definition_get(widget->type);

		if (type_definition->render)
		{
			match_assert(THIS_FILE, 241, !type_definition->needs_lighting || lighting);
			type_definition->render(object_index, widget->type_datum_index, lighting, animation);
		}

		widget_index = widget->next_widget_index;
	}
}

void widgets_update(
	real dt)
{
	short type;

	for (type = 0; type < NUMBER_OF_WIDGET_TYPES; type++)
	{
		struct widget_type_definition *type_definition = widget_type_definition_get(type);

		if (type_definition->update)
		{
			type_definition->update(dt);
		}
	}
}
