#ifndef UZENET_BOOT_CLIENT_H
#define UZENET_BOOT_CLIENT_H
#include <stdint.h>

/* UNTool owns Wi-Fi, hostname, PKI, saved SSL passthrough, reconnect policy,
 * and the persistent 9600-baud UART default. Games begin directly on the raw
 * mutually-authenticated TLS stream. */
#define UZENET_BOOT_BAUD                 9600UL
#define UZENET_BOOT_PROBE_BYTES          14u
#define UZENET_BOOT_MAX_RSVP_BYTES       10u
#define UZENET_CMD_ROM_IDENTIFY          0x20u
#define UZENET_CMD_SET_AUTO_FILTER       0x26u
#define UZENET_CMD_CHECK_RSVP            0x35u
#define UZENET_EVT_RSVP_RESULT           0x36u
#define UZENET_CMD_LINK_PING              0x37u
#define UZENET_EVT_LINK_PONG              0x38u
#define UZENET_PROBE_MODE_TCP_GAMEPLAY    0x20u

typedef enum { UZENET_BOOT_OK=0,UZENET_BOOT_NO_LINK,UZENET_BOOT_LINK_FAILED,
    UZENET_BOOT_SEND_FAILED,UZENET_BOOT_BAD_REPLY,UZENET_BOOT_BAUD_FAILED,UZENET_BOOT_CANCELLED } UzenetBootResult;
typedef struct { uint8_t length; uint8_t bytes[UZENET_BOOT_MAX_RSVP_BYTES]; } UzenetBootReply;

int16_t UzenetPlatformUartGet(void);
void UzenetPlatformUartPut(uint8_t byte);
void UzenetPlatformUartReopen(uint32_t baud);
void UzenetPlatformUartFlushRx(void);
void UzenetPlatformWaitFrame(void);
/* Optional cooperative cancel hook; the shared implementation defaults to zero. */
uint8_t UzenetPlatformCancelled(void);

void UzenetBootOpenDefault(void);
/* Send raw LINK_PING and wait for authenticated LINK_PONG. ESP-AT's persisted
 * CIPRECONNINTV performs any reconnect; this function changes no configuration. */
UzenetBootResult UzenetBootWaitForLink(uint16_t timeout_frames);
/* Compatibility name for long-running programs: now simply waits for the
 * firmware-managed saved-link reconnect instead of sending an AT reconnect. */
UzenetBootResult UzenetBootRetriggerLink(uint16_t timeout_frames);
/* LINK_PING/PONG, then the raw 14-byte ROM/RSVP probe on the same TLS stream. */
UzenetBootResult UzenetBootIdentify(const uint8_t rom_id[8],uint16_t auto_filter,
    uint8_t probe_mode,uint16_t send_timeout_frames,uint16_t reply_timeout_frames,UzenetBootReply *reply);
/* Optional high-bandwidth path. The helper guards +++, waits one second, changes
 * only UART_CUR, then uses AT+CIPSEND to resume the same saved SSL passthrough
 * connection and proves it again with LINK_PING/PONG. */
UzenetBootResult UzenetBootSetCurrentBaud(uint32_t baud,uint16_t settle_frames,uint16_t verify_timeout_frames);
UzenetBootResult UzenetBootRestoreDefaultBaud(uint16_t settle_frames,uint16_t verify_timeout_frames);
const char *UzenetBootResultText(UzenetBootResult result);
#endif
