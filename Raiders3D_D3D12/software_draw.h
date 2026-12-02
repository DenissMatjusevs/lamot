#pragma once
#include <windows.h>
#include <cstdio>

#define KEY_DOWN(key) ((GetAsyncKeyState(key) & 0x8000) != 0)

extern int min_clip_x, min_clip_y, max_clip_x, max_clip_y;

USHORT RGB16Bit565(int r, int g, int b);
DWORD Get_Clock();
DWORD Start_Clock();
DWORD Wait_Clock(DWORD count);
int Draw_Clip_Line16(int x0, int y0, int x1, int y1, int color, UCHAR* dest_buffer, int lpitch);
bool Open_Error_File(const char* filename);
void Close_Error_File();
void Write_Error(const char* format, ...);
