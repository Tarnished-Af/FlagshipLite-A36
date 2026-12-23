package android.view; public class SurfaceControl{static native void nativeSetBlurRegionsEx(long a,long b,SemBlurRegionData[] r);
public static void main(String[] a){System.load(a[0]);SemBlurRegionData f=new SemBlurRegionData(false),e=new SemBlurRegionData(true);
nativeSetBlurRegionsEx(0x111,0x222,new SemBlurRegionData[]{f,null,e});nativeSetBlurRegionsEx(1,2,null);nativeSetBlurRegionsEx(1,2,new SemBlurRegionData[0]);nativeSetBlurRegionsEx(1,0,new SemBlurRegionData[]{f});
SemBlurRegionData[] m=new SemBlurRegionData[600];java.util.Arrays.fill(m,f);for(int i=0;i<200;i++)nativeSetBlurRegionsEx(1,2,m);System.out.println("done");}}
