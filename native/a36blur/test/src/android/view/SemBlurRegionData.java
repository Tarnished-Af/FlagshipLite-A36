package android.view; import android.graphics.Rect; public class SemBlurRegionData{boolean e;android.graphics.Path p;android.graphics.Path getPath(){return p;} SemBlurRegionData(boolean e){this.e=e;}
int getBlurRadius(){return 50;} float[] getCornerRadii(){return e?null:new float[]{1,2,3,4,5,6,7,8};} float getAlpha(){return .5f;}
Rect getRect(){return e?null:new Rect(1,2,3,4);} Rect getClipRect(){return e?null:new Rect(5,6,7,8);}
SemBlurInfo.ColorCurve getColorCurve(){return e?null:new SemBlurInfo.ColorCurve();} SemBlurInfo.BlurGradient getBlurGradient(){return e?null:new SemBlurInfo.BlurGradient();} SemBlurInfo.BGColorAdjustment getBGColorAdjustment(){return e?null:new SemBlurInfo.BGColorAdjustment();}}
