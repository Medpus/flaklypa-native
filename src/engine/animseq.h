#pragma once

#include "engine/types.h"

#include "engine/scene.h"

#define ANIMSEQ_ACTOR_COUNT 6

typedef enum {
    ANIMSEQ_STILL = 1,
    ANIMSEQ_BORED,
    ANIMSEQ_CLICKED,
    ANIMSEQ_DIRECT,
    ANIMSEQ_SCENE
} AnimSequenceType;

int ANIMSEQ_IsActorShown(int actor);
int ANIMSEQ_AddActor(int actor, int hotspot);
void ANIMSEQ_RemoveActor(int actor);
int ANIMSEQ_SetSequence(int actor, Anim **anims, int type);
void ANIMSEQ_SetSequences(int actor, Anim **still, Anim **bored, Anim **clicked);
void ANIMSEQ_SetZ(int actor, int z);
void ANIMSEQ_PlayActor(int actor, Anim **anims);
void ANIMSEQ_Play(Anim **anims);
void ANIMSEQ_PlayAnim(Anim *anim);
void ANIMSEQ_Start(int actor, int type);
void ANIMSEQ_Reset(void);
void ANIMSEQ_Init(void);
int ANIMSEQ_Divide(int64_t dividend, int divisor);
