#include "unfs_client.h"
#include <string.h>
void uf_client_init(uf_client *c){memset(c,0,sizeof(*c));}
uint8_t uf_client_begin(uf_client *c,uint8_t op,const uint8_t *body,uint8_t len,uf_send_byte send,void *opaque){
    if(c->status==UF_PENDING||len>UF_PACKET_MAX-UF_HEADER-2||!send)return 0;
    if(len)memmove(c->packet+UF_HEADER,body,len);
    c->packet[0]=op;c->packet[1]=UF_VERSION;uf_put16(c->packet+2,++c->sequence);
    c->packet[4]=c->packet[5]=0;uf_put16(c->packet+6,c->mount);
    len+=UF_HEADER;uf_put16(c->packet+len,uf_crc16(c->packet,len));len+=2;
    c->operation=op;c->status=UF_PENDING;c->length=0;c->state=0;
    send(opaque,0xf0|UF_TUNNEL);send(opaque,len);
    for(uint8_t i=0;i<len;i++)send(opaque,c->packet[i]);
    return 1;
}
void uf_client_feed(uf_client *c,uint8_t b){
    switch(c->state){
    case 0:if((b&0xf0)==0xf0){c->tunnel=b&15;c->state=1;}break;
    case 1:c->frame_len=b;c->position=0;c->state=b?2:0;break;
    default:
        if(c->status==UF_PENDING&&c->tunnel==UF_TUNNEL&&c->frame_len<=UF_PACKET_MAX)c->packet[c->position]=b;
        if(++c->position<c->frame_len)break;
        c->state=0;
        if(c->tunnel!=UF_TUNNEL||c->status!=UF_PENDING||c->frame_len<UF_HEADER+2||c->frame_len>UF_PACKET_MAX)break;
        if(c->packet[0]!=c->operation||uf_get16(c->packet+2)!=c->sequence)break;
        if(uf_crc16(c->packet,c->frame_len-2)!=uf_get16(c->packet+c->frame_len-2)){c->status=UF_BAD_CRC;break;}
        if(c->packet[1]!=UF_VERSION){c->status=UF_UNSUPPORTED;break;}
        if(c->packet[5]||c->packet[4]>UF_BAD_CRC){c->status=UF_BAD_REQUEST;break;}
        if(c->operation!=UF_HELLO&&c->operation!=UF_MOUNT&&uf_get16(c->packet+6)!=c->mount){c->status=UF_STALE;break;}
        c->status=c->packet[4];c->length=c->frame_len-UF_HEADER-2;
        if(c->operation==UF_MOUNT&&c->status==UF_OK){c->mount=uf_get16(c->packet+6);if(!c->mount)c->status=UF_BAD_REQUEST;}
        if(c->operation==UF_UNMOUNT&&c->status==UF_OK)c->mount=0;
        break;
    }
}
uint8_t uf_client_read_result(const uf_client *c,uint16_t file,uint32_t off,uint8_t requested,const uint8_t **data,uint8_t *count){
    const uint8_t *p=c->packet+UF_HEADER;
    if(c->status!=UF_OK)return c->status;
    if(c->operation!=UF_READ||c->length<7||uf_get16(p)!=file||uf_get32(p+2)!=off||p[6]>requested||p[6]>UF_DATA_MAX||c->length!=7u+p[6])return UF_BAD_REQUEST;
    *count=p[6];*data=p+7;return UF_OK;
}
