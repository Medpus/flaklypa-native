#include "launcher/update.h"

#include <stdint.h>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#elif defined(SDL_PLATFORM_ANDROID)
#include "platform/android.h"
#endif

#define UPDATE_HOST "github.com"
#define UPDATE_PATH "/Medpus/flaklypa-native/releases/latest"
#define UPDATE_URL "https://" UPDATE_HOST UPDATE_PATH
#define UPDATE_TAG_MARKER "/releases/tag/"
#define UPDATE_USER_AGENT "flaklypa-native"
#define UPDATE_TIMEOUT_MS 4000
#define UPDATE_VERSION_SIZE 32

static SDL_Mutex *updateMutex;
static int updateStarted;
static int updateActive;
static Uint32 updateEvent;
static char updateVersion[UPDATE_VERSION_SIZE];

static int update_ParseVersion(const char *text, int parts[3])
{
    int i;

    if (!text)
        return 0;
    if (*text == 'v' || *text == 'V')
        text++;
    if (*text < '0' || *text > '9')
        return 0;
    parts[0] = parts[1] = parts[2] = 0;
    for (i = 0; i < 3; i++) {
        int value = 0;

        if (*text < '0' || *text > '9')
            return 0;
        while (*text >= '0' && *text <= '9') {
            if (value > 100000)
                return 0;
            value = value * 10 + (*text++ - '0');
        }
        parts[i] = value;
        if (*text == '\0')
            return 1;
        if (*text != '.' || i == 2)
            return 0;
        text++;
    }
    return 1;
}

static int update_IsNewer(const char *candidate, const char *current)
{
    int latest[3];
    int installed[3];
    int i;

    if (!update_ParseVersion(candidate, latest) || !update_ParseVersion(current, installed))
        return 0;
    for (i = 0; i < 3; i++) {
        if (latest[i] != installed[i])
            return latest[i] > installed[i];
    }
    return 0;
}

static int update_ExtractVersion(const char *location, char *version, size_t size)
{
    const char *tag = location ? SDL_strstr(location, UPDATE_TAG_MARKER) : NULL;
    size_t length = 0;

    if (!tag)
        return 0;
    tag += SDL_strlen(UPDATE_TAG_MARKER);
    if (*tag == 'v' || *tag == 'V')
        tag++;
    while (tag[length] && tag[length] != '/' && tag[length] != '?' && tag[length] != '#' && tag[length] != '\r'
        && tag[length] != '\n')
        length++;
    if (!length || length >= size)
        return 0;
    SDL_memcpy(version, tag, length);
    version[length] = '\0';
    return 1;
}

#ifdef _WIN32

typedef HINTERNET(WINAPI *WinHttpOpenFn)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef BOOL(WINAPI *WinHttpSetTimeoutsFn)(HINTERNET, int, int, int, int);
typedef HINTERNET(WINAPI *WinHttpConnectFn)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
typedef HINTERNET(WINAPI *WinHttpOpenRequestFn)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
typedef BOOL(WINAPI *WinHttpSetOptionFn)(HINTERNET, DWORD, LPVOID, DWORD);
typedef BOOL(WINAPI *WinHttpSendRequestFn)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL(WINAPI *WinHttpReceiveResponseFn)(HINTERNET, LPVOID);
typedef BOOL(WINAPI *WinHttpQueryHeadersFn)(HINTERNET, DWORD, LPCWSTR, LPVOID, LPDWORD, LPDWORD);
typedef BOOL(WINAPI *WinHttpCloseHandleFn)(HINTERNET);

static int update_FetchRedirect(char *location, size_t size)
{
    SDL_SharedObject *library = SDL_LoadObject("winhttp.dll");
    WinHttpOpenFn openSession;
    WinHttpSetTimeoutsFn setTimeouts;
    WinHttpConnectFn connectHost;
    WinHttpOpenRequestFn openRequest;
    WinHttpSetOptionFn setOption;
    WinHttpSendRequestFn sendRequest;
    WinHttpReceiveResponseFn receiveResponse;
    WinHttpQueryHeadersFn queryHeaders;
    WinHttpCloseHandleFn closeHandle;
    HINTERNET session = NULL;
    HINTERNET connection = NULL;
    HINTERNET request = NULL;
    DWORD disable = WINHTTP_DISABLE_REDIRECTS;
    wchar_t wide[512];
    DWORD wideBytes = sizeof(wide);
    int found = 0;

    if (!library)
        return 0;
    openSession = (WinHttpOpenFn)SDL_LoadFunction(library, "WinHttpOpen");
    setTimeouts = (WinHttpSetTimeoutsFn)SDL_LoadFunction(library, "WinHttpSetTimeouts");
    connectHost = (WinHttpConnectFn)SDL_LoadFunction(library, "WinHttpConnect");
    openRequest = (WinHttpOpenRequestFn)SDL_LoadFunction(library, "WinHttpOpenRequest");
    setOption = (WinHttpSetOptionFn)SDL_LoadFunction(library, "WinHttpSetOption");
    sendRequest = (WinHttpSendRequestFn)SDL_LoadFunction(library, "WinHttpSendRequest");
    receiveResponse = (WinHttpReceiveResponseFn)SDL_LoadFunction(library, "WinHttpReceiveResponse");
    queryHeaders = (WinHttpQueryHeadersFn)SDL_LoadFunction(library, "WinHttpQueryHeaders");
    closeHandle = (WinHttpCloseHandleFn)SDL_LoadFunction(library, "WinHttpCloseHandle");
    if (!openSession || !setTimeouts || !connectHost || !openRequest || !setOption || !sendRequest || !receiveResponse
        || !queryHeaders || !closeHandle)
        return 0;

    session = openSession(L"flaklypa-native", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
        session = openSession(L"flaklypa-native", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
        return 0;
    setTimeouts(session, UPDATE_TIMEOUT_MS, UPDATE_TIMEOUT_MS, UPDATE_TIMEOUT_MS, UPDATE_TIMEOUT_MS);
    connection = connectHost(session, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (connection) {
        request = openRequest(connection, L"HEAD", L"/Medpus/flaklypa-native/releases/latest", NULL, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    }
    if (request && setOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable))
        && sendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        && receiveResponse(request, NULL)
        && queryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, wide, &wideBytes,
            WINHTTP_NO_HEADER_INDEX)) {
        char *utf8 = SDL_iconv_string("UTF-8", "UTF-16LE", (const char *)wide, wideBytes + sizeof(wchar_t));

        if (utf8) {
            SDL_strlcpy(location, utf8, size);
            SDL_free(utf8);
            found = *location != '\0';
        }
    }
    if (request)
        closeHandle(request);
    if (connection)
        closeHandle(connection);
    closeHandle(session);
    return found;
}

#elif defined(SDL_PLATFORM_ANDROID)

static int update_FetchRedirect(char *location, size_t size)
{
    return ANDROID_FetchRedirect(UPDATE_URL, location, size);
}

#else

/* Stable libcurl ABI option and info numbers, avoiding a compile-time dependency on libcurl headers. */
#define CURL_OPT_URL 10002
#define CURL_OPT_USERAGENT 10018
#define CURL_OPT_NOBODY 44
#define CURL_OPT_FOLLOWLOCATION 52
#define CURL_OPT_TIMEOUT 13
#define CURL_OPT_CONNECTTIMEOUT 78
#define CURL_OPT_NOSIGNAL 99
#define CURL_INFO_REDIRECT_URL (0x100000 + 31)

typedef void *(*CurlInitFn)(void);
typedef int (*CurlSetOptFn)(void *, int, ...);
typedef int (*CurlPerformFn)(void *);
typedef int (*CurlGetInfoFn)(void *, int, ...);
typedef void (*CurlCleanupFn)(void *);

static SDL_SharedObject *update_LoadCurl(void)
{
    static const char *const names[] = {
#ifdef __APPLE__
        "/usr/lib/libcurl.4.dylib",
        "libcurl.4.dylib",
#else
        "libcurl.so.4",
        "libcurl-gnutls.so.4",
        "libcurl-nss.so.4",
#endif
    };
    int i;

    for (i = 0; i < (int)SDL_arraysize(names); i++) {
        SDL_SharedObject *library = SDL_LoadObject(names[i]);

        if (library)
            return library;
    }
    return NULL;
}

static int update_FetchRedirect(char *location, size_t size)
{
    SDL_SharedObject *library = update_LoadCurl();
    CurlInitFn easyInit;
    CurlSetOptFn easySetOpt;
    CurlPerformFn easyPerform;
    CurlGetInfoFn easyGetInfo;
    CurlCleanupFn easyCleanup;
    void *handle;
    char *redirect = NULL;
    int found = 0;

    if (!library)
        return 0;
    easyInit = (CurlInitFn)SDL_LoadFunction(library, "curl_easy_init");
    easySetOpt = (CurlSetOptFn)SDL_LoadFunction(library, "curl_easy_setopt");
    easyPerform = (CurlPerformFn)SDL_LoadFunction(library, "curl_easy_perform");
    easyGetInfo = (CurlGetInfoFn)SDL_LoadFunction(library, "curl_easy_getinfo");
    easyCleanup = (CurlCleanupFn)SDL_LoadFunction(library, "curl_easy_cleanup");
    if (!easyInit || !easySetOpt || !easyPerform || !easyGetInfo || !easyCleanup)
        return 0;

    handle = easyInit();
    if (!handle)
        return 0;
    easySetOpt(handle, CURL_OPT_URL, UPDATE_URL);
    easySetOpt(handle, CURL_OPT_USERAGENT, UPDATE_USER_AGENT);
    easySetOpt(handle, CURL_OPT_NOBODY, (intptr_t)1);
    easySetOpt(handle, CURL_OPT_FOLLOWLOCATION, (intptr_t)0);
    easySetOpt(handle, CURL_OPT_TIMEOUT, (intptr_t)(UPDATE_TIMEOUT_MS / 1000));
    easySetOpt(handle, CURL_OPT_CONNECTTIMEOUT, (intptr_t)(UPDATE_TIMEOUT_MS / 1000));
    easySetOpt(handle, CURL_OPT_NOSIGNAL, (intptr_t)1);
    if (easyPerform(handle) == 0 && easyGetInfo(handle, CURL_INFO_REDIRECT_URL, &redirect) == 0 && redirect
        && *redirect) {
        SDL_strlcpy(location, redirect, size);
        found = 1;
    }
    easyCleanup(handle);
    return found;
}

#endif

static int SDLCALL update_Worker(void *data)
{
    char location[512];
    char candidate[UPDATE_VERSION_SIZE];
    Uint32 eventType = 0;

    (void)data;
#ifdef FLAKLYPA_VERSION
    if (!update_FetchRedirect(location, sizeof(location)))
        return 0;
    if (!update_ExtractVersion(location, candidate, sizeof(candidate)))
        return 0;
    if (!update_IsNewer(candidate, FLAKLYPA_VERSION))
        return 0;

    SDL_LockMutex(updateMutex);
    if (updateActive) {
        SDL_strlcpy(updateVersion, candidate, sizeof(updateVersion));
        eventType = updateEvent;
    }
    SDL_UnlockMutex(updateMutex);

    if (eventType) {
        SDL_Event event;

        SDL_zero(event);
        event.type = eventType;
        SDL_PushEvent(&event);
    }
#endif
    return 0;
}

void UPDATE_Start(Uint32 eventType)
{
    SDL_Thread *thread;

#ifndef FLAKLYPA_VERSION
    (void)eventType;
    return;
#else
    if (SDL_getenv("FGP_NO_OPEN"))
        return;
    if (!updateMutex) {
        updateMutex = SDL_CreateMutex();
        if (!updateMutex)
            return;
    }
    SDL_LockMutex(updateMutex);
    updateEvent = eventType;
    updateActive = 1;
    if (updateStarted) {
        SDL_UnlockMutex(updateMutex);
        return;
    }
    updateStarted = 1;
    SDL_UnlockMutex(updateMutex);

    thread = SDL_CreateThread(update_Worker, "flaklypa-update", NULL);
    if (thread)
        SDL_DetachThread(thread);
#endif
}

void UPDATE_Stop(void)
{
    if (!updateMutex)
        return;
    SDL_LockMutex(updateMutex);
    updateActive = 0;
    SDL_UnlockMutex(updateMutex);
}

int UPDATE_GetVersion(char *text, size_t size)
{
    int available = 0;

    if (!updateMutex || !text || !size)
        return 0;
    SDL_LockMutex(updateMutex);
    if (*updateVersion) {
        SDL_strlcpy(text, updateVersion, size);
        available = 1;
    }
    SDL_UnlockMutex(updateMutex);
    return available;
}

void UPDATE_OpenPage(void)
{
    SDL_OpenURL(UPDATE_URL);
}
