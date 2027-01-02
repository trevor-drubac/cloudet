package io.github.cloudet.neverhoodgame;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.channels.FileChannel;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** The player's copy of the game: the seven .blb files in game/. Everything else is ignored. */
final class GameFiles {
    interface Progress { void at(String file, long bytes); }

    static final class Missing extends IOException { Missing(String files) { super(files); } }

    private interface Source { int read(byte[] buf) throws IOException; }

    private static final List<String> NEEDED = Arrays.asList("a.blb", "c.blb", "hd.blb", "i.blb", "m.blb", "s.blb", "t.blb");

    final File game;
    private final File part, image;
    private final Progress progress;
    private final byte[] buf = new byte[1 << 18];
    private long total;

    GameFiles(File home, Progress progress) {
        game = new File(home, "game");
        part = new File(home, "import.part");
        image = new File(part, "image");
        this.progress = progress;
    }

    private static String missing(File dir) {
        StringBuilder s = new StringBuilder();
        for (String f : NEEDED) if (new File(dir, f).length() == 0) s.append(s.length() == 0 ? "" : ", ").append(f.toUpperCase(Locale.ROOT));
        return s.toString();
    }

    boolean ready() {
        new File(game, "neverhood.dat").delete();   /* of another ScummVM version: would be used instead of the app's own */
        return missing(game).isEmpty();
    }

    /** keeps just this file in game/: with the game inside the APK, earlier imported copies are not needed */
    void unpackOnly(String name, long size, InputStream in) throws IOException {
        if (!game.isDirectory() && !game.mkdirs()) throw new IOException("cannot write to the phone's storage");
        File f = new File(game, name), tmp = new File(game, name + ".part");
        File[] l = game.listFiles();
        if (l != null) for (File o : l) if (!o.equals(f)) o.delete();
        if (f.length() == size) return;
        try (OutputStream out = new FileOutputStream(tmp)) { for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n); }
        f.delete();
        if (tmp.length() != size || !tmp.renameTo(f)) throw new IOException("cannot copy " + name);
    }

    void begin() throws IOException {
        delete(part);
        if (!part.mkdirs()) throw new IOException("cannot write to the phone's storage");
    }

    /** the game's own name for a file with this path, or null if the game does not need it */
    static String wanted(String path) {
        String name = path.substring(Math.max(path.lastIndexOf('/'), path.lastIndexOf('\\')) + 1).toLowerCase(Locale.ROOT);
        return NEEDED.contains(name) ? name : null;
    }

    /** The first copy found wins. It must not be replaced: when the whole phone storage is
     *  chosen, the search also meets the files being written here. */
    private void save(File to, Source in) throws IOException {
        if (to.exists()) return;
        try (OutputStream out = new FileOutputStream(to)) {
            for (int n; (n = in.read(buf)) > 0; ) {
                out.write(buf, 0, n);
                total += n;
                progress.at(to.getName().toUpperCase(Locale.ROOT), total);
            }
        }
    }

    void add(String path, InputStream in) throws IOException {
        String name = wanted(path);
        if (name != null) save(new File(part, name), in::read);
    }

    /** false: not a disc image */
    boolean addDiscImage(FileChannel ch) throws IOException {
        IsoReader iso = new IsoReader(ch);
        if (!iso.open()) return false;
        iso.walk((path, e) -> {
            String name = wanted(path);
            if (name != null) save(new File(part, name), e::read);
        });
        return true;
    }

    void addZip(InputStream in) throws IOException {
        try (ZipInputStream z = new ZipInputStream(in)) {
            for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                String n = e.getName().toLowerCase(Locale.ROOT);
                if (e.isDirectory()) continue;
                if (n.endsWith(".iso") || n.endsWith(".bin")) {
                    save(image, z::read);
                    try (FileInputStream f = new FileInputStream(image)) { addDiscImage(f.getChannel()); }
                    image.delete();
                } else add(n, z);
            }
        }
    }

    /** checks the copy and puts it in place */
    void finish() throws IOException {
        String m = missing(part);
        if (!m.isEmpty()) { delete(part); throw new Missing(m); }
        delete(game);
        if (!part.renameTo(game)) throw new IOException("cannot move the files into place");
    }

    void abort() { delete(part); }

    private static void delete(File f) {
        File[] l = f.listFiles();
        if (l != null) for (File c : l) delete(c);
        f.delete();
    }
}
