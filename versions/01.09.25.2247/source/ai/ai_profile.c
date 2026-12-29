/*
AI_PROFILE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include <stdio.h>
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "units/units.h"
#include "camera/observer.h"
#include "interface/interface.h"
#include "text/draw_string.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render_debug.h"
#include "ai/actions.h"
#include "ai/actors.h"
#include "ai/ai_profile.h"
#include "ai/encounters.h"
#include "ai/props.h"

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\ai_profile.c"

/* ---------- constants */

enum
{
	NUMBER_OF_AI_RENDER_SPRAY_MODES = 3
};

/* ---------- types */

struct ai_meter_definition
{
	short meter_id;
	short (*update)(void);
};

/* ---------- prototypes */

static void ai_profile_string(real_argb_color const *color, char const *string, short tab_count, short const *tab_stops);

static short ai_meter_encounter(void);
static short ai_meter_actor(void);
static short ai_meter_unit(void);
static short ai_meter_prop(void);
static short ai_meter_swarm_cache(void);
static short ai_meter_swarm_actor(void);
static short ai_meter_swarm_component(void);

static void ai_profile_show_stats(void);
static void ai_profile_show_actors(void);
static void ai_profile_show_swarms(void);
static void ai_profile_show_prop_types(void);
static void ai_profile_show_line_of_sight(void);
static void ai_profile_show_paths(void);
static void ai_profile_render_spray(void);

/* ---------- globals */

struct ai_meter_definition global_ai_meter_definitions[MAXIMUM_NUMBER_OF_AI_METERS] =
{
	{ 0, ai_meter_encounter },
	{ 1 },
	{ 2, ai_meter_actor },
	{ 3 },
	{ 4 },
	{ 5, ai_meter_unit },
	{ 6 },
	{ 7 },
	{ 8, ai_meter_prop },
	{ 9 },
	{ 10 },
	{ 11 },
	{ 12 },
	{ 13 },
	{ 14 },
	{ 15 },
	{ 16 },
	{ 17 },
	{ 18, ai_meter_swarm_actor },
	{ 19, ai_meter_swarm_cache },
	{ 20, ai_meter_swarm_component },
	{ 21 },
	{ 22 },
	{ 23 },
	{ 24 },
	{ 25 },
	{ 26 },
	{ 27 }
};

static char const *ai_render_spray_names[NUMBER_OF_AI_RENDER_SPRAY_MODES] =
{
	"none",
	"actions",
	"activation status"
};

struct ai_profile_state ai_profile;

char profilestring[1024];

short global_ai_profile_string_position;

/* ---------- code */

void ai_profile_initialize(
	void)
{
	csmemset(&ai_profile, 0, sizeof(ai_profile));
	ai_profile.show = TRUE;

	return;
}

void ai_profile_dispose(
	void)
{
	return;
}

void ai_profile_initialize_for_new_map(
	void)
{
	csmemset(ai_profile.meters, 0, sizeof(ai_profile.meters));

	return;
}

void ai_profile_dispose_from_old_map(
	void)
{
	return;
}

void ai_profile_update(
	void)
{
	short index;

	for (index = 0; index < MAXIMUM_NUMBER_OF_AI_METERS; index++)
	{
		struct ai_meter_definition *definition = &global_ai_meter_definitions[index];
		struct ai_meter *meter = &ai_profile.meters[index];

		match_assert(THIS_FILE, 140, definition->meter_id == index);

		if (definition->update)
		{
			meter->current_count = definition->update();
		}

		meter->last_count = meter->current_count;
		meter->current_count = 0;

		match_assert(THIS_FILE, 151, (meter->history_next_index >= 0) && (meter->history_next_index < AI_METER_HISTORY_TICKS));

		if (meter->history_next_index < meter->history_max_index)
		{
			meter->average_total -= meter->history_count[meter->history_next_index];
		}

		meter->history_count[meter->history_next_index] = meter->last_count;
		meter->history_next_index++;
		meter->history_max_index = MAX(meter->history_max_index, meter->history_next_index);
		meter->history_next_index %= AI_METER_HISTORY_TICKS;
		meter->average_count = meter->average_total / (real)meter->history_max_index;
	}

	return;
}

void ai_profile_display(
	char *string)
{
	sprintf(string + csstrlen(string), "ai enc % 2d/% 3d, actor % 3d/% 3d/% 3d, unit % 3d/% 3d/% 3d, props % 3d/% 3d|n",
		ai_profile.meters[1].last_count,
		ai_profile.meters[0].last_count,
		ai_profile.meters[4].last_count,
		ai_profile.meters[3].last_count,
		ai_profile.meters[2].last_count,
		ai_profile.meters[7].last_count,
		ai_profile.meters[6].last_count,
		ai_profile.meters[5].last_count,
		ai_profile.meters[8].last_count,
		0x300);

	return;
}

static void ai_profile_string(
	real_argb_color const *color,
	char const *string,
	short tab_count,
	short const *tab_stops)
{
	rectangle2d bounds;
	point2d cursor;

	bounds.y0 = global_ai_profile_string_position;
	bounds.x0 = 0;
	bounds.x1 = SHRT_MAX;
	bounds.y1 = SHRT_MAX;

	if (!color)
	{
		color = global_real_argb_white;
	}

	interface_set_bitmap_text_draw_mode(1, NONE, 0, 0, 5, 0);
	draw_string_set_color(color);
	draw_string_set_tab_stops(tab_stops, tab_count);
	rasterizer_draw_string(&bounds, NULL, &cursor, 0, string);
	draw_string_set_tab_stops(NULL, 0);

	global_ai_profile_string_position += bounds.y0 - cursor.y;

	return;
}

short ai_profile_change_render_spray(
	void)
{
	ai_profile.render_spray = (ai_profile.render_spray + 1) % NUMBER_OF_AI_RENDER_SPRAY_MODES;
	console_printf(FALSE, "AI line-spray: %s", ai_render_spray_names[ai_profile.render_spray]);

	return ai_profile.render_spray;
}

static short ai_meter_encounter(
	void)
{
	return encounter_data->actual_count;
}

static short ai_meter_actor(
	void)
{
	return actor_data->actual_count;
}

static short ai_meter_unit(
	void)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;
	short count = 0;

	actor_iterator_new(&iterator, FALSE);

	while (actor = actor_iterator_next(&iterator))
	{
		count += actor->meta.swarm ? actor->meta.swarm_unit_count : 1;
	}

	return count;
}

static short ai_meter_prop(
	void)
{
	return prop_data->actual_count;
}

static short ai_meter_swarm_cache(
	void)
{
	return swarm_data->actual_count;
}

static short ai_meter_swarm_actor(
	void)
{
	struct actor_iterator iterator;
	struct actor_datum *actor;
	short count = 0;

	actor_iterator_new(&iterator, FALSE);

	while (actor = actor_iterator_next(&iterator))
	{
		count += actor->meta.swarm;
	}

	return count;
}

static short ai_meter_swarm_component(
	void)
{
	return swarm_component_data->actual_count;
}

static void ai_profile_show_stats(
	void)
{
	short tab_stops[2] = { 150, 300 };

	sprintf(profilestring, "encounters %d/%d|tprops %d/%d",
		ai_profile.meters[1].last_count,
		ai_profile.meters[0].last_count,
		ai_profile.meters[8].last_count,
		0x300);
	ai_profile_string(global_real_argb_white, profilestring, 2, tab_stops);

	return;
}

static void ai_profile_show_actors(
	void)
{
	short tab_stops[2] = { 150, 300 };

	sprintf(profilestring, "actors %d/%d/%d|units %d/%d%d",
		ai_profile.meters[4].last_count,
		ai_profile.meters[3].last_count,
		ai_profile.meters[2].last_count,
		ai_profile.meters[7].last_count,
		ai_profile.meters[6].last_count,
		ai_profile.meters[5].last_count);
	ai_profile_string(global_real_argb_white, profilestring, 2, tab_stops);

	return;
}

static void ai_profile_show_swarms(
	void)
{
	short tab_stops[1] = { 150 };

	sprintf(profilestring, "swarms %d/%d/%d|tcomponents %d/%d",
		ai_profile.meters[19].last_count,
		ai_profile.meters[18].last_count,
		0x20,
		ai_profile.meters[20].last_count,
		0x100);
	ai_profile_string(global_real_argb_white, profilestring, 1, tab_stops);

	return;
}

static void ai_profile_show_prop_types(
	void)
{
	short tab_stops[3] = { 150, 300, 450 };

	sprintf(profilestring, "props a/o/u:|tenemy %d/%d/%d|tfriend %d/%d/%d|tdead %d/%d/%d",
		ai_profile.meters[12].last_count,
		ai_profile.meters[13].last_count,
		ai_profile.meters[14].last_count,
		ai_profile.meters[15].last_count,
		ai_profile.meters[16].last_count,
		ai_profile.meters[17].last_count,
		ai_profile.meters[9].last_count,
		ai_profile.meters[10].last_count,
		ai_profile.meters[11].last_count);
	ai_profile_string(global_real_argb_white, profilestring, 3, tab_stops);

	return;
}

static void ai_profile_show_line_of_sight(
	void)
{
	short tab_stops[3] = { 150, 300, 450 };

	sprintf(profilestring, "collisions %d|tlineofsight %d|tlineoffire %d|tfiringpoint %d",
		ai_profile.meters[21].last_count,
		ai_profile.meters[22].last_count,
		ai_profile.meters[23].last_count,
		ai_profile.meters[27].last_count);
	ai_profile_string(global_real_argb_white, profilestring, 3, tab_stops);

	return;
}

static void ai_profile_show_paths(
	void)
{
	short tab_stops[3] = { 150, 300, 450 };

	sprintf(profilestring, "path_flood %d|tpath_find %d|taction_change %d",
		ai_profile.meters[24].last_count,
		ai_profile.meters[25].last_count,
		ai_profile.meters[26].last_count);
	ai_profile_string(global_real_argb_white, profilestring, 3, tab_stops);

	return;
}

static void ai_profile_render_spray(
	void)
{
	struct observer_result const *camera = observer_get_camera(0);

	if (ai_profile.render_spray > 0 && camera)
	{
		struct actor_iterator iterator;
		struct actor_datum *actor;
		real_point3d origin;
		boolean active_only = TRUE;

		switch (ai_profile.render_spray)
		{
		case 2:
			active_only = FALSE;
			break;
		}

		point_from_line3d(&camera->position, &camera->forward, 0.05f, &origin);

		actor_iterator_new(&iterator, active_only);

		while (actor_iterator_next(&iterator))
		{
			real_argb_color const *color = NULL;

			actor = actor_get(iterator.index);

			switch (ai_profile.render_spray)
			{
			case 1:
				color = actor_action_debug_color(iterator.index);
				break;
			case 2:
				color = actor_activation_debug_color(iterator.index);
				break;
			}

			if (color)
			{
				if (actor->meta.swarm)
				{
					long unit_index = actor->meta.swarm_unit_index;

					while (unit_index != NONE)
					{
						struct unit_datum *unit = unit_get(unit_index);
						real_point3d head_position;

						unit_get_head_position(unit_index, &head_position);
						render_debug_line(TRUE, &origin, &head_position, color);
						unit_index = unit->unit.swarm_next_unit_index;
					}
				}
				else
				{
					render_debug_line(TRUE, &origin, &actor->input.position.head_position, color);
				}
			}
		}
	}

	return;
}

void ai_profile_render(
	void)
{
	global_ai_profile_string_position = rasterizer_globals.frame_bounds.y1 - 20;

	ai_profile_render_spray();

	if (ai_profile.show)
	{
		if (ai_profile.show_prop_types)
		{
			ai_profile_show_prop_types();
		}

		if (ai_profile.show_line_of_sight)
		{
			ai_profile_show_line_of_sight();
		}

		if (ai_profile.show_paths)
		{
			ai_profile_show_paths();
		}

		if (ai_profile.show_swarms)
		{
			ai_profile_show_swarms();
		}

		if (ai_profile.show_actors)
		{
			ai_profile_show_actors();
		}

		if (ai_profile.show_stats)
		{
			ai_profile_show_stats();
		}
	}

	return;
}
