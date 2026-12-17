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

static float g_scale = 1.0f;
static bool g_init = false;
static int64_t g_realBase, g_fakeBase;
static pthread_mutex_t g_mtx = PTHREAD_MUTEX_INITIALIZER;
static int (*old_cgt)(clockid_t, struct timespec *) = nullptr;

static inline int64_t ns(const timespec &t) {
    return (int64_t)t.tv_sec * 1000000000LL + t.tv_nsec;
}

int my_cgt(clockid_t clk, struct timespec *ts) {
    int r = old_cgt(clk, ts);
    if (r != 0 || clk != CLOCK_MONOTONIC) return r;
    int64_t real = ns(*ts);
    pthread_mutex_lock(&g_mtx);
    if (!g_init) { g_realBase = g_fakeBase = real; g_init = true; }
    int64_t fake = g_fakeBase + (int64_t)((real - g_realBase) * (double)g_scale);
    pthread_mutex_unlock(&g_mtx);
    ts->tv_sec = fake / 1000000000LL;
    ts->tv_nsec = fake % 1000000000LL;
    return 0;
}

void SetScale(float s) {
    if (!old_cgt) return;
    timespec t; old_cgt(CLOCK_MONOTONIC, &t);
    int64_t real = ns(t);
    pthread_mutex_lock(&g_mtx);
    if (g_init) {
        g_fakeBase += (int64_t)((real - g_realBase) * (double)g_scale);
        g_realBase = real;
    }
    g_scale = s;
    pthread_mutex_unlock(&g_mtx);
}

__attribute__((constructor))
static void InitSpeedHook() {
    DobbyHook((void *)clock_gettime, (void *)my_cgt, (void **)&old_cgt);
}
