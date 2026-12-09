/* SPDX-License-Identifier: GPL-3.0-or-later; exactly 24 cycles, including empty RX. */
#if UART != 0
	; Exactly 24 cycles on both paths, replacing the old 24-cycle padding.
	; One <=96-byte service response is outstanding; the 128-byte ring fits it.
	lds r16,_SFR_MEM_ADDR(UCSR0A) ; 2
	sbrs r16,RXC0              ; 1 empty / 2 ready
	rjmp uart_rx_empty         ; 2
	lds r18,_SFR_MEM_ADDR(UDR0) ; 2
	lds r16,uart_rx_head       ; 2
	ldi ZL,lo8(uart_rx_buf)    ; 1
	ldi ZH,hi8(uart_rx_buf)    ; 1
	clr r17                   ; 1 (r1 need not be zero inside this ISR)
	add ZL,r16                ; 1
	adc ZH,r17                ; 1
	st Z,r18                  ; 2
	inc r16                   ; 1
	andi r16,UART_RX_BUFFER_SIZE-1 ; 1
	sts uart_rx_head,r16       ; 2 => 19 so far
	nop
	nop
	nop
	rjmp uart_rx_done         ; 2 => 24
uart_rx_empty:                 ; 5 so far
	ldi r16,6                 ; 1
1:  dec r16                   ; 6*(1+2)-1 => 17
	brne 1b
	nop                       ; 5+1+17+1 => 24
uart_rx_done:
#else
	ldi ZL,8
1:  dec ZL
	brne 1b
#endif
