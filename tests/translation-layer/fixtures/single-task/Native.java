// SPDX-License-Identifier: GPL-2.0-or-later
package husk;

public final class Native {
    public static int glStarts;
    public static void startGL(Object view, Object renderer, int version) { glStarts++; }
    public static void requestRender() {}
    public static float density() { return 2; }
    public static int screenWidth() { return 786; }
    public static int screenHeight() { return 1704; }
    public static boolean nightMode() { return false; }
    public static void log(int level, String tag, String message) {}
    public static long uptimeNanos() { return System.nanoTime(); }
    public static void nativeLooperPrepare() {}
    public static boolean nativeLooperPoll() { return false; }
    public static boolean sessionEnded() { return false; }
    public static int[] pollInput() { return null; }
    public static byte[] readApkFile(int index, String name) { return null; }
    public static String packageName() { return "sample"; }
    public static String dataDir() { return "."; }
    public static String nativeLibraryDir() { return "./lib/arm64"; }
    public static String apkPath() { return "sample.apk"; }
    public static String[] splitPaths() { return null; }
}
