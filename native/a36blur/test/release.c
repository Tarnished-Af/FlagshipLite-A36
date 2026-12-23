#include <stdint.h>
static int released;static void rel(void*p){released++;}
__attribute__((visibility("default"))) int64_t Java_android_view_SurfaceControl_nativeGetNativeSurfaceControlFinalizer(void*e,void*c){return(int64_t)rel;}
__attribute__((visibility("default"))) int Java_android_view_SurfaceControl_released(void*e,void*c){return released;}
