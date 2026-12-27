#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"

extern s_data_array *g_havok_component_data;

void havok_components_initialize_for_new_map()
{
	data_make_valid(g_havok_component_data);
}
