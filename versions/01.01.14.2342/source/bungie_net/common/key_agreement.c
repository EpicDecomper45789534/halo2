/*
KEY_AGREEMENT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/key_agreement.h"
#include "bungie_net/common/public_key_crypt.h"
#include "bungie_net/common/random_numbers.h"
#include "bungie_net/network/transport_endpoint_winsock.h"
#include "memory/data_packet_groups.h"

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\common\\key_agreement.c"

/* ---------- constants */

#define MAXIMUM_KEY_PACKET_SIZE 128
#define MAXIMUM_KEY_MESSAGE_SIZE 512

enum
{
	_packet_class_key_agreement = 0,
	NUMBER_OF_KEY_AGREEMENT_PACKET_CLASSES
};

enum
{
	_packet_type_message_initiate_key_agreement = 0,
	_packet_type_message_finalize_key_agreement,
	NUMBER_OF_KEY_AGREEMENT_PACKET_TYPES
};

/* ---------- types */

struct message_initiate_key_agreement
{
	union message_encryption_key p;
	union message_encryption_key g;
	union message_encryption_key key;
};

struct message_finalize_key_agreement
{
	union message_encryption_key key;
};

/* ---------- prototypes */

static byte get_key_agreement_packet_type(message_header const *msgptr);
static boolean decode_key_agreement_packet(void *decoded_packet, void *encoded_packet, short *encoded_packet_size, short *packet_type, short *packet_version, short expected_packet_class);
static boolean encode_key_agreement_packet(void *decoded_packet, void *encoded_packet, short *encoded_packet_size, short packet_type, short packet_version);
static message_header *create_key_agreement_message(short packet_type, void *packet, void *buffer, unsigned short buffer_size);
static message_header *create_message_initiate_key_agreement(union message_encryption_key const *prime, union message_encryption_key const *g, union message_encryption_key const *key, void *buffer, unsigned short buffer_size);
static message_header *create_message_finalize_key_agreement(union message_encryption_key const *key, void *buffer, unsigned short buffer_size);

/* ---------- globals */

static struct data_packet_field message_initiate_key_agreement_fields[] =
{
	{ __pack_int64, 3 },
	{ __pack_end }
};

static struct data_packet_field message_finalize_key_agreement_fields[] =
{
	{ __pack_int64, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_initiate_key_agreement_packet =
{
	"message_initiate_key_agreement_packet",
	0,
	sizeof(struct message_initiate_key_agreement),
	1,
	message_initiate_key_agreement_fields
};

static struct data_packet_definition message_finalize_key_agreement_packet =
{
	"message_finalize_key_agreement_packet",
	0,
	sizeof(struct message_finalize_key_agreement),
	1,
	message_finalize_key_agreement_fields
};

static struct data_packet_group_packet key_agreement_packets[NUMBER_OF_KEY_AGREEMENT_PACKET_TYPES] =
{
	{ _packet_class_key_agreement, &message_initiate_key_agreement_packet },
	{ _packet_class_key_agreement, &message_finalize_key_agreement_packet }
};

static struct data_packet_group_definition key_agreement_packets_group =
{
	"key_agreement_packets_group",
	NUMBER_OF_KEY_AGREEMENT_PACKET_TYPES,
	NUMBER_OF_KEY_AGREEMENT_PACKET_CLASSES,
	sizeof(struct message_initiate_key_agreement),
	MAXIMUM_KEY_PACKET_SIZE,
	key_agreement_packets
};

static byte key_agreement_message[MAXIMUM_KEY_MESSAGE_SIZE];

/* ---------- private code */

static byte get_key_agreement_packet_type(
	message_header const *msgptr)
{
	byte message_type;
	unsigned short message_size = GET_MESSAGE_SIZE(*msgptr);

	match_assert(THIS_FILE, 77, (message_type= GET_MESSAGE_TYPE(*msgptr)) == _message_type_packet);

	return ((byte const *)msgptr)[message_size - 1];
}

static boolean decode_key_agreement_packet(
	void *decoded_packet,
	void *encoded_packet,
	short *encoded_packet_size,
	short *packet_type,
	short *packet_version,
	short expected_packet_class)
{
	return data_packet_group_decode_packet(&key_agreement_packets_group, decoded_packet, encoded_packet, encoded_packet_size, packet_type, packet_version, expected_packet_class);
}

static boolean encode_key_agreement_packet(
	void *decoded_packet,
	void *encoded_packet,
	short *encoded_packet_size,
	short packet_type,
	short packet_version)
{
	return data_packet_group_encode_packet(&key_agreement_packets_group, decoded_packet, encoded_packet, encoded_packet_size, packet_type, packet_version);
}

static message_header *create_key_agreement_message(
	short packet_type,
	void *packet,
	void *buffer,
	unsigned short buffer_size)
{
	message_header *message = NULL;
	byte encoded_packet[MAXIMUM_KEY_PACKET_SIZE] = { 0 };
	short encoded_packet_size = MAXIMUM_KEY_PACKET_SIZE;

	if (encode_key_agreement_packet(packet, encoded_packet, &encoded_packet_size, packet_type, 1))
	{
		message = create_message(_message_type_packet, encoded_packet, encoded_packet_size, buffer, buffer_size);
		if (message)
		{
			SET_FLAG(*message, _message_flag_encrypted_bit, FALSE);
			SET_FLAG(*message, _message_flag_new_encryption_key_bit, TRUE);
		}
	}

	return message;
}

static message_header *create_message_initiate_key_agreement(
	union message_encryption_key const *prime,
	union message_encryption_key const *g,
	union message_encryption_key const *key,
	void *buffer,
	unsigned short buffer_size)
{
	struct message_initiate_key_agreement packet;

	match_assert(THIS_FILE, 162, prime && g && key);

	packet.p = *prime;
	packet.g = *g;
	packet.key = *key;

	return create_key_agreement_message(_packet_type_message_initiate_key_agreement, &packet, buffer, buffer_size);
}

static message_header *create_message_finalize_key_agreement(
	union message_encryption_key const *key,
	void *buffer,
	unsigned short buffer_size)
{
	struct message_finalize_key_agreement packet;

	match_assert(THIS_FILE, 179, key);

	packet.key = *key;

	return create_key_agreement_message(_packet_type_message_finalize_key_agreement, &packet, buffer, buffer_size);
}

/* ---------- public code */

long is_message_encryption_key_message(
	message_header const *msgptr,
	unsigned short message_size,
	byte *packet_type)
{
	byte type;
	long flags;

	match_assert(THIS_FILE, 196, msgptr && packet_type);

	type = ((byte const *)msgptr)[message_size - 1];
	flags = GET_MESSAGE_FLAGS(*msgptr);
	*packet_type = type;

	return TEST_FLAG(flags, _message_flag_new_encryption_key_bit)
		&& GET_MESSAGE_TYPE(*msgptr) == _message_type_packet
		&& (type == _packet_type_message_initiate_key_agreement || type == _packet_type_message_finalize_key_agreement);
}

boolean initiate_key_exchange(
	struct transport_endpoint *endpoint,
	union message_encryption_key *public_key,
	union message_encryption_key *prime,
	union message_encryption_key *secret)
{
	boolean result = TRUE;
	union message_encryption_key g;
	message_header *message;

	generate_key_parameters(prime, secret, &g);
	generate_public_key(prime, secret, &g, public_key);

	message = create_message_initiate_key_agreement(prime, &g, public_key, key_agreement_message, MAXIMUM_KEY_MESSAGE_SIZE);
	if (message)
	{
		short message_size = GET_MESSAGE_SIZE(*message);

		byte_swap_message_header(message, _byte_order_network);
		if (write_endpoint(endpoint, message, message_size) != message_size)
		{
			result = FALSE;
		}
	}

	return result;
}

boolean complete_key_exchange(
	struct transport_endpoint *endpoint,
	message_header *msgptr,
	union message_encryption_key *prime,
	union message_encryption_key *secret,
	union message_encryption_key *private_key)
{
	boolean result = FALSE;
	short packet_version = 1;
	short encoded_packet_size;

	match_assert(THIS_FILE, 261, msgptr && prime && secret && private_key);

	encoded_packet_size = GET_MESSAGE_SIZE(*msgptr) - sizeof(message_header);
	if (GET_MESSAGE_TYPE(*msgptr) == _message_type_packet)
	{
		short packet_type = get_key_agreement_packet_type(msgptr);

		switch (packet_type)
		{
		case _packet_type_message_finalize_key_agreement:
		{
			struct message_finalize_key_agreement packet;

			if (decode_key_agreement_packet(&packet, msgptr + 1, &encoded_packet_size, &packet_type, &packet_version, _packet_class_key_agreement))
			{
				generate_private_key(&packet.key, prime, secret, private_key);
				result = TRUE;
			}
			break;
		}

		case _packet_type_message_initiate_key_agreement:
		{
			struct message_initiate_key_agreement packet;

			if (decode_key_agreement_packet(&packet, msgptr + 1, &encoded_packet_size, &packet_type, &packet_version, _packet_class_key_agreement))
			{
				union message_encryption_key public_key;
				message_header *message;

				secret->dwords[0] = randomrange(0xFF, packet.p.dwords[0] - 2);
				secret->dwords[1] = randomrange(0xFF, packet.p.dwords[1] - 2);
				generate_public_key(&packet.p, secret, &packet.g, &public_key);

				message = create_message_finalize_key_agreement(&public_key, key_agreement_message, MAXIMUM_KEY_MESSAGE_SIZE);
				if (message)
				{
					short message_size = GET_MESSAGE_SIZE(*message);

					byte_swap_message_header(message, _byte_order_network);
					if (write_endpoint(endpoint, message, message_size) == message_size)
					{
						generate_private_key(&packet.key, &packet.p, secret, private_key);
						result = TRUE;
					}
				}
			}
			break;
		}
		}
	}

	return result;
}

void initialize_key_agreement_packets(
	void)
{
	data_packet_group_initialize(&key_agreement_packets_group);
}
