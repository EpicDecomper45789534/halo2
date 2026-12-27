#ifndef __ASYNC_HELPERS_H__
#define __ASYNC_HELPERS_H__
#pragma once

/* ---------- headers */

#include "cseries/async.h"
#include "tag_files/files.h"

struct s_compare_tasks_data
{
	s_file_handle handle;
	unsigned long offset;
	bool valid;
};

void async_compare_tasks_start(s_compare_tasks_data *compare_task_data);
bool async_compare_tasks(s_compare_tasks_data *compare_tasks_data, e_async_completion (*callback_1)(s_async_task *), e_async_completion (*callback_2)(s_async_task *), e_async_priority async_priority_1, e_async_priority async_priority_2, s_async_task const *task_1, s_async_task const *task_2);

#endif // __ASYNC_HELPERS_H__
