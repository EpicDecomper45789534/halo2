/*
MESSAGE_HEADER.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "bungie_net/common/message_header.h"
#include "memory/byte_swapping.h"

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\common\\message_header.c"

/* ---------- public code */

void build_message_header(
	message_header *msg,
	unsigned short length,
	unsigned char type,
	unsigned char flags)
{
	match_assert(THIS_FILE, 67, msg);

	match_assert(THIS_FILE, 69, (0<=(length)) && ((length)<=MAXIMUM_MESSAGE_SIZE));
	SET_MESSAGE_SIZE(*msg, length);
	match_assert(THIS_FILE, 70, (0<(type)) && ((type)<NUMBER_OF_MESSAGE_TYPES));
	SET_MESSAGE_TYPE(*msg, type);
	match_assert(THIS_FILE, 71, (0<=flags) && ((flags)<=MESSAGE_FLAG_BITS_MASK));
	SET_MESSAGE_FLAGS(*msg, flags);
}

void byte_swap_message_header(
	message_header *header,
	long byte_order)
{
	match_assert(THIS_FILE, 80, header);

	if (byte_order == _byte_order_network)
	{
		*header = (message_header)SWAP2(*header);
	}
	else if (byte_order == _byte_order_host)
	{
		*header = (message_header)SWAP2(*header);
	}
	else
	{
		match_assert(THIS_FILE, 94, !"bad value for byte order");
	}
}

message_header *create_message(
	unsigned char type,
	void *data,
	unsigned short data_length,
	void *buffer,
	unsigned short buffer_size)
{
	short message_size = data_length + sizeof(message_header);
	message_header *message = (message_header *)buffer;

	if (message)
	{
		match_assert(THIS_FILE, 41, buffer_size >= message_size);
	}
	else
	{
		message = (message_header *)match_malloc(THIS_FILE, 46, message_size);
	}

	if (message)
	{
		build_message_header(message, message_size, type, 0);
		if (data)
		{
			csmemcpy(message + 1, data, data_length);
		}
	}

	return message;
}
