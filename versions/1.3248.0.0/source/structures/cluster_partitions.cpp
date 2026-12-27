#include "mcc/vista.h"

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "memory/data.h"
#include "objects/reference_lists.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\structures\\cluster_partitions.cpp"

enum
{
	MAXIMUM_CLUSTERS_PER_DATUM = 256,
	MAXIMUM_DATUM_REFERENCES_PER_MAP = 2048,
	MAXIMUM_CLUSTER_REFERENCES_PER_MAP = 2048
};

/* ---------- prototypes */

long *cluster_partition_get_first_reference(cluster_partition const *partition, short cluster_index);

/* ---------- public code */

void cluster_partition_new(cluster_partition *partition, char const *name, long payload_size)
{
	char buffer[256];

	partition->cluster_first_data_references = (long *)game_state_malloc(name, "cluster references", MAXIMUM_CLUSTERS_PER_STRUCTURE * sizeof(long));
	partition->data_reference_data = reference_list_new(csnzprintf(buffer, sizeof(buffer), sizeof(buffer), "cluster %s", name), payload_size, MAXIMUM_DATUM_REFERENCES_PER_MAP);
	partition->cluster_reference_data = reference_list_new(csnzprintf(buffer, sizeof(buffer), sizeof(buffer), "%s cluster", name), 0, MAXIMUM_CLUSTER_REFERENCES_PER_MAP);

	if (partition->cluster_first_data_references && partition->cluster_reference_data && partition->data_reference_data)
	{
	}
	else
	{
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2637).c_str(), c_string_converter(name).get_wide()); /* couldn't allocate %s cluster partition globals */
#else
		error(_error_log, "couldn't allocate %s cluster partition globals", name);
#endif
		match_halt(THIS_FILE, 56);
	}
}

void cluster_partition_make_invalid(cluster_partition *partition)
{
	if (partition->cluster_reference_data->valid)
	{
		data_make_invalid(partition->cluster_reference_data);
	}

	if (partition->data_reference_data->valid)
	{
		data_make_invalid(partition->data_reference_data);
	}
}

void cluster_partition_delete(cluster_partition *partition)
{
	if (partition->cluster_first_data_references != NULL)
	{
		partition->cluster_first_data_references = NULL;
	}

	if (partition->cluster_reference_data != NULL)
	{
		partition->cluster_reference_data = NULL;
	}

	if (partition->data_reference_data != NULL)
	{
		partition->data_reference_data = NULL;
	}
}

long cluster_partition_get_first_datum_index(cluster_partition const *partition, long *reference_index, short cluster_index)
{
	*reference_index = *cluster_partition_get_first_reference(partition, cluster_index);

	return reference_list_get_next_datum_index(partition->data_reference_data, reference_index);
}

long cluster_partition_get_first_datum_and_payload(cluster_partition const *partition, long *reference_index, short cluster_index, long payload_size, void const **payload)
{
	*reference_index = *cluster_partition_get_first_reference(partition, cluster_index);

	return reference_list_get_next_datum_and_payload(partition->data_reference_data, reference_index, payload_size, payload);
}
