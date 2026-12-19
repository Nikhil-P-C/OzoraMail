#include "platform/Notify.h"
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include "core/Watcher.h"
#ifdef __ANDROID__
#include <android/log.h>
#include <jni.h>
#endif

namespace om::platform {

static std::atomic<bool> g_fg{true};

static bool lifecycle(void*, SDL_Event* e) {            // runs synchronously on the thread that sends the event, so it still fires while the main loop is paused
    switch (e->type) {
        case SDL_EVENT_WILL_ENTER_BACKGROUND: case SDL_EVENT_DID_ENTER_BACKGROUND: g_fg = false; break;
        case SDL_EVENT_WILL_ENTER_FOREGROUND: case SDL_EVENT_DID_ENTER_FOREGROUND: g_fg = true; break;
    }
    return true;
}

void init() { static bool done = false; if (!done) { done = true; SDL_AddEventWatch(lifecycle, nullptr); } }
bool inForeground() { return g_fg.load(); }

#ifdef __ANDROID__
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "OzoraMail", __VA_ARGS__)

bool hasBackgroundWatcher() { return true; }
void requestNotificationPermission() {
    if (SDL_GetAndroidSDKVersion() >= 33) SDL_RequestAndroidPermission("android.permission.POST_NOTIFICATIONS", [](void*, const char*, bool) {}, nullptr);
}

// ---- calls from the UI into the Activity (OzoraMailActivity) -------------------------------------------------------
void setBackgroundService(bool on) {
    JNIEnv* env = (JNIEnv*)SDL_GetAndroidJNIEnv(); jobject act = (jobject)SDL_GetAndroidActivity();
    if (!env || !act) return;
    if (jclass cls = env->GetObjectClass(act)) {
        if (jmethodID m = env->GetMethodID(cls, "setMailService", "(Z)V")) env->CallVoidMethod(act, m, (jboolean)on);
        env->DeleteLocalRef(cls);
    }
    if (env->ExceptionCheck()) { env->ExceptionClear(); LOGI("setMailService failed"); }
    env->DeleteLocalRef(act);
}

SDL_Surface* renderEmoji(const std::string& utf8, int px) {
    JNIEnv* env = (JNIEnv*)SDL_GetAndroidJNIEnv(); jobject act = (jobject)SDL_GetAndroidActivity();
    if (!env || !act) return nullptr;
    SDL_Surface* out = nullptr;
    if (jclass cls = env->GetObjectClass(act)) {
        if (jmethodID m = env->GetMethodID(cls, "renderEmoji", "(Ljava/lang/String;I)[I")) {
            jstring js = env->NewStringUTF(utf8.c_str());
            jintArray arr = (jintArray)env->CallObjectMethod(act, m, js, (jint)px);
            if (!env->ExceptionCheck() && arr) {
                const jsize n = env->GetArrayLength(arr);
                if (n > 2) {
                    std::vector<jint> buf(n); env->GetIntArrayRegion(arr, 0, n, buf.data());
                    const int w = buf[0], h = buf[1];
                    if (w > 0 && h > 0 && (jsize)(2 + w * h) <= n && (out = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ARGB8888)))
                        for (int y = 0; y < h; ++y) std::memcpy((char*)out->pixels + (size_t)y * out->pitch, &buf[2 + y * w], (size_t)w * 4);
                }
                env->DeleteLocalRef(arr);
            }
            env->DeleteLocalRef(js);
        }
        env->DeleteLocalRef(cls);
    }
    if (env->ExceptionCheck()) { env->ExceptionClear(); LOGI("renderEmoji failed"); }
    env->DeleteLocalRef(act);
    return out;
}

// ---- the background watcher, owned by MailService (works with no Activity at all) -------------------------------------
static JavaVM* g_vm = nullptr;
static jobject g_ctx = nullptr;
static jclass g_notifier = nullptr;
static jmethodID g_post = nullptr;
static Watcher g_watcher;
static std::mutex g_wmu;

static void postNotification(const std::vector<Arrival>& a) {
    if (a.empty() || !g_vm || !g_post) return;
    JNIEnv* env = nullptr; bool attached = false;
    if (g_vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK) { if (g_vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return; attached = true; }
    const Arrival& last = a.back();
    std::string label = a.size() == 1 ? "NEW MAIL" : std::to_string(a.size()) + " NEW MAILS";
    if (!last.scope.empty()) label += " - " + last.box;                      // which group mailbox
    const std::string from = a.size() == 1 ? (last.from.empty() ? "New mail" : last.from) : (last.from.empty() ? "Several senders" : "Latest: " + last.from);
    jstring jl = env->NewStringUTF(label.c_str()), jf = env->NewStringUTF(from.c_str()), jx = env->NewStringUTF(last.subject.c_str());
    env->CallStaticVoidMethod(g_notifier, g_post, g_ctx, jl, jf, jx, (jint)(std::hash<std::string>{}(last.scope) & 0x3fffffff));
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    env->DeleteLocalRef(jl); env->DeleteLocalRef(jf); env->DeleteLocalRef(jx);
    if (attached) g_vm->DetachCurrentThread();
    LOGI("notified: %zu new", a.size());
}

extern "C" JNIEXPORT void JNICALL Java_com_ozora_ozoramail_MailService_nativeStart(JNIEnv* env, jclass, jobject ctx, jstring filesDir) {
    env->GetJavaVM(&g_vm);
    if (!g_ctx) g_ctx = env->NewGlobalRef(ctx);
    if (!g_notifier) {
        jclass c = env->FindClass("com/ozora/ozoramail/MailNotifier");
        if (!c) { env->ExceptionClear(); LOGI("watcher: MailNotifier class not found"); return; }
        g_notifier = (jclass)env->NewGlobalRef(c); env->DeleteLocalRef(c);
        g_post = env->GetStaticMethodID(g_notifier, "post", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;I)V");
    }
    const char* d = env->GetStringUTFChars(filesDir, nullptr); const std::string dir = d ? d : ""; if (d) env->ReleaseStringUTFChars(filesDir, d);
    std::thread([dir] {                                                  // (re)starting joins old workers: keep that off the service's main thread
        std::lock_guard<std::mutex> l(g_wmu);
        const bool ok = g_watcher.start(dir + "/accounts.conf", dir + "/watch.state", postNotification);
        LOGI("watcher %s (%s/accounts.conf)", ok ? "started" : "has nothing to watch", dir.c_str());
    }).detach();
}
extern "C" JNIEXPORT void JNICALL Java_com_ozora_ozoramail_MailService_nativeStop(JNIEnv*, jclass) {
    std::thread([] { std::lock_guard<std::mutex> l(g_wmu); g_watcher.stop(); LOGI("watcher stopped"); }).detach();
}
#else
bool hasBackgroundWatcher() { return false; }
void requestNotificationPermission() {}
void setBackgroundService(bool) {}
SDL_Surface* renderEmoji(const std::string&, int) { return nullptr; }
#endif

} // namespace om::platform
