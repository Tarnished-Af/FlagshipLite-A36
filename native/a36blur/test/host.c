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
void*dlopen(const char*p,int f){return(void*)1;}
void*dlsym(void*l,const char*n){return strcmp(n,"_ZN7android21SurfaceComposerClient11Transaction14setBlurRegionsERKNS_2spINS_14SurfaceControlEEERKNSt3__16vectorINS_10BlurRegionENS7_9allocatorIS9_EEEE")?0:(void*)g;}
int __system_property_get(const char*n,char*v){if(!strcmp(n,"ro.build.version.incremental")){const char*f=getenv("fw");strcpy(v,f?f:"A366EXXUCDZIF");return strlen(v);}const char*e=getenv(strrchr(n,'.')+1);if(!e)return 0;strcpy(v,e);return strlen(v);}
__attribute__((visibility("default"))) void Java_android_view_SurfaceControl_behind(void*e,void*c,int on){setenv("behind",on?"1":"0",1);}
__attribute__((visibility("default"))) int Java_android_view_SurfaceControl_lastRect(void*e,void*c,int i,int side){return ((int*)(last_regions+i*0x90+0x28))[side];}
