#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_flags.h"
#include "editor/editor_stubs.h"
#include "errors/error_geometry_old.h"
#include "game/players.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "networking/tools/remote_command.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "toolbox/game_helpers.h"
#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>
#include <string.h>

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\editor\\editor_flags.cpp"

enum
{
	k_number_of_cache_file_editor_flags = 8
};

/* ---------- types */

struct editor_comment_definition
{
	real_point3d position;
	long type;
	char name[32];
	char comment[256];
};

/* ---------- prototypes */

void editor_flag_new_internal(char const *name, char const *description, real_point3d const *point);
static editor_comment_definition const *editor_flags_get(long *flag_count);

/* ---------- globals */

bool enable_controller_flag_drop;
bool render_comment_flags;
bool render_comment_flags_text;
bool render_comment_flags_look_at;
editor_comment_definition g_cache_file_flags[k_number_of_cache_file_editor_flags];
long g_cache_file_flags_count;

/* ---------- private variables */

static c_static_string<32> g_default_flag_name;
static c_static_string<256> g_default_flag_description;
static c_static_string<32> g_valid_flag_substring;

/* ---------- code */

void editor_set_default_flag_name(char const *new_name)
{
	g_default_flag_name.set(new_name);
}

void editor_set_default_flag_description(char const *new_description)
{
	g_default_flag_description.set(new_description);
}

void editor_set_flag_filter_string(char const *new_filter_string)
{
	g_valid_flag_substring.set(new_filter_string);
}

void editor_flags_clear(void)
{
	if (!game_in_editor())
	{
#ifdef TAG_BUILD
		scenario *scenario = global_scenario_try_and_get();

		if (scenario)
		{
			tag_block_delete_all_elements(&scenario->comments);
		}
#else
		g_cache_file_flags_count = 0;
#endif
	}
}

void editor_scripted_flag_new_at_camera(char const *name, char const *description)
{
	long user_index = players_first_active_user();

	if (user_index != NONE)
	{
		s_observer_result const *camera = observer_get_camera(user_index);

		editor_flag_new_internal(name, description, &camera->position);
	}
}

void editor_scripted_flag_new_at_look_at_point(char const *name, char const *description)
{
	real_point3d look_at_point;

	if (user_get_look_at_point(players_first_active_user(), &look_at_point))
	{
		editor_flag_new_internal(name, description, &look_at_point);
	}
}

#ifdef TAG_BUILD

static editor_comment_definition const *editor_flags_get(long *flag_count)
{
	match_assert(THIS_FILE, 280, flag_count);

	editor_comment_definition const *flag_array = NULL;
	scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		*flag_count = scenario->comments.count;
		if (scenario->comments.count > 0)
		{
			flag_array = TAG_BLOCK_GET_RANGE(&scenario->comments, 0, scenario->comments.count, editor_comment_definition);
		}
	}
	else
	{
		*flag_count = 0;
	}

	return flag_array;
}

#else

static editor_comment_definition const *editor_flags_get(long *flag_count)
{
	match_assert(THIS_FILE, 280, flag_count);

	editor_comment_definition const *flag_array = NULL;

	*flag_count = g_cache_file_flags_count;
	flag_array = g_cache_file_flags;

	return flag_array;
}

#endif

void editor_flags_dump(char const *name)
{
	editor_flags_dump_named_filtered(name, name);
}

void editor_flags_dump_default(void)
{
	editor_flags_dump_named_filtered("", "");
}

void editor_flags_dump_named(char const *name)
{
	editor_flags_dump_named_filtered("", name);
}

void editor_flags_dump_named_filtered(char const *filter, char const *name)
{
	scenario *global_scenario = global_scenario_try_and_get();

	if (global_scenario)
	{
		c_static_string<256> output_name;

		c_report_directory directory;
		output_name.set(directory.get_path());
		output_name.append(scenario_get_name());
		if (name && name[0])
		{
			output_name.append("_");
			output_name.append(name);
		}

		error_geometry_initialize();
		error_geometry_set_name(output_name.get_string());
		error_geometry_set_transform(global_identity4x3);
		error_geometry_set_scale(100.0f);

		long comment_count;
		editor_comment_definition const *all_comment_flags = editor_flags_get(&comment_count);

		for (long comment_index = 0; comment_index < comment_count; comment_index++)
		{
			editor_comment_definition const *comment_flag = &all_comment_flags[comment_index];

			if (!filter || strstr(comment_flag->name, filter))
			{
				real_point3d comment_quad[4];

				comment_quad[0].x = comment_flag->position.x - 0.05f;
				comment_quad[0].y = comment_flag->position.y - 0.05f;
				comment_quad[0].z = comment_flag->position.z;
				comment_quad[1].x = comment_flag->position.x - 0.05f;
				comment_quad[1].y = comment_flag->position.y + 0.05f;
				comment_quad[1].z = comment_flag->position.z;
				comment_quad[2].x = comment_flag->position.x + 0.05f;
				comment_quad[2].y = comment_flag->position.y + 0.05f;
				comment_quad[2].z = comment_flag->position.z;
				comment_quad[3].x = comment_flag->position.x + 0.05f;
				comment_quad[3].y = comment_flag->position.y - 0.05f;
				comment_quad[3].z = comment_flag->position.z;

				error_geometry_named_polygon(comment_flag->name, NUMBEROF(comment_quad), comment_quad, global_real_argb_red);
			}
		}

		console_printf("exported '%s.wrl'", output_name.get_string());
		error_geometry_dispose();
	}
}

void editor_flags_export(char const *name)
{
	editor_flags_export_named_filtered(name, name);
}

void editor_flags_export_default(void)
{
	editor_flags_export_named_filtered("", "");
}

void editor_flags_export_named(char const *name)
{
	editor_flags_export_named_filtered("", name);
}

void editor_flags_export_named_filtered(char const *filter, char const *name)
{
	scenario *global_scenario = global_scenario_try_and_get();

	if (global_scenario)
	{
		c_static_string<256> output_name;

		c_report_directory directory;
		output_name.set(directory.get_path());
		output_name.append(scenario_get_name());
		if (name && name[0])
		{
			output_name.append("_");
			output_name.append(name);
		}
		output_name.append("_comments.txt");

		FILE *output_file;

		if (!fopen_s(&output_file, output_name.get_string(), "w"))
		{
			long comment_count;
			editor_comment_definition const *all_comment_flags = editor_flags_get(&comment_count);

			for (long comment_index = 0; comment_index < comment_count; comment_index++)
			{
				editor_comment_definition const *comment_flag = &all_comment_flags[comment_index];

				if (!filter || strstr(comment_flag->name, filter))
				{
					fprintf(output_file, "%f %f %f\n%s\n%s\n", comment_flag->position.x, comment_flag->position.y, comment_flag->position.z,
						comment_flag->name, comment_flag->comment);
				}
			}

			fclose(output_file);
			console_printf("exported '%s'", output_name.get_string());
		}
	}
}
