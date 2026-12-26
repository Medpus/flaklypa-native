#pragma once

#include "engine/draw.h"

#define PUZZLE3D_WIREFRAME 0x01
#define PUZZLE3D_FLAT 0x02
#define PUZZLE3D_TEXTURED 0x04
#define PUZZLE3D_ENVMAPPED 0x08
#define PUZZLE3D_LIT_TEXTURE 0x10
#define PUZZLE3D_LIT_ENVMAP 0x20
#define PUZZLE3D_TWO_SIDED 0x40

#define PUZZLE3D_MESH_SIZE 256
#define PUZZLE3D_SPRITES 10

typedef struct {
    float x;
    float y;
    float z;
} Vector3;

typedef struct {
    float x;
    float y;
} Vector2;

/* a key of a Kochanek-Bartels spline */
typedef struct {
    float time;
    Vector3 position;
    Vector3 incoming;
    Vector3 outgoing;
    float tension;
    float continuity;
    float bias;
    float unused[2];
} SplineKey;

typedef struct {
    SplineKey *keys;
    int count;
    int last;
} Spline;

typedef struct {
    char widthShift;
    short width;
    short height;
    unsigned short *pixels;
} Texture3d;

typedef struct {
    int flags;
    int unused;
    short color;
    float diffuse;
    float specular;
    float shininess;
    Texture3d *texture;
} MaterialSide;

typedef struct {
    MaterialSide sides[2];
} Material;

typedef struct {
    Vector3 position;
    Vector3 world;
    Vector3 screen;
    Vector3 normal;
    Vector3 rotatedNormal;
    float u;
    float v;
} Vertex;

typedef struct {
    Vertex *vertices[3];
    short indices[3];
    int visible;
    float depth;
    short drawIndex;
    Vector3 normal;
    Vector3 rotatedNormal;
    Material *material;
    unsigned char shade;
} Face;

typedef struct {
    Vertex *vertices;
    Face *faces;
    short faceCount;
    short vertexCount;
    Vector3 rotation;
    Vector3 position;
    Vector3 scale;
    float matrix[4][4];
    float rotationMatrix[4][4];
    Material *material;
    int visible;
} Object3d;

typedef struct {
    int visible;
    Vector3 position;
    float size;
    Texture3d *texture;
} Sprite3d;

typedef struct {
    Face **drawList;
    short drawCount;
    Object3d **objects;
    short objectCount;
    short maxObjects;
    Sprite3d **sprites;
    short spriteCount;
    Vector3 position;
    Vector3 target;
    float projectionX;
    float projectionY;
    float view[4][4];
    Material *material;
    int width;
    int height;
} Scene3d;

/* a model as it is stored in the program */
typedef struct {
    short vertexCount;
    short faceCount;
    double vertices[PUZZLE3D_MESH_SIZE][3];
    double faces[PUZZLE3D_MESH_SIZE][3];
} MeshData;

extern int PUZZLE3D_color;
extern Vector2 *PUZZLE3D_triangleCorners[3];
extern int PUZZLE3D_trianglePitch;
extern int PUZZLE3D_triangleHeight;
extern unsigned char *PUZZLE3D_trianglePixels;
extern int PUZZLE3D_pitch;
extern int PUZZLE3D_height;
extern char PUZZLE3D_textureShift;
extern int PUZZLE3D_width;

Spline *PUZZLE3D_CreateSpline(int keys);
void PUZZLE3D_AddKey(Spline *spline, Vector3 point, float time);
void PUZZLE3D_DrawSpline(Spline *spline, unsigned short *pixels, int steps, unsigned char red, unsigned char green,
    unsigned char blue);
void PUZZLE3D_Identity(float matrix[4][4]);
void PUZZLE3D_Multiply(float first[4][4], float second[4][4], float result[4][4]);
void PUZZLE3D_RotateX(float matrix[4][4], float degrees);
void PUZZLE3D_RotateY(float matrix[4][4], float degrees);
void PUZZLE3D_MapTexture(Object3d *object, Texture3d *texture, unsigned char axis);
Object3d *PUZZLE3D_CreateMesh(Scene3d *scene, float scaleX, float scaleY, float scaleZ, Material *material,
    MeshData *mesh);
Object3d *PUZZLE3D_CreateBox(Scene3d *scene, float width, float height, float depth, Material *front,
    Material *material, unsigned char shade);
void PUZZLE3D_Transform(Vector3 *point, float matrix[4][4], Vector3 *result);
void PUZZLE3D_UpdateMatrix(Object3d *object);
void PUZZLE3D_SetScale(Object3d *object, float x, float y, float z);
void PUZZLE3D_SetRotation(Object3d *object, float x, float y, float z);
void PUZZLE3D_SetPosition(Object3d *object, float x, float y, float z);
void PUZZLE3D_LookAt(float matrix[4][4], Vector3 position, Vector3 target);
void PUZZLE3D_SetCamera(Scene3d *scene, float x, float y, float z, float targetX, float targetY, float targetZ);
void PUZZLE3D_Render(Scene3d *scene, unsigned short *pixels, unsigned char *shadow);
Scene3d *PUZZLE3D_Create(int width, int height, float angle, int maxObjects, int maxFaces);
void PUZZLE3D_SetPerspective(Scene3d *scene, int width, int height, float angle);
void PUZZLE3D_Destroy(Scene3d *scene);
void PUZZLE3D_CopyTo555(SurfaceDesc *dest, short *source);
Texture3d *PUZZLE3D_LoadTexture(char *path);
Material *PUZZLE3D_CreateMaterial(int flags);
void PUZZLE3D_DestroyMaterial(Material *material);
void PUZZLE3D_SwapAxes(Vector3 *point);
void PUZZLE3D_FillTriangle(void);
