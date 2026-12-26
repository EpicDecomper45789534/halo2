#ifndef __LOGIC_MATCHMAKING_H__
#define __LOGIC_MATCHMAKING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

/* names are ours: the program only shows the groups */
enum e_matchmaker_status
{
	_matchmaker_status_none = 0,
	_matchmaker_status_succeeded,
	_matchmaker_status_first_in_progress,
	_matchmaker_status_last_in_progress = 6,
	_matchmaker_status_aborted,
	_matchmaker_status_first_failure,
	_matchmaker_status_last_failure = 11
};

/* ---------- types */

/* name of the class is ours, after the variable `matchmaker` */
class c_matchmaker
{
public:
	void initialize();
	void start();
	void abort();
	long update();
	long get_status() const;
	bool matchmaker_in_progress() const;
	bool matchmaker_failed() const;
	bool matchmaker_aborted() const;
	bool matchmaker_succeeded() const;

private:
	void (*m_state)();
	long m_status;
};

#endif // __LOGIC_MATCHMAKING_H__
