// SPDX-License-Identifier: GPL-2.0-or-later
package husk;

import android.app.Activity;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.os.Handler;
import android.os.Looper;
import java.lang.reflect.Field;
import java.util.List;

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
        if ("paused".equals(args[0])) game.huskStart();
        Activity page = new Activity();
        page.setIntent(new Intent().setClassName("sample", "WebPage"));
        stack.add(page);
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
        System.out.println("PASS: singleTask from " + args[0] + " and resumed");
    }
}
