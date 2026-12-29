#ifndef LISTENER_H
#define LISTENER_H

#define LISTENER_NAME_LEN 32
#define CONNECTION_QUEUE_LEN 8

#include <stdint.h>
#include <stdbool.h>
#include "process/channel/channel.h"

typedef struct {
  Channel *in;
  Channel *out;
} Connection;

typedef struct Listener{
  char name[LISTENER_NAME_LEN];

  uint32_t user_cnt;

  Connection connection_queue[CONNECTION_QUEUE_LEN];
  uint32_t oldest_connection_idx;
  uint32_t queue_len;

  struct Listener *next;
} Listener;

Listener *find_listener(char *name);
Listener *make_listener(char *name);
void inc_listener_user_cnt(Listener *l);
bool dec_listener_user_cnt(Listener *l);
bool add_connection(Listener *l, Channel *in, Channel *out);
bool take_connection(Listener *l, Connection *c_out);

#endif
