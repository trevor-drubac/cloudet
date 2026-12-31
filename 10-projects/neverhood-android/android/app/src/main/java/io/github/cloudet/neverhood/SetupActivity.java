package io.github.cloudet.neverhood;

import android.app.Activity;
import android.content.Intent;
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

/** First screen: starts the game, or first copies the player's disc into the app. */
public class SetupActivity extends Activity {
    private static final int FILE = 1, FOLDER = 2;
    private TextView text;
    private Button file, folder;
    private long lastShown;

    static File home(Activity a) {
        File d = a.getExternalFilesDir(null);      /* what the native side uses too */
        return d != null ? d : a.getFilesDir();
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (GameFiles.ready(home(this))) { play(); return; }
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
        file = button(l, R.string.pick_file, v -> startActivityForResult(
            new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*").putExtra("android.content.extra.SHOW_ADVANCED", true), FILE));
        folder = button(l, R.string.pick_folder, v -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).putExtra("android.content.extra.SHOW_ADVANCED", true), FOLDER));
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

    private void play() {
        startActivity(new Intent(this, GameActivity.class));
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
        } catch (GameFiles.NotTheGame e) {
            error = getString(R.string.not_game);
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
                } else try (InputStream in = getContentResolver().openInputStream(DocumentsContract.buildDocumentUriUsingTree(tree, child))) {
                    g.add(prefix + name, in);
                }
            }
        }
    }
}
