#ifndef __NETWORK_SERVER_MESSAGE_HANDLER_H__
#define __NETWORK_SERVER_MESSAGE_HANDLER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/message_header.h"
#include "bungie_net/network/transport_address.h"
#include "networking/network_server_manager.h"

/* ---------- prototypes */

boolean network_game_server_send_message_to_machine(struct network_game_server *server, struct network_machine const *machine, message_header *message);
boolean network_game_server_send_message_to_all_machines(struct network_game_server *server, message_header *message);
boolean network_game_server_send_player_joined_info_ingame(struct network_game_server *server, struct network_player *player);
boolean network_game_server_send_game_data_pregame(struct network_game_server *server);
boolean network_game_server_handle_datagram(struct network_game_server *server, message_header *message, unsigned short datagram_size, struct transport_address *source_address);
boolean network_game_server_handle_client_message(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, unsigned short message_buffer_size);

#endif
