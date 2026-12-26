#include "activities/puzzle3d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "activities/puzzle.h"
#include "engine/debug.h"
#include "engine/draw.h"
#include "engine/macros.h"
#include "engine/scene.h"
#include "engine/types.h"
#include "engine/windraw.h"

#define FIXED_ONE 65536.0f
#define DEGREES_TO_RADIANS 0.01745329238474369f
#define PI 3.14159274f
#define GREEN_MASK_555 0x3e0
#define NO_TINT ((short)-1)
#define BOUNDS_LIMIT 1.0e30f
#define BOX_VERTICES 26
#define BOX_FACES 12
#define BOX_SIDES 6

#define SWAP(a, b) ((a) ^= (b), (b) ^= (a), (a) ^= (b))

typedef struct {
    Vector3 position;
    float u;
    float v;
    float envU;
    float envV;
} ScreenVertex;

static int tangentsReady;
static unsigned char *shadowMask;
static Vector3 cameraPosition;
static float projectionY;
static float projectionX;

int PUZZLE3D_color;
Vector2 *PUZZLE3D_triangleCorners[3];
int PUZZLE3D_trianglePitch;
int PUZZLE3D_triangleHeight;
unsigned char *PUZZLE3D_trianglePixels;
int PUZZLE3D_pitch;
int PUZZLE3D_height;
char PUZZLE3D_textureShift;
int PUZZLE3D_width;

static int puzzle3d_Multiply14(int first, int second);
static void puzzle3d_ComputeTangents(Spline *spline);
static void puzzle3d_ComputeTangent(Spline *spline, SplineKey *previous, SplineKey *key, SplineKey *next);
static void puzzle3d_FirstTangent(SplineKey *first, SplineKey *second, SplineKey *third);
static void puzzle3d_LastTangent(SplineKey *third, SplineKey *second, SplineKey *last);
static void puzzle3d_StartLine(SplineKey *first, SplineKey *second);
static void puzzle3d_EndLine(SplineKey *first, SplineKey *second);
static void puzzle3d_ComputeNormals(Object3d *object);
static void puzzle3d_Center(Object3d *object);
static void puzzle3d_MapSphere(Vertex *vertex, float width, float height);
static void puzzle3d_TransformVertex(Vertex *vertex, float matrix[4][4], float rotation[4][4]);
static void puzzle3d_TransformNormal(Face *face, float rotation[4][4]);
static Unrounded puzzle3d_Project(Vector3 *point, Vector3 *screen);
static void puzzle3d_ProjectVertex(Vertex *vertex);
static int puzzle3d_IsOnScreen(Vector3 *screen, int margin);
static void puzzle3d_SortFaces(Face **faces, int first, int last);
static void puzzle3d_DrawFace(Face *face, unsigned short *pixels);
static int puzzle3d_IsFrontFacing(ScreenVertex *triangle);
static void puzzle3d_DrawSide(Face *face, ScreenVertex *triangle, unsigned short *pixels, char side);
static void puzzle3d_FillRows(int y, unsigned int rows, double *left, float leftStep, double *right, float rightStep);

#define SHADOW_LEFT_EDGE() \
    count1 = PUZZLE_FixedCeil(y2) - PUZZLE_FixedCeil(y1); \
    if (count1 > 0) { \
        if (count1 == 1) \
            slope1 = puzzle3d_Multiply14(x2 - x1, 0x40000000 / (y2 - y1 ? y2 - y1 : 1)); \
        else \
            slope1 = PUZZLE_FixedDiv(x2 - x1, y2 - y1); \
        left = x1 + PUZZLE_FixedMul(slope1, (PUZZLE_FixedCeil(y1) << 16) - y1); \
    }

#define SHADOW_RIGHT_EDGE() \
    count2 = PUZZLE_FixedCeil(y1) - PUZZLE_FixedCeil(y2); \
    if (count2 > 0) { \
        if (count2 == 1) \
            slope2 = puzzle3d_Multiply14(x1 - x2, 0x40000000 / (y1 - y2 ? y1 - y2 : 1)); \
        else \
            slope2 = PUZZLE_FixedDiv(x1 - x2, y1 - y2); \
        right = x2 + PUZZLE_FixedMul(slope2, (PUZZLE_FixedCeil(y2) << 16) - y2); \
    }

/* the shadow mask has half the resolution of the screen */
static void puzzle3d_FillShadow(ScreenVertex *triangle, unsigned char shade, unsigned char *mask)
{
    int x0 = (int)((triangle[0].position.x * 0.5f) * FIXED_ONE);
    int y0 = (int)((triangle[0].position.y * 0.5f) * FIXED_ONE);
    int x1 = (int)((triangle[1].position.x * 0.5f) * FIXED_ONE);
    int y1 = (int)((triangle[1].position.y * 0.5f) * FIXED_ONE);
    int x2 = (int)((triangle[2].position.x * 0.5f) * FIXED_ONE);
    int y2 = (int)((triangle[2].position.y * 0.5f) * FIXED_ONE);
    int slope1;
    int slope2;
    int count1;
    int count2;
    int left;
    int right;
    int rows;
    unsigned char *row;

    if (y0 > y1) {
        SWAP(x0, x1);
        SWAP(y0, y1);
    }
    if (y1 > y2) {
        SWAP(x1, x2);
        SWAP(y1, y2);
    }
    if (y1 < y0) {
        SWAP(x1, x0);
        SWAP(y1, y0);
    }
    count1 = PUZZLE_FixedCeil(y1) - PUZZLE_FixedCeil(y0);
    if (count1 == 1)
        slope1 = puzzle3d_Multiply14(x1 - x0, 0x40000000 / (y1 - y0));
    else
        slope1 = PUZZLE_FixedDiv(x1 - x0, y1 - y0);
    left = x0 + PUZZLE_FixedMul(slope1, (PUZZLE_FixedCeil(y0) << 16) - y0);
    count2 = PUZZLE_FixedCeil(y2) - PUZZLE_FixedCeil(y0);
    if (count2 == 1)
        slope2 = puzzle3d_Multiply14(x2 - x0, 0x40000000 / (y2 - y0));
    else
        slope2 = PUZZLE_FixedDiv(x2 - x0, y2 - y0);
    right = x0 + PUZZLE_FixedMul(slope2, (PUZZLE_FixedCeil(y0) << 16) - y0);
    rows = PUZZLE_FixedCeil(y2) - PUZZLE_FixedCeil(y0);
    if (slope1 > slope2) {
        SWAP(slope1, slope2);
        count2 = count1;
        SWAP(left, right);
        SWAP(x1, x2);
        SWAP(y1, y2);
    }
    count1 = PUZZLE_FixedCeil(y1) - PUZZLE_FixedCeil(y0);
    if (count1 <= 0) {
        SHADOW_LEFT_EDGE()
    }
    if (count2 <= 0) {
        SHADOW_RIGHT_EDGE()
    }
    row = mask + PUZZLE_FixedCeil(y0) * (PUZZLE3D_width >> 1);
    while (rows-- > 0) {
        int start = PUZZLE_FixedCeil(left);
        int end = PUZZLE_FixedCeil(right);

        if (start < end)
            memset(row + start, shade, end - start);
        if (count1-- > 1) {
            left += slope1;
        } else {
            SHADOW_LEFT_EDGE()
        }
        if (count2-- > 1) {
            right += slope2;
        } else {
            SHADOW_RIGHT_EDGE()
        }
        row += PUZZLE3D_width >> 1;
    }
}

static int puzzle3d_Multiply14(int first, int second)
{
    return (int)(((int64_t)first * second) >> 14);
}

static void puzzle3d_FillFlat(ScreenVertex *triangle, int color, unsigned short *pixels)
{
    int x0 = (int)(triangle[0].position.x * FIXED_ONE);
    int y0 = (int)(triangle[0].position.y * FIXED_ONE);
    int x1 = (int)(triangle[1].position.x * FIXED_ONE);
    int y1 = (int)(triangle[1].position.y * FIXED_ONE);
    int x2 = (int)(triangle[2].position.x * FIXED_ONE);
    int y2 = (int)(triangle[2].position.y * FIXED_ONE);
    int slope1;
    int slope2;
    int count1;
    int count2;
    int left;
    int right;
    int rows;
    unsigned char *row;

    if (y0 > y1) {
        SWAP(x0, x1);
        SWAP(y0, y1);
    }
    if (y1 > y2) {
        SWAP(x1, x2);
        SWAP(y1, y2);
    }
    if (y1 < y0) {
        SWAP(x1, x0);
        SWAP(y1, y0);
    }
    count1 = PUZZLE_FixedCeil(y1) - PUZZLE_FixedCeil(y0);
    if (count1 == 1)
        slope1 = puzzle3d_Multiply14(x1 - x0, 0x40000000 / (y1 - y0));
    else
        slope1 = PUZZLE_FixedDiv(x1 - x0, y1 - y0);
    left = x0 + PUZZLE_FixedMul(slope1, (PUZZLE_FixedCeil(y0) << 16) - y0);
    count2 = PUZZLE_FixedCeil(y2) - PUZZLE_FixedCeil(y0);
    if (count2 == 1)
        slope2 = puzzle3d_Multiply14(x2 - x0, 0x40000000 / (y2 - y0));
    else
        slope2 = PUZZLE_FixedDiv(x2 - x0, y2 - y0);
    right = x0 + PUZZLE_FixedMul(slope2, (PUZZLE_FixedCeil(y0) << 16) - y0);
    rows = PUZZLE_FixedCeil(y2) - PUZZLE_FixedCeil(y0);
    if (slope1 > slope2) {
        SWAP(slope1, slope2);
        count2 = count1;
        SWAP(left, right);
        SWAP(x1, x2);
        SWAP(y1, y2);
    }
    count1 = PUZZLE_FixedCeil(y1) - PUZZLE_FixedCeil(y0);
    if (count1 <= 0) {
        SHADOW_LEFT_EDGE()
    }
    if (count2 <= 0) {
        SHADOW_RIGHT_EDGE()
    }
    row = (unsigned char *)pixels + PUZZLE_FixedCeil(y0) * PUZZLE3D_pitch;
    while (rows-- > 0) {
        int start = PUZZLE_FixedCeil(left);
        int end = PUZZLE_FixedCeil(right);

        if (start < end) {
            unsigned short *pixel = (unsigned short *)row + start;

            do
                *pixel++ = (unsigned short)color;
            while (++start < end);
        }
        if (count1-- > 1) {
            left += slope1;
        } else {
            SHADOW_LEFT_EDGE()
        }
        if (count2-- > 1) {
            right += slope2;
        } else {
            SHADOW_RIGHT_EDGE()
        }
        row += PUZZLE3D_pitch;
    }
}

#define TEXTURE_AT(map, u, v) ((map)[((((v) >> 16) & mask) << PUZZLE3D_textureShift) + (((u) >> 16) & mask)])
#define HALF_BRIGHT(color) (((color) >> 1) & 0x7bef)

#define LEFT_EDGE() \
    count1 = PUZZLE_FixedCeil(y2) - PUZZLE_FixedCeil(y1); \
    if (count1 > 0) { \
        int frac; \
\
        if (count1 == 1) { \
            int inverse = 0x40000000 / (y2 - y1 ? y2 - y1 : 1); \
\
            slope1 = puzzle3d_Multiply14(x2 - x1, inverse); \
            stepU = puzzle3d_Multiply14(u2 - u1, inverse); \
            stepV = puzzle3d_Multiply14(v2 - v1, inverse); \
            if (envmap) { \
                stepEnvU = puzzle3d_Multiply14(envU2 - envU1, inverse); \
                stepEnvV = puzzle3d_Multiply14(envV2 - envV1, inverse); \
            } \
        } else { \
            int height = y2 - y1; \
\
            slope1 = PUZZLE_FixedDiv(x2 - x1, height); \
            stepU = PUZZLE_FixedDiv(u2 - u1, height); \
            stepV = PUZZLE_FixedDiv(v2 - v1, height); \
            if (envmap) { \
                stepEnvU = PUZZLE_FixedDiv(envU2 - envU1, height); \
                stepEnvV = PUZZLE_FixedDiv(envV2 - envV1, height); \
            } \
        } \
        frac = (PUZZLE_FixedCeil(y1) << 16) - y1; \
        left = x1 + PUZZLE_FixedMul(slope1, frac); \
        u = u1 + PUZZLE_FixedMul(stepU, frac); \
        v = v1 + PUZZLE_FixedMul(stepV, frac); \
        if (envmap) { \
            envU = envU1 + PUZZLE_FixedMul(stepEnvU, frac); \
            envV = envV1 + PUZZLE_FixedMul(stepEnvV, frac); \
        } \
    }

#define RIGHT_EDGE() \
    count2 = PUZZLE_FixedCeil(y1) - PUZZLE_FixedCeil(y2); \
    if (count2 > 0) { \
        if (count2 == 1) \
            slope2 = puzzle3d_Multiply14(x1 - x2, 0x40000000 / (y1 - y2 ? y1 - y2 : 1)); \
        else \
            slope2 = PUZZLE_FixedDiv(x1 - x2, y1 - y2); \
        right = x2 + PUZZLE_FixedMul(slope2, (PUZZLE_FixedCeil(y2) << 16) - y2); \
    }

static void puzzle3d_FillTextured(ScreenVertex *triangle, unsigned short *texture, unsigned short *envmap,
    unsigned short *pixels, int dimmed, short tint)
{
    int x0 = (int)(triangle[0].position.x * FIXED_ONE);
    int y0 = (int)(triangle[0].position.y * FIXED_ONE);
    int x1 = (int)(triangle[1].position.x * FIXED_ONE);
    int y1 = (int)(triangle[1].position.y * FIXED_ONE);
    int x2 = (int)(triangle[2].position.x * FIXED_ONE);
    int y2 = (int)(triangle[2].position.y * FIXED_ONE);
    float height12 = (float)((y1 - y2) * (1.0 / 65536));
    float height02 = (float)((y0 - y2) * (1.0 / 65536));
    double determinant = (x0 - x2) * (1.0 / 65536) * height12 - (x1 - x2) * (1.0 / 65536) * height02;
    double inverseDeterminant;
    int mask;
    int u0, v0, u1, v1, u2, v2;
    int envU0, envV0, envU1, envV1, envU2, envV2;
    int stepX, stepY, envStepX, envStepY;
    int slope1;
    int slope2;
    int count1;
    int count2;
    int left;
    int right;
    int rows;
    int u, v, envU, envV;
    int stepU, stepV, stepEnvU, stepEnvV;
    int frac;
    unsigned char *row;

    if (determinant == 0.0f)
        return;
    inverseDeterminant = 1.0f / determinant;
    mask = (1 << PUZZLE3D_textureShift) - 1;
    u0 = (int)triangle[0].u;
    v0 = (int)triangle[0].v;
    u1 = (int)triangle[1].u;
    v1 = (int)triangle[1].v;
    u2 = (int)triangle[2].u;
    v2 = (int)triangle[2].v;
    if (envmap) {
        envU0 = (int)triangle[0].envU;
        envV0 = (int)triangle[0].envV;
        envU1 = (int)triangle[1].envU;
        envV1 = (int)triangle[1].envV;
        envU2 = (int)triangle[2].envU;
        envV2 = (int)triangle[2].envV;
    }
    stepX = (int)(int64_t)(((u0 - u2) * height12 - (u1 - u2) * height02) * inverseDeterminant);
    stepY = (int)(int64_t)(((v0 - v2) * height12 - (v1 - v2) * height02) * inverseDeterminant);
    if (envmap) {
        envStepX = (int)(int64_t)(((envU0 - envU2) * height12 - (envU1 - envU2) * height02) * inverseDeterminant);
        envStepY = (int)(int64_t)(((envV0 - envV2) * height12 - (envV1 - envV2) * height02) * inverseDeterminant);
    }
    if (y0 > y1) {
        SWAP(x0, x1);
        SWAP(y0, y1);
        SWAP(u0, u1);
        SWAP(v0, v1);
        if (envmap) {
            SWAP(envU0, envU1);
            SWAP(envV0, envV1);
        }
    }
    if (y1 > y2) {
        SWAP(x1, x2);
        SWAP(y1, y2);
        SWAP(u1, u2);
        SWAP(v1, v2);
        if (envmap) {
            SWAP(envU1, envU2);
            SWAP(envV1, envV2);
        }
    }
    if (y1 < y0) {
        SWAP(x1, x0);
        SWAP(y1, y0);
        SWAP(u1, u0);
        SWAP(v1, v0);
        if (envmap) {
            SWAP(envU1, envU0);
            SWAP(envV1, envV0);
        }
    }
    count1 = PUZZLE_FixedCeil(y1) - PUZZLE_FixedCeil(y0);
    if (count1 == 1)
        slope1 = puzzle3d_Multiply14(x1 - x0, 0x40000000 / (y1 - y0));
    else
        slope1 = PUZZLE_FixedDiv(x1 - x0, y1 - y0);
    left = x0 + PUZZLE_FixedMul(slope1, (PUZZLE_FixedCeil(y0) << 16) - y0);
    count2 = PUZZLE_FixedCeil(y2) - PUZZLE_FixedCeil(y0);
    if (count2 == 1)
        slope2 = puzzle3d_Multiply14(x2 - x0, 0x40000000 / (y2 - y0));
    else
        slope2 = PUZZLE_FixedDiv(x2 - x0, y2 - y0);
    right = x0 + PUZZLE_FixedMul(slope2, (PUZZLE_FixedCeil(y0) << 16) - y0);
    rows = PUZZLE_FixedCeil(y2) - PUZZLE_FixedCeil(y0);
    if (slope1 > slope2) {
        SWAP(slope1, slope2);
        count2 = count1;
        SWAP(left, right);
        SWAP(x1, x2);
        SWAP(y1, y2);
        SWAP(u1, u2);
        SWAP(v1, v2);
        if (envmap) {
            SWAP(envU1, envU2);
            SWAP(envV1, envV2);
        }
    }
    count1 = PUZZLE_FixedCeil(y1) - PUZZLE_FixedCeil(y0);
    if (count1 == 1) {
        int inverse = 0x40000000 / (y1 - y0);

        stepU = puzzle3d_Multiply14(u1 - u0, inverse);
        stepV = puzzle3d_Multiply14(v1 - v0, inverse);
        if (envmap) {
            stepEnvU = puzzle3d_Multiply14(envU1 - envU0, inverse);
            stepEnvV = puzzle3d_Multiply14(envV1 - envV0, inverse);
        }
    } else {
        int height = y1 - y0;

        stepU = PUZZLE_FixedDiv(u1 - u0, height);
        stepV = PUZZLE_FixedDiv(v1 - v0, height);
        if (envmap) {
            stepEnvU = PUZZLE_FixedDiv(envU1 - envU0, height);
            stepEnvV = PUZZLE_FixedDiv(envV1 - envV0, height);
        }
    }
    frac = (PUZZLE_FixedCeil(y0) << 16) - y0;
    u = u0 + PUZZLE_FixedMul(stepU, frac);
    v = v0 + PUZZLE_FixedMul(stepV, frac);
    if (envmap) {
        envU = envU0 + PUZZLE_FixedMul(stepEnvU, frac);
        envV = envV0 + PUZZLE_FixedMul(stepEnvV, frac);
    }
    if (count1 <= 0) {
        LEFT_EDGE()
    }
    if (count2 <= 0) {
        RIGHT_EDGE()
    }
    row = (unsigned char *)pixels + PUZZLE_FixedCeil(y0) * PUZZLE3D_pitch;
    while (rows-- > 0) {
        if (dimmed) {
            int start = PUZZLE_FixedCeil(left);
            int end = PUZZLE_FixedCeil(right);
            int skip = (start << 16) - left;
            int textureU = u + PUZZLE_FixedMul(stepX, skip);
            int textureV = v + PUZZLE_FixedMul(stepY, skip);

            if (start < end) {
                unsigned short *pixel = (unsigned short *)row + start;

                do {
                    *pixel++ = HALF_BRIGHT(TEXTURE_AT(texture, textureU, textureV));
                    textureU += stepX;
                    textureV += stepY;
                } while (++start < end);
            }
        } else if (envmap) {
            int start = PUZZLE_FixedCeil(left);
            int end = PUZZLE_FixedCeil(right);
            int skip = (start << 16) - left;
            int textureU = u + PUZZLE_FixedMul(stepX, skip);
            int textureV = v + PUZZLE_FixedMul(stepY, skip);
            int mapU = envU + PUZZLE_FixedMul(envStepX, skip);
            int mapV = envV + PUZZLE_FixedMul(envStepY, skip);

            if (start < end) {
                unsigned short *pixel = (unsigned short *)row + start;

                do {
                    *pixel++ = HALF_BRIGHT(TEXTURE_AT(texture, textureU, textureV))
                        + HALF_BRIGHT(TEXTURE_AT(envmap, mapU, mapV));
                    textureU += stepX;
                    textureV += stepY;
                    mapU += envStepX;
                    mapV += envStepY;
                } while (++start < end);
            }
        } else {
            int start = PUZZLE_FixedCeil(left);
            int end = PUZZLE_FixedCeil(right);
            int skip = (start << 16) - left;
            int textureU = u + PUZZLE_FixedMul(stepX, skip);
            int textureV = v + PUZZLE_FixedMul(stepY, skip);

            if (tint != NO_TINT) {
                if (start < end) {
                    unsigned short *pixel = (unsigned short *)row + start;

                    do {
                        *pixel++ = PUZZLE_AddColors(TEXTURE_AT(texture, textureU, textureV), tint);
                        textureU += stepX;
                        textureV += stepY;
                    } while (++start < end);
                }
            } else if (start < end) {
                unsigned short *pixel = (unsigned short *)row + start;

                do {
                    *pixel++ = TEXTURE_AT(texture, textureU, textureV);
                    textureU += stepX;
                    textureV += stepY;
                } while (++start < end);
            }
        }
        if (count1-- > 1) {
            left += slope1;
            u += stepU;
            v += stepV;
            if (envmap) {
                envU += stepEnvU;
                envV += stepEnvV;
            }
        } else {
            LEFT_EDGE()
        }
        if (count2-- > 1) {
            right += slope2;
        } else {
            RIGHT_EDGE()
        }
        row += PUZZLE3D_pitch;
    }
}

Spline *PUZZLE3D_CreateSpline(int keys)
{
    Spline *spline = malloc(sizeof(*spline));

    memset(spline, 0, sizeof(*spline));
    spline->keys = malloc(keys * sizeof(*spline->keys));
    memset(spline->keys, 0, keys * sizeof(*spline->keys));
    return spline;
}

void PUZZLE3D_AddKey(Spline *spline, Vector3 point, float time)
{
    spline->keys[spline->count].position.x = point.x;
    spline->keys[spline->count].position.y = point.y;
    spline->keys[spline->count].position.z = point.z;
    spline->keys[spline->count].time = time;
    spline->last = spline->count;
    spline->count++;
}

static Vector3 puzzle3d_Interpolate(Spline *spline, float time)
{
    Vector3 result = {0.0f, 0.0f, 0.0f};
    SplineKey *keys;
    int i;
    Unrounded t, square, cube, stop, control;
    float t2, t3, start, end;

    if (spline->count <= 1)
        return result;
    if (!tangentsReady) {
        puzzle3d_ComputeTangents(spline);
        tangentsReady = 1;
    }
    keys = spline->keys;
    if (time < keys[0].time)
        return keys[0].position;
    if (time > keys[spline->last].time)
        return keys[spline->last].position;
    for (i = 0; i < spline->last; i++)
        if (!(keys[i + 1].time < time))
            break;
    t = (time - keys[i].time) / (keys[i + 1].time - keys[i].time);
    square = t * t;
    t2 = square;
    cube = square * t;
    t3 = cube;
    start = 2 * cube - t2 * 3.0f + 1.0f;
    end = t2 * 3.0f - 2 * cube;
    stop = t3 - 2 * t2 + t;
    control = t3 - t2;
    result.x = start * keys[i].position.x + stop * keys[i].outgoing.x + end * keys[i + 1].position.x
        + control * keys[i + 1].incoming.x;
    result.y = start * keys[i].position.y + stop * keys[i].outgoing.y + end * keys[i + 1].position.y
        + control * keys[i + 1].incoming.y;
    result.z = start * keys[i].position.z + stop * keys[i].outgoing.z + end * keys[i + 1].position.z
        + control * keys[i + 1].incoming.z;
    return result;
}

static void puzzle3d_ComputeTangents(Spline *spline)
{
    int i;

    if (spline->count > 2) {
        for (i = 1; i < spline->last; i++)
            puzzle3d_ComputeTangent(spline, &spline->keys[i - 1], &spline->keys[i], &spline->keys[i + 1]);
        puzzle3d_FirstTangent(&spline->keys[0], &spline->keys[1], &spline->keys[2]);
        puzzle3d_LastTangent(&spline->keys[spline->last - 2], &spline->keys[spline->last - 1],
            &spline->keys[spline->last]);
    } else {
        puzzle3d_StartLine(&spline->keys[0], &spline->keys[1]);
        puzzle3d_EndLine(&spline->keys[0], &spline->keys[1]);
    }
}

static void puzzle3d_ComputeTangent(Spline *spline, SplineKey *previous, SplineKey *key, SplineKey *next)
{
    float previousTime = previous->time;
    Unrounded time = key->time;
    Unrounded nextTime = next->time;
    float total, before, incomingPrevious, incomingNext, outgoingPrevious, outgoingNext;
    float notContinuity;
    Unrounded after, fromPrevious, toNext;

    if (previousTime > time) {
        time += spline->keys[spline->last].time;
        nextTime += spline->keys[spline->last].time;
    } else if (time > nextTime) {
        nextTime += spline->keys[spline->last].time;
    }
    notContinuity = 1.0f - key->continuity;
    incomingPrevious = (key->bias + 1.0f) * (1.0f - key->tension) * notContinuity;
    incomingNext = (key->continuity + 1.0f) * (1.0f - key->bias) * (1.0f - key->tension);
    total = nextTime - previousTime;
    before = (time - previousTime) / total;
    outgoingPrevious = (key->continuity + 1.0f) * (key->bias + 1.0f) * (1.0f - key->tension);
    outgoingNext = (1.0f - key->bias) * (1.0f - key->tension) * (float)(1.0f - key->continuity);
    after = (nextTime - time) / total;
    fromPrevious = key->position.x - previous->position.x;
    toNext = next->position.x - key->position.x;
    key->incoming.x = (incomingPrevious * fromPrevious + incomingNext * toNext) * before;
    key->outgoing.x = (outgoingPrevious * fromPrevious + outgoingNext * toNext) * after;
    fromPrevious = key->position.y - previous->position.y;
    toNext = next->position.y - key->position.y;
    key->incoming.y = (incomingPrevious * fromPrevious + incomingNext * toNext) * before;
    key->outgoing.y = (outgoingPrevious * fromPrevious + outgoingNext * toNext) * after;
    fromPrevious = key->position.z - previous->position.z;
    toNext = next->position.z - key->position.z;
    key->incoming.z = (incomingPrevious * fromPrevious + incomingNext * toNext) * before;
    key->outgoing.z = (outgoingPrevious * fromPrevious + outgoingNext * toNext) * after;
}

static void puzzle3d_FirstTangent(SplineKey *first, SplineKey *second, SplineKey *third)
{
    Unrounded span = third->time - first->time;
    Unrounded before = second->time - first->time;
    float totalX;
    Unrounded total;

    totalX = third->position.x - first->position.x;
    first->outgoing.x = ((second->position.x - first->position.x - totalX * 0.5f) * 1.5f
                            + (0.25f - before / (span + span) + 0.5f) * totalX)
        * (1.0f - first->tension);
    total = third->position.y - first->position.y;
    first->outgoing.y = ((second->position.y - first->position.y - total * 0.5f) * 1.5f
                            + (0.25f - before / (span + span) + 0.5f) * total)
        * (1.0f - first->tension);
    total = third->position.z - first->position.z;
    first->outgoing.z = ((second->position.z - first->position.z - total * 0.5f) * 1.5f
                            + (0.25f - before / (span + span) + 0.5f) * total)
        * (1.0f - first->tension);
}

static void puzzle3d_LastTangent(SplineKey *third, SplineKey *second, SplineKey *last)
{
    Unrounded span = last->time - third->time;
    Unrounded after = last->time - second->time;
    float totalX;
    Unrounded total;

    totalX = last->position.x - third->position.x;
    last->incoming.x = ((last->position.x - second->position.x - totalX * 0.5f) * 1.5f
                           + (0.25f - after / (span + span) + 0.5f) * totalX)
        * (1.0f - last->tension);
    total = last->position.y - third->position.y;
    last->incoming.y =
        ((last->position.y - second->position.y - total * 0.5f) * 1.5f + (0.25f - after / (span + span) + 0.5f) * total)
        * (1.0f - last->tension);
    total = last->position.z - third->position.z;
    last->incoming.z =
        ((last->position.z - second->position.z - total * 0.5f) * 1.5f + (0.25f - after / (span + span) + 0.5f) * total)
        * (1.0f - last->tension);
}

static void puzzle3d_StartLine(SplineKey *first, SplineKey *second)
{
    Unrounded factor = 1.0f - first->tension;

    first->outgoing.x = (second->position.x - first->position.x) * factor;
    first->outgoing.y = (second->position.y - first->position.y) * factor;
    first->outgoing.z = (second->position.z - first->position.z) * factor;
}

static void puzzle3d_EndLine(SplineKey *first, SplineKey *second)
{
    Unrounded factor = 1.0f - second->tension;

    second->incoming.x = (second->position.x - first->position.x) * factor;
    second->incoming.y = (second->position.y - first->position.y) * factor;
    second->incoming.z = (second->position.z - first->position.z) * factor;
}

void PUZZLE3D_DrawSpline(Spline *spline, unsigned short *pixels, int steps, unsigned char red, unsigned char green,
    unsigned char blue)
{
    SurfaceDesc desc;
    Vector3 previous;
    Vector3 point;
    float step;
    float t;
    float i;

    if (spline->count < 2)
        return;
    DRAW_GetSurfaceDesc(WINDRAW_GetBackBuffer(), &desc);
    step = spline->keys[spline->last].time / steps;
    t = 0.0f;
    if (step > spline->keys[spline->last].time)
        steps = (int)spline->keys[spline->last].time;
    if (step < 0.0f)
        step = 0.0f;
    tangentsReady = 0;
    previous = puzzle3d_Interpolate(spline, spline->keys[0].time);
    for (i = 0.0f; i < steps; i += 1.0f) {
        float next = step + t;

        point = puzzle3d_Interpolate(spline, next);
        t = next;
        if (desc.greenMask == GREEN_MASK_555)
            PUZZLE_DrawColorLine555((int)(previous.x * FIXED_ONE), (int)(previous.y * FIXED_ONE),
                (int)(point.x * FIXED_ONE), (int)(point.y * FIXED_ONE), pixels, red << 8, green << 8, blue << 8);
        else
            PUZZLE_DrawColorLine((int)(previous.x * FIXED_ONE), (int)(previous.y * FIXED_ONE),
                (int)(point.x * FIXED_ONE), (int)(point.y * FIXED_ONE), pixels, red << 8, green << 8, blue << 8);
        previous = point;
    }
}

void PUZZLE3D_Identity(float matrix[4][4])
{
    int i;
    int j;

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            if (i == j)
                matrix[i][j] = 1.0f;
            else
                matrix[i][j] = 0.0f;
}

void PUZZLE3D_Multiply(float first[4][4], float second[4][4], float result[4][4])
{
    int i;
    int j;

    for (j = 0; j < 4; j++)
        for (i = 0; i < 4; i++)
            result[i][j] = first[i][0] * second[0][j] + first[i][1] * second[1][j] + first[i][2] * second[2][j]
                + first[i][3] * second[3][j];
}

void PUZZLE3D_RotateX(float matrix[4][4], float degrees)
{
    float sine = (float)sin(degrees * DEGREES_TO_RADIANS);
    float cosine = (float)cos(degrees * DEGREES_TO_RADIANS);

    matrix[1][1] = cosine;
    matrix[2][1] = sine;
    matrix[1][2] = -sine;
    matrix[2][2] = cosine;
}

void PUZZLE3D_RotateY(float matrix[4][4], float degrees)
{
    Unrounded sine = (Unrounded)sin(degrees * DEGREES_TO_RADIANS);
    float cosine = (float)cos(degrees * DEGREES_TO_RADIANS);

    matrix[0][0] = cosine;
    matrix[2][0] = -sine;
    matrix[0][2] = sine;
    matrix[2][2] = cosine;
}

static void puzzle3d_RotateZ(float matrix[4][4], float degrees)
{
    float sine = (float)sin(degrees * DEGREES_TO_RADIANS);
    float cosine = (float)cos(degrees * DEGREES_TO_RADIANS);

    matrix[0][0] = cosine;
    matrix[1][0] = sine;
    matrix[0][1] = -sine;
    matrix[1][1] = cosine;
}

static Unrounded puzzle3d_Dot(Vector3 *first, Vector3 *second)
{
    return first->z * second->z + first->y * second->y + first->x * second->x;
}

static Vector3 puzzle3d_Cross(Vector3 *first, Vector3 *second)
{
    Vector3 result;

    result.x = second->z * first->y - first->z * second->y;
    result.y = first->z * second->x - second->z * first->x;
    result.z = first->x * second->y - second->x * first->y;
    return result;
}

static void puzzle3d_Normalize(Vector3 *vector)
{
    Unrounded inverse = 1.0f / (Unrounded)sqrt(vector->x * vector->x + vector->y * vector->y + vector->z * vector->z);

    vector->x *= inverse;
    vector->y *= inverse;
    vector->z *= inverse;
}

void PUZZLE3D_MapTexture(Object3d *object, Texture3d *texture, unsigned char axis)
{
    float minX = BOUNDS_LIMIT;
    float minY = BOUNDS_LIMIT;
    float minZ = BOUNDS_LIMIT;
    float maxX = -BOUNDS_LIMIT;
    float maxY = -BOUNDS_LIMIT;
    float maxZ = -BOUNDS_LIMIT;
    float width, height;
    Unrounded depth;
    float s, t;
    int i;

    for (i = 0; i < object->vertexCount; i++) {
        Vertex *vertex = &object->vertices[i];

        if (vertex->position.x > maxX)
            maxX = vertex->position.x;
        if (vertex->position.x < minX)
            minX = vertex->position.x;
        if (vertex->position.y > maxY)
            maxY = vertex->position.y;
        if (vertex->position.y < minY)
            minY = vertex->position.y;
        if (vertex->position.z > maxZ)
            maxZ = vertex->position.z;
        if (minZ > vertex->position.z)
            minZ = vertex->position.z;
    }
    width = maxX - minX;
    height = maxY - minY;
    depth = maxZ - minZ;
    for (i = 0; i < object->vertexCount; i++) {
        Vertex *vertex = &object->vertices[i];
        float x = vertex->position.x / width + 0.5f;
        float y = vertex->position.y / height + 0.5f;
        float z = vertex->position.z / depth + 0.5f;

        switch (axis) {
        case 0:
            s = y;
            t = z;
            break;
        case 1:
            s = x;
            t = z;
            break;
        case 2:
            s = x;
            t = y;
            break;
        }
        vertex->u = texture->width * s * FIXED_ONE;
        vertex->v = texture->height * t * FIXED_ONE;
    }
}

Object3d *PUZZLE3D_CreateMesh(Scene3d *scene, float scaleX, float scaleY, float scaleZ, Material *material,
    MeshData *mesh)
{
    Object3d *object = malloc(sizeof(*object));
    int i;

    memset(object, 0, sizeof(*object));
    PUZZLE3D_Identity(object->matrix);
    object->vertexCount = mesh->vertexCount;
    object->faceCount = mesh->faceCount;
    object->vertices = malloc(object->vertexCount * sizeof(*object->vertices));
    object->faces = malloc(object->faceCount * sizeof(*object->faces));
    object->material = material;
    object->visible = 1;
    for (i = 0; i < object->vertexCount; i++) {
        object->vertices[i].position.x = (float)mesh->vertices[i][0];
        object->vertices[i].position.y = (float)mesh->vertices[i][1];
        object->vertices[i].position.z = (float)mesh->vertices[i][2];
        PUZZLE3D_SwapAxes(&object->vertices[i].position);
        if (material->sides[0].texture)
            puzzle3d_MapSphere(&object->vertices[i], material->sides[0].texture->width,
                material->sides[0].texture->height);
    }
    for (i = 0; i < object->faceCount; i++) {
        object->faces[i].indices[0] = (short)mesh->faces[i][0];
        object->faces[i].indices[1] = (short)mesh->faces[i][1];
        object->faces[i].indices[2] = (short)mesh->faces[i][2];
        object->faces[i].vertices[0] = &object->vertices[object->faces[i].indices[0]];
        object->faces[i].vertices[1] = &object->vertices[object->faces[i].indices[1]];
        object->faces[i].vertices[2] = &object->vertices[object->faces[i].indices[2]];
        object->faces[i].material = material;
        object->faces[i].visible = 1;
    }
    puzzle3d_ComputeNormals(object);
    object->scale.x = scaleX;
    object->scale.y = scaleY;
    object->scale.z = scaleZ;
    scene->objects[scene->objectCount++] = object;
    PUZZLE3D_UpdateMatrix(object);
    puzzle3d_Center(object);
    return object;
}

static void puzzle3d_ComputeNormals(Object3d *object)
{
    int i;

    for (i = 0; i < object->vertexCount; i++) {
        object->vertices[i].normal.x = 0.0f;
        object->vertices[i].normal.y = 0.0f;
        object->vertices[i].normal.z = 0.0f;
    }
    for (i = 0; i < object->faceCount; i++) {
        short a = object->faces[i].indices[0];
        short b = object->faces[i].indices[1];
        short c = object->faces[i].indices[2];
        Vector3 first;
        Vector3 second;

        first.x = object->vertices[a].position.x - object->vertices[b].position.x;
        first.y = object->vertices[a].position.y - object->vertices[b].position.y;
        first.z = object->vertices[a].position.z - object->vertices[b].position.z;
        second.x = object->vertices[a].position.x - object->vertices[c].position.x;
        second.y = object->vertices[a].position.y - object->vertices[c].position.y;
        second.z = object->vertices[a].position.z - object->vertices[c].position.z;
        object->faces[i].normal = puzzle3d_Cross(&first, &second);
        puzzle3d_Normalize(&object->faces[i].normal);
        object->vertices[a].normal.x += object->faces[i].normal.x;
        object->vertices[a].normal.y += object->faces[i].normal.y;
        object->vertices[a].normal.z += object->faces[i].normal.z;
        object->vertices[b].normal.x += object->faces[i].normal.x;
        object->vertices[b].normal.y += object->faces[i].normal.y;
        object->vertices[b].normal.z += object->faces[i].normal.z;
        object->vertices[c].normal.x += object->faces[i].normal.x;
        object->vertices[c].normal.y += object->faces[i].normal.y;
        object->vertices[c].normal.z += object->faces[i].normal.z;
    }
    for (i = 0; i < object->vertexCount; i++)
        puzzle3d_Normalize(&object->vertices[i].normal);
}

static void puzzle3d_Center(Object3d *object)
{
    float minX = BOUNDS_LIMIT;
    float minY = BOUNDS_LIMIT;
    float minZ = BOUNDS_LIMIT;
    float maxX = -BOUNDS_LIMIT;
    float maxY = -BOUNDS_LIMIT;
    float maxZ = -BOUNDS_LIMIT;
    Vector3 center;
    int i;

    for (i = 0; i < object->vertexCount; i++) {
        Vertex *vertex = &object->vertices[i];

        if (vertex->position.x > maxX)
            maxX = vertex->position.x;
        if (vertex->position.x < minX)
            minX = vertex->position.x;
        if (vertex->position.y > maxY)
            maxY = vertex->position.y;
        if (vertex->position.y < minY)
            minY = vertex->position.y;
        if (vertex->position.z > maxZ)
            maxZ = vertex->position.z;
        if (minZ > vertex->position.z)
            minZ = vertex->position.z;
    }
    center.x = maxX - (maxX - minX) * 0.5f;
    center.y = maxY - (maxY - minY) * 0.5f;
    center.z = maxZ - (maxZ - minZ) * 0.5f;
    for (i = 0; i < object->vertexCount; i++) {
        Vertex *vertex = &object->vertices[i];

        vertex->position.x -= center.x;
        vertex->position.y -= center.y;
        vertex->position.z -= center.z;
    }
}

static void puzzle3d_MapSphere(Vertex *vertex, float width, float height)
{
    float x = vertex->position.x;
    float y = vertex->position.y;
    float z = vertex->position.z;
    Unrounded inverse = 1.0f / (Unrounded)sqrt(x * x + y * y + z * z);
    Unrounded s;
    float t;

    /* only x is scaled before the factor is rounded to a float */
    x *= inverse;
    z *= (float)inverse;
    t = (Unrounded)asin((Unrounded)(y * (float)inverse)) * 0.31830987334251404f + 0.5f;
    inverse = (float)sqrt(z * z + x * x);
    if (inverse == 0.0f) {
        s = 0.0f;
    } else {
        if (z == 0.0f) {
            s = x > 0.0f ? 0.0f : PI;
        } else {
            s = (Unrounded)acos(x / inverse);
            if (z < 0.0f)
                s = 6.2831854820251465f - s;
        }
        s *= 0.15915493667125702f;
    }
    vertex->u = s * width * FIXED_ONE;
    vertex->v = t * height * FIXED_ONE;
}

Object3d *PUZZLE3D_CreateBox(Scene3d *scene, float width, float height, float depth, Material *front,
    Material *material, unsigned char shade)
{
    Object3d *object = malloc(sizeof(*object));
    int i;

    memset(object, 0, sizeof(*object));
    PUZZLE3D_Identity(object->matrix);
    object->vertices = malloc(BOX_VERTICES * sizeof(*object->vertices));
    object->faces = malloc(BOX_FACES * sizeof(*object->faces));
    object->faceCount = BOX_FACES;
    object->vertexCount = 8;
    object->vertices[0].position.x = -width;
    object->vertices[0].position.y = -height;
    object->vertices[0].position.z = -depth;
    object->vertices[1].position.x = -width;
    object->vertices[1].position.y = -height;
    object->vertices[1].position.z = depth;
    object->vertices[2].position.x = width;
    object->vertices[2].position.y = -height;
    object->vertices[2].position.z = depth;
    object->vertices[3].position.x = width;
    object->vertices[3].position.y = -height;
    object->vertices[3].position.z = -depth;
    object->vertices[4].position.x = -width;
    object->vertices[4].position.y = height;
    object->vertices[4].position.z = -depth;
    object->vertices[5].position.x = -width;
    object->vertices[5].position.y = height;
    object->vertices[5].position.z = depth;
    object->vertices[6].position.x = width;
    object->vertices[6].position.y = height;
    object->vertices[6].position.z = depth;
    object->vertices[7].position.x = width;
    object->vertices[7].position.y = height;
    object->vertices[7].position.z = -depth;
    {
        short quads[BOX_SIDES][4] = {
            {1, 0, 3, 2}, {0, 4, 7, 3}, {4, 5, 6, 7}, {2, 6, 5, 1}, {3, 7, 6, 2}, {1, 5, 4, 0}};

        int j = 0;

        for (i = 0; i < BOX_SIDES; i++) {
            object->faces[j].indices[0] = quads[i][0];
            object->faces[j].indices[1] = quads[i][1];
            object->faces[j].indices[2] = quads[i][2];
            object->faces[j].vertices[0] = &object->vertices[quads[i][0]];
            object->faces[j].vertices[1] = &object->vertices[quads[i][1]];
            object->faces[j].vertices[2] = &object->vertices[quads[i][2]];
            object->faces[j].visible = 1;
            if (front->sides[0].texture) {
                object->faces[j].vertices[0]->u = 0.0f;
                object->faces[j].vertices[0]->v = 0.0f;
                if (front->sides[0].texture) {
                    object->faces[j].vertices[1]->u = front->sides[0].texture->width * FIXED_ONE;
                    object->faces[j].vertices[1]->v = 0.0f;
                    object->faces[j].vertices[2]->u = front->sides[0].texture->width * FIXED_ONE;
                    object->faces[j].vertices[2]->v = FIXED_ONE;
                }
            }
            j++;
            object->faces[j].indices[0] = quads[i][0];
            object->faces[j].indices[1] = quads[i][2];
            object->faces[j].indices[2] = quads[i][3];
            object->faces[j].vertices[0] = &object->vertices[quads[i][0]];
            object->faces[j].vertices[1] = &object->vertices[quads[i][2]];
            object->faces[j].vertices[2] = &object->vertices[quads[i][3]];
            object->faces[j].visible = 1;
            if (front->sides[0].texture) {
                object->faces[j].vertices[0]->u = 0.0f;
                object->faces[j].vertices[0]->v = 0.0f;
                object->faces[j].vertices[1]->u = front->sides[0].texture->width * FIXED_ONE;
                object->faces[j].vertices[1]->v = front->sides[0].texture->width * FIXED_ONE;
                object->faces[j].vertices[2]->u = 0.0f;
                object->faces[j].vertices[2]->v = front->sides[0].texture->width * FIXED_ONE;
            }
            j++;
        }
    }
    for (i = 0; i < BOX_FACES; i++) {
        if (i == 2 || i == 3)
            object->faces[i].material = front;
        else
            object->faces[i].material = material;
        object->faces[i].shade = shade;
    }
    object->material = front;
    object->visible = 1;
    puzzle3d_ComputeNormals(object);
    object->scale.x = 1.0f;
    object->scale.y = 1.0f;
    object->scale.z = 1.0f;
    scene->objects[scene->objectCount++] = object;
    PUZZLE3D_SetRotation(object, 0.0f, 0.0f, 90.0f);
    PUZZLE3D_UpdateMatrix(object);
    return object;
}

void PUZZLE3D_Transform(Vector3 *point, float matrix[4][4], Vector3 *result)
{
    result->x = point->x * matrix[0][0] + point->y * matrix[1][0] + point->z * matrix[2][0] + matrix[3][0];
    result->y = point->x * matrix[0][1] + point->y * matrix[1][1] + point->z * matrix[2][1] + matrix[3][1];
    result->z = point->x * matrix[0][2] + point->y * matrix[1][2] + point->z * matrix[2][2] + matrix[3][2];
}

void PUZZLE3D_UpdateMatrix(Object3d *object)
{
    float scale[4][4];
    float rotationX[4][4];
    float rotationY[4][4];
    float rotationZ[4][4];
    float rotationXY[4][4];

    PUZZLE3D_Identity(object->matrix);
    PUZZLE3D_Identity(object->rotationMatrix);
    PUZZLE3D_Identity(rotationXY);
    PUZZLE3D_Identity(rotationX);
    PUZZLE3D_Identity(rotationY);
    PUZZLE3D_Identity(rotationZ);
    PUZZLE3D_Identity(scale);
    PUZZLE3D_RotateX(rotationX, object->rotation.x);
    PUZZLE3D_RotateY(rotationY, object->rotation.y);
    puzzle3d_RotateZ(rotationZ, object->rotation.z);
    scale[0][0] = object->scale.x;
    scale[1][1] = object->scale.y;
    scale[2][2] = object->scale.z;
    PUZZLE3D_Multiply(rotationX, rotationY, rotationXY);
    PUZZLE3D_Multiply(rotationZ, rotationXY, object->rotationMatrix);
    PUZZLE3D_Multiply(scale, object->rotationMatrix, object->matrix);
    object->matrix[3][0] = object->position.x;
    object->matrix[3][1] = object->position.y;
    object->matrix[3][2] = object->position.z;
}

void PUZZLE3D_SetScale(Object3d *object, float x, float y, float z)
{
    object->scale.x = x;
    object->scale.y = y;
    object->scale.z = z;
}

void PUZZLE3D_SetRotation(Object3d *object, float x, float y, float z)
{
    object->rotation.x = x;
    object->rotation.y = y;
    object->rotation.z = z;
}

void PUZZLE3D_SetPosition(Object3d *object, float x, float y, float z)
{
    object->position.x = x;
    object->position.y = y;
    object->position.z = z;
}

void PUZZLE3D_LookAt(float matrix[4][4], Vector3 position, Vector3 target)
{
    Vector3 forward;
    Vector3 point;
    Vector3 up;
    Vector3 right;
    Vector3 offset;
    Unrounded dot;

    forward.x = target.x - position.x;
    forward.y = target.y - position.y;
    forward.z = target.z - position.z;
    puzzle3d_Normalize(&forward);
    if (forward.x == 0.0f && forward.z == 0.0f) {
        point.x = -forward.y;
        point.y = 0.0f;
        point.z = 0.0f;
    } else {
        point.x = target.x;
        point.y = target.y + 1.0f;
        point.z = target.z;
    }
    up.x = point.x - position.x;
    up.y = point.y - position.y;
    up.z = point.z - position.z;
    dot = puzzle3d_Dot(&up, &forward);
    up.x = up.x - dot * forward.x;
    up.y = up.y - dot * forward.y;
    up.z = up.z - dot * forward.z;
    puzzle3d_Normalize(&up);
    right = puzzle3d_Cross(&up, &forward);
    puzzle3d_Normalize(&right);
    offset.x = -right.x * position.x - right.y * position.y - right.z * position.z;
    offset.y = -up.x * position.x - up.y * position.y - up.z * position.z;
    offset.z = -forward.x * position.x - forward.y * position.y - forward.z * position.z;
    matrix[0][0] = right.x;
    matrix[1][0] = right.y;
    matrix[2][0] = right.z;
    matrix[0][1] = up.x;
    matrix[1][1] = up.y;
    matrix[2][1] = up.z;
    matrix[0][2] = forward.x;
    matrix[1][2] = forward.y;
    matrix[2][2] = forward.z;
    matrix[3][0] = offset.x;
    matrix[3][1] = offset.y;
    matrix[3][2] = offset.z;
}

void PUZZLE3D_SetCamera(Scene3d *scene, float x, float y, float z, float targetX, float targetY, float targetZ)
{
    scene->position.x = x;
    scene->position.y = y;
    scene->position.z = z;
    scene->target.x = targetX;
    scene->target.y = targetY;
    scene->target.z = targetZ;
    PUZZLE3D_LookAt(scene->view, scene->position, scene->target);
}

void PUZZLE3D_Render(Scene3d *scene, unsigned short *pixels, unsigned char *shadow)
{
    float world[4][4];
    float rotation[4][4];
    ScreenVertex triangle[3];
    Vector3 position;
    Vector3 screen;
    int i;
    int j;

    projectionX = scene->projectionX;
    projectionY = scene->projectionY;
    PUZZLE3D_width = scene->width;
    PUZZLE3D_height = scene->height;
    cameraPosition = scene->position;
    shadowMask = shadow;
    scene->drawCount = 0;
    for (i = 0; i < scene->objectCount; i++) {
        Object3d *object = scene->objects[i];

        if (object->visible) {
            PUZZLE3D_Multiply(object->matrix, scene->view, world);
            PUZZLE3D_Multiply(object->rotationMatrix, scene->view, rotation);
            for (j = 0; j < object->vertexCount; j++) {
                puzzle3d_TransformVertex(&object->vertices[j], world, rotation);
                puzzle3d_ProjectVertex(&object->vertices[j]);
            }
            for (j = 0; j < object->faceCount; j++) {
                if (object->faces[j].visible) {
                    puzzle3d_TransformNormal(&object->faces[j], rotation);
                    object->faces[j].depth = (object->vertices[object->faces[j].indices[2]].screen.z
                                                 + object->vertices[object->faces[j].indices[1]].screen.z
                                                 + object->vertices[object->faces[j].indices[0]].screen.z)
                        * 0.33333334f;
                    object->faces[j].drawIndex = scene->drawCount;
                    scene->drawList[scene->drawCount++] = &object->faces[j];
                }
            }
        }
    }
    if (scene->drawCount)
        puzzle3d_SortFaces(scene->drawList, 0, scene->drawCount - 1);
    for (i = scene->drawCount - 1; i >= 0; i--) {
        Face *face = scene->drawList[scene->drawList[i]->drawIndex];

        if (puzzle3d_IsOnScreen(&face->vertices[0]->screen, 0) && puzzle3d_IsOnScreen(&face->vertices[1]->screen, 0)
            && puzzle3d_IsOnScreen(&face->vertices[2]->screen, 0))
            puzzle3d_DrawFace(face, pixels);
    }
    for (i = 0; i < scene->spriteCount; i++) {
        Sprite3d *sprite = scene->sprites[i];

        if (sprite->visible) {
            float half = sprite->texture->height;

            PUZZLE3D_Transform(&sprite->position, scene->view, &position);
            if (position.z >= 1.0f) {
                float size = puzzle3d_Project(&position, &screen) * (projectionX * sprite->size);

                if (puzzle3d_IsOnScreen(&screen, (int)size)) {
                    triangle[0].position.x = screen.x - size;
                    triangle[0].position.y = screen.y - size;
                    PUZZLE3D_textureShift = sprite->texture->widthShift;
                    triangle[0].u = 0.0f;
                    triangle[1].u = 0.0f;
                    triangle[2].u = half;
                    triangle[1].position.y = screen.y - size;
                    triangle[1].position.x = screen.x + size;
                    triangle[2].position.x = screen.x + size;
                    triangle[2].position.y = screen.y + size;
                    puzzle3d_FillTextured(triangle, sprite->texture->pixels, 0, pixels, 0, NO_TINT);
                    triangle[0].u = 0.0f;
                    triangle[1].u = half;
                    triangle[2].u = half;
                    triangle[0].position.x = screen.x + size;
                    triangle[0].position.y = screen.y - size;
                    triangle[1].position.x = screen.x + size;
                    triangle[1].position.y = screen.y + size;
                    triangle[2].position.x = screen.x - size;
                    triangle[2].position.y = screen.y + size;
                    puzzle3d_FillTextured(triangle, sprite->texture->pixels, 0, pixels, 0, NO_TINT);
                }
            }
        }
    }
}

static void puzzle3d_TransformVertex(Vertex *vertex, float matrix[4][4], float rotation[4][4])
{
    vertex->world.x = vertex->position.x * matrix[0][0] + vertex->position.y * matrix[1][0]
        + vertex->position.z * matrix[2][0] + matrix[3][0];
    vertex->world.y = vertex->position.x * matrix[0][1] + vertex->position.y * matrix[1][1]
        + vertex->position.z * matrix[2][1] + matrix[3][1];
    vertex->world.z = vertex->position.x * matrix[0][2] + vertex->position.y * matrix[1][2]
        + vertex->position.z * matrix[2][2] + matrix[3][2];
    vertex->rotatedNormal.x =
        vertex->normal.x * rotation[0][0] + vertex->normal.y * rotation[1][0] + vertex->normal.z * rotation[2][0];
    vertex->rotatedNormal.y =
        vertex->normal.x * rotation[0][1] + vertex->normal.y * rotation[1][1] + vertex->normal.z * rotation[2][1];
    vertex->rotatedNormal.z =
        vertex->normal.x * rotation[0][2] + vertex->normal.y * rotation[1][2] + vertex->normal.z * rotation[2][2];
}

static void puzzle3d_TransformNormal(Face *face, float rotation[4][4])
{
    face->rotatedNormal.x =
        face->normal.x * rotation[0][0] + face->normal.y * rotation[1][0] + face->normal.z * rotation[2][0];
    face->rotatedNormal.y =
        face->normal.x * rotation[0][1] + face->normal.y * rotation[1][1] + face->normal.z * rotation[2][1];
    face->rotatedNormal.z =
        face->normal.x * rotation[0][2] + face->normal.y * rotation[1][2] + face->normal.z * rotation[2][2];
}

static Unrounded puzzle3d_Project(Vector3 *point, Vector3 *screen)
{
    float z = point->z;
    int bits = 0x7f000000 - *(int *)&point->z;
    Unrounded inverse = (2.0f - z * *(float *)&bits) * *(float *)&bits;

    screen->x = projectionX * point->x * inverse + PUZZLE3D_width * 0.5f;
    screen->y = projectionY * point->y * inverse + PUZZLE3D_height * 0.5f;
    screen->z = point->z;
    return inverse;
}

static void puzzle3d_ProjectVertex(Vertex *vertex)
{
    puzzle3d_Project(&vertex->world, &vertex->screen);
}

static int puzzle3d_IsOnScreen(Vector3 *screen, int margin)
{
    float low = (float)margin;

    if (screen->x < low)
        return 0;
    if (PUZZLE3D_width - margin < screen->x)
        return 0;
    if (screen->y < low)
        return 0;
    if (PUZZLE3D_height - margin < screen->y)
        return 0;
    return 1;
}

static void puzzle3d_SortFaces(Face **faces, int first, int last)
{
    int pivot = (int)faces[(first + last) >> 1]->depth;
    int i = first;
    int j = last;

    while (i <= j) {
        while ((int)faces[i]->depth < pivot)
            i++;
        while (pivot < (int)faces[j]->depth)
            j--;
        if (i <= j) {
            int depth = (int)faces[i]->depth;
            int index;

            faces[i]->depth = faces[j]->depth;
            faces[j]->depth = (float)depth;
            index = faces[i]->drawIndex;
            faces[i]->drawIndex = faces[j]->drawIndex;
            faces[j]->drawIndex = index;
            i++;
            j--;
        }
    }
    if (first < j)
        puzzle3d_SortFaces(faces, first, j);
    if (i < last)
        puzzle3d_SortFaces(faces, i, last);
}

static void puzzle3d_DrawFace(Face *face, unsigned short *pixels)
{
    ScreenVertex triangle[3];
    Material *material;

    triangle[0].position.x = face->vertices[0]->screen.x;
    triangle[0].position.y = face->vertices[0]->screen.y;
    triangle[0].position.z = face->vertices[0]->screen.z;
    triangle[1].position.x = face->vertices[1]->screen.x;
    triangle[1].position.y = face->vertices[1]->screen.y;
    triangle[1].position.z = face->vertices[1]->screen.z;
    triangle[2].position.x = face->vertices[2]->screen.x;
    triangle[2].position.y = face->vertices[2]->screen.y;
    triangle[2].position.z = face->vertices[2]->screen.z;
    material = face->material;
    if (!(material->sides[0].flags & PUZZLE3D_TWO_SIDED) && !puzzle3d_IsFrontFacing(triangle))
        return;
    if (shadowMask)
        puzzle3d_FillShadow(triangle, face->shade, shadowMask);
    if ((material->sides[0].flags & PUZZLE3D_TEXTURED) && (material->sides[1].flags & PUZZLE3D_ENVMAPPED)) {
        float halfWidth = (float)(short)(material->sides[0].texture->width >> 1);
        float halfHeight = (float)(short)(material->sides[0].texture->height >> 1);

        if (material->sides[0].texture->width != material->sides[1].texture->width)
            DEBUG_Error("TEXTURE & ENVMAP NEEDS TO HAVE THE SAME WIDTH!");
        PUZZLE3D_textureShift = material->sides[0].texture->widthShift;
        triangle[0].u = face->vertices[0]->u;
        triangle[0].v = face->vertices[0]->v;
        triangle[1].u = face->vertices[1]->u;
        triangle[1].v = face->vertices[1]->v;
        triangle[2].u = face->vertices[2]->u;
        triangle[2].v = face->vertices[2]->v;
        triangle[0].envU = (face->vertices[0]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
        triangle[0].envV = (face->vertices[0]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
        triangle[1].envU = (face->vertices[1]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
        triangle[1].envV = (face->vertices[1]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
        triangle[2].envU = (face->vertices[2]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
        triangle[2].envV = (face->vertices[2]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
        puzzle3d_FillTextured(triangle, material->sides[0].texture->pixels, material->sides[1].texture->pixels, pixels,
            0, NO_TINT);
    } else {
        puzzle3d_DrawSide(face, triangle, pixels, 0);
        puzzle3d_DrawSide(face, triangle, pixels, 1);
    }
}

static int puzzle3d_IsFrontFacing(ScreenVertex *triangle)
{
    if ((triangle[1].position.y - triangle[0].position.y) * (triangle[2].position.x - triangle[0].position.x)
            - (triangle[2].position.y - triangle[0].position.y) * (triangle[1].position.x - triangle[0].position.x)
        > 0.0f)
        return 1;
    return 0;
}

static void puzzle3d_DrawSide(Face *face, ScreenVertex *triangle, unsigned short *pixels, char side)
{
    MaterialSide *material = &face->material->sides[(int)side];

    if (material->flags & PUZZLE3D_WIREFRAME) {
        PUZZLE_DrawLine((int)(triangle[0].position.x * FIXED_ONE), (int)(triangle[0].position.y * FIXED_ONE),
            (int)(triangle[1].position.x * FIXED_ONE), (int)(triangle[1].position.y * FIXED_ONE), pixels);
        PUZZLE_DrawLine((int)(triangle[1].position.x * FIXED_ONE), (int)(triangle[1].position.y * FIXED_ONE),
            (int)(triangle[2].position.x * FIXED_ONE), (int)(triangle[2].position.y * FIXED_ONE), pixels);
        PUZZLE_DrawLine((int)(triangle[2].position.x * FIXED_ONE), (int)(triangle[2].position.y * FIXED_ONE),
            (int)(triangle[0].position.x * FIXED_ONE), (int)(triangle[0].position.y * FIXED_ONE), pixels);
    } else if (!(material->flags & (PUZZLE3D_FLAT | PUZZLE3D_LIT_TEXTURE | PUZZLE3D_LIT_ENVMAP))) {
        if (material->flags & PUZZLE3D_TEXTURED) {
            triangle[0].u = face->vertices[0]->u;
            triangle[0].v = face->vertices[0]->v;
            triangle[1].u = face->vertices[1]->u;
            triangle[1].v = face->vertices[1]->v;
            triangle[2].u = face->vertices[2]->u;
            triangle[2].v = face->vertices[2]->v;
            PUZZLE3D_textureShift = material->texture->widthShift;
            puzzle3d_FillTextured(triangle, material->texture->pixels, 0, pixels, 0, NO_TINT);
        } else if (material->flags & PUZZLE3D_ENVMAPPED) {
            float halfWidth = (float)(short)(material->texture->width >> 1);
            float halfHeight = (float)(short)(material->texture->height >> 1);

            triangle[0].u = (face->vertices[0]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
            triangle[0].v = (face->vertices[0]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
            triangle[1].u = (face->vertices[1]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
            triangle[1].v = (face->vertices[1]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
            triangle[2].u = (face->vertices[2]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
            triangle[2].v = (face->vertices[2]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
            PUZZLE3D_textureShift = material->texture->widthShift;
            puzzle3d_FillTextured(triangle, material->texture->pixels, 0, pixels, 0, NO_TINT);
        }
    } else {
        if (material->diffuse > 0.0f || material->specular > 0.0f) {
            short color = material->color;
            float shade = face->rotatedNormal.z * -0.5f + 0.5f;
            float red = (float)(short)((color >> 8) & 0xf8);
            float green = (float)(short)((color >> 3) & 0xfc);
            Unrounded blue = (float)((color & 0x1f) << 3);

            if (material->diffuse > 0.0f) {
                Unrounded light = shade * material->diffuse;

                red *= light;
                green *= light;
                blue = (float)(blue * light);
            }
            if (material->specular > 0.0f) {
                Unrounded highlight = (Unrounded)pow(shade, material->shininess) * material->specular * 255.0f;

                red += highlight;
                green += highlight;
                blue += highlight;
            }
            if (red <= 0.0f)
                red = 0.0f;
            else if (red >= 200.0f)
                red = 200.0f;
            if (green <= 0.0f)
                green = 0.0f;
            else if (green >= 200.0f)
                green = 200.0f;
            PUZZLE3D_color = (short)PUZZLE_Rgb((int)red, (int)green,
                (int)(blue <= 0.0f       ? 0.0f
                        : blue >= 200.0f ? 200.0f
                                         : blue));
        } else {
            PUZZLE3D_color = material->color;
        }
        if (material->flags & PUZZLE3D_FLAT) {
            puzzle3d_FillFlat(triangle, PUZZLE3D_color, pixels);
        } else {
            if (material->flags & PUZZLE3D_LIT_TEXTURE) {
                triangle[0].u = face->vertices[0]->u;
                triangle[0].v = face->vertices[0]->v;
                triangle[1].u = face->vertices[1]->u;
                triangle[1].v = face->vertices[1]->v;
                triangle[2].u = face->vertices[2]->u;
                triangle[2].v = face->vertices[2]->v;
            } else {
                float halfWidth = (float)(short)(material->texture->width >> 1);
                float halfHeight = (float)(short)(material->texture->height >> 1);

                triangle[0].u = (face->vertices[0]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
                triangle[0].v = (face->vertices[0]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
                triangle[1].u = (face->vertices[1]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
                triangle[1].v = (face->vertices[1]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
                triangle[2].u = (face->vertices[2]->rotatedNormal.x + 1.0f) * halfWidth * FIXED_ONE;
                triangle[2].v = (face->vertices[2]->rotatedNormal.y + 1.0f) * halfHeight * FIXED_ONE;
            }
            PUZZLE3D_textureShift = material->texture->widthShift;
            puzzle3d_FillTextured(triangle, material->texture->pixels, 0, pixels, 0, (short)PUZZLE3D_color);
        }
    }
}

Scene3d *PUZZLE3D_Create(int width, int height, float angle, int maxObjects, int maxFaces)
{
    Scene3d *scene = malloc(sizeof(*scene));
    double distance;

    memset(scene, 0, sizeof(*scene));
    scene->width = width;
    scene->height = height;
    distance = 1.0f / tan((angle * 0.5f) * DEGREES_TO_RADIANS);
    scene->projectionX = (float)(width * 0.5f / distance);
    scene->projectionY = (float)(height * 0.5f / (height / (float)width) / distance);
    scene->material = PUZZLE3D_CreateMaterial(PUZZLE3D_WIREFRAME);
    scene->objects = malloc(maxObjects * sizeof(*scene->objects));
    memset(scene->objects, 0, maxObjects * sizeof(*scene->objects));
    scene->objectCount = 0;
    scene->maxObjects = maxObjects;
    scene->sprites = malloc(PUZZLE3D_SPRITES * sizeof(*scene->sprites));
    memset(scene->sprites, 0, PUZZLE3D_SPRITES * sizeof(*scene->sprites));
    scene->spriteCount = 0;
    scene->drawList = malloc(maxFaces * sizeof(*scene->drawList));
    memset(scene->drawList, 0, maxFaces * sizeof(*scene->drawList));
    scene->drawCount = 0;
    return scene;
}

void PUZZLE3D_SetPerspective(Scene3d *scene, int width, int height, float angle)
{
    double distance = 1.0f / (Unrounded)tan((angle * 0.5f) * DEGREES_TO_RADIANS);

    scene->projectionX = (float)(width * 0.5f / distance);
    scene->projectionY = (float)(height * 0.5f / (height / (float)width) / distance);
}

void PUZZLE3D_Destroy(Scene3d *scene)
{
    int i;

    for (i = 0; i < scene->maxObjects; i++) {
        if (scene->objects[i]) {
            if (scene->objects[i]->vertices)
                free(scene->objects[i]->vertices);
            if (scene->objects[i]->faces)
                free(scene->objects[i]->faces);
            free(scene->objects[i]);
        }
    }
    free(scene->objects);
    for (i = 0; i < PUZZLE3D_SPRITES; i++)
        if (scene->sprites[i])
            free(scene->sprites[i]);
    free(scene->sprites);
    if (scene->drawList)
        free(scene->drawList);
    if (scene->material)
        PUZZLE3D_DestroyMaterial(scene->material);
    free(scene);
}

/* the textures are drawn into a 565 buffer, also when the screen is 555 */
void PUZZLE3D_CopyTo555(SurfaceDesc *dest, short *source)
{
    unsigned char *row = dest->pixels;
    short x;
    short y;

    for (y = 0; y < dest->height; y++) {
        for (x = 0; x < PUZZLE3D_width; x++) {
            short pixel = *source++;

            ((unsigned short *)row)[x] = ((pixel >> 1) & 0x7fe0) | (pixel & 0x1f);
        }
        row += dest->pitch;
    }
}

Texture3d *PUZZLE3D_LoadTexture(char *path)
{
    SurfaceDesc desc;
    Surface *surface = SCENE_LoadSurface(path);
    Texture3d *texture;
    unsigned char *row;
    int x;
    int y;

    if (!surface)
        DEBUG_Error("Unable to open %s", path);
    DRAW_LockSurface(surface, &desc);
    texture = malloc(sizeof(*texture));
    if (!texture)
        DEBUG_Error("Alloc failed!");
    texture->pixels = malloc(desc.width * desc.height * sizeof(*texture->pixels));
    if (!texture->pixels)
        DEBUG_Error("Alloc failed!");
    texture->width = (short)desc.width;
    texture->height = (short)desc.height;
    switch (texture->width) {
    case 2:
        texture->widthShift = 1;
        break;
    case 4:
        texture->widthShift = 2;
        break;
    case 8:
        texture->widthShift = 3;
        break;
    case 16:
        texture->widthShift = 4;
        break;
    case 32:
        texture->widthShift = 5;
        break;
    case 64:
        texture->widthShift = 6;
        break;
    case 128:
        texture->widthShift = 7;
        break;
    case 256:
        texture->widthShift = 8;
        break;
    }
    row = desc.pixels;
    for (y = 0; y < desc.height; y++) {
        for (x = 0; x < desc.width; x++) {
            short pixel = ((short *)row)[x];

            if (desc.greenMask == GREEN_MASK_555)
                pixel = PUZZLE_Rgb((unsigned char)(pixel >> 10) << 3, (unsigned char)(pixel >> 5) << 3,
                    (unsigned char)pixel << 3);
            texture->pixels[y * desc.width + x] = pixel;
        }
        row += desc.pitch;
    }
    WINDRAW_UnlockSurface(surface);
    WINDRAW_DestroySurface(surface);
    return texture;
}

Material *PUZZLE3D_CreateMaterial(int flags)
{
    Material *material = malloc(sizeof(*material));

    memset(material, 0, sizeof(*material));
    material->sides[0].flags = flags;
    material->sides[0].unused = 0;
    material->sides[0].texture = 0;
    material->sides[1].flags = 0;
    material->sides[1].unused = 0;
    material->sides[1].texture = 0;
    return material;
}

static void puzzle3d_DestroyTexture(Texture3d *texture)
{
    if (texture) {
        if (texture->pixels)
            free(texture->pixels);
        texture->pixels = 0;
        free(texture);
    }
}

void PUZZLE3D_DestroyMaterial(Material *material)
{
    if (material) {
        if (material->sides[0].texture)
            puzzle3d_DestroyTexture(material->sides[0].texture);
        if (material->sides[1].texture)
            puzzle3d_DestroyTexture(material->sides[1].texture);
        free(material);
    }
}

/* the meshes have z pointing up */
void PUZZLE3D_SwapAxes(Vector3 *point)
{
    float y = point->y;

    point->y = -point->z;
    point->z = y;
}

/*
 * The flat triangle is computed with 24 bits of precision and rounding towards zero. This stands in for that: the
 * sum of two numbers cut to the 24 bits of a float, towards zero, but with the range of a double. A difference
 * that a double cannot hold has to be rounded down as well.
 */
static double puzzle3d_Truncate(double first, double second)
{
    double sum = first + second;

    union {
        double value;
        int64_t bits;
    } result;

    result.value = sum;
    if ((result.value == first || result.value == second) && first * second < 0.0)
        result.value *= 1.0 - 1.0e-12;
    result.bits &= ~(int64_t)0x1fffffff;
    return result.value;
}

static int puzzle3d_Ceil(float value)
{
    return (int)puzzle3d_Truncate(value, 0.999f);
}

void PUZZLE3D_FillTriangle(void)
{
    Vector2 *top = PUZZLE3D_triangleCorners[0];
    Vector2 *middle = PUZZLE3D_triangleCorners[1];
    Vector2 *bottom = PUZZLE3D_triangleCorners[2];
    Vector2 *other;
    int topRow;
    int middleRow;
    int bottomRow;
    float middleWidth, middleHeight, totalWidth, totalHeight, lowerWidth, lowerHeight;
    float middleSlope, totalSlope, lowerSlope;
    float cross;
    double longEdge;
    double shortEdge;
    int longIsLeft;

    if (bottom->y < middle->y) {
        other = middle;
        middle = bottom;
        bottom = other;
    }
    if (bottom->y < top->y) {
        other = top;
        top = bottom;
        bottom = other;
    }
    if (middle->y < top->y) {
        other = top;
        top = middle;
        middle = other;
    }
    topRow = puzzle3d_Ceil(top->y);
    middleRow = puzzle3d_Ceil(middle->y);
    bottomRow = puzzle3d_Ceil(bottom->y);
    if (topRow == middleRow && topRow == bottomRow)
        return;

    middleWidth = (float)puzzle3d_Truncate(middle->x, -top->x);
    middleHeight = (float)puzzle3d_Truncate(middle->y, -top->y);
    totalWidth = (float)puzzle3d_Truncate(bottom->x, -top->x);
    totalHeight = (float)puzzle3d_Truncate(bottom->y, -top->y);
    lowerWidth = (float)puzzle3d_Truncate(bottom->x, -middle->x);
    lowerHeight = (float)puzzle3d_Truncate(bottom->y, -middle->y);
    cross = (float)puzzle3d_Truncate(puzzle3d_Truncate((double)totalWidth * middleHeight, 0.0),
        -puzzle3d_Truncate((double)middleWidth * totalHeight, 0.0));
    if (cross == 0.0f)
        return;

    middleSlope =
        middleHeight > 0.0f ? (float)puzzle3d_Truncate((double)middleWidth / middleHeight, 0.0) : middleHeight;
    totalSlope = totalHeight > 0.0f ? (float)puzzle3d_Truncate((double)totalWidth / totalHeight, 0.0) : totalHeight;
    lowerSlope = lowerHeight > 0.0f ? (float)puzzle3d_Truncate((double)lowerWidth / lowerHeight, 0.0) : lowerHeight;
    longIsLeft = middleHeight > 0.0f ? middleSlope > totalSlope : middleWidth >= 0.0f;

    longEdge = puzzle3d_Truncate(top->x,
        puzzle3d_Truncate((double)puzzle3d_Truncate((float)topRow, -top->y) * totalSlope, 0.0));
    if (middleRow > topRow) {
        shortEdge = puzzle3d_Truncate(top->x,
            puzzle3d_Truncate((double)puzzle3d_Truncate((float)topRow, -top->y) * middleSlope, 0.0));
        if (longIsLeft)
            puzzle3d_FillRows(topRow, middleRow - topRow, &longEdge, totalSlope, &shortEdge, middleSlope);
        else
            puzzle3d_FillRows(topRow, middleRow - topRow, &shortEdge, middleSlope, &longEdge, totalSlope);
    }
    if (bottomRow > middleRow) {
        shortEdge = puzzle3d_Truncate(middle->x,
            puzzle3d_Truncate((double)puzzle3d_Truncate((float)middleRow, -middle->y) * lowerSlope, 0.0));
        if (longIsLeft)
            puzzle3d_FillRows(middleRow, bottomRow - middleRow, &longEdge, totalSlope, &shortEdge, lowerSlope);
        else
            puzzle3d_FillRows(middleRow, bottomRow - middleRow, &shortEdge, lowerSlope, &longEdge, totalSlope);
    }
}

/* the colour holds two pixels, and is written so that the second one lands on the odd ones */
static void puzzle3d_FillRows(int y, unsigned int rows, double *left, float leftStep, double *right, float rightStep)
{
    int columns = PUZZLE3D_trianglePitch / (int)sizeof(unsigned short);

    /* A nearly horizontal edge can extend past either end of the row even with all corners on screen. */
    do {
        int start = (int)CLAMP(*left, 0, columns);
        int end = (int)CLAMP(*right, 0, columns);

        if (y >= 0 && y < PUZZLE3D_triangleHeight && end > start) {
            unsigned char *row = PUZZLE3D_trianglePixels + y * PUZZLE3D_trianglePitch;
            int width = end - start;
            unsigned short *pixel = (unsigned short *)row + start;

            if ((intptr_t)pixel & 2) {
                *pixel++ = (unsigned short)PUZZLE3D_color;
                width--;
            }
            for (; width > 1; width -= 2) {
                memcpy(pixel, &PUZZLE3D_color, sizeof(PUZZLE3D_color));
                pixel += 2;
            }
            if (width)
                *pixel = (unsigned short)PUZZLE3D_color;
        }
        *left = puzzle3d_Truncate(*left, leftStep);
        *right = puzzle3d_Truncate(*right, rightStep);
        y++;
    } while (--rows != 0);
}
