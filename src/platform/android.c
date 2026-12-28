#include <SDL3/SDL.h>

#ifdef SDL_PLATFORM_ANDROID

#include <jni.h>

#include "platform/android.h"

static SDL_AtomicInt keyboardHeight;
static SDL_AtomicInt safeLeft;
static SDL_AtomicInt safeTop;
static SDL_AtomicInt safeRight;
static SDL_AtomicInt safeBottom;

int ANDROID_GetKeyboardHeight(void)
{
    return SDL_GetAtomicInt(&keyboardHeight);
}

void ANDROID_GetSafeInsets(int *left, int *top, int *right, int *bottom)
{
    if (left)
        *left = SDL_GetAtomicInt(&safeLeft);
    if (top)
        *top = SDL_GetAtomicInt(&safeTop);
    if (right)
        *right = SDL_GetAtomicInt(&safeRight);
    if (bottom)
        *bottom = SDL_GetAtomicInt(&safeBottom);
}

JNIEXPORT void JNICALL Java_no_flaklypanative_flaklypa_FlaklypaActivity_setKeyboardHeight(JNIEnv *env, jclass type,
    jint height)
{
    SDL_SetAtomicInt(&keyboardHeight, height);
}

JNIEXPORT void JNICALL Java_no_flaklypanative_flaklypa_FlaklypaActivity_setSafeInsets(JNIEnv *env, jclass type,
    jint left, jint top, jint right, jint bottom)
{
    SDL_SetAtomicInt(&safeLeft, left);
    SDL_SetAtomicInt(&safeTop, top);
    SDL_SetAtomicInt(&safeRight, right);
    SDL_SetAtomicInt(&safeBottom, bottom);
}

void ANDROID_PrintFile(const char *path)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass type;
    jstring text;

    if (!env || !activity)
        return;
    type = (*env)->GetObjectClass(env, activity);
    text = (*env)->NewStringUTF(env, path);
    if (type && text) {
        jmethodID method = (*env)->GetMethodID(env, type, "printFile", "(Ljava/lang/String;)V");

        if (method)
            (*env)->CallVoidMethod(env, activity, method, text);
    }
    if (text)
        (*env)->DeleteLocalRef(env, text);
    if (type)
        (*env)->DeleteLocalRef(env, type);
    (*env)->DeleteLocalRef(env, activity);
}

int ANDROID_FetchRedirect(const char *url, char *location, size_t size)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass type;
    jstring target;
    int found = 0;

    if (!env || !activity || !url || !location || !size)
        return 0;
    type = (*env)->GetObjectClass(env, activity);
    target = (*env)->NewStringUTF(env, url);
    if (type && target) {
        jmethodID method = (*env)->GetMethodID(env, type, "fetchRedirect", "(Ljava/lang/String;)Ljava/lang/String;");

        if (method) {
            jstring result = (jstring)(*env)->CallObjectMethod(env, activity, method, target);

            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionClear(env);
            } else if (result) {
                const char *text = (*env)->GetStringUTFChars(env, result, NULL);

                if (text) {
                    SDL_strlcpy(location, text, size);
                    (*env)->ReleaseStringUTFChars(env, result, text);
                    found = *location != '\0';
                }
                (*env)->DeleteLocalRef(env, result);
            }
        }
    }
    if (target)
        (*env)->DeleteLocalRef(env, target);
    if (type)
        (*env)->DeleteLocalRef(env, type);
    (*env)->DeleteLocalRef(env, activity);
    return found;
}

#endif
