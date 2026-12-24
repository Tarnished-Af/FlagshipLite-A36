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
extern void *memcpy(void *to, const void *from, size_t n);
extern int open(const char *path, int flags, ...);
extern long read(int fd, void *buf, size_t n);
extern int close(int fd);
extern int pthread_mutex_lock(void *mutex);
extern int pthread_mutex_unlock(void *mutex);
extern void *dlopen(const char *path, int flags);
extern void *dlsym(void *lib, const char *name);
extern int strcmp(const char *a, const char *b);
extern int atoi(const char *s);
extern unsigned long strtoul(const char *s, char **end, int base);
struct time { long seconds, nanoseconds; };
extern int clock_gettime(int clock, struct time *now);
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
    struct vec path;     /* serialized shape; always empty here, see cut_shape() */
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
static int logged_curve, logged_clamp;

/* Test settings, read on every call so "setprop" works without a restart. */
static int setting(const char *name, int fallback) {
    char value[92] = "";
    return __system_property_get(name, value) > 0 ? atoi(value) : fallback;
}

/* Logs each different look once per app: colors and gradient. */
static void report(const struct blur_region *b, int index, int count) {
    static struct { float look[12]; } seen[48];
    static int n_seen;
    static char app[64];
    float look[12];
    for (int i = 0; i < 6; i++) look[i] = b->curve[i];
    for (int i = 0; i < 3; i++) { look[6 + i] = b->bg[i]; look[9 + i] = b->gradient[i]; }
    for (int s = 0; s < n_seen; s++) {
        int same = 1;
        for (int i = 0; same && i < 12; i++) same = seen[s].look[i] == look[i];
        if (same) return;
    }
    if (n_seen == 48) return;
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

/*
 * Tint. One UI sends a color curve with each region, but this phone's
 * surfaceflinger draws only the blur. So the blur goes on a layer of its own
 * behind the window, and flat gray layers between that and the window get
 * close to what the curves do: they narrow the brightness range and mute the
 * colors, without touching the text.
 */
#define MAX_TINTS 32
#define MAX_WINDOWS 16
#define KEYS_LIGHT 24        /* percent; measured on photos of a stock PIN pad */
#define KEYS_COLOR 1.25f     /* how much of the wallpaper's color that light has, against white */
#define CARDS 60             /* percent of what the curve asks for; looked most natural on the phone */
#define WIDE_SIDE 600
#define BLUR_LAYER (-1000)   /* the tints follow it, up to the window at 0 */
#define FX_SURFACE_EFFECT 0x00020000
#define NO_COLOR_FILL 0x00004000  /* without it a new layer is solid black */
#define FORMAT_TRANSLUCENT (-3)
#define FX_SURFACE_BUFFER 0x00040000
#define FORMAT_RGBA 1
#define GLOW_LAYER (-1)
#define GLOW 38              /* percent of light added to the clock digits; measured on the stock preview */
#define GLOW_COLOR 1.55f     /* how far that light leans to the color of the wallpaper */
#define GLOW_ALPHA 0.05f     /* and how much of the blur that hides */

static struct window {
    int layer_id;            /* 0: free */
    unsigned last_used;
    int shown;               /* tints in use */
    int blur_on_window;
    jlong blur;
    jlong tint[MAX_TINTS];
    jlong glow;
    uint64_t glow_key;       /* what the glow layer shows; 0: nothing */
} windows[MAX_WINDOWS];
static unsigned clock_ticks;
static long windows_lock[8];  /* zero is an unlocked pthread mutex */
static int layers_ready, logged_keys, logged_behind;
static void (*release_surface)(void *);
static jmethodID s_create, s_layer_id, s_set_layer, s_set_alpha, s_set_color, s_set_crop, s_set_corner, s_set_corners, s_reparent;

struct tint { float rgb[3], alpha; };

static struct tint gray_tint(float gray, float alpha) {
    return (struct tint){ { gray, gray, gray }, alpha };
}

struct box { int32_t left, top, right, bottom; };

/* A region with a path, for example the lock screen clock. */
struct shape {
    jobject path;
    struct box bounds;       /* of the path, in its own coordinates */
    int32_t dx, dy;          /* from there to the window */
    uint64_t key;            /* changes with the path */
    float alpha;
    int lifted;              /* One UI asks to brighten it */
};

static float clamp(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

/* Backgrounds fill the screen. The large cards in home screen edit do not start at its corner. */
static int is_background(const struct blur_region *b) {
    return b->rect[0] <= 0 && b->rect[1] <= 0 && b->rect[2] - b->rect[0] >= WIDE_SIDE && b->rect[3] - b->rect[1] >= WIDE_SIDE;
}

/*
 * PIN pad buttons lie on a blurred background and have a curve that lifts
 * dark colors, which no other surface seen so far does.
 */
static int is_key(const struct blur_region *r, int i) {
    return i > 0 && is_background(&r[0]) && !is_background(&r[i]) && r[i].curve[1] - r[i].curve[0] > 25.0f;
}

/* Backgrounds: matched to a screenshot of the stock quick panel. */
static struct tint background_tint(const struct blur_region *b) {
    float range_in = b->curve[2] - b->curve[0], range_out = b->curve[3] - b->curve[1];
    struct tint t = gray_tint((b->curve[1] + b->curve[3]) / 510.0f, range_in > 0.0f ? 1.0f - range_out / range_in : 0.0f);
    /* The shade sends no curve but a highest brightness. */
    if (t.alpha <= 0.0f && b->bg[0] > 0.0f) t = gray_tint(0.0f, 1.0f - b->bg[2]);
    return t;
}

static jclass keep_class(JNIEnv *env, const char *name) {
    jclass c = (*env)->FindClass(env, name);
    return c ? (*env)->NewGlobalRef(env, c) : NULL;
}

/*
 * Color. One UI's curves also make colors richer, which light cannot do. But
 * light in the color of the wallpaper comes close, so this keeps how far the
 * wallpaper's average color is from gray.
 */
static float wallpaper[3];
static long wallpaper_time;
static int wallpaper_state;  /* 0: not set up, 1: ready, -1: not available */
static jclass c_app, c_manager;
static jmethodID m_app, m_manager, m_colors, m_all, m_entries, m_array, m_key, m_value, m_int;

static int setup_wallpaper(JNIEnv *env) {
    jclass colors = (*env)->FindClass(env, "android/app/WallpaperColors"), map = colors ? (*env)->FindClass(env, "java/util/Map") : NULL;
    jclass set = map ? (*env)->FindClass(env, "java/util/Set") : NULL, entry = set ? (*env)->FindClass(env, "java/util/Map$Entry") : NULL;
    jclass number = entry ? (*env)->FindClass(env, "java/lang/Integer") : NULL;
    return number && (c_app = keep_class(env, "android/app/ActivityThread")) && (c_manager = keep_class(env, "android/app/WallpaperManager")) &&
        (m_app = (*env)->GetStaticMethodID(env, c_app, "currentApplication", "()Landroid/app/Application;")) &&
        (m_manager = (*env)->GetStaticMethodID(env, c_manager, "getInstance", "(Landroid/content/Context;)Landroid/app/WallpaperManager;")) &&
        (m_colors = (*env)->GetMethodID(env, c_manager, "getWallpaperColors", "(I)Landroid/app/WallpaperColors;")) &&
        (m_all = (*env)->GetMethodID(env, colors, "getAllColors", "()Ljava/util/Map;")) &&
        (m_entries = (*env)->GetMethodID(env, map, "entrySet", "()Ljava/util/Set;")) &&
        (m_array = (*env)->GetMethodID(env, set, "toArray", "()[Ljava/lang/Object;")) &&
        (m_key = (*env)->GetMethodID(env, entry, "getKey", "()Ljava/lang/Object;")) &&
        (m_value = (*env)->GetMethodID(env, entry, "getValue", "()Ljava/lang/Object;")) &&
        (m_int = (*env)->GetMethodID(env, number, "intValue", "()I"));
}

/* How far a sum of colors is from gray. */
static void away_from_gray(const float *sum, float total, float *out) {
    float gray = (0.2126f * sum[0] + 0.7152f * sum[1] + 0.0722f * sum[2]) / total;
    for (int c = 0; c < 3; c++) out[c] = sum[c] / total - gray;
}

static void add_color(uint32_t color, float weight, float *sum) {
    for (int c = 0; c < 3; c++) sum[c] += weight * (float)(color >> (16 - 8 * c) & 255) / 255.0f;
}

/* Returns the number of colors that the system knows, or -1 without a wallpaper color. */
static int read_wallpaper(JNIEnv *env, float *out) {
    jobject app = (*env)->CallStaticObjectMethod(env, c_app, m_app);
    jobject manager = app ? (*env)->CallStaticObjectMethod(env, c_manager, m_manager, app) : NULL;
    jobject colors = manager ? (*env)->CallObjectMethod(env, manager, m_colors, 2 /* FLAG_LOCK */) : NULL;
    if (manager && !colors && !(*env)->ExceptionCheck(env)) colors = (*env)->CallObjectMethod(env, manager, m_colors, 1 /* FLAG_SYSTEM */);
    jobject map = colors ? (*env)->CallObjectMethod(env, colors, m_all) : NULL;
    jobject set = map ? (*env)->CallObjectMethod(env, map, m_entries) : NULL;
    jobjectArray entries = set ? (*env)->CallObjectMethod(env, set, m_array) : NULL;
    jsize n = entries ? (*env)->GetArrayLength(env, entries) : 0;
    float sum[3] = { 0 }, total = 0.0f;
    for (jsize i = 0; i < n; i++) {
        jobject entry = (*env)->GetObjectArrayElement(env, entries, i);
        jobject key = entry ? (*env)->CallObjectMethod(env, entry, m_key) : NULL, value = key ? (*env)->CallObjectMethod(env, entry, m_value) : NULL;
        if (!value) return -1;
        uint32_t color = (uint32_t)(*env)->CallIntMethod(env, key, m_int);
        /* The number of pixels, but 0 for all colors if the system was only told the main ones. */
        float weight = (float)(*env)->CallIntMethod(env, value, m_int) + 1.0f;
        add_color(color, weight, sum);
        total += weight;
        (*env)->DeleteLocalRef(env, value);
        (*env)->DeleteLocalRef(env, key);
        (*env)->DeleteLocalRef(env, entry);
    }
    if (total > 0.0f) away_from_gray(sum, total, out);
    return colors ? n : -1;
}

/* Reads the wallpaper's color again if the last time is some seconds ago. */
static void update_wallpaper(JNIEnv *env) {
    struct time now = { 0 };
    clock_gettime(1 /* CLOCK_MONOTONIC */, &now);
    if (wallpaper_state < 0 || (wallpaper_state && now.seconds - wallpaper_time < 5) || (*env)->PushLocalFrame(env, 32)) return;
    wallpaper_time = now.seconds;
    if (!wallpaper_state) wallpaper_state = setup_wallpaper(env) ? 1 : -1;
    float color[3] = { 0 };
    int n = wallpaper_state > 0 ? read_wallpaper(env, color) : -1;
    static int last = -2;
    if (wallpaper_state < 0) LOGE("no access to the wallpaper's color; light is white");
    if ((*env)->ExceptionCheck(env)) n = -1;
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    if (n != last || color[0] != wallpaper[0] || color[1] != wallpaper[1] || color[2] != wallpaper[2])
        LOGI("wallpaper: %d colors, light %+.2f %+.2f %+.2f", n, (double)color[0], (double)color[1], (double)color[2]);
    last = n;
    memcpy(wallpaper, color, sizeof(color));
}

/* Light of the given brightness that leans to the color of the wallpaper. */
static void wallpaper_light(float light, float strength, float *rgb) {
    strength *= (float)setting("debug.a36blur.color", 100) / 100.0f;
    float color[3] = { wallpaper[0], wallpaper[1], wallpaper[2] }, sum[3] = { 0 };
    char fixed[92] = "";
    /* A color to use instead of the wallpaper's, such as c03060. */
    if (__system_property_get("debug.a36blur.rgb", fixed) == 6) {
        add_color((uint32_t)strtoul(fixed, NULL, 16), 1.0f, sum);
        away_from_gray(sum, 1.0f, color);
    }
    for (int c = 0; c < 3; c++) rgb[c] = clamp(light + strength * color[c], 0.0f, 1.0f);
}

/* PIN pad buttons: as bright as light can be, in the color of the wallpaper. */
static struct tint key_tint(float alpha) {
    struct tint t = { .alpha = alpha };
    wallpaper_light(0.4f, KEYS_COLOR, t.rgb);
    float most = t.rgb[0] > t.rgb[1] ? t.rgb[0] : t.rgb[1];
    if (t.rgb[2] > most) most = t.rgb[2];
    for (int c = 0; c < 3; c++) t.rgb[c] = most > 0.0f ? t.rgb[c] / most : 1.0f;
    return t;
}

/* Cards: the straight line through the curve, shifted by its bias. */
static struct tint card_tint(const struct blur_region *b) {
    float range_in = b->curve[2] - b->curve[0];
    if (range_in <= 0.0f) return gray_tint(0.0f, 0.0f);
    float slope = (b->curve[3] - b->curve[1]) / range_in;
    float black = b->curve[1] - b->curve[0] * slope + b->curve[4];
    float white = clamp((black + 255.0f * slope) / 255.0f, 0.0f, 1.0f);
    black = clamp(black / 255.0f, 0.0f, 1.0f);
    float alpha = 1.0f - (white - black);
    return gray_tint(alpha > 0.0f ? clamp(black / alpha, 0.0f, 1.0f) : 0.0f, alpha);
}

static void let_go(JNIEnv *env, jclass sc_class, jlong tx, jlong *layer) {
    if (!*layer) return;
    /* The transaction keeps its own reference until it is applied. */
    (*env)->CallStaticVoidMethod(env, sc_class, s_reparent, tx, *layer, (jlong)0);
    release_surface((void *)(uintptr_t)*layer);
    *layer = 0;
}

/* Finds the entry of a window. If there is none, takes over the one unused for longest. */
static struct window *find_window(JNIEnv *env, jclass sc_class, jlong tx, int layer_id, int create) {
    struct window *w = &windows[0];
    for (int i = 0; i < MAX_WINDOWS; i++) {
        if (windows[i].layer_id == layer_id) { w = &windows[i]; break; }
        if (windows[i].last_used < w->last_used) w = &windows[i];
    }
    if (w->layer_id != layer_id) {
        if (!create) return NULL;
        let_go(env, sc_class, tx, &w->blur);
        for (int i = 0; i < MAX_TINTS; i++) let_go(env, sc_class, tx, &w->tint[i]);
        w->layer_id = layer_id;
        let_go(env, sc_class, tx, &w->glow);
        w->glow_key = 0;
        w->shown = 0;
        w->blur_on_window = 1;  /* not known, so clear it */
    }
    w->last_used = ++clock_ticks;
    return w;
}

/* Creates a layer behind the window unless it exists. */
static int have_layer(JNIEnv *env, jclass sc_class, jlong tx, jlong sc, jlong *layer, int z, int format, int flags) {
    if (*layer) return 1;
    jstring name = (*env)->NewStringUTF(env, "a36blur");
    if (name) {
        *layer = (*env)->CallStaticLongMethod(env, sc_class, s_create, NULL, name, 0, 0, format, flags, sc, NULL);
        (*env)->DeleteLocalRef(env, name);
    }
    if ((*env)->ExceptionCheck(env) || !*layer) {
        (*env)->ExceptionClear(env);
        *layer = 0;
        layers_ready = 0;
        LOGE("cannot create a layer; tint is off");
        return 0;
    }
    (*env)->CallStaticVoidMethod(env, sc_class, s_set_layer, tx, *layer, z);
    return 1;
}

static void set_color(JNIEnv *env, jclass sc_class, jlong tx, jlong layer, const float *rgb) {
    jfloatArray color = (*env)->NewFloatArray(env, 3);
    if (!color) return;
    (*env)->SetFloatArrayRegion(env, color, 0, 3, rgb);
    (*env)->CallStaticVoidMethod(env, sc_class, s_set_color, tx, layer, color);
    (*env)->DeleteLocalRef(env, color);
}

static void set_alpha(JNIEnv *env, jclass sc_class, jlong tx, jlong layer, float alpha) {
    (*env)->CallStaticVoidMethod(env, sc_class, s_set_alpha, tx, layer, (jdouble)alpha);
}

static void show_tint(JNIEnv *env, jclass sc_class, jlong tx, jlong sc, struct window *w, const struct blur_region *b, struct tint t) {
    if (t.alpha <= 0.01f || w->shown == MAX_TINTS) return;
    jlong *layer = &w->tint[w->shown];
    if (!have_layer(env, sc_class, tx, sc, layer, BLUR_LAYER + 1 + w->shown, FORMAT_TRANSLUCENT, FX_SURFACE_EFFECT | NO_COLOR_FILL)) return;
    set_color(env, sc_class, tx, *layer, t.rgb);
    set_alpha(env, sc_class, tx, *layer, clamp(t.alpha, 0.0f, 0.9f) * b->alpha);
    (*env)->CallStaticVoidMethod(env, sc_class, s_set_crop, tx, *layer, b->rect[0], b->rect[1], b->rect[2], b->rect[3]);
    /* Two radii per corner, clockwise. Cards in a group are rounded only at the top or bottom. */
    const float *c = b->corners;
    if (c[0] == c[2] && c[0] == c[4] && c[0] == c[6])
        (*env)->CallStaticVoidMethod(env, sc_class, s_set_corner, tx, *layer, (jdouble)c[0]);
    else
        (*env)->CallStaticVoidMethod(env, sc_class, s_set_corners, tx, *layer, (jdouble)c[0], (jdouble)c[2], (jdouble)c[4], (jdouble)c[6]);
    w->shown++;
}

static void apply(jlong tx, jlong surface, struct blur_region *r, int count) {
    void *s = (void *)(uintptr_t)surface;
    struct vec v = { r, r + count, r + count };
    set_blur_regions((void *)(uintptr_t)tx, &s, &v);
}

/*
 * Glow. The clock's curve makes it much brighter, and a gray layer cannot have
 * the clock's shape. So we draw the shape ourselves into a small picture whose
 * color is brighter than its transparency allows. Drawn over the blur this
 * adds light and keeps the color. It also smooths the edges of the boxes.
 */
struct buffer_info { uint32_t width, height, layers, format; uint64_t usage; uint32_t stride, reserved0; uint64_t reserved1; };

static int (*bitmap_lock)(JNIEnv *env, jobject bitmap, void **pixels);
static int (*bitmap_unlock)(JNIEnv *env, jobject bitmap);
static void *(*buffer_from_java)(JNIEnv *env, jobject buffer);
static void (*buffer_describe)(const void *buffer, struct buffer_info *info);
static int (*buffer_lock)(void *buffer, uint64_t usage, int32_t fence, const void *rect, void **pixels);
static int (*buffer_unlock)(void *buffer, int32_t *fence);
static jclass c_bitmap, c_canvas, c_paint, c_buffer;
static jobject alpha_8;
static jmethodID m_new_bitmap, m_row_bytes, m_recycle, m_new_canvas, m_translate, m_draw_path, m_new_paint, m_new_buffer, m_close_buffer;
static jmethodID s_set_buffer, s_set_position;
static int glow_ready, logged_glow;

/* Copies the coverage of the path into pixels of the given color. */
static int fill_buffer(JNIEnv *env, jobject bitmap, int row_bytes, jobject java_buffer, int w, int h, const float *light) {
    void *buffer = buffer_from_java(env, java_buffer);
    struct buffer_info info = { 0 };
    unsigned char *from = NULL;
    uint32_t *to = NULL;
    if (!buffer || bitmap_lock(env, bitmap, (void **)&from)) return 0;
    int ok = !buffer_lock(buffer, 0x20 /* CPU_WRITE_RARELY */, -1, NULL, (void **)&to);
    if (ok) {
        uint32_t pixel[256];
        for (int i = 0; i < 256; i++) {
            pixel[i] = (uint32_t)((float)i * GLOW_ALPHA + 0.5f) << 24;
            for (int c = 0; c < 3; c++) pixel[i] |= (uint32_t)((float)i * light[c] + 0.5f) << (8 * c);
        }
        buffer_describe(buffer, &info);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) to[(uint32_t)y * info.stride + (uint32_t)x] = pixel[from[y * row_bytes + x]];
        ok = !buffer_unlock(buffer, NULL);
    }
    bitmap_unlock(env, bitmap);
    return ok;
}

/* Returns a HardwareBuffer with the shape, or NULL. */
static jobject draw_glow(JNIEnv *env, const struct shape *g, int w, int h, const float *light) {
    jobject bitmap = (*env)->CallStaticObjectMethod(env, c_bitmap, m_new_bitmap, w, h, alpha_8);
    jobject canvas = bitmap ? (*env)->NewObject(env, c_canvas, m_new_canvas, bitmap) : NULL;
    jobject paint = canvas ? (*env)->NewObject(env, c_paint, m_new_paint, 1 /* ANTI_ALIAS_FLAG */) : NULL;
    if (!paint) return NULL;
    (*env)->CallVoidMethod(env, canvas, m_translate, (jdouble)(1 - g->bounds.left), (jdouble)(1 - g->bounds.top));
    if (!(*env)->ExceptionCheck(env)) (*env)->CallVoidMethod(env, canvas, m_draw_path, g->path, paint);
    if ((*env)->ExceptionCheck(env)) return NULL;
    int row_bytes = (*env)->CallIntMethod(env, bitmap, m_row_bytes);
    jobject buffer = (*env)->CallStaticObjectMethod(env, c_buffer, m_new_buffer, w, h, FORMAT_RGBA, 1,
                                                    (jlong)0x920 /* CPU_WRITE_RARELY, GPU_SAMPLED_IMAGE, COMPOSER_OVERLAY */);
    if ((*env)->ExceptionCheck(env) || !buffer) return NULL;
    int ok = fill_buffer(env, bitmap, row_bytes, buffer, w, h, light);
    (*env)->CallVoidMethod(env, bitmap, m_recycle);
    if (ok && !(*env)->ExceptionCheck(env)) return buffer;
    (*env)->ExceptionClear(env);
    (*env)->CallVoidMethod(env, buffer, m_close_buffer);
    return NULL;
}

static void show_glow(JNIEnv *env, jclass sc_class, jlong tx, jlong sc, struct window *w, const struct shape *g) {
    int percent = setting("debug.a36blur.glow", GLOW);
    if (percent > 100) percent = 100;
    int width = g->bounds.right - g->bounds.left + 2, height = g->bounds.bottom - g->bounds.top + 2;
    int wanted = glow_ready && g->path && g->lifted && percent > 0 && width <= 2400 && height <= 2400;
    if (wanted) {
        float light[3];
        wallpaper_light((float)percent / 100.0f, GLOW_COLOR * (float)percent / GLOW, light);
        uint64_t key = g->key;
        for (int c = 0; c < 3; c++) key = key * 257 + (uint64_t)(light[c] * 255.0f) + 1;
        if (key != w->glow_key) {
            w->glow_key = 0;
            jobject buffer = draw_glow(env, g, width, height, light);
            if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
            if (buffer && have_layer(env, sc_class, tx, sc, &w->glow, GLOW_LAYER, FORMAT_RGBA, FX_SURFACE_BUFFER)) {
                (*env)->CallStaticVoidMethod(env, sc_class, s_set_buffer, tx, w->glow, buffer, (jlong)0, NULL);
                if (!(*env)->ExceptionCheck(env)) w->glow_key = key;
            }
            if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
            if (buffer) (*env)->CallVoidMethod(env, buffer, m_close_buffer);  /* the transaction has its own reference */
            if (!w->glow_key) {
                glow_ready = 0;
                LOGE("cannot draw the glow; it is off");
            } else if (!logged_glow) {
                logged_glow = 1;
                LOGI("glow: %dx%d, light %.2f %.2f %.2f", width, height, (double)light[0], (double)light[1], (double)light[2]);
            }
        }
    }
    if (!w->glow) return;
    int shown = wanted && w->glow_key;
    set_alpha(env, sc_class, tx, w->glow, shown ? g->alpha : 0.0f);
    if (shown) (*env)->CallStaticVoidMethod(env, sc_class, s_set_position, tx, w->glow, (jdouble)(g->bounds.left - 1 + g->dx), (jdouble)(g->bounds.top - 1 + g->dy));
}

/* Draws the regions, the first ones ("whole") with their tints. Returns 0 if the window itself has to carry the blur. */
static int draw_behind(JNIEnv *env, jclass sc_class, jlong tx, jlong sc, struct blur_region *r, int whole, int count, const struct shape *shape) {
    float backgrounds = (float)setting("debug.a36blur.tint", 100) / 100.0f;
    float cards = (float)setting("debug.a36blur.cards", CARDS) / 100.0f;
    float light = (float)setting("debug.a36blur.keys", KEYS_LIGHT) / 100.0f;
    int behind = setting("debug.a36blur.behind", 1);

    int id = (*env)->CallStaticIntMethod(env, sc_class, s_layer_id, sc);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); return 0; }
    if (id <= 0 || (*env)->PushLocalFrame(env, 32)) return 0;

    int keypad = 0;
    for (int i = 1; i < whole && !keypad; i++) keypad = is_key(r, i);
    if (behind && (keypad || shape->lifted)) update_wallpaper(env);

    pthread_mutex_lock(windows_lock);
    int done = 0;
    struct window *w = find_window(env, sc_class, tx, id, behind && count > 0);
    if (w) {
        int before = w->shown;
        w->shown = 0;
        if (behind && have_layer(env, sc_class, tx, sc, &w->blur, BLUR_LAYER, FORMAT_TRANSLUCENT, FX_SURFACE_EFFECT | NO_COLOR_FILL)) {
            if (keypad && !logged_keys) { logged_keys = 1; LOGI("PIN pad: %d regions", whole); }
            for (int i = 0; i < whole; i++) {
                struct tint t;
                if (keypad && is_key(r, i)) {
                    /* Same blur as the background, so the button has its color. */
                    r[i].radius = r[0].radius;
                    t = key_tint(light);
                } else if (is_background(&r[i])) {
                    t = background_tint(&r[i]);
                    /* This looked too dark on the PIN pad. */
                    t.alpha *= keypad ? 0.0f : backgrounds;
                } else {
                    t = card_tint(&r[i]);
                    t.alpha *= cards;
                }
                show_tint(env, sc_class, tx, sc, w, &r[i], t);
            }
            apply(tx, w->blur, r, count);
            show_glow(env, sc_class, tx, sc, w, shape);
            set_color(env, sc_class, tx, w->blur, (const float[]){ -1.0f, -1.0f, -1.0f });  /* no fill */
            set_alpha(env, sc_class, tx, w->blur, count > 0 ? 1.0f : 0.0f);
            if (w->blur_on_window) apply(tx, sc, NULL, 0);
            w->blur_on_window = 0;
            done = 1;
            if (!logged_behind) { logged_behind = 1; LOGI("blur drawn behind the window"); }
        } else {
            if (w->blur) {
                apply(tx, w->blur, NULL, 0);
                set_alpha(env, sc_class, tx, w->blur, 0.0f);
            }
            if (w->glow) set_alpha(env, sc_class, tx, w->glow, 0.0f);
            w->blur_on_window = 1;
        }
        for (int i = w->shown; i < before; i++)
            if (w->tint[i]) set_alpha(env, sc_class, tx, w->tint[i], 0.0f);
    }
    pthread_mutex_unlock(windows_lock);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
    return done;
}

/*
 * Shapes. One UI sends the lock screen clock as a region with a path, which
 * this phone's surfaceflinger ignores: it would blur the whole rectangle. So
 * the shape is cut into boxes, which it can draw.
 */
#define MAX_SPANS 6000
#define MAX_BOXES 500        /* each box is one more thing to draw */
#define MAX_TOLERANCE 8      /* pixels an edge may be off to save boxes */
#define FAR 16000

struct strip { int32_t top, bottom, left[2], right[2]; };  /* edges: lowest and highest */

static jclass c_region, c_iterator, c_rect;
static jmethodID m_new_region, m_new_region_box, m_set_path, m_new_iterator, m_next, m_new_rect;
static int shapes_ready, logged_shape;

static int near_edge(const int32_t *edge, int32_t v, int tolerance) {
    return v >= edge[1] - tolerance && v <= edge[0] + tolerance;
}

static void widen(int32_t *edge, int32_t v) {
    if (v < edge[0]) edge[0] = v;
    if (v > edge[1]) edge[1] = v;
}

/* Joins spans (sorted by top, then left) that follow each other downwards with nearly the same edges. */
static int join_spans(const struct box *in, int n, int tolerance, struct strip *out, int max) {
    int count = 0;
    for (int i = 0; i < n; i++) {
        int k = count - 1, looked = 0;
        for (; k >= 0 && looked < 64; k--, looked++) {
            struct strip *s = &out[k];
            if (s->bottom != in[i].top || !near_edge(s->left, in[i].left, tolerance) || !near_edge(s->right, in[i].right, tolerance)) continue;
            s->bottom = in[i].bottom;
            widen(s->left, in[i].left);
            widen(s->right, in[i].right);
            break;
        }
        if (k >= 0 && looked < 64) continue;
        if (count == max) return -1;
        out[count++] = (struct strip){ in[i].top, in[i].bottom, { in[i].left, in[i].left }, { in[i].right, in[i].right } };
    }
    return count;
}

/* Writes at most max boxes that make up the path to out, as copies of the region. Returns their number, 0 if it cannot. */
static int cut_shape(JNIEnv *env, jobject path, const struct blur_region *region, struct blur_region *out, int max, struct shape *g) {
    jobject clip = (*env)->NewObject(env, c_region, m_new_region_box, -FAR, -FAR, FAR, FAR);
    jobject shape = clip ? (*env)->NewObject(env, c_region, m_new_region) : NULL;
    if (!shape || !(*env)->CallBooleanMethod(env, shape, m_set_path, path, clip)) return 0;
    jobject iterator = (*env)->NewObject(env, c_iterator, m_new_iterator, shape);
    jobject rect = iterator ? (*env)->NewObject(env, c_rect, m_new_rect) : NULL;
    struct box *spans = rect ? calloc(MAX_SPANS, sizeof(*spans)) : NULL;
    struct strip *strips = spans ? calloc(MAX_BOXES, sizeof(*strips)) : NULL;
    int n = 0, count = -1, tolerance = 1;
    struct box all = { FAR, FAR, -FAR, -FAR };
    while (strips && n < MAX_SPANS && (*env)->CallBooleanMethod(env, iterator, m_next, rect)) {
        int32_t v[4];
        for (int i = 0; i < 4; i++) v[i] = (*env)->GetIntField(env, rect, f_rect[i]);
        struct box *b = &spans[n++];
        *b = (struct box){ v[0], v[1], v[2], v[3] };
        for (int i = 0; i < 4; i++) g->key = (g->key ^ (uint32_t)v[i]) * 1099511628211u;
        if (b->left < all.left) all.left = b->left;
        if (b->top < all.top) all.top = b->top;
        if (b->right > all.right) all.right = b->right;
        if (b->bottom > all.bottom) all.bottom = b->bottom;
    }
    if (n > 0 && n < MAX_SPANS && !(*env)->ExceptionCheck(env))
        while (tolerance <= MAX_TOLERANCE && (count = join_spans(spans, n, tolerance, strips, max)) < 0) tolerance++;

    /* A path outside of its rectangle must be relative to it. */
    const int32_t *area = region->rect;
    int inside = all.left >= area[0] - 2 && all.top >= area[1] - 2 && all.right <= area[2] + 2 && all.bottom <= area[3] + 2;
    int32_t dx = inside ? 0 : area[0], dy = inside ? 0 : area[1];
    if (!logged_shape) {
        logged_shape = 1;
        LOGI("shape: path=%d,%d,%d,%d %s, %d spans, %d boxes, tolerance %d",
             all.left, all.top, all.right, all.bottom, inside ? "in rect" : "relative", n, count, tolerance);
    }
    for (int i = 0; i < count; i++) {
        const struct strip *s = &strips[i];
        out[i] = *region;
        for (int c = 0; c < 8; c++) out[i].corners[c] = 0.0f;
        out[i].rect[0] = dx + (s->left[0] + s->left[1]) / 2;
        out[i].rect[1] = dy + s->top;
        out[i].rect[2] = dx + (s->right[0] + s->right[1]) / 2;
        out[i].rect[3] = dy + s->bottom;
    }
    g->bounds = all;
    g->dx = dx;
    g->dy = dy;
    free(strips);
    free(spans);
    return count > 0 ? count : 0;
}

static int setup_glow(JNIEnv *env, jclass sc_class) {
    void *graphics = dlopen("libjnigraphics.so", 2), *android = dlopen("libandroid.so", 2), *window = dlopen("libnativewindow.so", 2);
    if (!graphics || !android || !window) return 0;
    *(void **)&bitmap_lock = dlsym(graphics, "AndroidBitmap_lockPixels");
    *(void **)&bitmap_unlock = dlsym(graphics, "AndroidBitmap_unlockPixels");
    *(void **)&buffer_from_java = dlsym(android, "AHardwareBuffer_fromHardwareBuffer");
    *(void **)&buffer_describe = dlsym(window, "AHardwareBuffer_describe");
    *(void **)&buffer_lock = dlsym(window, "AHardwareBuffer_lock");
    *(void **)&buffer_unlock = dlsym(window, "AHardwareBuffer_unlock");
    if (!bitmap_lock || !bitmap_unlock || !buffer_from_java || !buffer_describe || !buffer_lock || !buffer_unlock) return 0;

    jclass config = (*env)->FindClass(env, "android/graphics/Bitmap$Config");
    jfieldID field = config ? (*env)->GetStaticFieldID(env, config, "ALPHA_8", "Landroid/graphics/Bitmap$Config;") : NULL;
    jobject value = field ? (*env)->GetStaticObjectField(env, config, field) : NULL;
    return value && (alpha_8 = (*env)->NewGlobalRef(env, value)) &&
        (c_bitmap = keep_class(env, "android/graphics/Bitmap")) &&
        (c_canvas = keep_class(env, "android/graphics/Canvas")) &&
        (c_paint = keep_class(env, "android/graphics/Paint")) &&
        (c_buffer = keep_class(env, "android/hardware/HardwareBuffer")) &&
        (m_new_bitmap = (*env)->GetStaticMethodID(env, c_bitmap, "createBitmap", "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;")) &&
        (m_row_bytes = (*env)->GetMethodID(env, c_bitmap, "getRowBytes", "()I")) &&
        (m_recycle = (*env)->GetMethodID(env, c_bitmap, "recycle", "()V")) &&
        (m_new_canvas = (*env)->GetMethodID(env, c_canvas, "<init>", "(Landroid/graphics/Bitmap;)V")) &&
        (m_translate = (*env)->GetMethodID(env, c_canvas, "translate", "(FF)V")) &&
        (m_draw_path = (*env)->GetMethodID(env, c_canvas, "drawPath", "(Landroid/graphics/Path;Landroid/graphics/Paint;)V")) &&
        (m_new_paint = (*env)->GetMethodID(env, c_paint, "<init>", "(I)V")) &&
        (m_new_buffer = (*env)->GetStaticMethodID(env, c_buffer, "create", "(IIIIJ)Landroid/hardware/HardwareBuffer;")) &&
        (m_close_buffer = (*env)->GetMethodID(env, c_buffer, "close", "()V")) &&
        (s_set_buffer = (*env)->GetStaticMethodID(env, sc_class, "nativeSetBuffer", "(JJLandroid/hardware/HardwareBuffer;JLjava/util/function/Consumer;)V")) &&
        (s_set_position = (*env)->GetStaticMethodID(env, sc_class, "nativeSetPosition", "(JJFF)V"));
}

static int setup_shapes(JNIEnv *env) {
    return (c_region = keep_class(env, "android/graphics/Region")) &&
        (c_iterator = keep_class(env, "android/graphics/RegionIterator")) &&
        (c_rect = keep_class(env, "android/graphics/Rect")) &&
        (m_new_region = (*env)->GetMethodID(env, c_region, "<init>", "()V")) &&
        (m_new_region_box = (*env)->GetMethodID(env, c_region, "<init>", "(IIII)V")) &&
        (m_set_path = (*env)->GetMethodID(env, c_region, "setPath", "(Landroid/graphics/Path;Landroid/graphics/Region;)Z")) &&
        (m_new_iterator = (*env)->GetMethodID(env, c_iterator, "<init>", "(Landroid/graphics/Region;)V")) &&
        (m_next = (*env)->GetMethodID(env, c_iterator, "next", "(Landroid/graphics/Rect;)Z")) &&
        (m_new_rect = (*env)->GetMethodID(env, c_rect, "<init>", "()V"));
}

static void set_regions(JNIEnv *env, jclass clazz, jlong tx, jlong sc, jobjectArray regions) {
    if (!tx || !sc) return;
    jsize n = regions ? (*env)->GetArrayLength(env, regions) : 0;
    struct blur_region *r = n > 0 ? calloc((size_t)n, sizeof(*r)) : NULL;
    if (n > 0 && !r) return;

    int used = 0, boxes = 0;
    int max_boxes = shapes_ready ? setting("debug.a36blur.shape", MAX_BOXES) : 0;  /* 0: off */
    if (max_boxes > MAX_BOXES) max_boxes = MAX_BOXES;
    struct blur_region *shape = NULL;
    struct shape glow = { .key = 14695981039346656037u };
    for (jsize i = 0; i < n; i++) {
        if ((*env)->PushLocalFrame(env, 16)) break;
        jobject keep = NULL;
        jobject o = (*env)->GetObjectArrayElement(env, regions, i);
        if (o) {
            struct blur_region *b = &r[used];
            *b = (struct blur_region){ 0 };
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

            jobject path = (*env)->CallObjectMethod(env, o, m_path);
            if (!path) {
                used++;
            } else if (!boxes && max_boxes > 0 && (shape = calloc(MAX_BOXES, sizeof(*shape)))) {
                report(b, i, n);
                boxes = cut_shape(env, path, b, shape, max_boxes, &glow);
                if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); boxes = 0; }
                /* No blur looks better than a blurred rectangle. */
                if (!boxes) { free(shape); shape = NULL; }
                else keep = path;
                glow.alpha = b->alpha;
                glow.lifted = b->curve[1] - b->curve[0] > 25.0f;
            }
        }
        keep = (*env)->PopLocalFrame(env, keep);
        if (keep) glow.path = keep;
        if ((*env)->ExceptionCheck(env)) { free(shape); free(r); return; }
    }
    int whole = used;  /* the boxes come after the ordinary regions */
    if (boxes) {
        struct blur_region *both = calloc((size_t)(used + boxes), sizeof(*both));
        if (both) {
            memcpy(both, r, (size_t)used * sizeof(*both));
            memcpy(both + used, shape, (size_t)boxes * sizeof(*both));
            free(r);
            r = both;
            used += boxes;
        }
        free(shape);
    }

    int scale = setting("debug.a36blur.scale", 100);
    int max = setting("debug.a36blur.max", 0);
    int plain = setting("debug.a36blur.plain", 0);
    for (int i = 0; i < used; i++) {
        if (i < whole) report(&r[i], i, whole);
        if (scale >= 0 && scale <= 400) r[i].radius = r[i].radius * (uint32_t)scale / 100;
        if (max > 0 && r[i].radius > (uint32_t)max) r[i].radius = (uint32_t)max;
        if (plain) {
            r[i].curve[0] = r[i].curve[1] = r[i].curve[4] = r[i].curve[5] = 0.0f;
            r[i].curve[2] = r[i].curve[3] = 255.0f;
        }
    }
    if (!layers_ready || !draw_behind(env, clazz, tx, sc, r, whole, used, &glow)) apply(tx, sc, r, used);
    if (glow.path) (*env)->DeleteLocalRef(env, glow.path);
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

    shapes_ready = setup_shapes(env);
    if (!shapes_ready) {
        (*env)->ExceptionClear(env);
        LOGE("no access to regions; shaped blur is off");
    }

    layers_ready = (s_create = (*env)->GetStaticMethodID(env, c, "nativeCreate",
                      "(Landroid/view/SurfaceSession;Ljava/lang/String;IIIIJLandroid/os/Parcel;)J")) &&
        (s_layer_id = (*env)->GetStaticMethodID(env, c, "nativeGetLayerId", "(J)I")) &&
        (s_set_layer = (*env)->GetStaticMethodID(env, c, "nativeSetLayer", "(JJI)V")) &&
        (s_set_alpha = (*env)->GetStaticMethodID(env, c, "nativeSetAlpha", "(JJF)V")) &&
        (s_set_color = (*env)->GetStaticMethodID(env, c, "nativeSetColor", "(JJ[F)V")) &&
        (s_set_crop = (*env)->GetStaticMethodID(env, c, "nativeSetWindowCrop", "(JJIIII)V")) &&
        (s_set_corner = (*env)->GetStaticMethodID(env, c, "nativeSetCornerRadius", "(JJF)V")) &&
        (s_set_corners = (*env)->GetStaticMethodID(env, c, "nativeSetCornerRadius", "(JJFFFF)V")) &&
        (s_reparent = (*env)->GetStaticMethodID(env, c, "nativeReparent", "(JJJ)V"));
    jmethodID finalizer = layers_ready ? (*env)->GetStaticMethodID(env, c, "nativeGetNativeSurfaceControlFinalizer", "()J") : NULL;
    if (finalizer) release_surface = (void (*)(void *))(uintptr_t)(*env)->CallStaticLongMethod(env, c, finalizer);
    layers_ready = release_surface != NULL;
    if (!layers_ready) {
        (*env)->ExceptionClear(env);
        LOGE("no access to surface functions; tint is off");
    }
    glow_ready = shapes_ready && layers_ready && setup_glow(env, c);
    if (!glow_ready) {
        (*env)->ExceptionClear(env);
        LOGE("no access to pictures; glow is off");
    }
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
