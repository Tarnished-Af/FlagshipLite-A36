package com.samsung.android.feature;

public class SemFloatingFeature {
    private static final SemFloatingFeature sInstance = new SemFloatingFeature();
    private final java.util.Hashtable<String, String> mFeatureList = new java.util.Hashtable<>();

    private SemFloatingFeature() {
        mFeatureList.put("SEC_FLOATING_FEATURE_COMMON_CONFIG_AI_VERSION", "20263");
        mFeatureList.put("SEC_FLOATING_FEATURE_GENAI_SUPPORT_C2PA", "TRUE");
    }
    /** The names of all flags, sorted. */
    public static String all() { return new java.util.TreeMap<>(sInstance.mFeatureList).toString(); }
}
