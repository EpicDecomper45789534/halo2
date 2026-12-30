#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/circular_queue.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\circular_queue.c"
#else
#define THIS_FILE "memory\\circular_queue.c"
#endif

#define CIRCULAR_QUEUE_SIGNATURE 'circ'

struct circular_queue
{
	char const *name;
	unsigned long signature;
	long read_offset;
	long write_offset;
	long buffer_size;
	char *buffer;
};

static void circular_queue_verify(struct circular_queue *queue);

struct circular_queue *circular_queue_new(
	char const *name,
	long size)
{
	struct circular_queue *queue;

	queue = (struct circular_queue *)match_malloc(THIS_FILE, 48, sizeof(struct circular_queue) + size + 1);
	if (queue)
	{
		csmemset(queue, 0, sizeof(struct circular_queue));
		queue->name = name;
		queue->signature = CIRCULAR_QUEUE_SIGNATURE;
		queue->buffer_size = size + 1;
		queue->buffer = (char *)(queue + 1);
		circular_queue_verify(queue);
	}

	return queue;
}

void circular_queue_delete(
	struct circular_queue *queue)
{
	circular_queue_verify(queue);

	match_free(THIS_FILE, 68, queue);
}

void circular_queue_reset(
	struct circular_queue *queue)
{
	queue->read_offset = queue->write_offset = 0;
}

long circular_queue_size(
	struct circular_queue *queue)
{
	long size;

	circular_queue_verify(queue);
	size = queue->write_offset - queue->read_offset;
	if (size < 0) size += queue->buffer_size;

	return size;
}

long circular_queue_free_space(
	struct circular_queue *queue)
{
	long free_space = queue->buffer_size - circular_queue_size(queue) - 1;

	return free_space;
}

boolean circular_queue_queue_data(
	struct circular_queue *queue,
	void const *data,
	long data_size)
{
	boolean success = FALSE;

	circular_queue_verify(queue);
	match_assert(THIS_FILE, 112, data && data_size>0 && data_size<queue->buffer_size);

	if (circular_queue_size(queue) + data_size < queue->buffer_size)
	{
		long contiguous = queue->buffer_size - queue->write_offset;

		if (data_size >= contiguous)
		{
			csmemcpy(queue->buffer + queue->write_offset, data, contiguous);
			queue->write_offset = 0;
			data = offset_pointer(data, contiguous);
			data_size -= contiguous;
		}
		if (data_size > 0)
		{
			csmemcpy(queue->buffer + queue->write_offset, data, data_size);
			queue->write_offset += data_size;
		}

		match_assert(THIS_FILE, 132, queue->write_offset>=0 && queue->write_offset<queue->buffer_size);
		success = TRUE;
	}

	return success;
}

boolean circular_queue_dequeue_data(
	struct circular_queue *queue,
	void *data,
	long data_size,
	boolean advance)
{
	boolean success = FALSE;

	circular_queue_verify(queue);

	match_assert(THIS_FILE, 149, data && data_size>0 && data_size<queue->buffer_size);

	if (data_size <= circular_queue_size(queue))
	{
		long contiguous = queue->buffer_size - queue->read_offset;
		long read_offset = queue->read_offset;

		if (data_size >= contiguous)
		{
			csmemcpy(data, queue->buffer + read_offset, contiguous);
			read_offset = 0;
			data = offset_pointer(data, contiguous);
			data_size -= contiguous;
		}
		if (data_size > 0)
		{
			csmemcpy(data, queue->buffer + read_offset, data_size);
			read_offset += data_size;
		}

		match_assert(THIS_FILE, 170, read_offset>=0 && read_offset<queue->buffer_size);
		if (advance) queue->read_offset = read_offset;
		success = TRUE;
	}

	return success;
}

static void circular_queue_verify(
	struct circular_queue *queue)
{
#ifdef DEBUG
	boolean valid = FALSE;

	if (queue &&
		queue->signature == CIRCULAR_QUEUE_SIGNATURE &&
		queue->buffer &&
		queue->buffer_size > 0 &&
		queue->read_offset >= 0 &&
		queue->read_offset < queue->buffer_size &&
		queue->write_offset >= 0 &&
		queue->write_offset < queue->buffer_size)
	{
		valid = TRUE;
	}
	match_vassert(THIS_FILE, 200, valid, csprintf(temporary, "the circular queue @%p appears to be corrupt.", queue));
#endif
}
