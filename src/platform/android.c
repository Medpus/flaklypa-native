#include <SDL3/SDL.h>

#ifdef SDL_PLATFORM_ANDROID

#include <jni.h>

#include "platform/android.h"

static SDL_AtomicInt keyboardHeight;

int ANDROID_GetKeyboardHeight(void)
{
    return SDL_GetAtomicInt(&keyboardHeight);
}

JNIEXPORT void JNICALL Java_no_flaklyparecomp_flaklypa_FlaklypaActivity_setKeyboardHeight(JNIEnv *env, jclass type,
    jint height)
{
    SDL_SetAtomicInt(&keyboardHeight, height);
}

void ANDROID_PrintFile(const char *path)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass type = (*env)->GetObjectClass(env, activity);
    jstring text = (*env)->NewStringUTF(env, path);

    (*env)->CallVoidMethod(env, activity, (*env)->GetMethodID(env, type, "printFile", "(Ljava/lang/String;)V"), text);
    (*env)->DeleteLocalRef(env, text);
    (*env)->DeleteLocalRef(env, type);
    (*env)->DeleteLocalRef(env, activity);
}

#endif
