#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/player_control.h"
#include "game/players.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_game_definitions.h"
#include "scenario/scenario.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_update.h"
#include "structures/structure_bsp_definitions.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_encoding.cpp"

enum
{
	k_player_index_bits = 4,
	k_simulation_player_update_count_bits = 5
};

/* ---------- prototypes */

bool simulation_compare_quantized_node_space_positions(real_point3d const *position_a, real_point3d const *position_b, long axis_encoding_bit_count);

/* ---------- globals */

static real const k_player_action_autoaim_level_minimum = 0.0f;

static real_rectangle3d const k_node_space_bounds = { -10.0f, 10.0f, -10.0f, 10.0f, -10.0f, 10.0f };

static long_point3d wiggle_table[] =
{
	{ 0, 0, 1 },
	{ 1, 1, 1 },
	{ -1, 1, 1 },
	{ 1, -1, 1 },
	{ -1, -1, 1 },
	{ 1, 1, -1 },
	{ -1, 1, -1 },
	{ 1, -1, -1 },
	{ -1, -1, -1 },
	{ 1, 0, 0 },
	{ 0, 1, 0 },
	{ -1, 0, 0 },
	{ 0, -1, 0 },
	{ 0, 0, -1 },
};

static profile_section network_simulation_write_quantized_position_section = { "network_simulation_write_quantized_position", NONE, true };

/* ---------- public code */

void simulation_read_quantized_position(c_bitstream *packet, real_point3d *position, long axis_encoding_bit_count)
{
	structure_bsp *bsp = global_structure_bsp_get();
	long_point3d point_quantization;

	packet->read_point3d("point-quantization", &point_quantization, axis_encoding_bit_count);
	dequantize_real_point3d(&point_quantization, &bsp->world_bounds, axis_encoding_bit_count, position);
}

bool simulation_compare_quantized_positions(real_point3d const *position_a, real_point3d const *position_b, long axis_encoding_bit_count)
{
	structure_bsp *bsp = global_structure_bsp_get();
	bool result = true;
	long_point3d point_quantization_a;
	long_point3d point_quantization_b;

	quantize_real_point3d(position_a, &bsp->world_bounds, axis_encoding_bit_count, &point_quantization_a);
	quantize_real_point3d(position_b, &bsp->world_bounds, axis_encoding_bit_count, &point_quantization_b);

	for (long axis = 0; axis < 3; axis++)
	{
		result = result && abs(point_quantization_a.n[axis] - point_quantization_b.n[axis]) <= 1;
	}

	return result;
}

void simulation_write_quantized_node_space_position(c_bitstream *packet, real_point3d const *position, long axis_encoding_bit_count)
{
	long_point3d point_quantization;

	match_assert(THIS_FILE, 152, packet);
	match_assert(THIS_FILE, 153, position);

	quantize_real_point3d(position, &k_node_space_bounds, axis_encoding_bit_count, &point_quantization);
	packet->write_point3d("node-point-quantization", &point_quantization, axis_encoding_bit_count);
}

void simulation_read_quantized_node_space_position(c_bitstream *packet, real_point3d *position, long axis_encoding_bit_count)
{
	long_point3d point_quantization;

	match_assert(THIS_FILE, 168, packet);
	match_assert(THIS_FILE, 169, position);

	packet->read_point3d("node-point-quantization", &point_quantization, axis_encoding_bit_count);
	dequantize_real_point3d(&point_quantization, &k_node_space_bounds, axis_encoding_bit_count, position);
}

bool simulation_compare_quantized_node_space_positions(real_point3d const *position_a, real_point3d const *position_b, long axis_encoding_bit_count)
{
	bool result = true;
	long_point3d point_quantization_a;
	long_point3d point_quantization_b;

	match_assert(THIS_FILE, 186, position_a);
	match_assert(THIS_FILE, 187, position_b);

	quantize_real_point3d(position_a, &k_node_space_bounds, axis_encoding_bit_count, &point_quantization_a);
	quantize_real_point3d(position_b, &k_node_space_bounds, axis_encoding_bit_count, &point_quantization_b);

	for (long axis = 0; axis < 3; axis++)
	{
		result = result && abs(point_quantization_a.n[axis] - point_quantization_b.n[axis]) <= 1;
	}

	return result;
}

bool player_action_compare(player_action const *action1, player_action *action2)
{
	bool actions_equal = true;
	s_aim_assist_targeting_result const *aim_assist1;
	s_aim_assist_targeting_result *aim_assist2;

	match_assert(THIS_FILE, 394, action1);
	match_assert(THIS_FILE, 395, action2);

	aim_assist1 = &action1->aim_assist_data;
	aim_assist2 = &action2->aim_assist_data;

	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->desired_facing_angles.yaw, action2->desired_facing_angles.yaw, 0.0f, 2.0f * _pi, 13, false, true);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->desired_facing_angles.pitch, action2->desired_facing_angles.pitch, -_pi, _pi, 12, false, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->throttle.i, action2->throttle.i, -1.0f, 1.0f, 5, true, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->throttle.j, action2->throttle.j, -1.0f, 1.0f, 5, true, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->primary_trigger, action2->primary_trigger, 0.0f, 1.0f, 5, false, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(action1->secondary_trigger, action2->secondary_trigger, 0.0f, 1.0f, 5, false, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(aim_assist1->primary_autoaim_level, aim_assist2->primary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false, false);
	actions_equal = actions_equal && c_bitstream::compare_quantized_reals(aim_assist1->secondary_autoaim_level, aim_assist2->secondary_autoaim_level, k_player_action_autoaim_level_minimum, 1.0f, 4, false, false);

	if (actions_equal)
	{
		action2->desired_facing_angles = action1->desired_facing_angles;
		action2->throttle = action1->throttle;
		action2->primary_trigger = action1->primary_trigger;
		action2->secondary_trigger = action1->secondary_trigger;
		aim_assist2->primary_autoaim_level = aim_assist1->primary_autoaim_level;
		aim_assist2->secondary_autoaim_level = aim_assist1->secondary_autoaim_level;
	}

	return actions_equal;
}
