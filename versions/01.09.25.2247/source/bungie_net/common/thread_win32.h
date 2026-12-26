#ifndef __THREAD_WIN32_H__
#define __THREAD_WIN32_H__

/* ---------- constants */

enum
{
	_thread_lowest_priority_bit = 1,
	_thread_highest_priority_bit = 2
};

/* ---------- types */

struct thread
{
	void *object;
	boolean in_use;
};

struct mutex
{
	void *object;
	char name[32];
	boolean in_use;
};

/* ---------- prototypes */

boolean create_thread(unsigned short flags, unsigned long (__stdcall *function)(void *), void *parameter, struct thread **thread_reference);
boolean thread_has_exited(struct thread *thread_reference);
void dispose_thread(struct thread *thread_reference);
boolean create_mutex(struct mutex **mutex_reference);
boolean take_mutex(struct mutex *mutex_reference, unsigned long timeout);
void release_mutex(struct mutex *mutex_reference);
void dispose_mutex(struct mutex *mutex_reference);

#endif
