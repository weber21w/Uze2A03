/* SPDX-License-Identifier: GPL-3.0-or-later
 * Foreground browser shared by the Uzebox players. Audio rendering is paused.
 * UART RX is serviced by the timing-preserving player_uart_rx.inc hook. */
#include <uzebox.h>
#include <spiram.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "player_network.h"
#include "player_input.h"
#include "player_text.h"
#include "uzenet_boot_client.h"
static PlayerNetworkWorkspace *player_network_work;
static const char player_network_heading[] PROGMEM="UZENET FILES";
uint8_t UzenetPlatformCancelled(void){return player_network_work->cancelled;}
void PlayerNetworkWaitFrame(void){
    WaitVsync(1);
    if(PlayerNetworkPollInput()&BTN_B)player_network_work->cancelled=1;
}
static void PlayerNetworkResetESP(void){
    // Reset restores UNTool's saved baud/link; it changes no persistent setting.
    PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(30);DDRD&=(u8)~_BV(PD3);
    UzenetBootOpenDefault();
}
static void PlayerNetworkPut(void *opaque,u8 byte){(void)opaque;UzenetPlatformUartPut(byte);}
static void PlayerNetworkPrint(u8 x,u8 y,const char *s,u8 max){while(*s&&max--)PlayerTextChar(x++,y,*s++);}
static void PlayerNetworkMessage(const char *s){
    ClearVram();PlayerTextFlash(1,0,player_network_heading);PlayerTextFlash(2,3,s);
    PlayerTextFlash(2,12,PSTR("B: cancel / back"));
}
// The kernel reads its counter one byte at a time, and the interrupt may count in
// between: 0x1FF could read as 0x2FF. Read until two agree.
static u16 PlayerNetworkFrames(void){
    u16 a=GetVsyncCounter(),b;
    while((b=GetVsyncCounter())!=a)a=b;
    return a;
}
static u8 PlayerNetworkRequest(u8 op,const u8 *body,u8 len){
    uf_client *c=&player_network_work->link;
    if(!uf_client_begin(c,op,body,len,PlayerNetworkPut,0))return UF_BAD_REQUEST;
    u16 start=PlayerNetworkFrames(),last=start;
    while(c->status==UF_PENDING){
        s16 byte;
        while((byte=UzenetPlatformUartGet())>=0)uf_client_feed(c,(u8)byte);
        if(c->status!=UF_PENDING)break;
        u16 now=PlayerNetworkFrames();
        if(now!=last){
            last=now;
            if(PlayerNetworkPollInput()&BTN_B){c->status=UF_CANCELLED;break;}
            if((u16)(now-start)>600){c->status=UF_TIMEOUT;break;}
        }
    }
    return c->status;
}
static const char *PlayerNetworkError(u8 result){
    switch(result){
    case UF_DENIED:return PSTR("Access denied");
    case UF_NOT_FOUND:return PSTR("Not found");
    case UF_UNAVAILABLE:return PSTR("Service unavailable");
    case UF_STALE:return PSTR("Catalog changed");
    case UF_TOO_LARGE:return PSTR("File too large");
    case UF_BAD_CRC:return PSTR("Checksum error");
    case UF_TIMEOUT:return PSTR("Timed out");
    case UF_CANCELLED:return PSTR("Cancelled");
    default:return PSTR("Network error");
    }
}
static void PlayerNetworkShowError(u8 error){
    PlayerNetworkMessage(PlayerNetworkError(error));
    for(;;){WaitVsync(1);if(PlayerNetworkPollInput()&(BTN_A|BTN_Y|BTN_B|PLAYER_BTN_MOUSE_LEFT))break;}
}
static PlayerNetworkRow *PlayerNetworkRowAt(u8 row){
#if PLAYER_NETWORK_SPI_ROWS
    u32 base=pgm_read_dword(&player_network_work->config->row_base)+(u32)row*sizeof(PlayerNetworkRow);
    SpiRamReadInto((u8)(base>>16),(u16)base,&player_network_work->row,sizeof(PlayerNetworkRow));
    return &player_network_work->row;
#else
    return player_network_work->rows+row;
#endif
}
static u8 PlayerNetworkPage(void){
    PlayerNetworkWorkspace *w=player_network_work;w->count=0;w->selected=0;w->next=w->offset;
    for(u8 row=0;row<PLAYER_NETWORK_ROWS;row++){
        u8 *b=w->link.packet+UF_HEADER;
        uf_put32(b,w->directory);uf_put32(b+4,w->next);b[8]=strlen(w->query);memcpy(b+9,w->query,b[8]);
        u8 request_len=9+b[8];
        if(w->limited){uf_put32(b+request_len,w->capacity);request_len+=4;}
        u8 result=PlayerNetworkRequest(UF_LIST,b,request_len);
        if(result==UF_BAD_REQUEST&&w->limited){w->limited=0;return PlayerNetworkPage();}
        if(result)return result;
        if(w->link.length<8)return UF_BAD_REQUEST;
        b=w->link.packet+UF_HEADER;u32 next=uf_get32(b),total=uf_get32(b+4);
        w->total=total;
        if(next==w->next){if(w->next<total||w->link.length!=8)return UF_BAD_REQUEST;break;}
        if(next!=w->next+1||next>total||w->link.length<19)return UF_BAD_REQUEST;
        PlayerNetworkRow *r;
#if PLAYER_NETWORK_SPI_ROWS
        r=&w->row;
#else
        r=w->rows+row;
#endif
        r->id=uf_get32(b+8);r->size=uf_get32(b+12);r->kind=b[16];
        u8 len=b[17];if(len>UF_LABEL_MAX||18u+len>=w->link.length||r->kind>1)return UF_BAD_REQUEST;
        u8 author=b[18+len];if(author>UF_AUTHOR_MAX||19u+len+author!=w->link.length)return UF_BAD_REQUEST;
        u8 copy=len<sizeof(r->label)-1?len:sizeof(r->label)-1;memcpy(r->label,b+18,copy);r->label[copy]=0;
        copy=author<sizeof(r->author)-1?author:sizeof(r->author)-1;memcpy(r->author,b+19+len,copy);r->author[copy]=0;
#if PLAYER_NETWORK_SPI_ROWS
        u32 row_pos=pgm_read_dword(&w->config->row_base)+(u32)row*sizeof(PlayerNetworkRow);
        SpiRamWriteFrom((u8)(row_pos>>16),(u16)row_pos,r,sizeof(*r));
#endif
        w->count++;w->next=next;
    }
    return UF_OK;
}
static u8 PlayerNetworkEditSearch(void){
    static const char keys[] PROGMEM="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -:";
    char *query=player_network_work->query;
    u8 key=0;sprites[0].x=16;sprites[0].y=40;
    char saved[UF_QUERY_MAX+1];memcpy(saved,query,sizeof(saved));
    for(;;){
        ClearVram();PlayerTextFlash(1,0,PSTR("SEARCH MUSIC"));
        PlayerNetworkPrint(1,2,query,30);if(strlen(query)>30)PlayerNetworkPrint(1,3,query+30,10);
        for(u8 i=0;i<39;i++)PlayerTextChar(2+4*(i%7),5+i/7,pgm_read_byte(keys+i));
        PlayerTextFlash(1,13,PSTR("DONE     DEL    CLEAR    BACK"));
        WaitVsync(1);
        u8 oldx=sprites[0].x,oldy=sprites[0].y;
        u16 hit=PlayerNetworkPollInput();
        u8 typed=player_input_key;
        if(typed==PLAYER_KEY_ENTER)return 1;
        if(typed==PLAYER_KEY_BACKSPACE||typed==PLAYER_KEY_DELETE){u8 n=strlen(query);if(n)query[n-1]=0;continue;}
        if(typed>=32&&typed<127){u8 n=strlen(query);if(n<UF_QUERY_MAX){query[n]=typed;query[n+1]=0;}continue;}
        if(!((ReadJoypad(0)|ReadJoypad(1))&MOUSE_SIGNATURE)){
            sprites[0].x=oldx;sprites[0].y=oldy;
            if(hit&BTN_LEFT)key=key?key-1:38;
            if(hit&BTN_RIGHT)key=key==38?0:key+1;
            if(hit&BTN_UP)key=key>=7?key-7:key;
            if(hit&BTN_DOWN)key=key+7<39?key+7:key;
            if(hit&(BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN)){
                sprites[0].x=(2+4*(key%7))*8;sprites[0].y=(5+key/7)*8;
            }
        }
        if(hit&BTN_SELECT)query[0]=0;
        if(hit&BTN_B){memcpy(query,saved,sizeof(saved));return 0;}
        if(hit&BTN_START)return 1;
        u8 len=strlen(query);
        if(hit&BTN_X){if(len)query[len-1]=0;continue;}
        if(hit&(BTN_Y|BTN_A|PLAYER_BTN_MOUSE_LEFT)){
            u8 x=sprites[0].x/8,y=sprites[0].y/8;
            if(y==13){if(x<8)return 1;else if(x<14){if(len)query[len-1]=0;}else if(x<23)query[0]=0;else{memcpy(query,saved,sizeof(saved));return 0;}}
            else if(y>=5&&y<=10&&x>=2){u8 col=(x-2)/4,idx=(y-5)*7+col;if(col<7&&idx<39&&len<UF_QUERY_MAX){query[len]=pgm_read_byte(keys+idx);query[len+1]=0;}}
        }
    }
}
static u8 PlayerNetworkButtonHit(u8 x,u8 y,u8 width,u8 height){
    return sprites[0].x >= (x<<3) && sprites[0].x <= ((x+width)<<3) &&
           sprites[0].y >= (y<<3) && sprites[0].y <= ((y+height)<<3);
}
static void PlayerNetworkDraw(void){
    PlayerNetworkWorkspace *w=player_network_work;ClearVram();PlayerTextFlash(1,0,player_network_heading);
    PlayerTextFlash(1,1,PSTR("Find:"));PlayerNetworkPrint(7,1,w->query,24);
    PlayerTextFlash(1,2,PSTR("By:"));
    if(w->count){PlayerNetworkRow *r=PlayerNetworkRowAt(w->selected);if(!r->kind)PlayerNetworkPrint(5,2,r->author,25);}
    for(u8 i=0;i<w->count;i++){
        PlayerNetworkRow *r=PlayerNetworkRowAt(i);
        PlayerTextChar(1,4+i,i==w->selected?'>':' ');PlayerTextChar(2,4+i,r->kind?'/':' ');PlayerNetworkPrint(3,4+i,r->label,25);
    }
    if(!w->count)PlayerTextFlash(3,5,PSTR("No matching files"));
    PlayerTextFlash(1,11,PSTR("X: search  L/R: pages"));PlayerTextFlash(1,12,PSTR("A/Y: open  B: parent/back"));
    PlayerTextFlash(1,13,PSTR("SEARCH   PREV    NEXT   BACK"));
    PrintLong(30,10,w->total);
}
static u8 PlayerNetworkDownload(void){
    PlayerNetworkWorkspace *w=player_network_work;u8 *b=w->link.packet+UF_HEADER;uf_put32(b,PlayerNetworkRowAt(w->selected)->id);
    u8 result=PlayerNetworkRequest(UF_OPEN,b,4);if(result)return result;
    if(w->link.length!=10)return UF_BAD_REQUEST;
    b=w->link.packet+UF_HEADER;u16 file=uf_get16(b);u32 size=uf_get32(b+2),expected=uf_get32(b+6);
    if(!file||size<pgm_read_word(&w->config->minimum_size))return UF_BAD_REQUEST;
    if(size>w->capacity)return UF_TOO_LARGE;
    PlayerNetworkMessage(PSTR("Downloading"));
    w->result->dirty=1;PlayerNetworkDownloadStarted();
    PlayerNetworkRow *selected=PlayerNetworkRowAt(w->selected);
    SpiRamWriteFrom(0,0,selected->label,sizeof(selected->label));
    u32 load_base=pgm_read_dword(&w->config->load_base),crc=0xffffffffUL;
    for(u32 offset=0;offset<size;){
        b=w->link.packet+UF_HEADER;uf_put16(b,file);uf_put32(b+2,offset);u8 wanted=size-offset>UF_DATA_MAX?UF_DATA_MAX:size-offset;b[6]=wanted;
        // Explicit offsets make bounded retries safe; each retry has a new request ID.
        for(u8 attempt=0;;attempt++){
            result=PlayerNetworkRequest(UF_READ,b,7);
            if(result!=UF_BAD_CRC||attempt==2)break;
            b=w->link.packet+UF_HEADER;uf_put16(b,file);uf_put32(b+2,offset);b[6]=wanted;
        }
        if(result)return result;
        const u8 *data;u8 count;result=uf_client_read_result(&w->link,file,offset,wanted,&data,&count);
        if(result||count!=wanted)return result?result:UF_BAD_REQUEST;
        u32 address=load_base+offset;SpiRamWriteFrom(address>>16,(u16)address,(void*)data,count);
        for(u8 i=0;i<count;i++)crc=uf_crc32_byte(crc,data[i]);offset+=count;
        if(!(offset&511)){PrintLong(20,6,offset);PrintLong(20,7,size);}
    }
    if((crc^0xffffffffUL)!=expected)return UF_BAD_CRC;
    w->result->size=size;w->result->loaded=1;
    b=w->link.packet+UF_HEADER;uf_put16(b,file);(void)PlayerNetworkRequest(UF_CLOSE,b,2);
    return UF_OK;
}
u8 PlayerNetworkBrowse(void *workspace,const PlayerNetworkConfig *config,u32 capacity,PlayerNetworkResult *output){
    player_network_work=workspace;
    PlayerNetworkWorkspace *w=player_network_work;memset(w,0,sizeof(*w));uf_client_init(&w->link);
    w->config=config;w->capacity=capacity;w->result=output;w->limited=1;
    memset(output,0,sizeof(*output));
    PlayerNetworkMessage(PSTR("Connecting"));
    PlayerNetworkResetESP();UzenetBootReply reply;
    for(u8 i=0;i<8;i++)w->link.packet[i]=pgm_read_byte((const u8*)pgm_read_ptr(&config->rom_id)+i);
    UzenetBootResult boot=UzenetBootIdentify(w->link.packet,0,UZENET_PROBE_MODE_TCP_GAMEPLAY,1800,300,&reply);
    if(boot!=UZENET_BOOT_OK){output->status=boot==UZENET_BOOT_CANCELLED?UF_CANCELLED:UF_UNAVAILABLE;if(boot!=UZENET_BOOT_CANCELLED)PlayerNetworkShowError(UF_UNAVAILABLE);return 0;}
#if PLAYER_NETWORK_BAUD != 9600UL
    boot=UzenetBootSetCurrentBaud(PLAYER_NETWORK_BAUD,12,90);
    if(boot!=UZENET_BOOT_OK){PlayerNetworkResetESP();if(boot!=UZENET_BOOT_CANCELLED)PlayerNetworkShowError(UF_UNAVAILABLE);return 0;}
    w->fast=1;
#endif
    u8 result=PlayerNetworkRequest(UF_HELLO,0,0),loaded=0;
    if(!result && (w->link.length!=3 || w->link.packet[8]<UF_PACKET_MAX ||
        w->link.packet[9]<UF_DATA_MAX || w->link.packet[10]<UF_QUERY_MAX))result=UF_UNSUPPORTED;
    if(!result){u8 *b=w->link.packet+UF_HEADER;const char *mount=pgm_read_ptr(&config->mount);u8 len=strlen_P(mount);memcpy_P(b,mount,len);result=PlayerNetworkRequest(UF_MOUNT,b,len);}
    if(result)goto end;
    result=PlayerNetworkPage();if(result)goto end;
    for(;;){
        PlayerNetworkDraw();WaitVsync(1);
        u8 oldx=sprites[0].x,oldy=sprites[0].y;
        u16 hit=PlayerNetworkPollInput();
        if(!((ReadJoypad(0)|ReadJoypad(1))&MOUSE_SIGNATURE)){sprites[0].x=oldx;sprites[0].y=oldy;}
        if(hit&BTN_UP){if(w->selected)w->selected--;sprites[0].y=(4+w->selected)*8;}
        if(hit&BTN_DOWN){if(w->selected+1<w->count)w->selected++;sprites[0].y=(4+w->selected)*8;}
        u8 row=sprites[0].y/8;if(row>=4&&row<4+w->count)w->selected=row-4;
        u8 click=(hit&(BTN_Y|BTN_A|PLAYER_BTN_MOUSE_LEFT))!=0;
        u8 search=(hit&BTN_X)||(click&&PlayerNetworkButtonHit(1,13,7,1));
        u8 prev=(hit&BTN_SL)||(click&&PlayerNetworkButtonHit(10,13,5,1));
        u8 next=(hit&BTN_SR)||(click&&PlayerNetworkButtonHit(17,13,5,1));
        u8 back=(hit&BTN_B)||(click&&PlayerNetworkButtonHit(24,13,7,1));
        if(search){PlayerNetworkEditSearch();w->offset=0;result=PlayerNetworkPage();}
        else if(prev){w->offset=w->offset<PLAYER_NETWORK_ROWS?0:w->offset-PLAYER_NETWORK_ROWS;result=PlayerNetworkPage();}
        else if(next){if(w->next<w->total){w->offset=w->next;result=PlayerNetworkPage();}}
        else if(back){if(w->depth){w->directory=w->parents[--w->depth];w->offset=0;w->query[0]=0;result=PlayerNetworkPage();}else break;}
        else if(click&&w->count){
            if((hit&PLAYER_BTN_MOUSE_LEFT)&&(row<4||row>=4+w->count))continue;
            PlayerNetworkRow *r=PlayerNetworkRowAt(w->selected);
            if(r->kind){if(w->depth>=6){result=UF_TOO_LARGE;break;}w->parents[w->depth++]=w->directory;w->directory=r->id;w->offset=0;w->query[0]=0;result=PlayerNetworkPage();}
            else{result=PlayerNetworkDownload();loaded=!result;break;}
        }
        if(result)break;
    }
end:
    if(result&&result!=UF_CANCELLED)PlayerNetworkShowError(result);
    if(result==UF_CANCELLED||result==UF_TIMEOUT||result==UF_BAD_CRC){
        // A broken/partial stream should not make cancellation wait on more I/O.
        PlayerNetworkResetESP();output->status=result;return 0;
    }
    player_network_work->cancelled=0;
    if(w->link.mount){w->link.status=UF_OK;(void)PlayerNetworkRequest(UF_UNMOUNT,0,0);}
#if PLAYER_NETWORK_BAUD != 9600UL
    if(w->fast&&UzenetBootRestoreDefaultBaud(12,90)!=UZENET_BOOT_OK)PlayerNetworkResetESP();
#endif
    output->status=result;return loaded;
}
