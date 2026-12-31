package io.github.cloudet.neverhood;

import android.os.Bundle;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.RelativeLayout;

import org.libsdl.app.SDLActivity;

/** The game: SDL's activity, with Esc and keyboard buttons in the bars beside the 4:3 picture. */
public class GameActivity extends SDLActivity {
    @Override protected String[] getLibraries() { return new String[] { "SDL2", "main" }; }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mBrokenLibraries || mLayout == null) return;
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        key(R.string.esc, KeyEvent.KEYCODE_ESCAPE, RelativeLayout.ALIGN_PARENT_LEFT);
        /* F11 is what the native side takes as "show or hide the keyboard" (shim.c) */
        key(R.string.keyboard, KeyEvent.KEYCODE_F11, RelativeLayout.ALIGN_PARENT_RIGHT);
    }

    private void key(int label, int code, int side) {
        Button b = new Button(this);
        b.setText(label);
        b.setAllCaps(false);
        b.setTextSize(12);
        b.setAlpha(0.45f);
        b.setFocusable(false);
        b.setGravity(Gravity.CENTER);
        b.setOnClickListener(v -> { onNativeKeyDown(code); onNativeKeyUp(code); });
        RelativeLayout.LayoutParams p = new RelativeLayout.LayoutParams(RelativeLayout.LayoutParams.WRAP_CONTENT, RelativeLayout.LayoutParams.WRAP_CONTENT);
        p.addRule(RelativeLayout.ALIGN_PARENT_TOP);
        p.addRule(side);
        mLayout.addView(b, p);
    }
}
