#ifndef __LICENSING_H__
#define __LICENSING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* An assertion names _licsec_TOTAL_SIZE; the others are ours. */
enum
{
	_licsec_unknown0 = 0,
	_licsec_unlicensed,
	_licsec_TOTAL_SIZE
};

/* ---------- globals */

extern bool g_licsec[_licsec_TOTAL_SIZE];

/* ---------- inlines */

/* static, as sapien has licensing_update twice, in shell and in player_profile; nothing is left of it in the tools */
static inline void licensing_update(void)
{
}

static inline bool licensing_is_valid(void)
{
	bool valid = true;

	return valid;
}

static inline bool licensing_initialize(void)
{
	return true;
}

static inline void licensing_set(long offset, bool value)
{
	match_line_base(163);
	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 1, offset >= 0 && offset < _licsec_TOTAL_SIZE);

	g_licsec[offset] = value;
}

static inline bool licensing_get(long offset)
{
	match_line_base(144);
	match_assert("e:\\h2v\\main\\source\\main\\licensing.h", __LINE__Var + 1, offset >= 0 && offset < _licsec_TOTAL_SIZE);

	return g_licsec[offset];
}

#endif // __LICENSING_H__
