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
extern int pthread_create(long *thread, const void *attributes, void *(*run)(void *), void *argument);
extern int pthread_detach(long thread);
extern void *dlopen(const char *path, int flags);
extern void *dlsym(void *lib, const char *name);
extern int strcmp(const char *a, const char *b);
extern int strncmp(const char *a, const char *b, size_t n);
extern int atoi(const char *s);
extern unsigned long strtoul(const char *s, char **end, int base);
struct time { long seconds, nanoseconds; };
extern int clock_gettime(int clock, struct time *now);
extern int nanosleep(const struct time *wait, struct time *left);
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

static const char *process_name(void) {
    static char name[64];
    if (!name[0]) {
        int fd = open("/proc/self/cmdline", 02000000 /* O_CLOEXEC */);
        if (fd >= 0) { read(fd, name, sizeof(name) - 1); close(fd); }
    }
    return name;
}

/*
 * The launcher's blur (app drawer, Recents, home screen edit) looks too heavy
 * without One UI's own shaders. Its strengths were chosen on the phone and
 * have settings of their own, so the shade and the lock screen keep theirs.
 */
static int is_launcher(void) {
    static int known;   /* 1: yes, -1: no */
    if (!known) known = strcmp(process_name(), "com.sec.android.app.launcher") ? -1 : 1;
    return known > 0;
}

/* Logs each different look once per app: colors and gradient. */
static void report(const struct blur_region *b, int index, int count) {
    static struct { float look[12]; } seen[48];
    static int n_seen;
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
    LOGI("%s %d/%d radius=%u alpha=%.2f rect=%d,%d,%d,%d curve=%.0f,%.0f,%.0f,%.0f,%.2f,%.2f bg=%.2f,%.2f,%.2f gradient=%.2f,%.2f,%.2f",
         process_name(), index + 1, count, b->radius, (double)b->alpha, b->rect[0], b->rect[1], b->rect[2], b->rect[3],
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
#define MAX_CUTS 8           /* cards that are partly behind another one */
#define MAX_WINDOWS 16
#define KEYS_LIGHT 24        /* percent; measured on photos of a stock PIN pad */
#define KEYS_COLOR 1.25f     /* how much of the wallpaper's color that light has, against white */
#define CARDS 60             /* percent of what the curve asks for; looked most natural on the phone */
#define HOME_SCALE 25        /* the same for the launcher, chosen on the phone */
#define HOME_TINT 55
#define HOME_CARDS 0
#define WIDE_SIDE 600
#define BLUR_LAYER (-1000)   /* the tints follow it, up to the window at 0 */
#define FX_SURFACE_EFFECT 0x00020000
#define NO_COLOR_FILL 0x00004000  /* without it a new layer is solid black */
#define FORMAT_TRANSLUCENT (-3)
#define FX_SURFACE_BUFFER 0x00040000
#define FORMAT_RGBA 1
#define GLOW_LAYER (-1)
#define OLD_GLOW_LAYER (-2)
#define GLOW 38              /* percent of light added to the clock digits; measured on the stock preview */
#define GLOW_COLOR 1.55f     /* how far that light leans to the color of the wallpaper */
#define CLOCK_LIFT 0.487f    /* added to the brightness of the wallpaper under the clock */
#define GLOW_ALPHA 0.05f     /* and how much of the blur that hides */

struct paint {
    int follow;            /* use colors from the picture once there is one */
    int local;             /* 1: colors from the picture, 0: the same light everywhere */
    float light[3];
    float lift, richness;
    int32_t x, y;          /* where the buffer is on the screen */
};

static struct window {
    int layer_id;            /* 0: free */
    unsigned last_used;
    int shown;               /* tints in use */
    int blur_on_window;
    jlong blur;
    jlong tint[MAX_TINTS];
    int cut;                 /* cut tints in use */
    jlong frame[MAX_CUTS];   /* shows only the visible part of the tint inside */
    jlong cut_tint[MAX_CUTS];
    jlong glow;
    jlong old_glow;          /* the colors before these, under them while they fade in */
    long fade;               /* how long that takes, in milliseconds; 0: not fading */
    struct time fade_start;
    uint64_t glow_key;       /* what the glow layer shows; 0: nothing */
    uint64_t glow_look;      /* the same without the version of the picture */
    float glow_alpha;        /* 0: not on screen */
    struct time glow_time;   /* when One UI last sent it */
    jobject mask;            /* coverage of the path, to paint it again */
    uint64_t mask_key;
    int mask_size[2];
    struct paint paint;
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

static long passed(const struct time *since) {
    struct time now = { 0 };
    clock_gettime(1 /* CLOCK_MONOTONIC */, &now);
    return (now.seconds - since->seconds) * 1000 + (now.nanoseconds - since->nanoseconds) / 1000000;
}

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
 * Color. One UI's curves also make colors richer, each spot in its own color.
 * surfaceflinger cannot do that here, so we take a small picture of the
 * wallpaper (live ones too), blur it, and work the colors out ourselves.
 */
#define COLS 54
#define ROWS 117

typedef float cells[ROWS][COLS][3];
static cells picture;                /* 0 to 1; guarded by windows_lock, like the next three */
static int picture_version;          /* 0: no picture yet */
static int32_t picture_size[2];
static int capturing, fading;
static long picture_time;
static int picture_state;            /* 0: not set up, 1: ready, -1: not available */
static JavaVM *java;
static jclass c_windows;
static jobject argb_8888;
static jmethodID m_windows, m_wallpaper, m_copy, m_width, m_height, m_row_bytes, m_recycle;
static int (*bitmap_lock)(JNIEnv *env, jobject bitmap, void **pixels);
static int (*bitmap_unlock)(JNIEnv *env, jobject bitmap);

static jobject bitmap_config(JNIEnv *env, const char *name) {
    jclass config = (*env)->FindClass(env, "android/graphics/Bitmap$Config");
    jfieldID field = config ? (*env)->GetStaticFieldID(env, config, name, "Landroid/graphics/Bitmap$Config;") : NULL;
    jobject value = field ? (*env)->GetStaticObjectField(env, config, field) : NULL;
    return value ? (*env)->NewGlobalRef(env, value) : NULL;
}

static int setup_picture(JNIEnv *env) {
    jclass manager = (*env)->FindClass(env, "android/view/IWindowManager"), bitmap = manager ? (*env)->FindClass(env, "android/graphics/Bitmap") : NULL;
    return bitmap && bitmap_lock && bitmap_unlock && !(*env)->GetJavaVM(env, &java) && (argb_8888 = bitmap_config(env, "ARGB_8888")) &&
        (c_windows = keep_class(env, "android/view/WindowManagerGlobal")) &&
        (m_windows = (*env)->GetStaticMethodID(env, c_windows, "getWindowManagerService", "()Landroid/view/IWindowManager;")) &&
        (m_wallpaper = (*env)->GetMethodID(env, manager, "screenshotWallpaper", "()Landroid/graphics/Bitmap;")) &&
        (m_copy = (*env)->GetMethodID(env, bitmap, "copy", "(Landroid/graphics/Bitmap$Config;Z)Landroid/graphics/Bitmap;")) &&
        (m_width = (*env)->GetMethodID(env, bitmap, "getWidth", "()I")) &&
        (m_height = (*env)->GetMethodID(env, bitmap, "getHeight", "()I")) &&
        (m_row_bytes = (*env)->GetMethodID(env, bitmap, "getRowBytes", "()I")) &&
        (m_recycle = (*env)->GetMethodID(env, bitmap, "recycle", "()V"));
}

/* Averages every third pixel of each cell. */
static void shrink(const unsigned char *pixels, int row_bytes, int w, int h, cells out) {
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            uint32_t sum[3] = { 0 }, n = 0;
            for (int v = y * h / ROWS; v < (y + 1) * h / ROWS; v += 3)
                for (int u = x * w / COLS; u < (x + 1) * w / COLS; u += 3, n++)
                    for (int c = 0; c < 3; c++) sum[c] += pixels[v * row_bytes + u * 4 + c];
            for (int c = 0; c < 3; c++) out[y][x][c] = n ? (float)sum[c] / (float)n / 255.0f : 0.0f;
        }
}

/* One pass over five cells, down or across. Three passes each way are close to a real blur of 49 pixels. */
static void blur_pass(cells from, cells to, int down) {
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            for (int c = 0; c < 3; c++) {
                float sum = 0.0f;
                for (int d = -2; d <= 2; d++) {
                    int v = down ? y + d : y, u = down ? x : x + d;
                    v = v < 0 ? 0 : v >= ROWS ? ROWS - 1 : v;
                    u = u < 0 ? 0 : u >= COLS ? COLS - 1 : u;
                    sum += from[v][u][c];
                }
                to[y][x][c] = sum / 5.0f;
            }
}

/* Takes the picture. Returns 2 if it is a new one, 1 if it looks the same, 0 if there is no wallpaper to see now, -1 if that will not change. */
static int capture(JNIEnv *env) {
    jobject windows = (*env)->CallStaticObjectMethod(env, c_windows, m_windows);
    jobject shot = windows && !(*env)->ExceptionCheck(env) ? (*env)->CallObjectMethod(env, windows, m_wallpaper) : NULL;
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionDescribe(env); (*env)->ExceptionClear(env); return -1; }
    if (!shot) return 0;
    jobject copy = (*env)->CallObjectMethod(env, shot, m_copy, argb_8888, (jboolean)0);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); return -1; }
    if (!copy) return 0;
    int w = (*env)->CallIntMethod(env, copy, m_width), h = (*env)->CallIntMethod(env, copy, m_height);
    int row_bytes = (*env)->CallIntMethod(env, copy, m_row_bytes);
    cells *work = calloc(2, sizeof(*work));
    unsigned char *pixels = NULL;
    int ok = work && w >= COLS && h > w && row_bytes >= w * 4 && !bitmap_lock(env, copy, (void **)&pixels);
    if (ok) {
        shrink(pixels, row_bytes, w, h, work[0]);
        bitmap_unlock(env, copy);
    }
    (*env)->CallVoidMethod(env, copy, m_recycle);
    (*env)->CallVoidMethod(env, shot, m_recycle);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (ok) {
        for (int i = 0; i < 6; i++) blur_pass(work[i & 1], work[~i & 1], i & 1);
        float most = 0.0f, change = 0.0f, mean[3] = { 0 };
        pthread_mutex_lock(windows_lock);
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLS; x++)
                for (int c = 0; c < 3; c++) {
                    float v = work[0][y][x][c], d = v - picture[y][x][c];
                    if (v > most) most = v;
                    if (d < 0.0f) d = -d;
                    if (d > change) change = d;
                    mean[c] += v / (ROWS * COLS);
                }
        /* While the screen turns on the wallpaper can still be black. */
        ok = most > 0.04f;
        int changed = ok && (!picture_version || change > 0.01f);
        if (changed) {
            memcpy(picture, work[0], sizeof(picture));
            picture_size[0] = w;
            picture_size[1] = h;
            picture_version++;
            ok = 2;
        }
        pthread_mutex_unlock(windows_lock);
        if (changed && picture_version <= 3) LOGI("wallpaper: %dx%d, average %.2f %.2f %.2f", w, h, (double)mean[0], (double)mean[1], (double)mean[2]);
    }
    free(work);
    return ok;
}

static int repaint(JNIEnv *env, long fade);
static void *fade_thread(void *unused);

/*
 * On its own thread, so that the lock screen does not wait for it. Live
 * wallpapers move, so it goes on for as long as the clock is on screen: often
 * while the colors change, rarely while they do not.
 */
static void *capture_thread(void *unused) {
    (void)unused;
    JNIEnv *env = NULL;
    int result = 0;
    if (!(*java)->AttachCurrentThread(java, (void *)&env, NULL)) {
        struct time began = { 0 };
        clock_gettime(1, &began);
        for (long wait = 200;;) {
            if ((*env)->PushLocalFrame(env, 16)) break;
            struct time start = { 0 };
            clock_gettime(1, &start);
            result = capture(env);
            long took = passed(&start);
            /* The last colors have to be there first. New ones take as long as the next picture, so a moving wallpaper never makes them stop. */
            for (int i = 0; fading && i < 80; i++) nanosleep(&(struct time){ 0, 10000000 }, NULL);
            long fade = took + 130 < 200 ? 200 : took + 130 > 600 ? 600 : took + 130;
            int visible = result >= 0 && setting("debug.a36blur.live", 1) ? repaint(env, fade) : 0;
            if (result == 2 && setting("debug.a36blur.trace", 0)) LOGI("trace: new colors, picture %ld ms, all %ld ms, fade %ld ms", took, passed(&start), fade);
            (*env)->PopLocalFrame(env, NULL);
            /* At first the wallpaper may still be black or fading in. */
            if (result < 0 || (passed(&began) > 1000 && (!result || !visible))) break;
            wait = result == 2 ? 100 : wait < 1000 ? wait + 100 : 1000;
            nanosleep(&(struct time){ wait / 1000, wait % 1000 * 1000000 }, NULL);
        }
        (*java)->DetachCurrentThread(java);
    }
    pthread_mutex_lock(windows_lock);
    if (result < 0) picture_state = -1;
    capturing = 0;
    pthread_mutex_unlock(windows_lock);
    static int last = 1;
    if (result < 0) LOGE("no access to the wallpaper; light is white");
    else if (!picture_version && last) LOGI("no picture of the wallpaper this time");
    last = picture_version;
    return NULL;
}

/* Takes a new picture if the last one is some seconds old. */
static void update_picture(JNIEnv *env) {
    struct time now = { 0 };
    clock_gettime(1 /* CLOCK_MONOTONIC */, &now);
    pthread_mutex_lock(windows_lock);
    int start = !capturing && picture_state >= 0 && (!picture_state || now.seconds - picture_time >= 2);
    if (start) {
        picture_time = now.seconds;
        if (!picture_state) {
            picture_state = setup_picture(env) ? 1 : -1;
            if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
            if (picture_state < 0) LOGE("no pictures of the wallpaper; light is white");
        }
        long thread = 0;
        capturing = picture_state > 0 && !pthread_create(&thread, NULL, capture_thread, NULL);
        if (capturing) pthread_detach(thread);
    }
    pthread_mutex_unlock(windows_lock);
}

/* A color to use instead of the wallpaper's, such as c03060. */
static int fixed_color(float *rgb) {
    char value[92] = "";
    if (__system_property_get("debug.a36blur.rgb", value) != 6) return 0;
    uint32_t color = (uint32_t)strtoul(value, NULL, 16);
    for (int c = 0; c < 3; c++) rgb[c] = (float)(color >> (16 - 8 * c) & 255) / 255.0f;
    return 1;
}

/* Light of the given brightness that leans to a color. */
static void color_light(const float *color, float light, float strength, float *rgb) {
    float gray = 0.2126f * color[0] + 0.7152f * color[1] + 0.0722f * color[2];
    strength *= (float)setting("debug.a36blur.color", 100) / 100.0f;
    for (int c = 0; c < 3; c++) rgb[c] = clamp(light + strength * (color[c] - gray), 0.0f, 1.0f);
}

/*
 * What the clock's curve makes of a blurred color: brighter and richer, with
 * the same hue. Measured on the stock preview with two wallpapers.
 */
static void clock_color(const float *in, float lift, float richness, float *out) {
    float most = in[0], least = in[0];
    for (int c = 1; c < 3; c++) {
        if (in[c] > most) most = in[c];
        if (in[c] < least) least = in[c];
    }
    float light = lift + 1.445f * most, span = most - least;
    float s = most > 0.0f ? span / most : 0.0f, half = __builtin_elementwise_sqrt(s);
    /* s to the power of 0.625 */
    float rich = clamp(0.93f * richness * half * __builtin_elementwise_sqrt(__builtin_elementwise_sqrt(half)), 0.0f, 1.0f);
    for (int c = 0; c < 3; c++) out[c] = clamp(light * (1.0f - (span > 0.0f ? (most - in[c]) / span : 0.0f) * rich), 0.0f, 1.0f);
}

/* PIN pad buttons: as bright as light can be, in the color of the wallpaper there. */
static struct tint key_tint(const int32_t *rect, float alpha) {
    struct tint t = { .alpha = alpha };
    float color[3] = { 0 };
    if (!fixed_color(color) && picture_version) {
        int x = (rect[0] + rect[2]) / 2 * COLS / picture_size[0], y = (rect[1] + rect[3]) / 2 * ROWS / picture_size[1];
        if (x >= 0 && x < COLS && y >= 0 && y < ROWS) memcpy(color, picture[y][x], sizeof(color));
    }
    color_light(color, 0.4f, KEYS_COLOR, t.rgb);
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

static void drop_mask(JNIEnv *env, struct window *w) {
    if (!w->mask) return;
    (*env)->CallVoidMethod(env, w->mask, m_recycle);
    (*env)->DeleteGlobalRef(env, w->mask);
    w->mask = NULL;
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
        for (int i = 0; i < MAX_CUTS; i++) {
            let_go(env, sc_class, tx, &w->cut_tint[i]);
            let_go(env, sc_class, tx, &w->frame[i]);
        }
        w->layer_id = layer_id;
        let_go(env, sc_class, tx, &w->glow);
        let_go(env, sc_class, tx, &w->old_glow);
        w->fade = 0;
        w->glow_key = 0;
        w->glow_alpha = 0.0f;
        drop_mask(env, w);
        w->shown = w->cut = 0;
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

/*
 * Stacked notifications: a narrower card lies behind the first one and shows
 * only below it. One UI's shader lets the front card replace what is behind
 * it, but two of our gray layers add up. So the one behind starts where the
 * front card ends. Returns the first visible row of card i.
 */
static int32_t visible_top(const struct blur_region *r, int whole, int i) {
    const struct blur_region *b = &r[i];
    int32_t top = b->rect[1];
    for (int j = 0; j < whole; j++) {
        const struct blur_region *f = &r[j];
        if (j == i || is_background(f) || f->alpha <= 0.0f || f->alpha < b->alpha) continue;
        if (f->rect[0] + 4 > b->rect[0] || f->rect[2] - 4 < b->rect[2]) continue;    /* not wider on both sides */
        if (f->rect[1] > b->rect[1] || f->rect[3] <= top) continue;                  /* not over its top */
        /* A card on top of a larger one, such as a button, comes after it. */
        if (f->rect[3] >= b->rect[3] && j < i) continue;
        top = f->rect[3] < b->rect[3] ? f->rect[3] : b->rect[3];
    }
    return top;
}

static void show_tint(JNIEnv *env, jclass sc_class, jlong tx, jlong sc, struct window *w, const struct blur_region *b, int32_t top, struct tint t) {
    if (t.alpha <= 0.01f || top >= b->rect[3]) return;
    jlong *layer;
    int flags = FX_SURFACE_EFFECT | NO_COLOR_FILL, cut = top > b->rect[1] && w->cut < MAX_CUTS;
    if (cut) {
        /* The tint keeps its full size, so its corners stay as they are, inside a layer that has the size of the visible part. */
        jlong *frame = &w->frame[w->cut];
        layer = &w->cut_tint[w->cut];
        if (!have_layer(env, sc_class, tx, sc, frame, BLUR_LAYER + 1 + MAX_TINTS + w->cut, FORMAT_TRANSLUCENT, flags) ||
            !have_layer(env, sc_class, tx, *frame, layer, 0, FORMAT_TRANSLUCENT, flags)) return;
        set_color(env, sc_class, tx, *frame, (const float[]){ -1.0f, -1.0f, -1.0f });  /* no fill */
        (*env)->CallStaticVoidMethod(env, sc_class, s_set_crop, tx, *frame, b->rect[0], top, b->rect[2], b->rect[3]);
    } else {
        if (w->shown == MAX_TINTS) return;
        layer = &w->tint[w->shown];
        if (!have_layer(env, sc_class, tx, sc, layer, BLUR_LAYER + 1 + w->shown, FORMAT_TRANSLUCENT, flags)) return;
    }
    set_color(env, sc_class, tx, *layer, t.rgb);
    set_alpha(env, sc_class, tx, *layer, clamp(t.alpha, 0.0f, 0.9f) * b->alpha);
    (*env)->CallStaticVoidMethod(env, sc_class, s_set_crop, tx, *layer, b->rect[0], b->rect[1], b->rect[2], b->rect[3]);
    /* Two radii per corner, clockwise. Cards in a group are rounded only at the top or bottom. */
    const float *c = b->corners;
    if (c[0] == c[2] && c[0] == c[4] && c[0] == c[6])
        (*env)->CallStaticVoidMethod(env, sc_class, s_set_corner, tx, *layer, (jdouble)c[0]);
    else
        (*env)->CallStaticVoidMethod(env, sc_class, s_set_corners, tx, *layer, (jdouble)c[0], (jdouble)c[2], (jdouble)c[4], (jdouble)c[6]);
    if (cut) w->cut++;
    else w->shown++;
}

static void apply(jlong tx, jlong surface, struct blur_region *r, int count) {
    void *s = (void *)(uintptr_t)surface;
    struct vec v = { r, r + count, r + count };
    set_blur_regions((void *)(uintptr_t)tx, &s, &v);
}

/*
 * Glow. The clock's curve makes it much brighter, and a gray layer cannot have
 * the clock's shape. So we draw the shape ourselves, in the colors that the
 * curve makes of the wallpaper behind it. Without a picture of the wallpaper
 * it gets a color that is brighter than its transparency allows, which adds
 * light to the blur. Both also smooth the edges of the boxes.
 */
struct buffer_info { uint32_t width, height, layers, format; uint64_t usage; uint32_t stride, reserved0; uint64_t reserved1; };

static void *(*buffer_from_java)(JNIEnv *env, jobject buffer);
static void (*buffer_describe)(const void *buffer, struct buffer_info *info);
static int (*buffer_lock)(void *buffer, uint64_t usage, int32_t fence, const void *rect, void **pixels);
static int (*buffer_unlock)(void *buffer, int32_t *fence);
static jclass c_bitmap, c_canvas, c_paint, c_buffer;
static jobject alpha_8;
static jmethodID m_new_bitmap, m_new_canvas, m_translate, m_draw_path, m_new_paint, m_new_buffer, m_close_buffer;
static jmethodID s_set_buffer, s_set_position;
static int glow_ready, logged_glow;
static int can_apply;        /* our own transactions work too */
static jclass c_surface;
static jmethodID s_new_transaction, s_apply;

/* The path in the colors of the picture; from is its coverage. */
static void paint_picture(const unsigned char *from, int row_bytes, uint32_t *to, uint32_t stride, int w, int h, const struct paint *p) {
    static cells colors;   /* guarded by windows_lock */
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) clock_color(picture[y][x], p->lift, p->richness, colors[y][x]);
    float across = (float)COLS / (float)picture_size[0], down = (float)ROWS / (float)picture_size[1];
    for (int y = 0; y < h; y++) {
        float v = clamp(((float)(p->y + y) + 0.5f) * down - 0.5f, 0.0f, ROWS - 1.001f);
        int v0 = (int)v;
        float row[COLS][3];
        for (int x = 0; x < COLS; x++)
            for (int c = 0; c < 3; c++) row[x][c] = colors[v0][x][c] + (v - (float)v0) * (colors[v0 + 1][x][c] - colors[v0][x][c]);
        for (int x = 0; x < w; x++) {
            uint32_t cover = from[y * row_bytes + x], pixel = cover << 24;
            if (cover) {
                float u = clamp(((float)(p->x + x) + 0.5f) * across - 0.5f, 0.0f, COLS - 1.001f);
                int u0 = (int)u;
                for (int c = 0; c < 3; c++)
                    pixel |= (uint32_t)((float)cover * (row[u0][c] + (u - (float)u0) * (row[u0 + 1][c] - row[u0][c])) + 0.5f) << (8 * c);
            }
            to[(uint32_t)y * stride + (uint32_t)x] = pixel;
        }
    }
}

/* Copies the coverage of the path into colored pixels. */
static int fill_buffer(JNIEnv *env, jobject bitmap, int row_bytes, jobject java_buffer, int w, int h, const struct paint *p) {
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
            for (int c = 0; c < 3; c++) pixel[i] |= (uint32_t)((float)i * p->light[c] + 0.5f) << (8 * c);
        }
        buffer_describe(buffer, &info);
        if (p->local) paint_picture(from, row_bytes, to, info.stride, w, h, p);
        else for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) to[(uint32_t)y * info.stride + (uint32_t)x] = pixel[from[y * row_bytes + x]];
        ok = !buffer_unlock(buffer, NULL);
    }
    bitmap_unlock(env, bitmap);
    return ok;
}

/* Returns a HardwareBuffer with the shape, or NULL. */
/* The coverage of the path, kept with the window. */
static int draw_mask(JNIEnv *env, struct window *w, const struct shape *g, int width, int height) {
    if (w->mask && w->mask_key == g->key && w->mask_size[0] == width && w->mask_size[1] == height) return 1;
    drop_mask(env, w);
    jobject bitmap = (*env)->CallStaticObjectMethod(env, c_bitmap, m_new_bitmap, width, height, alpha_8);
    jobject canvas = bitmap ? (*env)->NewObject(env, c_canvas, m_new_canvas, bitmap) : NULL;
    jobject paint = canvas ? (*env)->NewObject(env, c_paint, m_new_paint, 1 /* ANTI_ALIAS_FLAG */) : NULL;
    if (!paint) return 0;
    (*env)->CallVoidMethod(env, canvas, m_translate, (jdouble)(1 - g->bounds.left), (jdouble)(1 - g->bounds.top));
    if (!(*env)->ExceptionCheck(env)) (*env)->CallVoidMethod(env, canvas, m_draw_path, g->path, paint);
    if ((*env)->ExceptionCheck(env) || !(w->mask = (*env)->NewGlobalRef(env, bitmap))) return 0;
    w->mask_key = g->key;
    w->mask_size[0] = width;
    w->mask_size[1] = height;
    return 1;
}

/* Paints the window's mask into a new buffer and gives that to its glow layer. */
static int paint_glow(JNIEnv *env, jclass sc_class, jlong tx, struct window *w) {
    int row_bytes = (*env)->CallIntMethod(env, w->mask, m_row_bytes);
    jobject buffer = (*env)->CallStaticObjectMethod(env, c_buffer, m_new_buffer, w->mask_size[0], w->mask_size[1], FORMAT_RGBA, 1,
                                                    (jlong)0x920 /* CPU_WRITE_RARELY, GPU_SAMPLED_IMAGE, COMPOSER_OVERLAY */);
    if ((*env)->ExceptionCheck(env) || !buffer) return 0;
    int ok = fill_buffer(env, w->mask, row_bytes, buffer, w->mask_size[0], w->mask_size[1], &w->paint);
    if (ok) (*env)->CallStaticVoidMethod(env, sc_class, s_set_buffer, tx, w->glow, buffer, (jlong)0, NULL);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); ok = 0; }
    (*env)->CallVoidMethod(env, buffer, m_close_buffer);  /* the transaction has its own reference */
    return ok;
}

/* Shows the glow. While new colors fade in, the old ones stay under them. */
static void show_colors(JNIEnv *env, jclass sc_class, jlong tx, struct window *w) {
    float part = w->fade ? clamp((float)passed(&w->fade_start) / (float)w->fade, 0.0f, 1.0f) : 1.0f;
    if (part >= 1.0f) w->fade = 0;
    set_alpha(env, sc_class, tx, w->glow, w->glow_alpha * part);
    if (w->old_glow) set_alpha(env, sc_class, tx, w->old_glow, part < 1.0f ? w->glow_alpha : 0.0f);
}

static jlong own_transaction(JNIEnv *env) {
    static jlong tx;   /* guarded by windows_lock */
    if (!tx) tx = (*env)->CallStaticLongMethod(env, c_surface, s_new_transaction);
    return tx;
}

static void apply_own(JNIEnv *env, jlong tx) {
    if (!(*env)->ExceptionCheck(env)) (*env)->CallStaticVoidMethod(env, c_surface, s_apply, tx, (jboolean)0, (jboolean)0);
}

/* Moves the fades on, once per frame at 60 Hz, until all are done. The pictures are taken meanwhile. */
static void *fade_thread(void *unused) {
    (void)unused;
    JNIEnv *env = NULL;
    int attached = !(*java)->AttachCurrentThread(java, (void *)&env, NULL);
    for (int going = 1; going;) {
        nanosleep(&(struct time){ 0, 16000000 }, NULL);
        going = 0;
        pthread_mutex_lock(windows_lock);
        jlong tx = attached ? own_transaction(env) : 0;
        int changed = 0;
        for (int i = 0; i < MAX_WINDOWS && tx; i++) {
            struct window *w = &windows[i];
            if (!w->fade || !w->glow) continue;
            show_colors(env, c_surface, tx, w);
            changed = 1;
            going |= w->fade > 0;
        }
        if (changed) apply_own(env, tx);
        if (attached && (*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); going = 0; }
        if (!going) fading = 0;
        pthread_mutex_unlock(windows_lock);
    }
    if (attached) (*java)->DetachCurrentThread(java);
    return NULL;
}

/* Gives the clock the colors of a new picture, over the given time. Returns 0 if no clock is on screen. */
static int repaint(JNIEnv *env, long fade) {
    int visible = 0, painted = 0;
    /* 2 is on, 0 is not known; the wallpaper is not worth following in Always On Display. */
    int screen = setting("debug.tracing.screen_state", 0);
    if (!can_apply || (screen && screen != 2)) return 0;
    pthread_mutex_lock(windows_lock);
    jlong tx = own_transaction(env);
    for (int i = 0; i < MAX_WINDOWS && tx && glow_ready && !(*env)->ExceptionCheck(env); i++) {
        struct window *w = &windows[i];
        long age = passed(&w->glow_time);
        /* One UI does not always say when the clock goes away. */
        if (!w->glow || !w->mask || !w->paint.follow || !picture_version || w->glow_alpha <= 0.0f || age > 40000) continue;
        visible = 1;
        uint64_t key = w->glow_look * 257 + (uint64_t)picture_version;
        /* While the clock moves, One UI's own transactions paint it. */
        if (key == w->glow_key || age < 150 || w->fade) continue;
        w->paint.local = 1;
        if (w->old_glow) {
            jlong layer = w->old_glow;
            w->old_glow = w->glow;
            w->glow = layer;
            (*env)->CallStaticVoidMethod(env, c_surface, s_set_layer, tx, w->old_glow, OLD_GLOW_LAYER);
            (*env)->CallStaticVoidMethod(env, c_surface, s_set_layer, tx, w->glow, GLOW_LAYER);
            (*env)->CallStaticVoidMethod(env, c_surface, s_set_position, tx, w->glow, (jdouble)w->paint.x, (jdouble)w->paint.y);
            w->fade = fade;
            clock_gettime(1, &w->fade_start);
        }
        if (!paint_glow(env, c_surface, tx, w)) { w->fade = 0; w->glow_key = 0; break; }
        if (w->old_glow) {
            clock_gettime(1, &w->fade_start);  /* painting took some time */
            show_colors(env, c_surface, tx, w);
        }
        w->glow_key = key;
        painted = 1;
    }
    if (painted) apply_own(env, tx);
    if (painted && !fading) {
        long thread = 0;
        fading = !pthread_create(&thread, NULL, fade_thread, NULL);
        if (fading) pthread_detach(thread);
        else for (int i = 0; i < MAX_WINDOWS; i++)
            if (windows[i].fade) { windows[i].fade = 0; show_colors(env, c_surface, tx, &windows[i]); apply_own(env, tx); }
    }
    pthread_mutex_unlock(windows_lock);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); return 0; }
    return visible;
}

static void show_glow(JNIEnv *env, jclass sc_class, jlong tx, jlong sc, struct window *w, const struct shape *g) {
    int percent = setting("debug.a36blur.glow", GLOW);
    if (percent > 100) percent = 100;
    int width = g->bounds.right - g->bounds.left + 2, height = g->bounds.bottom - g->bounds.top + 2;
    int wanted = glow_ready && g->path && g->lifted && percent > 0 && width <= 2400 && height <= 2400;
    if (wanted) {
        struct paint p = { .x = g->bounds.left - 1 + g->dx, .y = g->bounds.top - 1 + g->dy };
        float color[3] = { 0 }, strength = (float)percent / GLOW;
        int richness = setting("debug.a36blur.color", 100);
        p.follow = !fixed_color(color) && richness > 0;
        p.local = p.follow && picture_version;
        p.lift = CLOCK_LIFT * strength;
        p.richness = (float)richness / 100.0f;
        color_light(color, (float)percent / 100.0f, GLOW_COLOR * strength, p.light);
        uint64_t key = (g->key * 257 + (uint64_t)percent) * 1009 + (uint64_t)richness;
        if (p.local) key = (key * 4099 + (uint64_t)p.x) * 4099 + (uint64_t)p.y;
        for (int c = 0; c < 3; c++) key = key * 257 + (uint64_t)(p.light[c] * 255.0f) + 1;
        /* If only the picture is new, repaint() fades to it once the clock is at rest. */
        int later = p.local && w->glow_key && w->glow_look == key && w->glow_alpha > 0.0f && w->mask && w->old_glow && setting("debug.a36blur.live", 1);
        w->glow_look = key;
        key = key * 257 + (uint64_t)(p.local ? picture_version : 0);
        /* repaint() needs the mask, which goes away with the clock. */
        if (!later && (key != w->glow_key || !w->mask)) {
            w->glow_key = 0;
            w->paint = p;
            w->fade = 0;
            if (can_apply && p.follow) have_layer(env, sc_class, tx, sc, &w->old_glow, OLD_GLOW_LAYER, FORMAT_RGBA, FX_SURFACE_BUFFER);
            if (draw_mask(env, w, g, width, height) && have_layer(env, sc_class, tx, sc, &w->glow, GLOW_LAYER, FORMAT_RGBA, FX_SURFACE_BUFFER) &&
                paint_glow(env, sc_class, tx, w)) w->glow_key = key;
            if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
            if (!w->glow_key) {
                glow_ready = 0;
                LOGE("cannot draw the glow; it is off");
            } else if (logged_glow <= p.local) {
                logged_glow = p.local + 1;
                LOGI("glow: %dx%d, %s, light %.2f %.2f %.2f", width, height, p.local ? "colors of the wallpaper" : "one color", (double)p.light[0], (double)p.light[1], (double)p.light[2]);
            }
        }
    }
    int shown = wanted && w->glow_key;
    w->glow_alpha = shown ? g->alpha : 0.0f;
    clock_gettime(1, &w->glow_time);
    if (!shown) {
        drop_mask(env, w);
        w->fade = 0;
    }
    if (!w->glow) return;
    show_colors(env, sc_class, tx, w);
    if (!shown) return;
    jdouble x = g->bounds.left - 1 + g->dx, y = g->bounds.top - 1 + g->dy;
    (*env)->CallStaticVoidMethod(env, sc_class, s_set_position, tx, w->glow, x, y);
    if (w->old_glow) (*env)->CallStaticVoidMethod(env, sc_class, s_set_position, tx, w->old_glow, x, y);
}

/* Draws the regions, the first ones ("whole") with their tints. Returns 0 if the window itself has to carry the blur. */
static int draw_behind(JNIEnv *env, jclass sc_class, jlong tx, jlong sc, struct blur_region *r, int whole, int count, const struct shape *shape) {
    float backgrounds = (float)(is_launcher() ? setting("debug.a36blur.home_tint", HOME_TINT) : setting("debug.a36blur.tint", 100)) / 100.0f;
    float cards = (float)(is_launcher() ? setting("debug.a36blur.home_cards", HOME_CARDS) : setting("debug.a36blur.cards", CARDS)) / 100.0f;
    float light = (float)setting("debug.a36blur.keys", KEYS_LIGHT) / 100.0f;
    int behind = setting("debug.a36blur.behind", 1);

    int id = (*env)->CallStaticIntMethod(env, sc_class, s_layer_id, sc);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); return 0; }
    if (id <= 0 || (*env)->PushLocalFrame(env, 32)) return 0;

    int keypad = 0;
    for (int i = 1; i < whole && !keypad; i++) keypad = is_key(r, i);
    if (behind && (keypad || shape->lifted)) update_picture(env);

    pthread_mutex_lock(windows_lock);
    int done = 0;
    struct window *w = find_window(env, sc_class, tx, id, behind && (count > 0 || shape->path));
    if (w) {
        int before = w->shown, cut_before = w->cut;
        w->shown = w->cut = 0;
        if (behind && have_layer(env, sc_class, tx, sc, &w->blur, BLUR_LAYER, FORMAT_TRANSLUCENT, FX_SURFACE_EFFECT | NO_COLOR_FILL)) {
            if (keypad && !logged_keys) { logged_keys = 1; LOGI("PIN pad: %d regions", whole); }
            int stacks = setting("debug.a36blur.stack", 1);
            for (int i = 0; i < whole; i++) {
                struct tint t;
                int32_t top = r[i].rect[1];
                if (keypad && is_key(r, i)) {
                    /* Same blur as the background, so the button has its color. */
                    r[i].radius = r[0].radius;
                    t = key_tint(r[i].rect, light);
                } else if (is_background(&r[i])) {
                    t = background_tint(&r[i]);
                    /* This looked too dark on the PIN pad. */
                    t.alpha *= keypad ? 0.0f : backgrounds;
                } else {
                    t = card_tint(&r[i]);
                    t.alpha *= cards;
                    if (stacks && !keypad) top = visible_top(r, whole, i);
                }
                show_tint(env, sc_class, tx, sc, w, &r[i], top, t);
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
            w->glow_alpha = 0.0f;
            drop_mask(env, w);
            w->blur_on_window = 1;
        }
        for (int i = w->shown; i < before; i++)
            if (w->tint[i]) set_alpha(env, sc_class, tx, w->tint[i], 0.0f);
        for (int i = w->cut; i < cut_before; i++)
            if (w->cut_tint[i]) set_alpha(env, sc_class, tx, w->cut_tint[i], 0.0f);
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
static jmethodID m_approximate, m_new_region, m_new_region_box, m_set_path, m_new_iterator, m_next, m_new_rect;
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

    return (alpha_8 = bitmap_config(env, "ALPHA_8")) &&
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

/* Whether the digits can be drawn in the colors of the wallpaper, which needs no blur under them. */
static int paints_clock(void) {
    float color[3];
    return glow_ready && layers_ready && picture_version && !fixed_color(color) &&
        setting("debug.a36blur.glow", GLOW) > 0 && setting("debug.a36blur.color", 100) > 0 && setting("debug.a36blur.behind", 1);
}

/* Finds where the path is, much faster than cut_shape(), because the clock's animation needs it for every frame. */
static int measure_path(JNIEnv *env, jobject path, const struct blur_region *region, struct shape *g) {
    jfloatArray points = (*env)->CallObjectMethod(env, path, m_approximate, (jdouble)0.5);
    jsize n = points && !(*env)->ExceptionCheck(env) ? (*env)->GetArrayLength(env, points) / 3 * 3 : 0;
    float *p = n > 0 && n < 300000 ? calloc((size_t)n, sizeof(*p)) : NULL;
    if (!p) return 0;
    (*env)->GetFloatArrayRegion(env, points, 0, n, p);
    float low[2] = { FAR, FAR }, high[2] = { -FAR, -FAR };
    for (int i = 0; i < n; i++) {
        uint32_t bits;
        memcpy(&bits, &p[i], sizeof(bits));
        g->key = (g->key ^ bits) * 1099511628211u;
        if (i % 3 == 0) continue;  /* how far along the path the point is */
        int axis = i % 3 - 1;
        if (p[i] < low[axis]) low[axis] = p[i];
        if (p[i] > high[axis]) high[axis] = p[i];
    }
    free(p);
    if (!(low[0] >= -FAR && low[1] >= -FAR && high[0] <= FAR && high[1] <= FAR && low[0] < high[0] && low[1] < high[1])) return 0;
    g->bounds = (struct box){ (int32_t)(low[0] + FAR) - FAR - 1, (int32_t)(low[1] + FAR) - FAR - 1,
                              (int32_t)(high[0] + FAR) - FAR + 2, (int32_t)(high[1] + FAR) - FAR + 2 };
    /* A path outside of its rectangle must be relative to it. */
    const int32_t *area = region->rect;
    int inside = g->bounds.left >= area[0] - 4 && g->bounds.top >= area[1] - 4 && g->bounds.right <= area[2] + 4 && g->bounds.bottom <= area[3] + 4;
    g->dx = inside ? 0 : area[0];
    g->dy = inside ? 0 : area[1];
    return 1;
}

static int setup_shapes(JNIEnv *env) {
    jclass path = (*env)->FindClass(env, "android/graphics/Path");
    return path && (m_approximate = (*env)->GetMethodID(env, path, "approximate", "(F)[F")) &&
        (c_region = keep_class(env, "android/graphics/Region")) &&
        (c_iterator = keep_class(env, "android/graphics/RegionIterator")) &&
        (c_rect = keep_class(env, "android/graphics/Rect")) &&
        (m_new_region = (*env)->GetMethodID(env, c_region, "<init>", "()V")) &&
        (m_new_region_box = (*env)->GetMethodID(env, c_region, "<init>", "(IIII)V")) &&
        (m_set_path = (*env)->GetMethodID(env, c_region, "setPath", "(Landroid/graphics/Path;Landroid/graphics/Region;)Z")) &&
        (m_new_iterator = (*env)->GetMethodID(env, c_iterator, "<init>", "(Landroid/graphics/Region;)V")) &&
        (m_next = (*env)->GetMethodID(env, c_iterator, "next", "(Landroid/graphics/Rect;)Z")) &&
        (m_new_rect = (*env)->GetMethodID(env, c_rect, "<init>", "()V"));
}

/*
 * Digits. While the screen turns on, One UI holds the clock's glass back for
 * about half a second. With a clock color of 0 to 20 % the digits are then
 * nearly or fully transparent, so the clock is gone until the glass comes.
 * While there is no glass, a color filter puts color under such digits. It
 * lies on the paint of the text, which One UI does not touch when it changes
 * the color, and it leaves opaque digits, as in Always On Display, alone.
 */
#define MAX_DIGITS 24
#define WAITING 35           /* percent; chosen on the phone. One UI's own fade to glass starts from 50 */
#define FAINT 64             /* digits on glass with less alpha than this need it */

static struct digit { jweak view; jobject filter; uint32_t color; } digits[MAX_DIGITS];
static int digit_count, logged_digits;
static int digits_state;     /* 0: not set up, 1: ready, -1: not available or not needed in this app */
static int looking;          /* the thread is running */
static jlong glass;          /* the window with the clock's glass, 0: none */
static long digits_lock[8];  /* zero is an unlocked pthread mutex; guards all of the above */
static jclass c_group, c_text, c_filter;
static jobject windows_global, dst_over;
static jfieldID f_views;
static jmethodID m_to_array, m_children, m_child, m_get_paint, m_attached, m_redraw, m_get_color, m_set_filter, m_new_filter;

static int setup_digits(JNIEnv *env) {
    jclass global = (*env)->FindClass(env, "android/view/WindowManagerGlobal"), view = global ? (*env)->FindClass(env, "android/view/View") : NULL;
    jclass list = view ? (*env)->FindClass(env, "java/util/ArrayList") : NULL, paint = list ? (*env)->FindClass(env, "android/graphics/Paint") : NULL;
    jclass mode = paint ? (*env)->FindClass(env, "android/graphics/BlendMode") : NULL;
    jmethodID instance = mode ? (*env)->GetStaticMethodID(env, global, "getInstance", "()Landroid/view/WindowManagerGlobal;") : NULL;
    jfieldID over = instance ? (*env)->GetStaticFieldID(env, mode, "DST_OVER", "Landroid/graphics/BlendMode;") : NULL;
    jobject windows = over ? (*env)->CallStaticObjectMethod(env, global, instance) : NULL;
    return windows && !(*env)->ExceptionCheck(env) &&
        (windows_global = (*env)->NewGlobalRef(env, windows)) &&
        (dst_over = (*env)->NewGlobalRef(env, (*env)->GetStaticObjectField(env, mode, over))) &&
        (c_group = keep_class(env, "android/view/ViewGroup")) &&
        (c_text = keep_class(env, "android/widget/TextView")) &&
        (c_filter = keep_class(env, "android/graphics/BlendModeColorFilter")) &&
        (f_views = (*env)->GetFieldID(env, global, "mViews", "Ljava/util/ArrayList;")) &&
        (m_to_array = (*env)->GetMethodID(env, list, "toArray", "()[Ljava/lang/Object;")) &&
        (m_children = (*env)->GetMethodID(env, c_group, "getChildCount", "()I")) &&
        (m_child = (*env)->GetMethodID(env, c_group, "getChildAt", "(I)Landroid/view/View;")) &&
        (m_get_paint = (*env)->GetMethodID(env, c_text, "getPaint", "()Landroid/text/TextPaint;")) &&
        (m_attached = (*env)->GetMethodID(env, view, "isAttachedToWindow", "()Z")) &&
        (m_redraw = (*env)->GetMethodID(env, view, "postInvalidate", "()V")) &&
        (m_get_color = (*env)->GetMethodID(env, paint, "getColor", "()I")) &&
        (m_set_filter = (*env)->GetMethodID(env, paint, "setColorFilter", "(Landroid/graphics/ColorFilter;)Landroid/graphics/ColorFilter;")) &&
        (m_new_filter = (*env)->GetMethodID(env, c_filter, "<init>", "(ILandroid/graphics/BlendMode;)V"));
}

/* Views change on the main thread meanwhile, so a child can be missing. */
static void find_digits(JNIEnv *env, jobject view, int depth, struct digit *found, int *count) {
    if (!view || depth > 60 || *count == MAX_DIGITS || (*env)->PushLocalFrame(env, 8)) return;
    if ((*env)->IsInstanceOf(env, view, c_group)) {
        int n = (*env)->CallIntMethod(env, view, m_children);
        for (int i = 0; i < n && !(*env)->ExceptionCheck(env); i++) {
            jobject child = (*env)->CallObjectMethod(env, view, m_child, i);
            if ((*env)->ExceptionCheck(env)) break;
            find_digits(env, child, depth + 1, found, count);
            if (child) (*env)->DeleteLocalRef(env, child);
        }
    } else if ((*env)->IsInstanceOf(env, view, c_text) &&
               (*env)->GetMethodID(env, (*env)->GetObjectClass(env, view), "getPathForBlur", "()Landroid/graphics/Path;")) {
        found[*count] = (struct digit){ .view = (*env)->NewWeakGlobalRef(env, view) };
        if (found[*count].view) ++*count;
    }
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, NULL);
}

static void drop_digits(JNIEnv *env, struct digit *d, int count) {
    for (int i = 0; i < count; i++) {
        (*env)->DeleteWeakGlobalRef(env, d[i].view);
        if (d[i].filter) (*env)->DeleteGlobalRef(env, d[i].filter);
    }
}

/* Whether these are still the digits on screen. Called with digits_lock. */
static int digits_attached(JNIEnv *env) {
    int attached = digit_count > 0;
    for (int i = 0; i < digit_count && attached; i++) {
        jobject view = (*env)->NewLocalRef(env, digits[i].view);
        attached = view && (*env)->CallBooleanMethod(env, view, m_attached) && !(*env)->ExceptionCheck(env);
        if (view) (*env)->DeleteLocalRef(env, view);
    }
    return attached;
}

/* The filter is only a field in Java until the main thread draws with it, so this is safe on any thread. Called with digits_lock. */
static void filter_digits(JNIEnv *env, int on) {
    for (int i = 0; i < digit_count; i++) {
        struct digit *d = &digits[i];
        if (!d->filter || (*env)->PushLocalFrame(env, 8)) continue;
        jobject view = (*env)->NewLocalRef(env, d->view), paint = view ? (*env)->CallObjectMethod(env, view, m_get_paint) : NULL;
        if (paint && !(*env)->ExceptionCheck(env)) {
            (*env)->CallObjectMethod(env, paint, m_set_filter, on ? d->filter : NULL);
            if (!(*env)->ExceptionCheck(env)) (*env)->CallVoidMethod(env, view, m_redraw);
        }
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        (*env)->PopLocalFrame(env, NULL);
    }
}

/* Makes the filter for each digit that needs one, from the color it has on glass. Called with digits_lock. */
static int prepare_digits(JNIEnv *env) {
    int percent = setting("debug.a36blur.waiting", WAITING), faint = 0;
    if (percent > 100) percent = 100;
    for (int i = 0; i < digit_count; i++) {
        struct digit *d = &digits[i];
        if ((*env)->PushLocalFrame(env, 8)) break;
        jobject view = (*env)->NewLocalRef(env, d->view), paint = view ? (*env)->CallObjectMethod(env, view, m_get_paint) : NULL;
        uint32_t color = paint && !(*env)->ExceptionCheck(env) ? (uint32_t)(*env)->CallIntMethod(env, paint, m_get_color) : 0xff000000u;
        uint32_t wanted = percent > 0 && color >> 24 < FAINT ? (uint32_t)(percent * 255 / 100) << 24 | (color & 0xffffff) : 0;
        if (wanted != d->color && !(*env)->ExceptionCheck(env)) {
            jobject filter = wanted ? (*env)->NewObject(env, c_filter, m_new_filter, (jint)wanted, dst_over) : NULL;
            if ((*env)->ExceptionCheck(env)) filter = NULL;
            if (d->filter) (*env)->DeleteGlobalRef(env, d->filter);
            d->filter = filter ? (*env)->NewGlobalRef(env, filter) : NULL;
            d->color = d->filter ? wanted : 0;
        }
        faint += d->filter != NULL;
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        (*env)->PopLocalFrame(env, NULL);
    }
    return faint;
}

/* Looks at the digits once the glass is complete, without holding up the lock screen. */
static void *digits_thread(void *unused) {
    (void)unused;
    JNIEnv *env = NULL;
    int attached = !(*java)->AttachCurrentThread(java, (void *)&env, NULL);
    nanosleep(&(struct time){ 0, 600000000 }, NULL);
    if (attached && !(*env)->PushLocalFrame(env, 32)) {
        struct digit found[MAX_DIGITS];
        int count = 0;
        pthread_mutex_lock(digits_lock);
        if (!digits_state) {
            digits_state = setup_digits(env) ? 1 : -1;
            if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
            if (digits_state < 0) LOGE("no access to the clock's digits; they may be gone until the blur is there");
        }
        int look = digits_state > 0 && glass && !digits_attached(env);
        pthread_mutex_unlock(digits_lock);
        if (look) {
            jobject views = (*env)->GetObjectField(env, windows_global, f_views);
            jobjectArray roots = views ? (*env)->CallObjectMethod(env, views, m_to_array) : NULL;
            jsize n = roots && !(*env)->ExceptionCheck(env) ? (*env)->GetArrayLength(env, roots) : 0;
            for (jsize i = 0; i < n; i++) {
                jobject root = (*env)->GetObjectArrayElement(env, roots, i);
                find_digits(env, root, 0, found, &count);
                if (root) (*env)->DeleteLocalRef(env, root);
            }
        }
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        pthread_mutex_lock(digits_lock);
        if (look) {
            drop_digits(env, digits, digit_count);
            memcpy(digits, found, (size_t)count * sizeof(*found));
            digit_count = count;
        }
        /* Without glass the digits have other colors; there is another chance next time. */
        if (digits_state > 0 && glass) {
            int faint = prepare_digits(env);
            if (logged_digits != faint + 1) LOGI("clock: %d digits, %d stay visible without blur", digit_count, faint);
            logged_digits = faint + 1;
        }
        pthread_mutex_unlock(digits_lock);
        (*env)->PopLocalFrame(env, NULL);
    }
    pthread_mutex_lock(digits_lock);
    looking = 0;
    pthread_mutex_unlock(digits_lock);
    if (attached) (*java)->DetachCurrentThread(java);
    return NULL;
}

/* Called for each window that sends regions, with whether the clock is among them. */
static void follow_glass(JNIEnv *env, jlong sc, int clock) {
    if (digits_state < 0 || (!clock && !glass)) return;
    pthread_mutex_lock(digits_lock);
    if (!digits_state && !looking && strcmp(process_name(), "com.android.systemui")) digits_state = -1;
    if (digits_state >= 0 && clock && glass != sc) {
        if (!glass) filter_digits(env, 0);
        glass = sc;
        long thread = 0;
        looking = looking || (!(*env)->GetJavaVM(env, &java) && !pthread_create(&thread, NULL, digits_thread, NULL));
        if (thread) pthread_detach(thread);
    } else if (!clock && glass == sc) {
        glass = 0;
        filter_digits(env, 1);
    }
    pthread_mutex_unlock(digits_lock);
}

static void set_regions(JNIEnv *env, jclass clazz, jlong tx, jlong sc, jobjectArray regions) {
    if (!tx || !sc) return;
    int trace = setting("debug.a36blur.trace", 0);
    struct time began = { 0 }, ended = { 0 };
    if (trace) clock_gettime(1 /* CLOCK_MONOTONIC */, &began);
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
                glow.lifted = b->curve[1] - b->curve[0] > 25.0f;
                int measured = glow.lifted && paints_clock() && measure_path(env, path, b, &glow);
                if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); measured = 0; }
                if (!measured) boxes = cut_shape(env, path, b, shape, max_boxes, &glow);
                if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); boxes = 0; }
                /* No blur looks better than a blurred rectangle. */
                if (!boxes) { free(shape); shape = NULL; }
                if (boxes || measured) keep = path;
                glow.alpha = clamp(b->alpha, 0.0f, 1.0f);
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

    int scale = is_launcher() ? setting("debug.a36blur.home_scale", HOME_SCALE) : setting("debug.a36blur.scale", 100);
    int max = setting("debug.a36blur.max", 0);
    int plain = setting("debug.a36blur.plain", 0);
    for (int i = 0; i < used; i++) {
        if (i < whole) report(&r[i], i, whole);
        /* The app drawer asks for 3, which would make its tint opaque. */
        r[i].alpha = clamp(r[i].alpha, 0.0f, 1.0f);
        if (scale >= 0 && scale <= 400) r[i].radius = r[i].radius * (uint32_t)scale / 100;
        if (max > 0 && r[i].radius > (uint32_t)max) r[i].radius = (uint32_t)max;
        if (plain) {
            r[i].curve[0] = r[i].curve[1] = r[i].curve[4] = r[i].curve[5] = 0.0f;
            r[i].curve[2] = r[i].curve[3] = 255.0f;
        }
    }
    if (!layers_ready || !draw_behind(env, clazz, tx, sc, r, whole, used, &glow)) apply(tx, sc, r, used);
    if (trace) {
        clock_gettime(1, &ended);
        LOGI("trace: %d regions, %d boxes, clock %s alpha %.2f at %d,%d to %d,%d; %ld us", (int)n, boxes,
             !glow.path ? "none" : glow.lifted ? "bright" : "plain", (double)glow.alpha, glow.bounds.left + glow.dx, glow.bounds.top + glow.dy,
             glow.bounds.right + glow.dx, glow.bounds.bottom + glow.dy,
             (ended.seconds - began.seconds) * 1000000 + (ended.nanoseconds - began.nanoseconds) / 1000);
    }
    follow_glass(env, sc, glow.path != NULL);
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
    can_apply = glow_ready && (c_surface = (*env)->NewGlobalRef(env, c)) &&
        (s_new_transaction = (*env)->GetStaticMethodID(env, c, "nativeCreateTransaction", "()J")) &&
        (s_apply = (*env)->GetStaticMethodID(env, c, "nativeApplyTransaction", "(JZZ)V"));
    if (!can_apply) {
        (*env)->ExceptionClear(env);
        LOGE("no own transactions; the clock does not follow live wallpapers");
    }
    return 1;
}

/*
 * Interpreter. When it listens it sets g_interpreter_mode, which makes the
 * audio HAL look for a microphone tuning that this phone does not have. The
 * microphone then fails to start (error -131) and the app hears silence. So
 * that one request is dropped and the ordinary microphone is used.
 */
static int (*set_parameters)(const void *text);
static void (*text_new)(void *text, const char *value);
static void (*text_delete)(void *text);

static int wifi_call;

static int send_parameters(const char *text) {
    void *string = NULL;  /* android::String8 is one pointer */
    text_new(&string, text);
    int status = set_parameters(&string);
    text_delete(&string);
    return status;
}

static jint set_audio_parameters(JNIEnv *env, jclass clazz, jstring value) {
    (void)clazz;
    static const char mode[] = "g_interpreter_mode=", call[] = "g_call_state=";
    const char *text = value ? (*env)->GetStringUTFChars(env, value, NULL) : NULL;
    if (value && !text) return -1;
    if (text && !strncmp(text, mode, sizeof(mode) - 1) && strcmp(text + sizeof(mode) - 1, "0") && setting("debug.a36blur.interpreter", 1)) {
        LOGI("ordinary microphone instead of %s", text);
        (*env)->ReleaseStringUTFChars(env, value, text);
        return 0;
    }
    /* Telecom says what kind of call it is before it sets the phone state. */
    if (text && !strncmp(text, call, sizeof(call) - 1)) wifi_call = (strtoul(text + sizeof(call) - 1, NULL, 10) & 0x100000) != 0;
    int status = send_parameters(text ? text : "");
    if (text) (*env)->ReleaseStringUTFChars(env, value, text);
    /* As this firmware's own function reports it: fine, audio server died, or failed. */
    return status == 0 ? 0 : status == -32 ? 100 : 1;
}

/*
 * Call Screening uses mode 4 (CALL_SCREEN). The phone's audio HAL connects the
 * call's sound only in mode 2 (IN_CALL), so the caller hears nothing. So only the audio server sees mode 2; apps still see mode 4. That
 * also connects the microphone, so it is muted until the mode changes: One UI
 * is not told, and what it asks for meanwhile is done afterwards.
 *
 * The sound of Wi-Fi calls does not pass the modem. They use mode 3
 * (IN_COMMUNICATION), where the audio server can put a voice into the call. Text
 * Call asks for that with l_screen_call, so we do the same. Setting: 1 is
 * on, 2 is on with the microphone open (for tests), 0 is off.
 */
static int (*set_phone_state)(int state, unsigned uid);
static int (*mute_microphone)(_Bool on);
static int (*microphone_muted)(_Bool *on);
static long mute_lock[8];         /* zero is an unlocked pthread mutex */
static int screened;              /* we keep the microphone muted */
static int voice_in_call;         /* we asked for the voice in a Wi-Fi call */
static _Bool wanted_mute;         /* what One UI wants */

static jint audio_result(int status) { return status == 0 ? 0 : status == -32 ? 100 : 1; }

static int start_screening(void) {
    pthread_mutex_lock(mute_lock);
    if (!screened) {
        wanted_mute = 0;
        microphone_muted(&wanted_mute);
    }
    int status = mute_microphone(1);
    if (!status) screened = 1;
    pthread_mutex_unlock(mute_lock);
    return status;
}

static void stop_screening(void) {
    pthread_mutex_lock(mute_lock);
    if (screened) {
        screened = 0;
        int status = mute_microphone(wanted_mute);
        LOGI("microphone %s again: %d", wanted_mute ? "muted" : "open", status);
    }
    pthread_mutex_unlock(mute_lock);
}

static jint set_audio_phone_state(JNIEnv *env, jclass clazz, jint state, jint uid) {
    (void)env, (void)clazz;
    int screening = state == 4 ? setting("debug.a36blur.screening", 1) : 0, used = state, muted = 0;
    if (screening > 0 && (!wifi_call || setting("debug.a36blur.screening_wifi", 1))) {
        /* Better a silent greeting than a caller who listens to the room. */
        muted = screening != 2 ? start_screening() : 0;
        if (!muted) used = wifi_call ? 3 : 2;
        else LOGE("cannot mute the microphone: %d; Call Screening stays silent", muted);
    }
    if (voice_in_call && used == state) {
        voice_in_call = 0;
        LOGI("voice in the Wi-Fi call off: %d", send_parameters("audioParam;l_screen_call=off"));
    }
    int status = set_phone_state(used, (unsigned)uid);
    if (used == state) stop_screening();
    else if (screened) mute_microphone(1);  /* the call's sound is new, so once more */
    if (used == 3 && state == 4) {
        voice_in_call = 1;
        LOGI("voice in the Wi-Fi call on: %d", send_parameters("audioParam;l_screen_call=on"));
    }
    LOGI("phone state %d, sent as %d%s: %d", state, used, screened ? " with the microphone muted" : "", status);
    return audio_result(status);
}

static jint set_microphone_mute(JNIEnv *env, jclass clazz, jboolean on) {
    (void)env, (void)clazz;
    pthread_mutex_lock(mute_lock);
    wanted_mute = on != 0;
    int status = mute_microphone(wanted_mute || screened);
    pthread_mutex_unlock(mute_lock);
    return audio_result(status);
}

static jboolean get_microphone_mute(JNIEnv *env, jclass clazz) {
    (void)env, (void)clazz;
    _Bool on = 0;
    if (screened) on = wanted_mute;
    else microphone_muted(&on);
    return on;
}

static int setup_phone_state(JNIEnv *env) {
    static const JNINativeMethod methods[] = {
        { "setPhoneState", "(II)I", (void *)set_audio_phone_state },
        { "muteMicrophone", "(Z)I", (void *)set_microphone_mute },
        { "isMicrophoneMuted", "()Z", (void *)get_microphone_mute },
    };
    void *audio = dlopen("libaudioclient.so", 2);
    if (!audio) return 0;
    *(void **)&set_phone_state = dlsym(audio, "_ZN7android11AudioSystem13setPhoneStateE12audio_mode_tj");
    *(void **)&mute_microphone = dlsym(audio, "_ZN7android11AudioSystem14muteMicrophoneEb");
    *(void **)&microphone_muted = dlsym(audio, "_ZN7android11AudioSystem17isMicrophoneMutedEPb");
    jclass system = set_phone_state && mute_microphone && microphone_muted ? (*env)->FindClass(env, "android/media/AudioSystem") : NULL;
    return system && !(*env)->RegisterNatives(env, system, methods, 3);
}

static int setup_audio(JNIEnv *env) {
    static const JNINativeMethod method = { "setParameters", "(Ljava/lang/String;)I", (void *)set_audio_parameters };
    void *audio = dlopen("libaudioclient.so", 2), *utils = dlopen("libutils.so", 2);
    if (!audio || !utils) return 0;
    *(void **)&set_parameters = dlsym(audio, "_ZN7android11AudioSystem13setParametersERKNS_7String8E");
    *(void **)&text_new = dlsym(utils, "_ZN7android7String8C1EPKc");
    *(void **)&text_delete = dlsym(utils, "_ZN7android7String8D1Ev");
    jclass system = set_parameters && text_new && text_delete ? (*env)->FindClass(env, "android/media/AudioSystem") : NULL;
    return system && !(*env)->RegisterNatives(env, system, &method, 1);
}

/*
 * Visual Cloud Core writes the "edited with AI" record (C2PA) into photos. It
 * picks the code for the phone's C2PA library by the Galaxy AI version flag.
 * The module raises that flag for other apps, but the A36 has the older library,
 * so the app would call functions that are not there. Every app process gets
 * its name here before any of its own code runs. In that one process we take
 * the flag out again: stock has none, and the app then uses the older code.
 */
static void (*set_process_name)(JNIEnv *env, jobject clazz, jstring name);

static int hide_ai_version(JNIEnv *env) {
    jclass features = (*env)->FindClass(env, "com/samsung/android/feature/SemFloatingFeature");
    jfieldID one = features ? (*env)->GetStaticFieldID(env, features, "sInstance", "Lcom/samsung/android/feature/SemFloatingFeature;") : NULL;
    jfieldID list = one ? (*env)->GetFieldID(env, features, "mFeatureList", "Ljava/util/Hashtable;") : NULL;
    jclass table = list ? (*env)->FindClass(env, "java/util/Hashtable") : NULL;
    jmethodID take = table ? (*env)->GetMethodID(env, table, "remove", "(Ljava/lang/Object;)Ljava/lang/Object;") : NULL;
    jobject instance = take ? (*env)->GetStaticObjectField(env, features, one) : NULL;
    jobject values = instance ? (*env)->GetObjectField(env, instance, list) : NULL;
    jstring key = values ? (*env)->NewStringUTF(env, "SEC_FLOATING_FEATURE_COMMON_CONFIG_AI_VERSION") : NULL;
    if (key) (*env)->CallObjectMethod(env, values, take, key);
    if (!(*env)->ExceptionCheck(env)) return key != NULL;
    (*env)->ExceptionClear(env);
    return 0;
}

static void name_process(JNIEnv *env, jclass clazz, jstring name) {
    set_process_name(env, clazz, name);
    if (!name || (*env)->ExceptionCheck(env)) return;
    const char *text = (*env)->GetStringUTFChars(env, name, NULL);
    if (!text) { (*env)->ExceptionClear(env); return; }
    int ours = !strcmp(text, "com.samsung.android.visual.cloudcore");
    (*env)->ReleaseStringUTFChars(env, name, text);
    if (!ours) return;
    if (hide_ai_version(env)) LOGI("Visual Cloud Core uses the phone's own C2PA library");
    else LOGE("cannot hide the AI version from Visual Cloud Core; it may crash");
}

static int setup_process_name(JNIEnv *env) {
    static const JNINativeMethod method = { "setArgV0Native", "(Ljava/lang/String;)V", (void *)name_process };
    void *runtime = dlopen("libandroid_runtime.so", 2);
    if (runtime) *(void **)&set_process_name = dlsym(runtime, "_Z27android_os_Process_setArgV0P7_JNIEnvP8_jobjectP8_jstring");
    jclass process = set_process_name ? (*env)->FindClass(env, "android/os/Process") : NULL;
    return process && !(*env)->RegisterNatives(env, process, &method, 1);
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
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) return JNI_VERSION_1_6;
    if (!setup_audio(env)) {
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        LOGE("no access to audio settings; Interpreter keeps its own microphone mode");
    }
    if (!setup_phone_state(env)) {
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        LOGE("no access to the phone state; Call Screening stays silent");
    }
    if (!setup_process_name(env)) {
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        LOGE("no access to process names; AI edits in Photo Editor may fail");
    }
    void *gui = dlopen("libgui.so", 2 /* RTLD_NOW */);
    if (gui) *(void **)&set_blur_regions = dlsym(gui, SET_BLUR_REGIONS);
    if (!set_blur_regions) {
        LOGE("libgui has no setBlurRegions; nothing changed");
        return JNI_VERSION_1_6;
    }
    if (setup(env)) {
        LOGI("blur regions enabled");
    } else {
        /* Leave the phone as it was rather than stop it from starting. */
        if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionDescribe(env); (*env)->ExceptionClear(env); }
        LOGE("this firmware has a different blur interface; nothing changed");
    }
    return JNI_VERSION_1_6;
}
