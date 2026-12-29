#ifndef __AI_INFORMATION_H__
#define __AI_INFORMATION_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_ai_information_none = 0,
	_ai_information_allegiance
};

/* ---------- types */

struct ai_unit_information_look_data
{
	long unit_index;
};

struct ai_object_information_look_data
{
	long object_index;
};

union ai_information_look_data
{
	struct ai_unit_information_look_data unit;
	struct ai_object_information_look_data object;
};

struct ai_allegiance_information_data
{
	short team_index;
	short other_team_index;
	boolean enemy;
};

union ai_information_data
{
	long values[2];
	struct ai_allegiance_information_data allegiance;
};

struct ai_information_packet
{
	long target_unit_index;
	short communication_type;
	short dialogue_type_index;
	short damage_category;
	boolean updated_dialogue_timers;
	short look_priority;
	short look_type;
	union ai_information_look_data look_data;
	short information_type;
	long information_data[2];
};

#endif // __AI_INFORMATION_H__
