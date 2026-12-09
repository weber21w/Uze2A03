/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UZE_PLAYER_TEXT_H
#define UZE_PLAYER_TEXT_H
#include <uzebox.h>
#include <avr/pgmspace.h>
static inline void PlayerTextChar(u8 x, u8 y, char c){
    if(c < 32 || (u8)c > 126) c = '?';
    if(c >= 'a' && c <= 'z') c -= 32;
    SetTile(x, y, (u8)(c - 32));
}
static inline void PlayerTextRam(u8 x, u8 y, const char *s, u8 width){
    while(*s && width--) PlayerTextChar(x++, y, *s++);
}
static inline void PlayerTextFlash(u8 x, u8 y, const char *s){
    char c;
    while((c = pgm_read_byte(s++)) != 0) PlayerTextChar(x++, y, c);
}
#endif
