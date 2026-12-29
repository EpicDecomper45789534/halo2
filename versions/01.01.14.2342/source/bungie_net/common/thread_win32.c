/*
THREAD_WIN32.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/thread_win32.h"

#include <stdio.h>
#include <xtl.h>

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\common\\thread_win32.c"

/* ---------- constants */

#define MAXIMUM_NUMBER_OF_THREADS 32
#define MAXIMUM_NUMBER_OF_MUTEXES 32
#define THREAD_STACK_SIZE 0x4000

/* ---------- prototypes */

static struct thread *get_thread_from_pool(void);
static struct mutex *get_mutex_from_pool(void);

/* ---------- globals */

static long mutex_count = 0;
static struct thread threads[MAXIMUM_NUMBER_OF_THREADS];
static struct mutex mutexes[MAXIMUM_NUMBER_OF_MUTEXES];

/* ---------- public code */

boolean create_thread(
	unsigned short flags,
	unsigned long (__stdcall *function)(void *),
	void *parameter,
	struct thread **thread_reference)
{
	boolean success = FALSE;
	struct thread *thread;

	match_assert(THIS_FILE, 107, function);
	match_assert(THIS_FILE, 108, thread_reference);

	thread = get_thread_from_pool();
	if (thread)
	{
		unsigned long thread_id;

		thread->object = CreateThread(NULL, THREAD_STACK_SIZE, function, parameter, CREATE_SUSPENDED, &thread_id);
		if (thread->object)
		{
			long priority = THREAD_PRIORITY_NORMAL;

			if (TEST_FLAG(flags, _thread_lowest_priority_bit))
			{
				priority = THREAD_PRIORITY_BELOW_NORMAL;
			}
			else if (TEST_FLAG(flags, _thread_highest_priority_bit))
			{
				priority = THREAD_PRIORITY_ABOVE_NORMAL;
			}

			if (SetThreadPriority(thread->object, priority) && ResumeThread(thread->object) != NONE)
			{
				success = TRUE;
			}
			else
			{
				CloseHandle(thread->object);
				thread = NULL;
			}
		}
	}

	*thread_reference = thread;

	return success;
}

boolean thread_has_exited(
	struct thread *thread_reference)
{
	boolean result = FALSE;
	unsigned long exit_code;

	match_assert(THIS_FILE, 152, thread_reference);

	if (GetExitCodeThread(thread_reference->object, &exit_code) && exit_code != STILL_ACTIVE)
	{
		result = TRUE;
	}

	return result;
}

void dispose_thread(
	struct thread *thread_reference)
{
	match_assert(THIS_FILE, 168, thread_reference);
	match_assert(THIS_FILE, 169, thread_reference->in_use);

	CloseHandle(thread_reference->object);
	thread_reference->object = NULL;
	thread_reference->in_use = FALSE;
}

boolean create_mutex(
	struct mutex **mutex_reference)
{
	boolean success = FALSE;
	struct mutex *mutex;

	match_assert(THIS_FILE, 184, mutex_reference);

	mutex = get_mutex_from_pool();
	if (mutex)
	{
		_snprintf(mutex->name, sizeof(mutex->name), "mutex_%ld", mutex_count++);
		mutex->object = CreateMutex(NULL, FALSE, mutex->name);
		if (mutex->object)
		{
			success = TRUE;
		}
		else
		{
			mutex = NULL;
		}
	}

	*mutex_reference = mutex;

	return success;
}

boolean take_mutex(
	struct mutex *mutex_reference,
	unsigned long timeout)
{
	boolean result = FALSE;
	unsigned long wait_result;

	match_assert(THIS_FILE, 211, mutex_reference);

	wait_result = WaitForSingleObject(mutex_reference->object, timeout);
	if (wait_result == WAIT_OBJECT_0 || wait_result == WAIT_ABANDONED)
	{
		result = TRUE;
	}

	return result;
}

void release_mutex(
	struct mutex *mutex_reference)
{
	match_assert(THIS_FILE, 230, mutex_reference);

	ReleaseMutex(mutex_reference->object);
}

void dispose_mutex(
	struct mutex *mutex_reference)
{
	match_assert(THIS_FILE, 240, mutex_reference);
	match_assert(THIS_FILE, 241, mutex_reference->in_use);

	CloseHandle(mutex_reference->object);
	mutex_reference->name[0] = '\0';
	mutex_reference->object = NULL;
	mutex_reference->in_use = FALSE;
}

/* ---------- private code */

static struct thread *get_thread_from_pool(
	void)
{
	struct thread *thread = NULL;
	long i;

	for (i = 0; i < MAXIMUM_NUMBER_OF_THREADS; i++)
	{
		if (!threads[i].in_use)
		{
			thread = &threads[i];
			thread->object = NULL;
			thread->in_use = TRUE;
			break;
		}
	}

	return thread;
}

static struct mutex *get_mutex_from_pool(
	void)
{
	struct mutex *mutex = NULL;
	long i;

	for (i = 0; i < MAXIMUM_NUMBER_OF_MUTEXES; i++)
	{
		if (!mutexes[i].in_use)
		{
			mutex = &mutexes[i];
			mutex->name[0] = '\0';
			mutex->object = NULL;
			mutex->in_use = TRUE;
			break;
		}
	}

	return mutex;
}
