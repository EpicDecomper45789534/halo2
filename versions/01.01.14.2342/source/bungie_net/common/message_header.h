#ifndef __MESSAGE_HEADER_H__
#define __MESSAGE_HEADER_H__

/* ---------- constants */

enum
{
	_message_flag_encrypted_bit = 0,
	_message_flag_new_encryption_key_bit,
	MESSAGE_FLAG_BITS_MASK = 3,
	MESSAGE_TYPE_FLAG_BITS_MASK = 12,
	MESSAGE_SIZE_FLAG_BITS_MASK = 0xFFF0
};

enum
{
	_message_type_unknown = 0,
	_message_type_error,
	_message_type_data,
	_message_type_packet,
	NUMBER_OF_MESSAGE_TYPES
};

enum
{
	_byte_order_host = 0,
	_byte_order_network
};

enum
{
	MAXIMUM_MESSAGE_SIZE = 4095
};

/* ---------- macros */

#define GET_MESSAGE_FLAGS(header) ((header) & MESSAGE_FLAG_BITS_MASK)
#define GET_MESSAGE_TYPE(header) (((header) & MESSAGE_TYPE_FLAG_BITS_MASK) >> 2)
#define GET_MESSAGE_SIZE(header) ((header) >> 4)

#define SET_MESSAGE_FLAGS(header, flags) ((header) = (message_header)(((header) & ~MESSAGE_FLAG_BITS_MASK) | (flags)))
#define SET_MESSAGE_TYPE(header, type) ((header) = (message_header)(((header) & ~MESSAGE_TYPE_FLAG_BITS_MASK) | (((type) & 3) << 2)))
#define SET_MESSAGE_SIZE(header, size) ((header) = (message_header)(((header) & ~MESSAGE_SIZE_FLAG_BITS_MASK) | ((size) << 4)))

/* ---------- types */

typedef unsigned short message_header;

/* ---------- prototypes */

void build_message_header(message_header *msg, unsigned short length, unsigned char type, unsigned char flags);
void byte_swap_message_header(message_header *header, long byte_order);
message_header *create_message(unsigned char type, void *data, unsigned short data_length, void *buffer, unsigned short buffer_size);

#endif
