#include "platform/thread.h"

#include <setjmp.h>

#include <SDL3/SDL.h>

#include "platform/windows.h"

/* The clock starts at a number that differs from one run to the next, like the time since Windows was started. */
#define START_MASK 0x0fffffff

typedef struct {
    LPTHREAD_START_ROUTINE start;
    void *param;
    SDL_Thread *thread;
    SDL_AtomicInt isRunning;
    SDL_AtomicInt isTerminated;
    DWORD result;
    jmp_buf end;
} Thread;

/* The game never uses more than one thread besides its own. */
static Thread thread;
static _Thread_local int isInThread;

DWORD timeGetTime(void)
{
    static DWORD start;

    if (!start) {
        SDL_Time now;

        SDL_GetCurrentTime(&now);
        start = (DWORD)(now / SDL_NS_PER_MS & START_MASK) | 1;
    }
    return start + (DWORD)SDL_GetTicks();
}

MMRESULT timeBeginPeriod(UINT period)
{
    return 0;
}

MMRESULT timeEndPeriod(UINT period)
{
    return 0;
}

void Sleep(DWORD milliseconds)
{
    SDL_Delay(milliseconds);
}

void InitializeCriticalSection(CRITICAL_SECTION *section)
{
    *section = (CRITICAL_SECTION)SDL_CreateMutex();
}

void DeleteCriticalSection(CRITICAL_SECTION *section)
{
    SDL_DestroyMutex((SDL_Mutex *)*section);
}

void EnterCriticalSection(CRITICAL_SECTION *section)
{
    SDL_LockMutex((SDL_Mutex *)*section);
}

void LeaveCriticalSection(CRITICAL_SECTION *section)
{
    SDL_UnlockMutex((SDL_Mutex *)*section);
}

HANDLE CreateMutex(void *security, BOOL owned, LPCSTR name)
{
    return NULL;
}

BOOL ReleaseMutex(HANDLE mutex)
{
    return TRUE;
}

DWORD GetLastError(void)
{
    return ERROR_SUCCESS;
}

static int SDLCALL thread_Run(void *unused)
{
    isInThread = 1;
    if (!setjmp(thread.end))
        thread.result = thread.start(thread.param);
    SDL_SetAtomicInt(&thread.isRunning, 0);
    return 0;
}

static void thread_Join(void)
{
    SDL_WaitThread(thread.thread, NULL);
    thread.thread = NULL;
}

HANDLE CreateThread(void *security, DWORD stackSize, LPTHREAD_START_ROUTINE start, LPVOID param, DWORD flags,
    DWORD *threadId)
{
    SDL_PropertiesID properties = SDL_CreateProperties();

    thread_Join();
    thread.start = start;
    thread.param = param;
    SDL_SetAtomicInt(&thread.isRunning, 1);
    SDL_SetAtomicInt(&thread.isTerminated, 0);
    SDL_SetPointerProperty(properties, SDL_PROP_THREAD_CREATE_ENTRY_FUNCTION_POINTER, (void *)(intptr_t)thread_Run);
    SDL_SetStringProperty(properties, SDL_PROP_THREAD_CREATE_NAME_STRING, "game");
    SDL_SetNumberProperty(properties, SDL_PROP_THREAD_CREATE_STACKSIZE_NUMBER, stackSize);
    thread.thread = SDL_CreateThreadWithProperties(properties);
    SDL_DestroyProperties(properties);
    return thread.thread ? &thread : NULL;
}

BOOL GetExitCodeThread(HANDLE handle, DWORD *code)
{
    if (!handle)
        return FALSE;
    *code = SDL_GetAtomicInt(&thread.isRunning) ? STILL_ACTIVE : thread.result;
    return TRUE;
}

BOOL TerminateThread(HANDLE handle, DWORD code)
{
    SDL_SetAtomicInt(&thread.isTerminated, 1);
    thread_Join();
    thread.result = code;
    return TRUE;
}

/* A thread cannot be stopped from the outside on every system, so this is called from what the threads of the game
   do all the time. */
void THREAD_EndIfTerminated(void)
{
    if (isInThread && SDL_GetAtomicInt(&thread.isTerminated))
        longjmp(thread.end, 1);
}

BOOL CloseHandle(HANDLE handle)
{
    return TRUE;
}

DWORD MsgWaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL waitAll, DWORD timeout, DWORD wakeMask)
{
    return WAIT_TIMEOUT;
}
