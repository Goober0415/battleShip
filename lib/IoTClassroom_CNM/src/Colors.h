/* 
 * Project: colors.h
 * Description: Header file for color mapping
 * Brian Rashap
 * 10-Feb-2020
 */

#ifndef _COLORS_H_
#define _COLORS_H_

const int black = 0x000000;
const int white = 0xFFFFFF;
const int red = 0xFF0000;
const int lime = 0x00FF00;
const int blue = 0x0000FF;
const int yellow = 0xFFFF00;
const int cyan = 0x00FFFF;
const int magenta = 0xFF00FF;
const int silver = 0xC0C0C0;
const int gray = 0x808080;
const int maroon = 0x800000;
const int olive = 0x808000;
const int green = 0x008000;
const int purple = 0x800080;
const int teal = 0x008080;
const int navy = 0x000080;
const int orange = 0xFFA500;
const int indigo = 0x4B0082;
const int violet = 0x9400D3;
const int maize = 0xF2C649;
const int pink = 0xFFC0CB;
const int turquoise = 0x40E0D0;
const int carrot = 0xED9121;
const int chocolate = 0xD2691E;
const int salmon = 0xC67171;
const int tomato = 0xFF6347;

const int rainbow[] = {red, orange, yellow, green, blue, indigo,violet};


// ---------- Colors ----------
const uint32_t COLOR_HIT    = 0xFF0000;   // red
const uint32_t COLOR_MISS   = 0x202020;   // dim white
const uint32_t COLOR_CURSOR = 0xFFFFFF;   // white
const uint32_t COLOR_PLACED = 0x002000;   // dim green (placement only)
const uint32_t COLOR_OVER   = 0xFFFF00;   // yellow: cursor on a placed ship

#endif // _COLORS_H_

