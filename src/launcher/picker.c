#include "launcher/picker.h"

#ifdef SDL_PLATFORM_ANDROID

#include <jni.h>

static SDL_DialogFileCallback finish;

/* Android exposes chosen files as SAF document URIs rather than POSIX paths. FlaklypaActivity mirrors the chosen
   directory structure in cache where each file stores its document URI. */
static void picker_Show(const char *method, SDL_DialogFileCallback callback)
{
    JNIEnv *env = SDL_GetAndroidJNIEnv();
    jobject activity = SDL_GetAndroidActivity();
    jclass type;

    if (!env || !activity) {
        callback(NULL, NULL, -1);
        return;
    }
    type = (*env)->GetObjectClass(env, activity);
    finish = callback;
    if (type) {
        jmethodID id = (*env)->GetMethodID(env, type, method, "()V");

        if (id)
            (*env)->CallVoidMethod(env, activity, id);
        else
            callback(NULL, NULL, -1);
        (*env)->DeleteLocalRef(env, type);
    } else {
        callback(NULL, NULL, -1);
    }
    (*env)->DeleteLocalRef(env, activity);
}

void PICKER_ChooseFiles(SDL_Window *window, SDL_DialogFileCallback callback)
{
    (void)window;
    picker_Show("chooseFiles", callback);
}

void PICKER_ChooseDirectory(SDL_Window *window, SDL_DialogFileCallback callback)
{
    (void)window;
    picker_Show("chooseDirectory", callback);
}

JNIEXPORT void JNICALL Java_no_flaklypanative_flaklypa_FlaklypaActivity_finishChoice(JNIEnv *env, jclass type,
    jobjectArray paths)
{
    int count = paths ? (*env)->GetArrayLength(env, paths) : 0;
    char **list = SDL_calloc(count + 1, sizeof(*list));
    int i;

    (void)type;
    /* The system can restart the process while the user picks files. */
    if (!list || !finish) {
        SDL_free(list);
        return;
    }
    for (i = 0; i < count; i++) {
        jstring path = (*env)->GetObjectArrayElement(env, paths, i);
        const char *text = path ? (*env)->GetStringUTFChars(env, path, NULL) : NULL;

        list[i] = SDL_strdup(text ? text : "");
        if (text)
            (*env)->ReleaseStringUTFChars(env, path, text);
        if (path)
            (*env)->DeleteLocalRef(env, path);
    }
    finish(NULL, paths ? (const char *const *)list : NULL, -1);
    for (i = 0; i < count; i++)
        SDL_free(list[i]);
    SDL_free(list);
}

SDL_IOStream *PICKER_Open(const char *path)
{
    char *address = SDL_LoadFile(path, NULL);
    SDL_IOStream *stream = address ? SDL_IOFromFile(address, "rb") : NULL;

    SDL_free(address);
    return stream;
}

#else

static const char *picker_FindDownloads(void)
{
    const char *downloads = SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS);

    return downloads && SDL_GetPathInfo(downloads, NULL) ? downloads : NULL;
}

void PICKER_ChooseFiles(SDL_Window *window, SDL_DialogFileCallback callback)
{
    static const SDL_DialogFileFilter filters[] = {
        {"CD-filer og arkiver", "iso;bin;cue;img;ccd;mdf;mds;nrg;zip;7z;rar"},
        {"Alle filer", "*"},
    };

    SDL_ShowOpenFileDialog(callback, NULL, window, filters, SDL_arraysize(filters), picker_FindDownloads(), true);
}

void PICKER_ChooseDirectory(SDL_Window *window, SDL_DialogFileCallback callback)
{
    SDL_ShowOpenFolderDialog(callback, NULL, window, picker_FindDownloads(), true);
}

SDL_IOStream *PICKER_Open(const char *path)
{
    return SDL_IOFromFile(path, "rb");
}

#endif
