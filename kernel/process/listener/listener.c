#include "process/listener/listener.h"
#include "process/fd/fd.h"
#include "memory/heap/kernelHeap.h"
#include "streq/streq.h"
#include "strlen/strlen.h"
#include <stddef.h>

static Listener *head = NULL;

Listener *find_listener(char *name)
{
  Listener *curr_walk = head;
  while (curr_walk) {
    if (streq(curr_walk->name, name))
      break;
    curr_walk = curr_walk->next;
  }

  if (curr_walk)
    return curr_walk;

  return NULL;
}

Listener *make_listener(char *name)
{
  uint32_t name_len = strlen(name);
  if (name_len == 0 || name_len > LISTENER_NAME_LEN - 1 || find_listener(name))
    return NULL;

  Listener *l = kmalloc(sizeof(Listener));
  if (!l)
    return NULL;

  for (uint32_t i = 0; i < name_len; i++) {
    l->name[i] = name[i];
  }
  l->name[name_len] = 0;

  l->user_cnt = 0;
  
  for (uint32_t i = 0; i < CONNECTION_QUEUE_LEN; i++) {
    l->connection_queue[i] = (Connection) {NULL, NULL};
  }
  l->oldest_connection_idx = 0;
  l->queue_len = 0;

  if (!head){
    head = l;
    l->next = NULL;
  }
  else{
    l->next = head;
    head = l;
  }

  return l;
}

static bool release_if_unused(Listener *l)
{
  if (l->user_cnt == 0) {
    if (head == l){
      head = l->next;
    }
    else{
      Listener *curr_walk = head;
      while (curr_walk->next != l) {
        curr_walk = curr_walk->next;
      }

      curr_walk->next = l->next;
    }

    for (uint32_t i = 0; i < CONNECTION_QUEUE_LEN; i++) {
      if (l->connection_queue[i].in == NULL || l->connection_queue[i].out == NULL)
        continue;
      dec_channel_user_cnt(l->connection_queue[i].in, FILE_CHANNEL_READ);
      dec_channel_user_cnt(l->connection_queue[i].out, FILE_CHANNEL_WRITE);
    }

    kfree(l);

    return true;
  }
  return false;
}

void inc_listener_user_cnt(Listener *l)
{
  l->user_cnt++;
}

bool dec_listener_user_cnt(Listener *l)
{
  if (l->user_cnt > 0)
    l->user_cnt--;
  
  return release_if_unused(l);
}

bool add_connection(Listener *l, Channel *in, Channel *out){
  uint32_t next_idx = (l->oldest_connection_idx + l->queue_len) % CONNECTION_QUEUE_LEN;

  if (l->connection_queue[next_idx].in != NULL || l->connection_queue[next_idx].out != NULL)
    return false;

  l->connection_queue[next_idx].in = in;
  l->connection_queue[next_idx].out = out;
  inc_channel_user_cnt(l->connection_queue[next_idx].in, FILE_CHANNEL_READ);
  inc_channel_user_cnt(l->connection_queue[next_idx].out, FILE_CHANNEL_WRITE);
  l->queue_len++;

  return true;
}

bool take_connection(Listener *l, Connection *c_out)
{
  if (l->queue_len == 0)
    return false;

  *c_out = l->connection_queue[l->oldest_connection_idx];
  l->connection_queue[l->oldest_connection_idx] = (Connection) {NULL, NULL};
  l->oldest_connection_idx = (l->oldest_connection_idx+1) % CONNECTION_QUEUE_LEN;
  l->queue_len--;
  
  return true;
}
