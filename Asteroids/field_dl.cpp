// Window and message loop adapted from portable/ch01/Raiders3D/raiders3d.cpp.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <ddraw.h>
#include <cstdio>
#include <array>
#include <cmath>
#include <cstdlib>
#include "t3dlib1.h"

#define WINDOW_CLASS_NAME "FieldDL_DX7"
#define WINDOW_TITLE "FIELD_DL - DirectDraw 7"
#define WINDOW_WIDTH 640
#define WINDOW_HEIGHT 480
#define WINDOW_BPP 32

#ifndef WINDOWED_APP
#define WINDOWED_APP 0
#endif

HWND main_window_handle = nullptr;
HINSTANCE main_instance = nullptr;

namespace {
// Simulation from T3D/CHAP_04/FIELD_DL.C.
constexpr std::array<DWORD, 16> palette{
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
    0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
    0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
};

struct Point { float x, y; };
struct Matrix {
    float m[3][3];
    Point apply(Point p) const
    {
        return {p.x*m[0][0] + p.y*m[1][0] + m[2][0],
                p.x*m[0][1] + p.y*m[1][1] + m[2][1]};
    }
};

constexpr std::array<Point, 6> outline{{
    {4.0f, 3.5f}, {8.5f, -3.0f}, {6.0f, -5.0f},
    {2.0f, -3.0f}, {-4.0f, -6.0f}, {-3.5f, 5.5f}
}};

void advance(float& position, float& velocity, float limit)
{
    position += velocity;
    if (position < 40 || position > limit) {
        velocity = -velocity;
        position += velocity;
    }
}

struct Asteroid {
    std::array<Point, outline.size()> vertices;
    Point center, velocity;
    Matrix rotation;
    DWORD color;

    void initialize()
    {
        color = palette[1 + std::rand() % 14];
        center = {float(41 + std::rand() % 599), float(41 + std::rand() % 439)};
        velocity = {float(-10 + std::rand() % 20), float(-10 + std::rand() % 20)};
        const float angle = float(-50 + std::rand() % 100) / 100;
        const float c = std::cos(angle), s = std::sin(angle);
        rotation = {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
        const float scale = float(std::rand() % 30) / 10;
        const Matrix scaling{{{scale, 0, 0}, {0, scale, 0}, {0, 0, 1}}};
        for (size_t i = 0; i < vertices.size(); ++i)
            vertices[i] = scaling.apply(outline[i]);
    }

    void step()
    {
        for (auto& vertex : vertices)
            vertex = rotation.apply(vertex);
        advance(center.x, velocity.x, 600);
        advance(center.y, velocity.y, 440);
    }
};

std::array<Asteroid, 10> asteroids{};

bool Game_Init()
{
    Open_Error_File("field_dl_error.txt");
    if (!DDraw_Init(WINDOW_WIDTH, WINDOW_HEIGHT, WINDOW_BPP, 1))
        return false;

    for (auto& asteroid : asteroids) {
        asteroid.initialize();
        const DWORD rgb = asteroid.color;
        asteroid.color = DDraw_RGB32(BYTE(rgb >> 16), BYTE(rgb >> 8), BYTE(rgb));
    }
    return true;
}

void Game_Shutdown()
{
    DDraw_Shutdown();
    Close_Error_File();
}

void Game_Main()
{
    Start_Clock();
    if (lpddsprimary->IsLost() == DDERR_SURFACELOST ||
        lpddsback->IsLost() == DDERR_SURFACELOST) {
        if (FAILED(lpdd->RestoreAllSurfaces())) {
            Wait_Clock(30);
            return;
        }
    }

    if (DDraw_Fill_Surface(lpddsback, 0)) {
        if (UCHAR* pixels = DDraw_Lock_Back_Surface()) {
            for (auto& asteroid : asteroids) {
                asteroid.step();
                Point previous = asteroid.vertices.back();
                for (Point next : asteroid.vertices) {
                    Draw_Clip_Line32(int(asteroid.center.x + previous.x),
                                     int(asteroid.center.y + previous.y),
                                     int(asteroid.center.x + next.x),
                                     int(asteroid.center.y + next.y),
                                     asteroid.color, pixels, back_lpitch);
                    previous = next;
                }
            }
            DDraw_Unlock_Back_Surface();
            DDraw_Flip();
        }
    }

    Wait_Clock(30);
}
} // namespace

static const wchar_t fullscreen_display[] = LR"(\\.\DISPLAY2)";

static BOOL CALLBACK FindFullscreenMonitor(HMONITOR handle, HDC, LPRECT, LPARAM context)
{
    MONITORINFOEXW info = {};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(handle, &info) &&
        lstrcmpiW(info.szDevice, fullscreen_display) == 0)
        {
        *reinterpret_cast<HMONITOR*>(context) = handle;
        return FALSE;
        }
    return TRUE;
}

LRESULT CALLBACK WindowProc(HWND hwnd,
						    UINT msg,
                            WPARAM wparam,
                            LPARAM lparam)
{
// this is the main message handler of the system
PAINTSTRUCT	ps;		   // used in WM_PAINT
HDC			hdc;	   // handle to a device context

// what is the message
switch(msg)
	{
    case WM_KEYDOWN:
        PostMessage(hwnd, WM_CLOSE, 0, 0);
        return 0;

    case WM_SETCURSOR:
        if (!WINDOWED_APP && LOWORD(lparam) == HTCLIENT)
            {
            SetCursor(nullptr);
            return TRUE;
            }
        break;

    case WM_CREATE:
        {
		// do initialization stuff here
		return(0);
		} break;

    case WM_PAINT:
         {
         // start painting
         hdc = BeginPaint(hwnd,&ps);

         // end painting
         EndPaint(hwnd,&ps);
         return(0);
        } break;

	case WM_DESTROY:
		{
		// kill the application
		PostQuitMessage(0);
		return(0);
		} break;

	default:break;

    } // end switch

// process any messages that we didn't take care of
return (DefWindowProc(hwnd, msg, wparam, lparam));

} // end WinProc

// WINMAIN ////////////////////////////////////////////////

int WINAPI WinMain(
    _In_ HINSTANCE hinstance,
    _In_opt_ HINSTANCE hprevinstance,
    _In_ LPSTR lpcmdline,
    _In_ int ncmdshow)
{
// this is the winmain function

WNDCLASS winclass;	// this will hold the class we create
HWND	 hwnd;		// generic window handle
MSG		 msg = {};		// generic message
//HDC      hdc;       // generic dc
//PAINTSTRUCT ps;     // generic paintstruct

// first fill in the window class stucture
winclass.style			= CS_DBLCLKS | CS_OWNDC |
                          CS_HREDRAW | CS_VREDRAW;
winclass.lpfnWndProc	= WindowProc;
winclass.cbClsExtra		= 0;
winclass.cbWndExtra		= 0;
winclass.hInstance		= hinstance;
winclass.hIcon			= LoadIcon(NULL, IDI_APPLICATION);
winclass.hCursor		= LoadCursor(NULL, IDC_ARROW);
winclass.hbrBackground	= (HBRUSH)GetStockObject(BLACK_BRUSH);
winclass.lpszMenuName	= NULL;
winclass.lpszClassName	= WINDOW_CLASS_NAME;

// register the window class
if (!RegisterClass(&winclass))
	return(0);

// create the window, note the test to see if WINDOWED_APP is
// true to select the appropriate window flags
if (!(hwnd = CreateWindow(WINDOW_CLASS_NAME, // class
						  WINDOW_TITLE,	 // title
						  (WINDOWED_APP ? (WS_OVERLAPPED | WS_SYSMENU | WS_CAPTION) : (WS_POPUP)),
					 	  0,0,	   // x,y
						  WINDOW_WIDTH,  // width
                          WINDOW_HEIGHT, // height
						  NULL,	   // handle to parent
						  NULL,	   // handle to menu
						  hinstance,// instance
						  NULL)))	// creation parms
return(0);

// save the window handle and instance in a global
main_window_handle = hwnd;
main_instance      = hinstance;

// resize the window so that client is really width x height
if (WINDOWED_APP)
{
// now resize the window, so the client area is the actual size requested
// since there may be borders and controls if this is going to be a windowed app
// if the app is not windowed then it won't matter
RECT window_rect = {0,0,WINDOW_WIDTH,WINDOW_HEIGHT};

// make the call to adjust window_rect
AdjustWindowRectEx(&window_rect,
     GetWindowStyle(main_window_handle),
     GetMenu(main_window_handle) != NULL,
     GetWindowExStyle(main_window_handle));

// now resize the window with a call to MoveWindow()
MoveWindow(main_window_handle,
           0, // x position
           0, // y position
           window_rect.right - window_rect.left, // width
           window_rect.bottom - window_rect.top, // height
           FALSE);

// show the window, so there's no garbage on first render
} // end if windowed
else
{
    HMONITOR target = nullptr;
    EnumDisplayMonitors(nullptr, nullptr, FindFullscreenMonitor, reinterpret_cast<LPARAM>(&target));
    if (!target)
        target = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);

    MONITORINFO monitor = {};
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfo(target, &monitor))
        SetWindowPos(hwnd, nullptr, monitor.rcMonitor.left, monitor.rcMonitor.top,
                     monitor.rcMonitor.right - monitor.rcMonitor.left,
                     monitor.rcMonitor.bottom - monitor.rcMonitor.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
}

ShowWindow(main_window_handle, ncmdshow);

// perform all game console specific initialization
if (!Game_Init())
    {
    MessageBox(hwnd, "Could not initialize DirectDraw 7.", WINDOW_TITLE, MB_OK | MB_ICONERROR);
    Game_Shutdown();
    DestroyWindow(hwnd);
    return 1;
    }



// enter main event loop
while(1)
	{
	while (PeekMessage(&msg,NULL,0,0,PM_REMOVE))
		{
		// test if this is a quit
        if (msg.message == WM_QUIT)
           break;

		// translate any accelerator keys
		TranslateMessage(&msg);

		// send the message to the window proc
		DispatchMessage(&msg);
		} // end message loop

    if (msg.message == WM_QUIT)
        break;

    // main game processing goes here
    if (GetForegroundWindow() == hwnd && !IsIconic(hwnd))
        Game_Main();
    else
        WaitMessage();

	} // end while

// shutdown game and release all resources
Game_Shutdown();


// return to Windows like this
return static_cast<int>(msg.wParam);

} // end WinMain
