#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "game/game_portals.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_portal_activation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\visibility\\visibility_portal_activation.cpp"

enum
{
	k_active_portal_bitvector_size = BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE) * sizeof(unsigned long)
};

/* ---------- types */

struct s_structure_portal_device_machine_association
{
	c_object_identifier object_identifier;
	short first_game_portal_index;
	word game_portal_index_count;
};

/* ---------- prototypes */

void portal_activation_clear_portals(void);

/* ---------- globals */

static unsigned long *g_active_portal_bitvector;

/* ---------- private code */

void portal_activation_clear_portals(void)
{
	c_object_iterator<device_datum> iterator;

	iterator.begin(_object_mask_machine, 0);
	while (iterator.next())
	{
		machine_datum *machine = machine_get(iterator.get_index());

		machine->machine.door_machine_first_portal_index = NONE;
		machine->machine.door_machine_portal_index_count = 0;
	}
}

void portal_activation_dispose(void)
{
}

void portal_activation_initialize_for_new_map(void)
{
}

void portal_activation_dispose_from_old_map(void)
{
}
