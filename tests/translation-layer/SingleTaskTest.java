// SPDX-License-Identifier: GPL-2.0-or-later
package husk;

import android.app.Activity;
import android.app.ActivityThread;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.view.WindowManager;
import android.view.WindowManagerImpl;
import java.lang.reflect.Field;
import java.util.List;
import java.util.Map;

public final class SingleTaskTest {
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
    public static void main(String[] args) throws Exception {
        Looper.prepareMainLooper();
        Handler handler = new Handler();
        field(AppRunner.class, "sHandler").set(null, handler);
        List<Activity> stack = (List<Activity>) field(AppRunner.class, "sStack").get(null);
        Manifest.Component c = new Manifest.Component();
        c.kind = "activity";
        c.name = Game.class.getName();
        c.launchMode = ActivityInfo.LAUNCH_SINGLE_TASK;
        Manifest.activities.add(c);

        Game game = new Game();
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
        Object global = field(WindowManagerImpl.class, "mGlobal").get(manager);
        Field views = field(global.getClass(), "mViews");
        View root = new View(game);
        View overlay = new View(game);
        manager.addView(root, new WindowManager.LayoutParams());
        List<?> snapshot = (List<?>) views.get(global);
        assert snapshot.size() == 1 && snapshot.get(0) == root;
        manager.addView(overlay, new WindowManager.LayoutParams());
        assert ((List<?>) views.get(global)).get(1) == overlay;
        manager.removeView(overlay);
        manager.removeView(root);
        assert ((List<?>) views.get(global)).isEmpty() && snapshot.size() == 1;
        AppRunner.resetSession();
        assert records.isEmpty();
        System.out.println("PASS: singleTask from " + args[0] + " and resumed");
    }
}
