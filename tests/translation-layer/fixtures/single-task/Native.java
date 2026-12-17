// SPDX-License-Identifier: GPL-2.0-or-later
package husk;

public final class Native {
    public static void log(int level, String tag, String message) {}
    public static long uptimeNanos() { return System.nanoTime(); }
    public static void nativeLooperPrepare() {}
    public static boolean nativeLooperPoll() { return false; }
    public static boolean sessionEnded() { return false; }
    public static int[] pollInput() { return null; }
    public static byte[] readApkFile(int index, String name) { return null; }
    public static String packageName() { return "sample"; }
    public static String dataDir() { return "."; }
    public static String apkPath() { return "sample.apk"; }
    public static String[] splitPaths() { return null; }
}
