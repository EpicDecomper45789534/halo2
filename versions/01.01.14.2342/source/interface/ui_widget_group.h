#ifndef __UI_WIDGET_GROUP_H__
#define __UI_WIDGET_GROUP_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define UI_WIDGET_COLLECTION_DEFINITION_TAG 'Soul'
#define VIRTUAL_KEYBOARD_DEFINITION_TAG 'vcky'
#define MULTIPLAYER_SCENARIO_DESCRIPTION_DEFINITION_TAG 'mply'

/* ---------- prototypes */

void ui_load_tags_for_scenario(long scenario_tag_index);

#endif
