#pragma once
#include <windows.h>

extern UCHAR* back_buffer;
extern int back_lpitch;

bool InitializeFrameOutput(HWND window, int width, int height);
void ClearFrame();
void DrawFrameText(const char* text, int x, int y, COLORREF color);
bool PresentFrame();
void ShutdownFrameOutput();
