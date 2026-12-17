// SPDX-License-Identifier: GPL-2.0-or-later
package husk;

import android.app.Activity;
import android.app.ActivityThread;
import android.content.ContextWrapper;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.res.AssetManager;
import android.content.res.Resources;
import android.graphics.Canvas;
import android.opengl.GLSurfaceView;
import android.os.Handler;
import android.os.Looper;
import android.util.TypedValue;
import android.view.MotionEvent;
import android.view.SurfaceView;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.view.WindowManagerImpl;
import android.view.animation.AlphaAnimation;
import android.view.animation.Animation;
import android.view.animation.AnimationSet;
import android.view.animation.Transformation;
import android.widget.FrameLayout;
import java.lang.reflect.Field;
import java.util.List;
import java.util.Map;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class SingleTaskTest {
    private static void checkGLStartup(Game game, WindowManagerImpl manager) throws Exception {
        GLSurfaceView.Renderer renderer = new GLSurfaceView.Renderer() {
            public void onSurfaceCreated(GL10 gl, EGLConfig config) {}
            public void onSurfaceChanged(GL10 gl, int w, int h) {}
            public void onDrawFrame(GL10 gl) {}
        };
        java.lang.reflect.Method sizeChanged = SurfaceView.class.getDeclaredMethod("sizeChanged");
        sizeChanged.setAccessible(true);
        for (boolean late : new boolean[]{false, true}) {
            int before = Native.glStarts;
            GLSurfaceView view = new GLSurfaceView(game);
            if (!late) view.setRenderer(renderer);
            manager.addView(view, new WindowManager.LayoutParams());
            assert Native.glStarts == before : "renderer started before surface layout";
            view.layout(0, 0, 786, 1704);
            sizeChanged.invoke(view);
            if (late) view.setRenderer(renderer);
            assert Native.glStarts == before + 1;
            assert view.huskTakeResize() == (786L << 32 | 1704L);
            manager.removeViewImmediate(view);
        }
    }

    private static void checkExitAnimation() {
        AnimationSet set = new AnimationSet(true);
        StringBuilder events = new StringBuilder();
        set.setAnimationListener(new Animation.AnimationListener() {
            public void onAnimationStart(Animation a) { assert a == set; events.append('S'); }
            public void onAnimationEnd(Animation a) { assert a == set; events.append('E'); }
            public void onAnimationRepeat(Animation a) { throw new AssertionError(); }
        });
        for (long duration : new long[]{50, 100}) {
            Animation fade = new AlphaAnimation(1, 0);
            fade.setDuration(duration);
            set.addAnimation(fade);
        }
        Transformation t = new Transformation();
        set.initialize(100, 100, 100, 100);
        assert set.getTransformation(1000, t);
        assert set.getTransformation(1050, t);
        assert !set.getTransformation(1100, t);
        assert !set.getTransformation(1101, t);
        assert events.toString().equals("SE") : "missing or repeated set callbacks: " + events;
        set.start();
        assert set.getTransformation(1200, t);
        set.cancel();
        set.cancel();
        assert events.toString().equals("SESE");
    }

    private static final class TouchView extends View {
        int downs;
        TouchView(Activity a) { super(a); }
        public boolean dispatchTouchEvent(MotionEvent e) {
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN) downs++;
            return true;
        }
    }
    private static void checkFadeFrame(Game game) {
        FrameLayout parent = new FrameLayout(game);
        int[] draws = {0};
        View child = new View(game) {
            public void draw(Canvas c) { draws[0]++; }
        };
        parent.addView(child);
        child.startAnimation(new AlphaAnimation(1, 0));
        Canvas canvas = new Canvas();
        parent.draw(canvas);
        assert draws[0] == 0 : "exit frame flashed at full opacity";
        parent.draw(canvas);
        assert draws[0] == 1 : "fade remained after the animation";
    }
    private static void tap(int x, int y) {
        assert ViewRoot.dispatchTouch(MotionEvent.obtain(0, 0, MotionEvent.ACTION_DOWN, x, y, 0));
        assert ViewRoot.dispatchTouch(MotionEvent.obtain(0, 1, MotionEvent.ACTION_UP, x, y, 0));
    }

    public static final class Game extends Activity {
        private static int instances;
        int starts, resumes, pauses, intents;
        public Game() { assert ++instances == 1 : "created a second game activity"; }
        protected void onStart() { starts++; }
        protected void onResume() { resumes++; }
        protected void onPause() { pauses++; }
        protected void onNewIntent(Intent i) {
            assert !isResumed() && "return".equals(i.getAction());
            intents++;
        }
        protected void onActivityResult(int request, int result, Intent data) {
            throw new AssertionError("unexpected activity result");
        }
    }

    private static Field field(Class<?> type, String name) throws Exception {
        Field f = type.getDeclaredField(name);
        f.setAccessible(true);
        return f;
    }

    @SuppressWarnings("unchecked")
    private static void checkFloatingTheme() throws Exception {
        Resources.Theme theme = new Resources(new AssetManager()).newTheme();
        Map<Integer, TypedValue> attrs = (Map<Integer, TypedValue>) field(Resources.Theme.class, "mAttrs").get(theme);
        TypedValue floating = new TypedValue();
        floating.type = TypedValue.TYPE_INT_BOOLEAN;
        floating.data = 1;
        attrs.put(S.Window[S.Window_windowIsFloating], floating);
        ContextWrapper context = new ContextWrapper(null) {
            public Resources.Theme getTheme() { return theme; }
        };
        Window dialog = new Window(context);
        assert dialog.isFloating();
        assert (dialog.getAttributes().flags & WindowManager.LayoutParams.FLAG_DIM_BEHIND) != 0;
        assert dialog.getAttributes().dimAmount == 0.6f;
        Window icon = new Window(context);
        icon.setDimAmount(0);
        icon.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        assert icon.isFloating();
        assert (icon.getAttributes().flags & WindowManager.LayoutParams.FLAG_DIM_BEHIND) == 0;
        assert icon.getAttributes().dimAmount == 0;
    }

    @SuppressWarnings("unchecked")
    public static void main(String[] args) throws Exception {
        Looper.prepareMainLooper();
        checkFloatingTheme();
        checkExitAnimation();
        Handler handler = new Handler();
        field(AppRunner.class, "sHandler").set(null, handler);
        List<Activity> stack = (List<Activity>) field(AppRunner.class, "sStack").get(null);
        Manifest.Component c = new Manifest.Component();
        c.kind = "activity";
        c.name = Game.class.getName();
        c.launchMode = ActivityInfo.LAUNCH_SINGLE_TASK;
        Manifest.activities.add(c);

        Game game = new Game();
        checkFadeFrame(game);
        game.setIntent(new Intent("original").setClassName("sample", c.name));
        field(Activity.class, "mVisibleFromClient").setBoolean(game, false);
        stack.add(game);
        ActivityThread.huskTrackActivity(game);
        ActivityThread thread = ActivityThread.currentActivityThread();
        Map<?, ?> records = (Map<?, ?>) field(ActivityThread.class, "mActivities").get(thread);
        ActivityThread.ActivityClientRecord record = (ActivityThread.ActivityClientRecord) records.values().iterator().next();
        Field paused = field(record.getClass(), "paused");
        assert paused.getBoolean(record) && field(record.getClass(), "activity").get(record) == game;
        assert thread.getActivity(record.token) == game;
        if ("paused".equals(args[0])) game.huskStart();
        Activity page = new Activity();
        page.setIntent(new Intent().setClassName("sample", "WebPage"));
        stack.add(page);
        ActivityThread.huskTrackActivity(page);
        assert records.size() == 2;
        Intent reply = new Intent("return").setClassName("sample", c.name);
        AppRunner.startActivity(page, reply, -1, null);
        page.finish();
        handler.post(() -> {
            assert stack.size() == 1 && AppRunner.top() == game && page.isDestroyed();
            assert game.intents == 1 && game.starts == 1 && game.resumes == 1;
            assert "original".equals(game.getIntent().getAction());
            AppRunner.startActivity(game, reply, -1, null);
            handler.post(() -> {
                assert game.intents == 2 && game.starts == 1 && game.pauses == 1 && game.resumes == 2;
                Looper.myLooper().quit();
            });
        });
        Looper.loop();
        assert records.size() == 1 && !paused.getBoolean(record);
        game.huskPause();
        assert paused.getBoolean(record);
        WindowManagerImpl manager = new WindowManagerImpl(game);
        checkGLStartup(game, manager);
        Object global = field(WindowManagerImpl.class, "mGlobal").get(manager);
        Field views = field(global.getClass(), "mViews");
        TouchView root = new TouchView(game);
        TouchView overlay = new TouchView(game);
        manager.addView(root, new WindowManager.LayoutParams());
        List<?> snapshot = (List<?>) views.get(global);
        assert snapshot.size() == 1 && snapshot.get(0) == root;
        WindowManager.LayoutParams params = new WindowManager.LayoutParams();
        params.flags = WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE;
        manager.addView(overlay, params);
        assert ((List<?>) views.get(global)).get(1) == overlay;
        ViewRoot floating = ViewRoot.of(overlay);
        field(ViewRoot.class, "mX").setInt(floating, 393);
        field(ViewRoot.class, "mY").setInt(floating, 970);
        field(ViewRoot.class, "mW").setInt(floating, 87);
        field(ViewRoot.class, "mH").setInt(floating, 87);
        tap(100, 300);
        assert root.downs == 1 && overlay.downs == 0 : "outside tap blocked by non-focusable dialog";
        tap(403, 980);
        assert root.downs == 1 && overlay.downs == 1;
        params.flags = 0;
        manager.updateViewLayout(overlay, params);
        tap(100, 300);
        assert root.downs == 1 && overlay.downs == 2 : "modal dialog must still block outside taps";
        manager.removeView(overlay);
        manager.removeView(root);
        assert ((List<?>) views.get(global)).isEmpty() && snapshot.size() == 1;
        AppRunner.resetSession();
        assert records.isEmpty();
        System.out.println("PASS: singleTask from " + args[0] + " and resumed");
    }
}
