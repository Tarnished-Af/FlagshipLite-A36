/*
 * a36blur - fills in SurfaceControl.nativeSetBlurRegionsEx on phones whose
 * libandroid_runtime.so ships it as an empty function.
 *
 * The zygote loads this file through System.loadLibrary("compiler_rt"), which
 * calls JNI_OnLoad below. It registers our own version of the method, which
 * turns the Java blur description into BlurRegion structs and hands them to
 * the phone's own libgui. No system library is modified.
 */
#include <jni.h>
#include <stddef.h>
#include <stdint.h>

#define TAG "a36blur"
#define LOGI(...) __android_log_print(4, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(6, TAG, __VA_ARGS__)

extern int __android_log_print(int prio, const char *tag, const char *fmt, ...);
extern void *calloc(size_t n, size_t size);
extern void free(void *p);
extern int open(const char *path, int flags, ...);
extern long read(int fd, void *buf, size_t n);
extern int close(int fd);
extern void *dlopen(const char *path, int flags);
extern void *dlsym(void *lib, const char *name);
extern int strcmp(const char *a, const char *b);
extern int atoi(const char *s);
extern int __system_property_get(const char *name, char *value);

/* std::vector as laid out by libc++ */
struct vec { void *begin, *end, *cap; };

/* android::BlurRegion on this firmware */
struct blur_region {
    uint32_t radius;
    float corners[8];
    float alpha;
    int32_t rect[4];
    int32_t clip[4];
    float curve[6];      /* minX minY maxX maxY bias saturation */
    float bg[3];         /* amount minLevel maxLevel */
    float gradient[3];   /* amount pivotPercent direction */
    struct vec path;     /* serialized shape; always empty here */
};
_Static_assert(offsetof(struct blur_region, alpha) == 0x24, "alpha");
_Static_assert(offsetof(struct blur_region, curve) == 0x48, "curve");
_Static_assert(offsetof(struct blur_region, bg) == 0x60, "bg");
_Static_assert(offsetof(struct blur_region, path) == 0x78, "path");
_Static_assert(sizeof(struct blur_region) == 0x90, "size");

/* The struct above was only checked on this firmware. */
#define FIRMWARE "A366EXXUCDZIF"

/* SurfaceComposerClient::Transaction::setBlurRegions(
 *     const sp<SurfaceControl>&, const std::vector<BlurRegion>&) in libgui.
 * Looked up at run time: a missing symbol must not stop the phone from starting. */
#define SET_BLUR_REGIONS "_ZN7android21SurfaceComposerClient11Transaction14setBlurRegionsERKNS_2spINS_14SurfaceControlEEE" \
                         "RKNSt3__16vectorINS_10BlurRegionENS7_9allocatorIS9_EEEE"
static void *(*set_blur_regions)(void *transaction, void *const *surface, const struct vec *regions);

static jmethodID m_radius, m_corners, m_alpha, m_rect, m_clip, m_curve, m_gradient, m_bg, m_path;
static jfieldID f_rect[4], f_curve[6], f_bg[3], f_gradient[3];
static int logged_path, logged_curve, logged_clamp;

/* Test settings, read on every call so "setprop" works without a restart. */
static int setting(const char *name, int fallback) {
    char value[92] = "";
    return __system_property_get(name, value) > 0 ? atoi(value) : fallback;
}

/* Logs each different look once per app: strength, colors and gradient. */
static void report(const struct blur_region *b, int index, int count) {
    static struct { uint32_t radius; float look[12]; } seen[48];
    static int n_seen;
    static char app[64];
    float look[12];
    for (int i = 0; i < 6; i++) look[i] = b->curve[i];
    for (int i = 0; i < 3; i++) { look[6 + i] = b->bg[i]; look[9 + i] = b->gradient[i]; }
    for (int s = 0; s < n_seen; s++) {
        int same = seen[s].radius == b->radius;
        for (int i = 0; same && i < 12; i++) same = seen[s].look[i] == look[i];
        if (same) return;
    }
    if (n_seen == 48) return;
    seen[n_seen].radius = b->radius;
    for (int i = 0; i < 12; i++) seen[n_seen].look[i] = look[i];
    n_seen++;
    if (!app[0]) {
        int fd = open("/proc/self/cmdline", 02000000 /* O_CLOEXEC */);
        if (fd >= 0) { read(fd, app, sizeof(app) - 1); close(fd); }
    }
    LOGI("%s %d/%d radius=%u alpha=%.2f rect=%d,%d,%d,%d curve=%.0f,%.0f,%.0f,%.0f,%.2f,%.2f bg=%.2f,%.2f,%.2f gradient=%.2f,%.2f,%.2f",
         app, index + 1, count, b->radius, (double)b->alpha, b->rect[0], b->rect[1], b->rect[2], b->rect[3],
         (double)look[0], (double)look[1], (double)look[2], (double)look[3], (double)look[4], (double)look[5],
         (double)look[6], (double)look[7], (double)look[8], (double)look[9], (double)look[10], (double)look[11]);
}

static void read_ints(JNIEnv *env, jobject region, jmethodID getter, const jfieldID *f, int32_t *out) {
    jobject o = (*env)->CallObjectMethod(env, region, getter);
    if (!o) return;
    for (int i = 0; i < 4; i++) out[i] = (*env)->GetIntField(env, o, f[i]);
}

static void read_floats(JNIEnv *env, jobject region, jmethodID getter, const jfieldID *f, int n, float *out) {
    jobject o = (*env)->CallObjectMethod(env, region, getter);
    if (!o) return;
    for (int i = 0; i < n; i++) out[i] = (*env)->GetFloatField(env, o, f[i]);
}

static void set_regions(JNIEnv *env, jclass clazz, jlong tx, jlong sc, jobjectArray regions) {
    (void)clazz;
    if (!tx || !sc) return;
    jsize n = regions ? (*env)->GetArrayLength(env, regions) : 0;
    struct blur_region *r = n > 0 ? calloc((size_t)n, sizeof(*r)) : NULL;
    if (n > 0 && !r) return;

    int used = 0;
    for (jsize i = 0; i < n; i++) {
        if ((*env)->PushLocalFrame(env, 16)) break;
        jobject o = (*env)->GetObjectArrayElement(env, regions, i);
        if (o && (*env)->CallObjectMethod(env, o, m_path)) {
            /* A shape we cannot pass on yet: no blur looks better than a blurred box. */
            if (!logged_path) { logged_path = 1; LOGI("skipped a shaped blur region"); }
        } else if (o) {
            struct blur_region *b = &r[used++];
            /* What "not set" means for each effect. */
            b->curve[2] = b->curve[3] = 255.0f;
            b->bg[2] = 1.0f;
            b->gradient[1] = 1.0f;

            b->radius = (uint32_t)(*env)->CallIntMethod(env, o, m_radius);
            b->alpha = (*env)->CallFloatMethod(env, o, m_alpha);
            jfloatArray c = (*env)->CallObjectMethod(env, o, m_corners);
            if (c && (*env)->GetArrayLength(env, c) >= 8)
                (*env)->GetFloatArrayRegion(env, c, 0, 8, b->corners);
            read_ints(env, o, m_rect, f_rect, b->rect);
            read_ints(env, o, m_clip, f_rect, b->clip);
            read_floats(env, o, m_curve, f_curve, 6, b->curve);
            read_floats(env, o, m_bg, f_bg, 3, b->bg);
            read_floats(env, o, m_gradient, f_gradient, 3, b->gradient);
        }
        (*env)->PopLocalFrame(env, NULL);
        if ((*env)->ExceptionCheck(env)) { free(r); return; }
    }

    int scale = setting("debug.a36blur.scale", 100);
    int max = setting("debug.a36blur.max", 0);
    int plain = setting("debug.a36blur.plain", 0);
    for (int i = 0; i < used; i++) {
        report(&r[i], i, used);
        if (scale >= 0 && scale <= 400) r[i].radius = r[i].radius * (uint32_t)scale / 100;
        if (max > 0 && r[i].radius > (uint32_t)max) r[i].radius = (uint32_t)max;
        if (plain) {
            r[i].curve[0] = r[i].curve[1] = r[i].curve[4] = r[i].curve[5] = 0.0f;
            r[i].curve[2] = r[i].curve[3] = 255.0f;
        }
    }
    void *surface = (void *)(uintptr_t)sc;
    struct vec v = { r, r + used, r + used };
    set_blur_regions((void *)(uintptr_t)tx, &surface, &v);
    free(r);
}

/* Not implemented; only reports that the system asked for them. */
static void set_curve(JNIEnv *env, jclass clazz, jlong tx, jlong sc, jfloatArray curve) {
    (void)env; (void)clazz; (void)tx; (void)sc; (void)curve;
    if (!logged_curve) { logged_curve = 1; LOGI("layer color curve requested"); }
}

static void set_clamp(JNIEnv *env, jclass clazz, jlong tx, jlong sc, jboolean clamp) {
    (void)env; (void)clazz; (void)tx; (void)sc;
    if (!logged_clamp) { logged_clamp = 1; LOGI("blur clamp requested: %d", clamp); }
}

static int get_fields(JNIEnv *env, const char *cls, const char *type, const char *const *names, int n, jfieldID *out) {
    jclass c = (*env)->FindClass(env, cls);
    if (!c) return 0;
    for (int i = 0; i < n; i++)
        if (!(out[i] = (*env)->GetFieldID(env, c, names[i], type))) return 0;
    return 1;
}

static int setup(JNIEnv *env) {
    static const char *const rect[] = {"left", "top", "right", "bottom"};
    static const char *const curve[] = {"mMinX", "mMinY", "mMaxX", "mMaxY", "mCurveBias", "mSaturation"};
    static const char *const bg[] = {"mAmount", "mMinLevel", "mMaxLevel"};
    static const char *const gradient[] = {"mPercent", "mPivotPercent", "mDirection"};
    static const JNINativeMethod method = {
        "nativeSetBlurRegionsEx", "(JJ[Landroid/view/SemBlurRegionData;)V", (void *)set_regions};
    static const JNINativeMethod reports[] = {
        {"nativeSetBackgroundBlurColorCurve", "(JJ[F)V", (void *)set_curve},
        {"nativeSetBlurClamp", "(JJZ)V", (void *)set_clamp}};

    jclass c = (*env)->FindClass(env, "android/view/SemBlurRegionData");
    if (!c) return 0;
    if (!(m_radius = (*env)->GetMethodID(env, c, "getBlurRadius", "()I"))) return 0;
    if (!(m_corners = (*env)->GetMethodID(env, c, "getCornerRadii", "()[F"))) return 0;
    if (!(m_alpha = (*env)->GetMethodID(env, c, "getAlpha", "()F"))) return 0;
    if (!(m_rect = (*env)->GetMethodID(env, c, "getRect", "()Landroid/graphics/Rect;"))) return 0;
    if (!(m_clip = (*env)->GetMethodID(env, c, "getClipRect", "()Landroid/graphics/Rect;"))) return 0;
    if (!(m_curve = (*env)->GetMethodID(env, c, "getColorCurve", "()Landroid/view/SemBlurInfo$ColorCurve;"))) return 0;
    if (!(m_gradient = (*env)->GetMethodID(env, c, "getBlurGradient", "()Landroid/view/SemBlurInfo$BlurGradient;"))) return 0;
    if (!(m_bg = (*env)->GetMethodID(env, c, "getBGColorAdjustment", "()Landroid/view/SemBlurInfo$BGColorAdjustment;"))) return 0;

    if (!(m_path = (*env)->GetMethodID(env, c, "getPath", "()Landroid/graphics/Path;"))) return 0;

    if (!get_fields(env, "android/graphics/Rect", "I", rect, 4, f_rect)) return 0;
    if (!get_fields(env, "android/view/SemBlurInfo$ColorCurve", "F", curve, 6, f_curve)) return 0;
    if (!get_fields(env, "android/view/SemBlurInfo$BGColorAdjustment", "F", bg, 3, f_bg)) return 0;
    if (!get_fields(env, "android/view/SemBlurInfo$BlurGradient", "F", gradient, 3, f_gradient)) return 0;

    c = (*env)->FindClass(env, "android/view/SurfaceControl");
    if (!c || (*env)->RegisterNatives(env, c, &method, 1) != JNI_OK) return 0;
    for (int i = 0; i < 2; i++)
        if ((*env)->RegisterNatives(env, c, &reports[i], 1) != JNI_OK) (*env)->ExceptionClear(env);
    return 1;
}

__attribute__((visibility("default"))) jint JNI_OnLoad(JavaVM *vm, void *reserved) {
    (void)reserved;
    JNIEnv *env = NULL;
    char firmware[92] = "";
    __system_property_get("ro.build.version.incremental", firmware);
    if (strcmp(firmware, FIRMWARE)) {
        LOGE("made for " FIRMWARE ", this is %s; nothing changed", firmware);
        return JNI_VERSION_1_6;
    }
    void *gui = dlopen("libgui.so", 2 /* RTLD_NOW */);
    if (gui) *(void **)&set_blur_regions = dlsym(gui, SET_BLUR_REGIONS);
    if (!set_blur_regions) {
        LOGE("libgui has no setBlurRegions; nothing changed");
        return JNI_VERSION_1_6;
    }
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) return JNI_VERSION_1_6;
    if (setup(env)) {
        LOGI("blur regions enabled");
    } else {
        /* Leave the phone as it was rather than stop it from starting. */
        if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionDescribe(env); (*env)->ExceptionClear(env); }
        LOGE("this firmware has a different blur interface; nothing changed");
    }
    return JNI_VERSION_1_6;
}
