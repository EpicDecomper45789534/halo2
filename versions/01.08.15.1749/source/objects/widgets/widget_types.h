#ifndef __WIDGET_TYPES_H__
#define __WIDGET_TYPES_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_widget_type_flag = 0,
	_widget_type_antenna,
	_widget_type_glow,
	_widget_type_light_volume,
	_widget_type_lightning,
	NUMBER_OF_WIDGET_TYPES
};

/* ---------- types */

struct render_lighting;
struct render_animation;

struct widget_type_definition
{
	long group_tag;
	boolean needs_lighting;
	void (*initialize)(void);
	void (*initialize_for_new_map)(void);
	void (*dispose_from_old_map)(void);
	void (*dispose)(void);
	long (*new_proc)(long definition_index);
	void (*delete_proc)(long widget_datum_index);
	void (*update)(real dt);
	void (*render)(long object_index, long widget_datum_index, struct render_lighting const *lighting, struct render_animation const *animation);
};

/* ---------- globals */

extern struct widget_type_definition widget_type_definitions[NUMBER_OF_WIDGET_TYPES];

/* ---------- inline code */

static __inline struct widget_type_definition *widget_type_definition_get(
	short type)
{
	match_assert("c:\\halo\\source\\objects\\widgets\\widget_types.h", 150, type>=0 && type<NUMBER_OF_WIDGET_TYPES);

	return &widget_type_definitions[type];
}

#endif
