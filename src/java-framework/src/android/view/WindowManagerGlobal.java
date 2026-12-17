package android.view;

import husk.ViewRoot;
import java.util.ArrayList;

/** Window roots exposed to Android libraries that inspect windows from a worker thread. */
public final class WindowManagerGlobal {
    private static final WindowManagerGlobal INSTANCE = new WindowManagerGlobal();
    private volatile ArrayList<View> mViews = new ArrayList<>();

    private WindowManagerGlobal() {}
    public static WindowManagerGlobal getInstance() { return INSTANCE; }

    public static void huskWindowsChanged() {
        ArrayList<View> views = new ArrayList<>(ViewRoot.roots().size());
        for (ViewRoot root : ViewRoot.roots()) views.add(root.getView());
        INSTANCE.mViews = views;
    }
}
