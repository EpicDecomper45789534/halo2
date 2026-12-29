#ifndef __BIPED_LIMP_NOODLE_H__
#define __BIPED_LIMP_NOODLE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

long biped_limp_noodle_get_max_relaxation_iterations(long biped_index);
boolean biped_limp_noodle_relax_nodes_onto_environment(long biped_index);

#endif
