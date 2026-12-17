#include <list>
#include <vector>
#include <cstring>
#include <pthread.h>
#include <thread>
#include <string>
#include <jni.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <dlfcn.h>
#include <time.h>
#include "Includes/Logger.h"
#include "Includes/obfuscate.h"
#include "Includes/Utils.hpp"
#include "Menu/Menu.hpp"
#include "Menu/Jni.hpp"
#include "Includes/Macros.h"
#include "dobby.h"

// ---------- Speed (time scale) ----------
static float g_scale = 1.0f;
static bool g_init = false;
static int64_t g_realBase, g_fakeBase;
static pthread_mutex_t g_mtx = PTHREAD_MUTEX_INITIALIZER;
static int (*old_cgt)(clockid_t, struct timespec *) = nullptr;

static inline int64_t ns(const timespec &t) {
    return (int64_t) t.tv_sec * 1000000000LL + t.tv_nsec;
}

int my_cgt(clockid_t clk, struct timespec *ts) {
    int r = old_cgt(clk, ts);
    if (r != 0 || ts == nullptr || clk != CLOCK_MONOTONIC) return r;
    int64_t real = ns(*ts);
    pthread_mutex_lock(&g_mtx);
    if (!g_init) { g_realBase = g_fakeBase = real; g_init = true; }
    int64_t fake = g_fakeBase + (int64_t) ((real - g_realBase) * (double) g_scale);
    pthread_mutex_unlock(&g_mtx);
    ts->tv_sec = fake / 1000000000LL;
    ts->tv_nsec = fake % 1000000000LL;
    return 0;
}

void SetScale(float s) {
    if (!old_cgt) return;
    timespec t;
    old_cgt(CLOCK_MONOTONIC, &t);
    int64_t real = ns(t);
    pthread_mutex_lock(&g_mtx);
    if (g_init) {
        g_fakeBase += (int64_t) ((real - g_realBase) * (double) g_scale);
        g_realBase = real;
    }
    g_scale = s;
    pthread_mutex_unlock(&g_mtx);
}

// Helper so the call compiles with either Dobby signature (void* or function pointer)
struct AnyPtr {
    void *p;
    template<class T> operator T() const { return (T) p; }
};

// ---------- Menu ----------
jobjectArray GetFeatureList(JNIEnv *env, jobject context) {
    jobjectArray ret;

    const char *features[] = {
            OBFUSCATE("SeekBar_Speed (10 = normal)_1_30"),
    };

    int Total_Feature = (sizeof features / sizeof features[0]);
    ret = (jobjectArray)
            env->NewObjectArray(Total_Feature, env->FindClass(OBFUSCATE("java/lang/String")),
                                env->NewStringUTF(""));

    for (int i = 0; i < Total_Feature; i++)
        env->SetObjectArrayElement(ret, i, env->NewStringUTF(features[i]));

    return (ret);
}

void Changes(JNIEnv *env, jclass clazz, jobject obj, jint featNum, jstring featName, jint value, jlong Lvalue, jboolean boolean, jstring text) {
    switch (featNum) {
        case 0:
            SetScale((float) value / 10.0f);
            break;
        default:
            break;
    }
}

// Runs when System.loadLibrary is called
__attribute__((constructor))
void lib_main() {
    DobbyHook((void *) clock_gettime, AnyPtr{(void *) my_cgt}, AnyPtr{(void *) &old_cgt});
    LOGI(OBFUSCATE("Speed hook installed"));
}
      - uses: actions/upload-artifact@v4
        with:
          name: so
          if-no-files-found: warn
          path: |
            app/build/intermediates/cxx/Debug/*/obj/local/arm64-v8a/*.so
            app/build/intermediates/cxx/Debug/*/lib/arm64-v8a/*.so
