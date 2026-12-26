#ifndef __KEY_AGREEMENT_H__
#define __KEY_AGREEMENT_H__

/* ---------- headers */

#include "bungie_net/common/message_encryption.h"

/* ---------- prototypes */

struct transport_endpoint;

long is_message_encryption_key_message(message_header const *msgptr, unsigned short message_size, byte *packet_type);
boolean initiate_key_exchange(struct transport_endpoint *endpoint, union message_encryption_key *public_key, union message_encryption_key *prime, union message_encryption_key *secret);
boolean complete_key_exchange(struct transport_endpoint *endpoint, message_header *msgptr, union message_encryption_key *prime, union message_encryption_key *secret, union message_encryption_key *private_key);
void initialize_key_agreement_packets(void);

#endif
