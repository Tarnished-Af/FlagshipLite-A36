#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
int __android_log_print(int p,const char*t,const char*f,...){va_list a;va_start(a,f);printf("[%d %s] ",p,t);vprintf(f,a);puts("");fflush(stdout);return 0;}
static struct{void*sc;int count;unsigned last;}seen[4096];static int n_seen;
static void*last_sc;static char last_regions[1024*0x90];
static void note(void*sc,long k,char*b){if(k&&k<=1024){last_sc=sc;memcpy(last_regions,b,k*0x90);}int i=0;while(i<n_seen&&seen[i].sc!=sc)i++;if(i==n_seen)n_seen++;seen[i].sc=sc;seen[i].count=k;seen[i].last=k?*(unsigned*)(b+(k-1)*0x90):0;}
__attribute__((visibility("default"))) int Java_android_view_SurfaceControl_blurCount(void*e,void*c,int64_t sc){for(int i=0;i<n_seen;i++)if((int64_t)seen[i].sc==sc)return seen[i].count;return 0;}
__attribute__((visibility("default"))) int Java_android_view_SurfaceControl_lastRadius(void*e,void*c,int64_t sc){for(int i=0;i<n_seen;i++)if((int64_t)seen[i].sc==sc)return seen[i].last;return 0;}
static int n; void*g(void*tx,void*const*sc,char**v)__asm__("_ZN7android21SurfaceComposerClient11Transaction14setBlurRegionsERKNS_2spINS_14SurfaceControlEEERKNSt3__16vectorINS_10BlurRegionENS7_9allocatorIS9_EEEE");
void*g(void*tx,void*const*sc,char**v){note(*sc,(v[1]-v[0])/0x90,v[0]);if(n++>3)return tx;long k=(v[1]-v[0])/0x90;printf("tx=%p sc=%p count=%ld cap_ok=%d\n",tx,*sc,k,v[1]==v[2]);for(long i=0;i<k&&i<2;i++){char*b=v[0]+i*0x90;printf(" r=%u",*(uint32_t*)b);for(int o=4;o<0x28;o+=4)printf(" %g",*(float*)(b+o));printf(" |");for(int o=0x28;o<0x48;o+=4)printf(" %d",*(int*)(b+o));printf(" |");for(int o=0x48;o<0x78;o+=4)printf(" %g",*(float*)(b+o));printf(" | %p %p\n",*(void**)(b+0x78),*(void**)(b+0x80));}fflush(stdout);return tx;}
#include <unistd.h>
int memfd_create(const char*,unsigned);
int open(const char*p,int f,...){const char*me=getenv("app");if(!me)me="com.android.systemui";if(strcmp(p,"/proc/self/cmdline"))abort();int fd=memfd_create("name",0);if(write(fd,me,strlen(me)+1)<1)abort();lseek(fd,0,0);return fd;}
void*dlopen(const char*p,int f){return(void*)1;}
#include <jni.h>
static void*field(JNIEnv*e,jobject o){jclass c=(*e)->GetObjectClass(e,o);return (*e)->GetDirectBufferAddress(e,(*e)->GetObjectField(e,o,(*e)->GetFieldID(e,c,"pixels","Ljava/nio/ByteBuffer;")));}
static struct{void*pixels;uint32_t size[3];}hb;static int bitmap_locks,buffer_locks;
static int bl(JNIEnv*e,jobject b,void**p){__atomic_add_fetch(&bitmap_locks,1,5);*p=field(e,b);return 0;}
static int bu(JNIEnv*e,jobject b){__atomic_sub_fetch(&bitmap_locks,1,5);return 0;}
static void*fj(JNIEnv*e,jobject b){jclass c=(*e)->GetObjectClass(e,b);const char*n[]={"width","height","stride"};hb.pixels=field(e,b);for(int i=0;i<3;i++)hb.size[i]=(*e)->GetIntField(e,b,(*e)->GetFieldID(e,c,n[i],"I"));return &hb;}
static void de(const void*b,uint32_t*d){memset(d,0,40);d[0]=hb.size[0];d[1]=hb.size[1];d[2]=1;d[3]=1;d[6]=hb.size[2];}
static int lo(void*b,uint64_t u,int f,const void*r,void**p){if(b!=&hb||f!=-1||r)abort();buffer_locks++;*p=hb.pixels;return 0;}
static int un(void*b,int*f){buffer_locks--;return 0;}
__attribute__((visibility("default"))) int Java_android_view_SurfaceControl_locks(void*e,void*c){return bitmap_locks+buffer_locks;}
static char param[200];static int answer,strings;
static void tn(char**s,const char*v){strings++;*s=strdup(v);}static void td(char**s){strings--;free(*s);}static int sp(char*const*s){strcpy(param,*s);return answer;}
static int state,muted,mute_answer;static int mm(_Bool on){if(!mute_answer)muted=on;return mute_answer;}static int im(_Bool*on){*on=muted;return 0;}
/* The room must never be connected to a screened call, not even for a moment. */
static int ps(int s,unsigned uid){const char*e=getenv("screening");if(uid!=1000)abort();if(e&&*e=='1'&&s==2&&state!=2&&getenv("expect_mute")&&!muted)abort();state=s;return answer;}
__attribute__((visibility("default"))) int Java_android_media_AudioSystem_realMute(JNIEnv*e,jclass c){return muted;}
__attribute__((visibility("default"))) void Java_android_media_AudioSystem_expectMute(JNIEnv*e,jclass c,int on,int a){mute_answer=a;if(on)setenv("expect_mute","1",1);else unsetenv("expect_mute");}
__attribute__((visibility("default"))) int Java_android_media_AudioSystem_lastState(JNIEnv*e,jclass c){return state;}
__attribute__((visibility("default"))) void Java_android_media_AudioSystem_screening(JNIEnv*e,jclass c,int on){char v[2]={(char)(48+on),0};setenv("screening",v,1);}
__attribute__((visibility("default"))) jstring Java_android_media_AudioSystem_last(JNIEnv*e,jclass c){if(strings)abort();return (*e)->NewStringUTF(e,param);}
__attribute__((visibility("default"))) void Java_android_media_AudioSystem_answer(JNIEnv*e,jclass c,int a){answer=a;}
static char process[200];static void pn(JNIEnv*e,jobject c,jstring n){if(!n){(*e)->ThrowNew(e,(*e)->FindClass(e,"java/lang/IllegalArgumentException"),"name");return;}const char*t=(*e)->GetStringUTFChars(e,n,0);strcpy(process,t);(*e)->ReleaseStringUTFChars(e,n,t);}
__attribute__((visibility("default"))) jstring Java_android_os_Process_lastName(JNIEnv*e,jclass c){return (*e)->NewStringUTF(e,process);}
void*dlsym(void*l,const char*n){static const struct{const char*n;void*f;}s[]={{"_Z27android_os_Process_setArgV0P7_JNIEnvP8_jobjectP8_jstring",pn},{"_ZN7android21SurfaceComposerClient11Transaction14setBlurRegionsERKNS_2spINS_14SurfaceControlEEERKNSt3__16vectorINS_10BlurRegionENS7_9allocatorIS9_EEEE",g},{"AndroidBitmap_lockPixels",bl},{"AndroidBitmap_unlockPixels",bu},{"AHardwareBuffer_fromHardwareBuffer",fj},{"AHardwareBuffer_describe",de},{"AHardwareBuffer_lock",lo},{"AHardwareBuffer_unlock",un},{"_ZN7android11AudioSystem13setParametersERKNS_7String8E",sp},{"_ZN7android7String8C1EPKc",tn},{"_ZN7android7String8D1Ev",td},{"_ZN7android11AudioSystem13setPhoneStateE12audio_mode_tj",ps},{"_ZN7android11AudioSystem14muteMicrophoneEb",mm},{"_ZN7android11AudioSystem17isMicrophoneMutedEPb",im}};for(unsigned i=0;i<sizeof s/sizeof*s;i++)if(!strcmp(n,s[i].n))return s[i].f;return 0;}
int __system_property_get(const char*n,char*v){if(!strcmp(n,"ro.build.version.incremental")){const char*f=getenv("fw");strcpy(v,f?f:"A366EXXUCDZIF");return strlen(v);}const char*e=getenv(strrchr(n,'.')+1);if(!e)return 0;strcpy(v,e);return strlen(v);}
__attribute__((visibility("default"))) void Java_android_view_SurfaceControl_behind(void*e,void*c,int on){setenv("behind",on?"1":"0",1);}
__attribute__((visibility("default"))) int Java_android_view_SurfaceControl_lastRect(void*e,void*c,int i,int side){return ((int*)(last_regions+i*0x90+0x28))[side];}
