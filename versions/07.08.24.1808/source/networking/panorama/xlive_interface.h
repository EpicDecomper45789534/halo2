#ifndef __XLIVE_INTERFACE_H__
#define __XLIVE_INTERFACE_H__
#pragma once

/* What the game calls in xlive.dll. halo2.exe imports it by ordinal, and the public documentation of Games for Windows - LIVE has the names. Only what our files need is declared. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_xlive_error_io_pending = 997
};

enum e_xlive_signin_state
{
	_xlive_signin_state_not_signed_in = 0,
	_xlive_signin_state_signed_in_locally,
	_xlive_signin_state_signed_in_to_live
};

/* ---------- macros */

#define XHasOverlappedIoCompleted(overlapped) (*(unsigned long volatile *)&(overlapped)->internal_low != k_xlive_error_io_pending)

/* ---------- types */

struct s_xlive_overlapped
{
	unsigned long internal_low;
	unsigned long internal_high;
	unsigned long internal_context;
	void *event;
	void *completion_routine;
	unsigned long completion_context;
	unsigned long extended_error;
};

struct s_xlive_user_achievement
{
	unsigned long user_index;
	unsigned long achievement_id;
};

/* ---------- prototypes */

extern "C"
{
	unsigned long __stdcall XCancelOverlapped(s_xlive_overlapped *overlapped);
	unsigned long __stdcall XGetOverlappedExtendedError(s_xlive_overlapped *overlapped);
	unsigned long __stdcall XGetOverlappedResult(s_xlive_overlapped *overlapped, unsigned long *result, int wait);
	unsigned long __stdcall XUserWriteAchievements(unsigned long achievement_count, s_xlive_user_achievement const *achievements, s_xlive_overlapped *overlapped);
}

#endif // __XLIVE_INTERFACE_H__
