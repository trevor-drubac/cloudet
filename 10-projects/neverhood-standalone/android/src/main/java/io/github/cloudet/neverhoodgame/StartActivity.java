package io.github.cloudet.neverhoodgame;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.res.AssetFileDescriptor;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.BufferedInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;

import org.scummvm.scummvm.R;
import org.scummvm.scummvm.ScummVMActivity;

/** First screen: starts the game, or first copies the player's files into the app. */
public class StartActivity extends Activity {
    private static final int FILE = 1, FOLDER = 2;
    private TextView text;
    private Button file, folder;
    private long lastShown;

    static File home(Activity a) {
        File d = a.getExternalFilesDir(null);
        return d != null ? d : a.getDir("home", Context.MODE_PRIVATE);   /* not getFilesDir(): ScummVM tidies that */
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (bundled()) return;
        if (new GameFiles(home(this), null).ready()) { play(); return; }
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setGravity(Gravity.CENTER_VERTICAL);
        l.setPadding(pad, pad * 2, pad, pad * 2);
        text = new TextView(this);
        text.setTextSize(17);
        text.setText(R.string.intro);
        text.setPadding(0, 0, 0, pad);
        l.addView(text);
        folder = button(l, R.string.pick_folder, v -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).putExtra("android.content.extra.SHOW_ADVANCED", true), FOLDER));
        file = button(l, R.string.pick_file, v -> startActivityForResult(
            new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*").putExtra("android.content.extra.SHOW_ADVANCED", true), FILE));
        ScrollView s = new ScrollView(this);
        s.setFillViewport(true);
        s.addView(l);
        setContentView(s);
    }

    private Button button(LinearLayout l, int label, View.OnClickListener c) {
        Button b = new Button(this);
        b.setText(label);
        b.setOnClickListener(c);
        l.addView(b);
        return b;
    }

    /** An APK made by tools/pack.sh carries the game. The engine reads it from there, but
     *  recognises the game by a real file, so HD.BLB (4 MB) is copied out. */
    private boolean bundled() {
        try (AssetFileDescriptor last = getAssets().openFd("t.blb"); AssetFileDescriptor hd = getAssets().openFd("hd.blb"); InputStream in = hd.createInputStream()) {
            new GameFiles(home(this), null).unpackOnly("hd.blb", hd.getLength(), in);
        } catch (IOException e) {
            return false;       /* no game inside: the normal app */
        }
        play();
        return true;
    }

    private void play() {
        startActivity(new Intent(this, ScummVMActivity.class).putExtra("game", new GameFiles(home(this), null).game.getPath()));
        finish();
    }

    private void busy(boolean on) {
        file.setEnabled(!on);
        folder.setEnabled(!on);
        if (on) getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        busy(true);
        text.setText(getString(R.string.copying, "", 0));
        new Thread(() -> copy(request, uri), "import").start();
    }

    private void copy(int request, Uri uri) {
        GameFiles g = new GameFiles(home(this), (name, bytes) -> {
            long now = System.currentTimeMillis();
            if (now - lastShown < 200) return;
            lastShown = now;
            runOnUiThread(() -> text.setText(getString(R.string.copying, name, bytes >> 20)));
        });
        String error = null;
        try {
            g.begin();
            if (request == FOLDER) tree(g, uri, DocumentsContract.getTreeDocumentId(uri), "", 0);
            else if (!image(g, uri))
                try (InputStream in = new BufferedInputStream(getContentResolver().openInputStream(uri), 1 << 16)) { g.addZip(in); }
            g.finish();
        } catch (GameFiles.Missing e) {
            error = getString(R.string.missing, e.getMessage());
        } catch (IOException | RuntimeException e) {
            error = e.getMessage() != null ? e.getMessage() : e.toString();
            g.abort();
        }
        String err = error;
        runOnUiThread(() -> {
            if (isDestroyed()) return;
            busy(false);
            if (err == null) play();
            else text.setText(getString(R.string.failed, err) + "\n\n" + getString(R.string.intro));
        });
    }

    private boolean image(GameFiles g, Uri uri) throws IOException {
        try (ParcelFileDescriptor fd = getContentResolver().openFileDescriptor(uri, "r"); FileInputStream in = new FileInputStream(fd.getFileDescriptor())) {
            return g.addDiscImage(in.getChannel());
        }
    }

    private void tree(GameFiles g, Uri tree, String id, String prefix, int depth) throws IOException {
        String[] cols = { DocumentsContract.Document.COLUMN_DOCUMENT_ID, DocumentsContract.Document.COLUMN_DISPLAY_NAME, DocumentsContract.Document.COLUMN_MIME_TYPE };
        try (Cursor c = getContentResolver().query(DocumentsContract.buildChildDocumentsUriUsingTree(tree, id), cols, null, null, null)) {
            while (c != null && c.moveToNext()) {
                String child = c.getString(0), name = c.getString(1);
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(c.getString(2))) {
                    if (depth < 6) tree(g, tree, child, prefix + name + "/", depth + 1);
                } else if (GameFiles.wanted(name) != null) try (InputStream in = getContentResolver().openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, child))) {
                    g.add(prefix + name, in);
                }
            }
        }
    }
}
