#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_definitions.h"
#ifndef TAG_BUILD
#include "cache/cache_files.h"
#endif
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\models\\models.cpp"

/* ---------- types */

struct s_model_permutation_possibility
{
	long region_permutation_index;
	long variant_permutation_index;
	long state;
	unsigned long state_property_flags;
	long looping_effect_definition_index;
	string_id looping_effect_marker_name;
	real probability;
};

/* ---------- code */

/* Asks for the state without its properties when no permutation has them. */

bool model_has_animation(long model_index)
{
	bool has_animation;
	s_model_definition const *model_definition = model_definition_get(model_index);

	match_assert(THIS_FILE, 843, model_definition);

	has_animation = model_definition->animation_graph.index != NONE;

	return has_animation;
}

render_model_definition *model_get_render_model(long model_index)
{
	s_model_definition const *model_definition = model_definition_get(model_index);

	match_assert(THIS_FILE, 853, model_definition);

	render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);

	return render_model;
}

long model_get_animation_graph_index(long model_index)
{
	s_model_definition const *model_definition = model_definition_get(model_index);

	match_assert(THIS_FILE, 863, model_definition);

	return model_definition->animation_graph.index;
}

long model_select_permutation_possibility(long possibility_count, s_model_permutation_possibility const *possibilities)
{
	long possibility_index = NONE;

	match_assert(THIS_FILE, 792, possibility_count==0 || possibilities!=NULL);

	if (possibility_count == 0)
	{
		possibility_index = NONE;
	}
	else if (possibility_count == 1)
	{
		possibility_index = 0;
	}
	else if (possibility_count > 1)
	{
		real probability_sum = 0.0f;
		real cumulative_probability;
		real p;
		long i;

		for (i = 0; i < possibility_count; i++)
		{
			probability_sum = (probability_sum + possibilities[i].probability);
		}

		p = _real_random(get_random_seed_address(), "model-permutation", THIS_FILE, 819) * probability_sum;
		cumulative_probability = 0.0f;

		for (i = 0; i < possibility_count; i++)
		{
			cumulative_probability += possibilities[i].probability;

			if (p <= cumulative_probability || i == possibility_count - 1)
			{
				possibility_index = i;
				break;
			}
		}
	}

	return possibility_index;
}
