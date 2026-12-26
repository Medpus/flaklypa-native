#include "racing/blit.h"

#include <math.h>
#include <stddef.h>

#include "engine/macros.h"
#include "engine/platform.h"
#include "engine/types.h"

#define PI 3.14159265f
#define HALF_PI 1.57079633f

#define FIXED_SHIFT 16
#define FIXED_UNIT (1 << FIXED_SHIFT)
#define FIXED_ONE 65536.0f
#define CORNERS 4
#define MAX_CLIPPED_VERTICES 128

/* The pivoted texture reaches this far ahead of and behind the point it turns around, in half sizes */
#define PIVOT_FRONT -0.3f
#define PIVOT_BACK -1.7f

typedef struct Vertex {
    float x;
    float y;
    float top;
    int row;
    float u;
    float v;
    struct Vertex *next;
    struct Vertex *previous;
} Vertex;

/* a * x + b * y > distance on the inside */
typedef struct {
    float a;
    float b;
    float distance;
} Plane;

static void blit_FillPolygon(unsigned short *dest, Vertex *polygon, int count, int pitch, unsigned short *texture,
    int dudx, int dvdx, unsigned short colorKey);
static void blit_ClipPolygon(Vertex *polygon, int count, Plane *planes, int planeCount, Vertex **result,
    int *resultCount);
static Vertex *blit_AddVertex(Vertex *from, Vertex *to, float t);

static Plane clipPlanes[] = {
    {1.0f, 0.0f, 160.0f},
    {-1.0f, 0.0f, -639.0f},
    {0.0f, 1.0f, 0.0f},
    {0.0f, -1.0f, -479.0f},
};
static int clipPlaneCount = LENGTH(clipPlanes);

static int clipVertexCount;
static Vertex clipVertices[MAX_CLIPPED_VERTICES];

void BLIT_DrawRotated(unsigned short *dest, Texture *texture, float x, float y, float angle, float scale, int pitch,
    ClipRect *clip)
{
    Vertex corners[CORNERS];
    Vertex *polygon;
    unsigned short colorKey;
    float u;
    float v;
    float du;
    Unrounded turned;
    float dx;
    float dy;
    float sideX;
    Unrounded sideY;
    Unrounded nearX;
    Unrounded nearY;
    Unrounded farX;
    Unrounded farY;
    Unrounded dy02;
    Unrounded dy12;
    Unrounded inverse;
    int count;
    int dudx;
    int dvdx;
    int i;

    colorKey = texture->pixels[0];
    clipPlanes[0].distance = (float)clip->left;
    clipPlanes[1].distance = -(float)clip->right;
    clipPlanes[2].distance = (float)clip->top;
    clipPlanes[3].distance = -(float)clip->bottom;

    turned = angle + PI;
    dx = -((Unrounded)cos(-turned) * texture->halfWidth * scale);
    dy = -((Unrounded)sin(-turned) * texture->halfWidth * scale);
    sideX = -(Unrounded)cos(-(turned + HALF_PI)) * texture->halfHeight * scale;
    sideY = -(Unrounded)sin(-(turned + HALF_PI)) * texture->halfHeight * scale;

    nearX = x + dx;
    corners[0].x = nearX - sideX;
    nearY = y + dy;
    corners[0].y = nearY - sideY;
    u = texture->u;
    corners[0].u = u;
    v = texture->v;
    corners[0].v = v;

    farX = x - dx;
    corners[1].x = farX - sideX;
    farY = y - dy;
    corners[1].y = farY - sideY;
    u = texture->width;
    corners[1].u = u + texture->u;
    v = texture->v;
    corners[1].v = v;

    corners[2].x = farX + sideX;
    corners[2].y = (float)farY + sideY;
    u = texture->width;
    corners[2].u = u + texture->u;
    v = texture->height;
    corners[2].v = v + texture->v;

    corners[3].x = (float)nearX + sideX;
    corners[3].y = (float)nearY + sideY;
    u = texture->u;
    corners[3].u = u;
    v = texture->height;
    corners[3].v = v + texture->v;

    dy12 = corners[1].y - corners[2].y;
    dy02 = corners[0].y - corners[2].y;
    inverse = 1.0f / ((corners[0].x - corners[2].x) * dy12 - (corners[1].x - corners[2].x) * dy02) * FIXED_ONE;
    du = -texture->width;
    dudx = (int)(inverse * (du * dy12));
    dvdx = (int)(-(inverse * ((dy12 - dy02) * texture->height)));

    for (i = 0; i < CORNERS; i++) {
        corners[i].next = &corners[(i + 1) & (CORNERS - 1)];
        corners[i].previous = &corners[(i - 1) & (CORNERS - 1)];
    }
    blit_ClipPolygon(corners, CORNERS, clipPlanes, clipPlaneCount, &polygon, &count);
    if (polygon)
        blit_FillPolygon(dest, polygon, count, pitch, texture->pixels, dudx, dvdx, colorKey);
}

/* A side of the polygon on the row that is drawn, in fixed point */
typedef struct {
    int x;
    int xStep;
    int u;
    int uStep;
    int v;
    int vStep;
} Edge;

/* Values that do not fit keep their low bits */
static __inline int blit_ToFixed(double value)
{
    return (int)(int64_t)(value * FIXED_ONE);
}

/* Starts an edge on the first row below from. The steps are kept when the edge goes no further down */
static __inline void blit_StartEdge(Edge *edge, const Vertex *from, const Vertex *to)
{
    double height;
    double prestep;
    double slope;

    height = (double)to->y - from->y;
    if (height > 0.0) {
        prestep = (double)from->top - from->y;
        slope = ((double)to->x - from->x) / height;
        edge->xStep = blit_ToFixed(slope);
        edge->x = blit_ToFixed(prestep * slope + from->x);
        slope = ((double)to->u - from->u) / height;
        edge->uStep = blit_ToFixed(slope);
        edge->u = blit_ToFixed(prestep * slope + from->u);
        slope = ((double)to->v - from->v) / height;
        edge->vStep = blit_ToFixed(slope);
        edge->v = blit_ToFixed(prestep * slope + from->v);
    } else {
        edge->x = blit_ToFixed(from->x);
        edge->u = blit_ToFixed(from->u);
        edge->v = blit_ToFixed(from->v);
    }
}

static void blit_FillPolygon(unsigned short *dest, Vertex *polygon, int count, int pitch, unsigned short *texture,
    int dudx, int dvdx, unsigned short colorKey)
{
    Vertex *vertex;
    Vertex *left;
    Vertex *right;
    Vertex *lowest;
    Vertex *next;
    Edge leftEdge = {0};
    Edge rightEdge = {0};
    unsigned short *line;
    unsigned short *out;
    unsigned short texel;
    int u;
    int v;
    int offset;
    int width;
    int x;
    int y;
    int i;

    /* Moves the corners to where pixel centers have whole coordinates */
    vertex = polygon;
    for (i = 0; i < count; i++) {
        vertex->x -= 0.5f;
        vertex->y -= 0.5f;
        vertex->top = (float)ceil(vertex->y);
        vertex->row = (int)vertex->top;
        vertex = vertex->next;
    }

    left = polygon;
    lowest = polygon;
    vertex = polygon->next;
    for (i = 1; i < count; i++) {
        if (vertex->y < left->y)
            left = vertex;
        if (vertex->y > lowest->y)
            lowest = vertex;
        vertex = vertex->next;
    }

    y = left->row;
    if (y == lowest->row)
        return;
    right = left;
    if (y == left->next->row)
        right = left->next;
    else if (y == left->previous->row)
        left = left->previous;

    line = dest + y * pitch;
    do {
        if (y >= left->row) {
            next = left->previous;
            while (next->row == left->row && next != lowest) {
                left = next;
                next = next->previous;
            }
            blit_StartEdge(&leftEdge, left, next);
            left = next;
        } else {
            leftEdge.x += leftEdge.xStep;
            leftEdge.u += leftEdge.uStep;
            leftEdge.v += leftEdge.vStep;
        }

        if (y >= right->row) {
            next = right->next;
            while (next->row == right->row && next != lowest) {
                right = next;
                next = next->next;
            }
            blit_StartEdge(&rightEdge, right, next);
            right = next;
        } else {
            rightEdge.x += rightEdge.xStep;
        }

        x = (unsigned int)(leftEdge.x + FIXED_UNIT) >> FIXED_SHIFT;
        width = ((unsigned int)(rightEdge.x + FIXED_UNIT) >> FIXED_SHIFT) - x - 1;
        if (width > 0) {
            /* From the left edge to the first pixel that is drawn */
            offset = ((leftEdge.x + FIXED_UNIT) & ~(FIXED_UNIT - 1)) - leftEdge.x;
            u = leftEdge.u + (int)(((int64_t)dudx * offset) >> FIXED_SHIFT);
            v = leftEdge.v + (int)(((int64_t)dvdx * offset) >> FIXED_SHIFT);
            out = line + x;
            do {
                texel =
                    texture[((unsigned int)v >> FIXED_SHIFT) * BLIT_TEXTURE_WIDTH + ((unsigned int)u >> FIXED_SHIFT)];
                u += dudx;
                v += dvdx;
                if (texel != colorKey)
                    *out = texel;
                out++;
            } while (--width);
        }
        line += pitch;
    } while (++y < lowest->row);
}

static void blit_ClipPolygon(Vertex *polygon, int count, Plane *planes, int planeCount, Vertex **result,
    int *resultCount)
{
    Plane *plane;
    Vertex *head;
    Vertex *first;
    Vertex *vertex;
    Vertex *next;
    Vertex *added;
    Vertex *last;
    Unrounded distance;
    float nextDistance;
    int newCount;
    int code;
    int i;
    int j;

    head = polygon;
    clipVertexCount = 0;
    for (i = 0; i < planeCount; i++) {
        plane = &planes[i];
        first = head;
        vertex = head;
        head = NULL;
        newCount = 0;
        distance = plane->a * vertex->x + plane->b * vertex->y - plane->distance;
        for (j = 0; j < count; j++) {
            next = vertex->next;
            if (!next)
                next = first;
            nextDistance = plane->a * next->x + plane->b * next->y - plane->distance;
            code = 0;
            if (distance <= 0.0f)
                code = 1;
            if (nextDistance <= 0.0f)
                code |= 2;
            switch (code) {
            case 0:
                if (!head) {
                    last = vertex;
                    head = vertex;
                    newCount++;
                } else {
                    last->next = vertex;
                    vertex->previous = last;
                    last = vertex;
                    newCount++;
                }
                break;
            case 1:
                added = blit_AddVertex(vertex, next, -(distance / (nextDistance - distance)));
                if (!head) {
                    last = added;
                    head = added;
                    newCount++;
                } else {
                    last->next = added;
                    added->previous = last;
                    last = added;
                    newCount++;
                }
                break;
            case 2:
                added = blit_AddVertex(vertex, next, -(distance / (nextDistance - distance)));
                if (!head) {
                    head = vertex;
                } else {
                    last->next = vertex;
                    vertex->previous = last;
                }
                vertex->next = added;
                added->previous = vertex;
                last = added;
                newCount += 2;
                break;
            }
            if (head)
                last->next = NULL;
            vertex = next;
            distance = nextDistance;
        }
        if (!head) {
            *resultCount = 0;
            *result = NULL;
            return;
        }
        head->previous = last;
        count = newCount;
    }
    if (head)
        last->next = head;
    *result = head;
    *resultCount = count;
}

static Vertex *blit_AddVertex(Vertex *from, Vertex *to, float t)
{
    Vertex *vertex;

    vertex = &clipVertices[clipVertexCount++];
    vertex->x = (to->x - from->x) * t + from->x;
    vertex->y = (to->y - from->y) * t + from->y;
    vertex->u = (to->u - from->u) * t + from->u;
    vertex->v = (to->v - from->v) * t + from->v;
    return vertex;
}

void BLIT_DrawPivoted(unsigned short *dest, Texture *texture, float x, float y, float angle, float scale, int pitch,
    ClipRect *clip)
{
    Vertex corners[CORNERS];
    Vertex *polygon;
    unsigned short colorKey;
    float u;
    float v;
    float du;
    Unrounded turned;
    Unrounded cosine;
    Unrounded sine;
    float frontX;
    float frontY;
    float backX;
    float backY;
    float leftX;
    float leftY;
    float rightX;
    Unrounded rightY;
    Unrounded nearX;
    Unrounded nearY;
    Unrounded farX;
    Unrounded farY;
    Unrounded dy02;
    Unrounded dy12;
    Unrounded inverse;
    int count;
    int dudx;
    int dvdx;
    int i;

    colorKey = texture->pixels[0];
    clipPlanes[0].distance = (float)clip->left;
    clipPlanes[1].distance = -(float)clip->right;
    clipPlanes[2].distance = (float)clip->top;
    clipPlanes[3].distance = -(float)clip->bottom;

    turned = angle + PI;
    cosine = (Unrounded)cos(-turned) * texture->halfWidth * scale;
    backX = cosine * PIVOT_BACK;
    sine = (Unrounded)sin(-turned) * texture->halfWidth * scale;
    backY = sine * PIVOT_BACK;
    frontX = (float)cosine * PIVOT_FRONT;
    frontY = sine * PIVOT_FRONT;
    cosine = (Unrounded)cos(-(turned + HALF_PI)) * texture->halfHeight * scale;
    leftX = cosine * PIVOT_FRONT;
    sine = (Unrounded)sin(-(turned + HALF_PI)) * texture->halfHeight * scale;
    leftY = sine * PIVOT_FRONT;
    rightX = (float)cosine * PIVOT_BACK;
    rightY = sine * PIVOT_BACK;

    nearX = x + frontX;
    corners[0].x = nearX - leftX;
    nearY = y + frontY;
    corners[0].y = nearY - leftY;
    u = texture->u;
    corners[0].u = u;
    v = texture->v;
    corners[0].v = v;

    farX = x - backX;
    corners[1].x = farX - leftX;
    farY = y - backY;
    corners[1].y = farY - leftY;
    u = texture->width;
    corners[1].u = u + texture->u;
    v = texture->v;
    corners[1].v = v;

    corners[2].x = farX + rightX;
    corners[2].y = (float)farY + rightY;
    u = texture->width;
    corners[2].u = u + texture->u;
    v = texture->height;
    corners[2].v = v + texture->v;

    corners[3].x = (float)nearX + rightX;
    corners[3].y = (float)nearY + rightY;
    u = texture->u;
    corners[3].u = u;
    v = texture->height;
    corners[3].v = v + texture->v;

    dy12 = corners[1].y - corners[2].y;
    dy02 = corners[0].y - corners[2].y;
    inverse = 1.0f / ((corners[0].x - corners[2].x) * dy12 - (corners[1].x - corners[2].x) * dy02) * FIXED_ONE;
    du = -texture->width;
    dudx = (int)(inverse * (du * dy12));
    dvdx = (int)(-(inverse * ((dy12 - dy02) * texture->height)));

    for (i = 0; i < CORNERS; i++) {
        corners[i].next = &corners[(i + 1) & (CORNERS - 1)];
        corners[i].previous = &corners[(i - 1) & (CORNERS - 1)];
    }
    blit_ClipPolygon(corners, CORNERS, clipPlanes, clipPlaneCount, &polygon, &count);
    if (polygon)
        blit_FillPolygon(dest, polygon, count, pitch, texture->pixels, dudx, dvdx, colorKey);
}
