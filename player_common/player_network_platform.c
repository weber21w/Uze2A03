/* SPDX-License-Identifier: GPL-3.0-or-later; saved Uzenet UART adapter. */
#include <avr/io.h>
#include <uzebox.h>
#include "uzenet_boot_client.h"
int16_t UzenetPlatformUartGet(void){return UartReadChar();}
void UzenetPlatformUartPut(uint8_t byte){while(!(UCSR0A&_BV(UDRE0))){} UDR0=byte;}
void UzenetPlatformUartReopen(uint32_t baud){
    UCSR0B=0;UCSR0A=_BV(U2X0)|_BV(TXC0);
    uint16_t divider=(F_CPU+4UL*baud)/(8UL*baud)-1;
    UBRR0H=divider>>8;UBRR0L=divider;UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    InitUartRxBuffer();InitUartTxBuffer();UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
void UzenetPlatformUartFlushRx(void){InitUartRxBuffer();while(UCSR0A&_BV(RXC0)){volatile uint8_t ignored=UDR0;(void)ignored;}}
extern void PlayerNetworkWaitFrame(void);
void UzenetPlatformWaitFrame(void){PlayerNetworkWaitFrame();}
