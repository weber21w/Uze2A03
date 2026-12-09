/* Small transport-independent UNFS client. GPL-3.0-or-later. */
#ifndef UZENET_UNFS_CLIENT_H
#define UZENET_UNFS_CLIENT_H
#include "../uzenet-common/unfs_protocol.h"
typedef void (*uf_send_byte)(void *opaque,uint8_t byte);
typedef struct {
    uint8_t packet[UF_PACKET_MAX];
    uint16_t sequence,mount;
    uint8_t operation,status,length,state,tunnel,frame_len,position;
} uf_client;
void uf_client_init(uf_client *c);
/* One outstanding request. Body is copied before TX. status becomes PENDING.
 * App owns deadlines/cancel and calls feed continuously while waiting. */
uint8_t uf_client_begin(uf_client *c,uint8_t op,const uint8_t *body,uint8_t len,uf_send_byte send,void *opaque);
void uf_client_feed(uf_client *c,uint8_t byte);
/* Validates shape AND expected file/offset/count before exposing read data. */
uint8_t uf_client_read_result(const uf_client *c,uint16_t file,uint32_t offset,uint8_t requested,const uint8_t **data,uint8_t *count);
#endif
