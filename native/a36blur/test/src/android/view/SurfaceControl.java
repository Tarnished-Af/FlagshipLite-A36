package android.view; public class SurfaceControl{static native void nativeSetBlurRegionsEx(long a,long b,SemBlurRegionData[] r);static native void nativeSetBackgroundBlurColorCurve(long a,long b,float[] c);static native void nativeSetBlurClamp(long a,long b,boolean c);

static long nativeCreate(SurfaceSession s,String n,int w,int h,int f,int flags,long parent,android.os.Parcel p){if(flags!=0x40000||f!=1)if((flags&~0x4000)!=0x20000||f!=-3)throw new AssertionError();TintTest.Layer l=new TintTest.Layer();l.parent=parent;if((flags&0x4000)!=0||flags==0x40000)l.color=new float[]{-1,-1,-1};long id=TintTest.next++;TintTest.layers.put(id,l);return id;}
static native long nativeGetNativeSurfaceControlFinalizer();
static native void behind(int on);static native int released();static native int locks();
static void nativeSetBuffer(long t,long s,android.hardware.HardwareBuffer b,long f,java.util.function.Consumer<Object> c){if(f!=0||c!=null)throw new AssertionError();TintTest.layers.get(s).buffer=b;}
static void nativeSetPosition(long t,long s,float x,float y){TintTest.layers.get(s).x=x;TintTest.layers.get(s).y=y;}
static volatile int applied;static long nativeCreateTransaction(){return 77;}static void nativeApplyTransaction(long t,boolean sync,boolean oneWay){if(t!=77||sync||oneWay)throw new AssertionError();applied++;}
static native int lastRect(int i,int side);static native int blurCount(long sc);static native int lastRadius(long sc);
static int nativeGetLayerId(long sc){return (int)sc;}
static void nativeSetLayer(long t,long s,int z){TintTest.layers.get(s).z=z;}
static void nativeSetAlpha(long t,long s,float a){TintTest.layers.get(s).alpha=a;}
static void nativeSetColor(long t,long s,float[] c){TintTest.layers.get(s).color=c;}
static void nativeSetWindowCrop(long t,long s,int l,int a,int r,int b){TintTest.layers.get(s).crop=new android.graphics.Rect(l,a,r,b);}
static void nativeSetCornerRadius(long t,long s,float r){TintTest.layers.get(s).corner=r;}
static void nativeSetCornerRadius(long t,long s,float a,float b,float c,float d){TintTest.layers.get(s).corner=a*1000+b*100+c*10+d;}
static void nativeReparent(long t,long s,long p){TintTest.layers.get(s).parent=p;}
static Thread main;
public static void main(String[] a){main=Thread.currentThread();System.load(a[1]);System.load(a[0]);SemBlurRegionData f=new SemBlurRegionData(false),e=new SemBlurRegionData(true);
nativeSetBlurRegionsEx(0x111,0x222,new SemBlurRegionData[]{f,null,e});nativeSetBlurRegionsEx(1,2,null);nativeSetBlurRegionsEx(1,2,new SemBlurRegionData[0]);nativeSetBlurRegionsEx(1,0,new SemBlurRegionData[]{f});
SemBlurRegionData[] m=new SemBlurRegionData[600];java.util.Arrays.fill(m,f);for(int i=0;i<200;i++)nativeSetBlurRegionsEx(1,2,m);SemBlurRegionData s=new SemBlurRegionData(false);s.p=new android.graphics.Path();nativeSetBlurRegionsEx(3,4,new SemBlurRegionData[]{s});nativeSetBackgroundBlurColorCurve(1,2,null);nativeSetBlurClamp(1,2,true);if(System.getenv("app")!=null){TintTest.runOnHome();System.exit(0);}if("0".equals(System.getenv("behind")))TintTest.runOnWindow();else {TintTest.run();ShapeTest.run();DigitsTest.run();}android.media.AudioSystem.test();android.os.Process.test();System.out.println("done");}}
