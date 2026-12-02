#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ddraw.h>
#include <cstdio>
#include <array>
#include <cmath>
#include <cstdlib>
#include "t3dlib1.h"
#include "field_dl.h"

using namespace std;

namespace {
// Simulation from T3D/CHAP_04/FIELD_DL.C.
constexpr array<DWORD, 16> palette{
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

constexpr array<Point, 6> outline{{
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
    array<Point, outline.size()> vertices;
    Point center, velocity;
    Matrix rotation;
    DWORD color;

    void initialize()
    {
        color = palette[1 + rand() % 14];
        center = {float(41 + rand() % 599), float(41 + rand() % 439)};
        velocity = {float(-10 + rand() % 20), float(-10 + rand() % 20)};
        const float angle = float(-50 + rand() % 100) / 100;
        const float c = cos(angle), s = sin(angle);
        rotation = {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
        const float scale = float(rand() % 30) / 10;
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

array<Asteroid, 10> asteroids{};
} // namespace

bool Game_Init()
{
    Open_Error_File("field_dl_error.txt");
    if (!DDraw_Init(FIELD_WIDTH, FIELD_HEIGHT, FIELD_BPP, 1))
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
