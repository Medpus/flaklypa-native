#include "engine/animseq.h"

#include <limits.h>
#include <string.h>

#include "engine/event.h"
#include "engine/handler.h"
#include "engine/macros.h"
#include "engine/mouse.h"

#define HANDLER_PRIORITY -10
#define BORED_DELAY 15000
#define BORED_DELAY_RANDOM 10000

typedef struct {
    Anim **anims;
    int count;
    int index;
    int unused;
} Sequence;

typedef struct {
    int id;
    int used;
    Anim *anim;
    Sequence still;
    Sequence bored;
    Sequence clicked;
    Sequence direct;
    int next;
    int current;
    int owner;
    int boredTime;
    int hotspot;
    int z;
} Actor;

Sequence ANIMSEQ_scene;
Actor ANIMSEQ_actors[ANIMSEQ_ACTOR_COUNT];

static int animseq_Find(int id);
static void animseq_ApplyActor(Actor *actor, Sequence *sequence);
static void animseq_SetSequence(Sequence *sequence, Anim **anims);
static int animseq_Count(Anim **anims);
static Anim *animseq_Current(Sequence *sequence);
static int animseq_Advance(Sequence *sequence, Anim **anim);
static int animseq_SetNext(int mask, int type, int owner);
static int animseq_IsIdle(int mask);
static void animseq_PlayShared(int mask, int type, Anim *anim);
static void animseq_Start(Actor *actor, int type);
static void animseq_ResetActor(Actor *actor);
static void animseq_RemoveActors(void);
static int animseq_HandleEvent(Event *event);
static void animseq_MouseDown(int hotspot, int x, int y);
static void animseq_Click(Actor *actor);
static void animseq_AnimFinished(Anim *anim);
static void animseq_NextInScene(Anim *anim);
static int animseq_Previous(Sequence *sequence, Anim **anim);
static void animseq_NextForActors(Anim *anim);
static void animseq_NextForActor(Actor *actor, Anim *anim);
static void animseq_ResetBoredTime(Actor *actor);
static int animseq_IsBored(Actor *actor);
static void animseq_KeyPress(int key);
static void animseq_SkipScene(void);

static int animseq_FindFree(void)
{
    int i;

    for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
        if (!ANIMSEQ_actors[i].used)
            return i;
    }
    return -1;
}

int ANIMSEQ_IsActorShown(int id)
{
    int i = animseq_Find(id);

    if (i >= 0) {
        Actor *actor = &ANIMSEQ_actors[i];

        if (actor->anim && SCENE_IsAdded(actor->anim))
            return 1;
    }
    return 0;
}

static int animseq_Find(int id)
{
    int i;

    for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
        if (ANIMSEQ_actors[i].used && ANIMSEQ_actors[i].id == id)
            return i;
    }
    return -1;
}

int ANIMSEQ_AddActor(int id, int hotspot)
{
    Actor *actor;
    int i;

    if (animseq_Find(id) >= 0)
        return 0;
    i = animseq_FindFree();
    if (i < 0)
        return 0;
    actor = &ANIMSEQ_actors[i];
    memset(actor, 0, sizeof(*actor));
    actor->id = id;
    actor->owner = id;
    actor->used = 1;
    actor->hotspot = hotspot;
    actor->z = 0;
    return 1;
}

void ANIMSEQ_RemoveActor(int id)
{
    int i = animseq_Find(id);

    if (i >= 0) {
        Actor *actor = &ANIMSEQ_actors[i];

        if (actor->anim && SCENE_IsAdded(actor->anim))
            SCENE_RemoveAnim(actor->anim);
        actor->used = 0;
    }
}

int ANIMSEQ_SetSequence(int id, Anim **anims, int type)
{
    int i = animseq_Find(id);

    if (i >= 0) {
        Actor *actor = &ANIMSEQ_actors[i];
        Sequence *sequence;

        switch (type) {
        case ANIMSEQ_STILL:
            sequence = &actor->still;
            break;
        case ANIMSEQ_BORED:
            sequence = &actor->bored;
            break;
        case ANIMSEQ_CLICKED:
            sequence = &actor->clicked;
            break;
        case ANIMSEQ_DIRECT:
            sequence = &actor->direct;
            break;
        default:
            return 0;
        }
        animseq_SetSequence(sequence, anims);
        animseq_ApplyActor(actor, sequence);
        return 1;
    }
    return 0;
}

static void animseq_ApplyActor(Actor *actor, Sequence *sequence)
{
    int i;

    for (i = 0; i < sequence->count; i++) {
        Anim *anim = sequence->anims[i];

        anim->hotspot = actor->hotspot;
        anim->conflicts |= actor->id;
    }
}

static void animseq_SetSequence(Sequence *sequence, Anim **anims)
{
    sequence->anims = anims;
    sequence->count = animseq_Count(anims);
    sequence->index = 0;
    sequence->unused = 0;
}

static int animseq_Count(Anim **anims)
{
    int count;

    if (!anims)
        return 0;
    for (count = 0; anims[count]; count++)
        ;
    return count;
}

void ANIMSEQ_SetSequences(int id, Anim **still, Anim **bored, Anim **clicked)
{
    ANIMSEQ_SetSequence(id, still, ANIMSEQ_STILL);
    ANIMSEQ_SetSequence(id, bored, ANIMSEQ_BORED);
    ANIMSEQ_SetSequence(id, clicked, ANIMSEQ_CLICKED);
}

void ANIMSEQ_SetZ(int id, int z)
{
    int i = animseq_Find(id);

    if (i >= 0)
        ANIMSEQ_actors[i].z = z;
}

void ANIMSEQ_PlayActor(int id, Anim **anims)
{
    int i = animseq_Find(id);

    if (i >= 0) {
        Sequence *sequence;

        ANIMSEQ_SetSequence(id, anims, ANIMSEQ_DIRECT);
        sequence = &ANIMSEQ_actors[i].direct;
        if (sequence->count > 0) {
            Anim *anim = animseq_Current(sequence);

            animseq_SetNext(anim->conflicts, ANIMSEQ_DIRECT, id);
            if (animseq_IsIdle(anim->conflicts)) {
                animseq_PlayShared(anim->conflicts, ANIMSEQ_DIRECT, anim);
                animseq_Advance(sequence, NULL);
            }
        }
    }
}

static Anim *animseq_Current(Sequence *sequence)
{
    if (!sequence->count)
        return NULL;
    return sequence->anims[sequence->index];
}

static int animseq_Advance(Sequence *sequence, Anim **anim)
{
    if (anim)
        *anim = NULL;
    if (!sequence->count)
        return 1;
    if (anim)
        *anim = sequence->anims[sequence->index];
    sequence->index = (sequence->index + 1) % sequence->count;
    return sequence->index == 0;
}

static int animseq_SetNext(int mask, int type, int owner)
{
    int count = 0;
    int i;

    for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
        if (ANIMSEQ_actors[i].used && (ANIMSEQ_actors[i].id & mask)) {
            Actor *actor = &ANIMSEQ_actors[i];

            actor->next = type;
            if (owner)
                actor->owner = owner;
            count++;
        }
    }
    return count;
}

static int animseq_IsIdle(int mask)
{
    int i;

    for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
        Actor *actor = &ANIMSEQ_actors[i];

        if (actor->used && (actor->id & mask) && actor->anim && SCENE_IsPlaying(actor->anim))
            return 0;
    }
    return 1;
}

static void animseq_PlayShared(int mask, int type, Anim *anim)
{
    int z = INT_MIN;
    int i;

    for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
        Actor *actor = &ANIMSEQ_actors[i];

        if (actor->used && (actor->id & mask)) {
            if (actor->anim && SCENE_IsAdded(actor->anim))
                SCENE_RemoveAnim(actor->anim);
            actor->current = type;
            actor->anim = anim;
            actor->next = ANIMSEQ_STILL;
            z = MAX(z, actor->z);
        }
    }
    SCENE_PlayAnim(anim);
    if (!anim->defaultZ && z != INT_MIN)
        SCENE_SetAnimZ(anim, z);
}

void ANIMSEQ_Play(Anim **anims)
{
    animseq_SetSequence(&ANIMSEQ_scene, anims);
    if (ANIMSEQ_scene.count > 0) {
        Anim *anim = animseq_Current(&ANIMSEQ_scene);

        animseq_SetNext(anim->conflicts, ANIMSEQ_SCENE, 0);
        if (animseq_IsIdle(anim->conflicts)) {
            animseq_PlayShared(anim->conflicts, ANIMSEQ_SCENE, anim);
            animseq_Advance(&ANIMSEQ_scene, NULL);
            EVENT_SetCursor(CURSOR_none);
        } else {
            EVENT_SetCursor(CURSOR_wait);
        }
    }
}

void ANIMSEQ_PlayAnim(Anim *anim)
{
    static Anim *anims[2];

    anims[0] = anim;
    ANIMSEQ_Play(anims);
}

void ANIMSEQ_Start(int id, int type)
{
    int i = animseq_Find(id);

    if (i >= 0)
        animseq_Start(&ANIMSEQ_actors[i], type);
}

static void animseq_Start(Actor *actor, int type)
{
    Sequence *sequence;
    Anim *anim;

    if (actor->owner != actor->id) {
        int i = animseq_Find(actor->owner);

        actor->owner = actor->id;
        actor = &ANIMSEQ_actors[i];
    }
    switch (type) {
    case ANIMSEQ_STILL:
        sequence = &actor->still;
        break;
    case ANIMSEQ_BORED:
        sequence = &actor->bored;
        break;
    case ANIMSEQ_CLICKED:
        sequence = &actor->clicked;
        break;
    case ANIMSEQ_DIRECT:
        sequence = &actor->direct;
        break;
    case ANIMSEQ_SCENE:
        sequence = &ANIMSEQ_scene;
        break;
    default:
        return;
    }
    anim = animseq_Current(sequence);
    if (animseq_IsIdle(anim->conflicts)) {
        switch (type) {
        case ANIMSEQ_CLICKED:
        case ANIMSEQ_SCENE:
            EVENT_SetCursor(CURSOR_none);
            break;
        }
        animseq_PlayShared(anim->conflicts, type, anim);
        animseq_Advance(sequence, NULL);
    }
}

void ANIMSEQ_Reset(void)
{
    int i;

    for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
        Actor *actor = &ANIMSEQ_actors[i];

        if (actor->used)
            animseq_ResetActor(actor);
    }
    ANIMSEQ_scene.index = 0;
    ANIMSEQ_scene.count = 0;
    ANIMSEQ_scene.anims = NULL;
    EVENT_SetCursor(NULL);
}

static void animseq_ResetActor(Actor *actor)
{
    actor->next = ANIMSEQ_STILL;
    if (actor->anim && SCENE_IsPlaying(actor->anim))
        SCENE_StopAnim(actor->anim);
    animseq_Start(actor, ANIMSEQ_STILL);
}

void ANIMSEQ_Init(void)
{
    HANDLER_Add(HANDLER_PRIORITY, animseq_HandleEvent);
}

static void animseq_End(void)
{
    animseq_RemoveActors();
    animseq_SetSequence(&ANIMSEQ_scene, NULL);
    HANDLER_Remove(HANDLER_PRIORITY, animseq_HandleEvent);
}

static void animseq_RemoveActors(void)
{
    int i;

    for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
        Actor *actor = &ANIMSEQ_actors[i];

        if (actor->used)
            ANIMSEQ_RemoveActor(actor->id);
    }
}

static int animseq_HandleEvent(Event *event)
{
    switch (event->type) {
    case EVENT_MOUSE_DOWN:
        animseq_MouseDown(event->hotspot, EVENT_X(event), EVENT_Y(event));
        break;
    case EVENT_ANIM_FINISHED:
        animseq_AnimFinished((Anim *)event->data);
        break;
    case EVENT_KEY_PRESS:
        animseq_KeyPress(event->position);
        break;
    case EVENT_END_SCENE:
        animseq_End();
        break;
    }
    return 0;
}

static void animseq_MouseDown(int hotspot, int x, int y)
{
    int i;

    if (hotspot) {
        for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
            if (ANIMSEQ_actors[i].used) {
                Actor *actor = &ANIMSEQ_actors[i];

                if (actor->hotspot == hotspot) {
                    animseq_Click(actor);
                    break;
                }
            }
        }
    }
}

static void animseq_Click(Actor *actor)
{
    if (actor->next == ANIMSEQ_STILL && actor->clicked.count) {
        Anim *anim = animseq_Current(&actor->clicked);

        animseq_SetNext(anim->conflicts, ANIMSEQ_CLICKED, actor->id);
        EVENT_SetCursor(CURSOR_wait);
    }
}

static void animseq_AnimFinished(Anim *anim)
{
    animseq_NextInScene(anim);
    animseq_NextForActors(anim);
}

static void animseq_NextInScene(Anim *anim)
{
    Anim *last;
    int i = animseq_Previous(&ANIMSEQ_scene, &last);

    if (last != anim)
        return;
    if (!anim->conflicts && SCENE_IsAdded(anim))
        SCENE_RemoveAnim(anim);
    if (ANIMSEQ_scene.count <= i + 1) {
        EVENT_SetCursor(NULL);
        HANDLER_Post(EVENT_SEQUENCE_FINISHED, 0, 0, 0, 0, 0, (intptr_t)ANIMSEQ_scene.anims, 0);
    } else {
        Anim *next = animseq_Current(&ANIMSEQ_scene);

        if (!SCENE_IsPlaying(next)) {
            animseq_SetNext(next->conflicts, ANIMSEQ_SCENE, 0);
            if (animseq_IsIdle(next->conflicts)) {
                animseq_Advance(&ANIMSEQ_scene, NULL);
                animseq_PlayShared(next->conflicts, ANIMSEQ_SCENE, next);
            }
        }
    }
}

static int animseq_Previous(Sequence *sequence, Anim **anim)
{
    int i;

    if (sequence->count <= 0)
        i = -1;
    else if (!sequence->index)
        i = sequence->count - 1;
    else
        i = sequence->index - 1;
    if (anim) {
        *anim = i >= 0 ? sequence->anims[i] : NULL;
    }
    return i;
}

static void animseq_NextForActors(Anim *anim)
{
    int i;

    for (i = 0; i < ANIMSEQ_ACTOR_COUNT; i++) {
        if (ANIMSEQ_actors[i].used) {
            Actor *actor = &ANIMSEQ_actors[i];

            if (actor->anim == anim)
                animseq_NextForActor(actor, anim);
        }
    }
}

static void animseq_NextForActor(Actor *actor, Anim *anim)
{
    if (actor->anim == anim) {
        switch (actor->current) {
        case ANIMSEQ_CLICKED:
            EVENT_SetCursor(NULL);
        case ANIMSEQ_BORED:
        case ANIMSEQ_DIRECT:
        case ANIMSEQ_SCENE:
            animseq_ResetBoredTime(actor);
            break;
        }
        switch (actor->next) {
        case ANIMSEQ_STILL:
            if (animseq_IsBored(actor))
                actor->next = ANIMSEQ_BORED;
            break;
        }
        animseq_Start(actor, actor->next);
    }
}

static void animseq_ResetBoredTime(Actor *actor)
{
    actor->boredTime = EVENT_GetTime() + BORED_DELAY;
    actor->boredTime += EVENT_Random(BORED_DELAY_RANDOM);
}

static int animseq_IsBored(Actor *actor)
{
    if (!actor->bored.count)
        return 0;
    return EVENT_GetTime() >= actor->boredTime;
}

static void animseq_KeyPress(int key)
{
    if (key == ' ') {
        animseq_SkipScene();
        ANIMSEQ_Reset();
    }
}

static void animseq_SkipScene(void)
{
    int i;

    for (i = 0; i < ANIMSEQ_scene.count; i++) {
        Anim *anim = ANIMSEQ_scene.anims[i];

        if (SCENE_IsPlaying(anim))
            SCENE_RemoveAnim(anim);
    }
    animseq_SetSequence(&ANIMSEQ_scene, NULL);
}

int ANIMSEQ_Divide(int64_t dividend, int divisor)
{
    return (int)(dividend / divisor);
}
