# FIELD_DL on the Raiders3D DirectDraw 7 framework

The Win32 window and message loop come from portable/ch01/Raiders3D.
The project builds that same t3dlib1.cpp directly. Game_Init, Game_Main,
and Game_Shutdown run the FIELD_DL asteroid simulation using the shared
DirectDraw back buffer, line rasterizer, presentation, and frame timing.

The simulation uses the original six vertices, 3 × 3 matrices, and
bounce limits in a 640 × 480 buffer. The default borderless mode follows
Raiders3D's DISPLAY2 preference and falls back to the nearest monitor.
Press any key while the demo has focus to exit.

Build with Visual Studio 2022 and the Windows SDK, from this directory:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Release
.\build\Release\FieldDL_DX7.exe
```

Pass -DFIELD_DL_WINDOWED=ON to CMake for the 640 × 480 window.
