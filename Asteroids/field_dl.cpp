#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ddraw.h>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <string>
#include "t3dlib1.h"
#include "field_dl.h"

using namespace std;

static VERTEX2DF transform_vertex(VERTEX2DF vertex, MATRIX3X3& matrix)
{
    MATRIX1X3 input = { {{vertex.x, vertex.y, 1.0f}} };
    MATRIX1X3 output;

    Mat_Mul_1X3_3X3(&input, &matrix, &output);

    return { output.M[0], output.M[1] };
}

const int NUM_ASTEROIDS = 5;
const int NUM_VERTICES = 6;
const VERTEX2DF asteroid_outline[NUM_VERTICES] = {
    {8.0f, 7.0f}, 
    {17.0f, -6.0f}, 
    {12.0f, -10.0f},
    {4.0f, -6.0f}, 
    {-8.0f, -12.0f}, 
    {-7.0f, 11.0f}
};

static void advance_axis(float& position, float& velocity, float limit)
{
    position += velocity;
    if (position < 40 || position > limit) {
        velocity = -velocity;
        position += velocity;
    }
}

struct Asteroid {
    VERTEX2DF vertices[NUM_VERTICES];
    VERTEX2DF center, velocity;
    MATRIX3X3 rotation, scaling;
    DWORD color;

    void initialize()
    {
        const auto& entry = palette[1 + rand() % 14];
        color = DDraw_RGB32(entry.peRed, entry.peGreen, entry.peBlue);

        center = {
            float(RAND_RANGE(41, 600)),
            float(RAND_RANGE(41, 440))
        };
        velocity = { 
            float(RAND_RANGE(1, 1)), 
            float(RAND_RANGE(1, 1)) 
        };

        const int angle_deg = RAND_RANGE(-5, 5);
        const float angle_rad = float(DEG_TO_RAD(angle_deg));
        const float c = cos(angle_rad);
        const float s = sin(angle_rad);
        rotation = {{
            {
                {c, -s, 0},
                {s, c, 0},
                {0, 0, 1}
            }
        }};

        const float scale = RAND_RANGE(10, 30) / 10.0f;
        scaling = {{
            {
                {scale, 0, 0},
                {0, scale, 0},
                {0, 0, 1}
            }
        }};
        for (size_t i = 0; i < NUM_VERTICES; ++i)
            vertices[i] = transform_vertex(asteroid_outline[i], scaling);
    }

    void step()
    {
        for (auto& vertex : vertices)
            vertex = transform_vertex(vertex, rotation);
        advance_axis(center.x, velocity.x, 600);
        advance_axis(center.y, velocity.y, 440);
    }
};

Asteroid asteroids[NUM_ASTEROIDS];

bool Game_Init()
{
    Open_Error_File("field_dl_error.txt");

    char executablePath[MAX_PATH];
    const DWORD length = GetModuleFileNameA(nullptr, executablePath, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        Write_Error("Could not locate asteroids.pal beside the executable.\n");
        return false;
    }
    const string executable(executablePath, length);
    const string palettePath = executable.substr(0, executable.find_last_of("\\/") + 1) + "asteroids.pal";
    if (!Load_Palette_From_File(palettePath.c_str(), palette)) {
        Write_Error("Could not load palette: %s\n", palettePath.c_str());
        return false;
    }
    if (!DDraw_Init(FIELD_WIDTH, FIELD_HEIGHT, FIELD_BPP, 1))
        return false;

    for (auto& asteroid : asteroids)
        asteroid.initialize();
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
                VERTEX2DF previous = asteroid.vertices[NUM_VERTICES - 1];
                for (VERTEX2DF next : asteroid.vertices) {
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
