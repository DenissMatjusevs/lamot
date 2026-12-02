// Window and message loop adapted from portable/ch01/Raiders3D/raiders3d.cpp.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include "field_dl.h"

#define WINDOW_CLASS_NAME "FieldDL_DX7"
#define WINDOW_TITLE "FIELD_DL - DirectDraw 7"

#ifndef WINDOWED_APP
#define WINDOWED_APP 0
#endif

HWND main_window_handle = nullptr;
HINSTANCE main_instance = nullptr;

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

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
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
						      FIELD_WIDTH,  // width
                              FIELD_HEIGHT, // height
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
    RECT window_rect = {0,0,FIELD_WIDTH,FIELD_HEIGHT};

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
        MessageBox(hwnd, "Could not initialize Asteroids. Check asteroids.pal and field_dl_error.txt.", WINDOW_TITLE, MB_OK | MB_ICONERROR);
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
