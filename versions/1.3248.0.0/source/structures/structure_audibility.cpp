#include "mcc/vista.h"

/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_portals.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "structures/structure_audibility.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\structures\\structure_audibility.cpp"

/* Distances between clusters are stored in a byte. What is in between is spread over the range of the structure. */
enum
{
	k_zero_encoded_cluster_distance = 0,
	k_max_encoded_cluster_distance = UNSIGNED_CHAR_MAX
};

/* Structures without audibility have the older sound cluster data: a distance and a flag in a byte. */
enum
{
	_encoded_sound_ai_deafening_bit = 7
};

static real const k_maximum_cluster_distance = 256.0f;

/* ---------- prototypes */

long encode_row_and_column_to_index(long row_index, long column_index, long matrix_rank);

/* ---------- private code */

/* The matrices are symmetric, so only what is right of the diagonal is stored. */

long encode_row_and_column_to_index(long row_index, long column_index, long matrix_rank)
{
	match_assert(THIS_FILE, 633, IN_RANGE(row_index, 0, matrix_rank-1));
	match_assert(THIS_FILE, 634, IN_RANGE(column_index, 0, matrix_rank-1));
	match_assert(THIS_FILE, 635, row_index!=column_index);

	long min_index = MIN(row_index, column_index);
	long max_index = MAX(row_index, column_index);
	long start_offset = matrix_rank * min_index - min_index * (min_index + 1) / 2;

	return start_offset + max_index - min_index - 1;
}
