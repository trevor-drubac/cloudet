package io.github.cloudet.neverhood;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.channels.FileChannel;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** The player's copy of the game on the phone: game/cd is the disc (drive D: in the
 *  game), game/hd what the original installer put on the hard disk. */
final class GameFiles {
    interface Progress { void at(String file, long bytes); }

    static final class NotTheGame extends IOException { }

    private static final String[] NEEDED = { "DATA/A.BLB", "DATA/HD.BLB", "DATA/T.BLB", "SETUP/NHC.EXE", "SETUP/SMACKW32.DLL" };
    private static final String[][] INSTALL = {
        { "SETUP/NHC.EXE", "nhc.exe" }, { "SETUP/SMACKW32.DLL", "smackw32.dll" }, { "DATA/HD.BLB", "HD.BLB" } };

    private final File base, part;
    private final Progress progress;
    private final byte[] buf = new byte[1 << 18];
    private long total;

    GameFiles(File home, Progress progress) {
        base = new File(home, "game");
        part = new File(home, "import.part");
        this.progress = progress;
    }

    static boolean ready(File home) {
        File g = new File(home, "game");
        for (String[] f : INSTALL) if (!new File(g, "hd/" + f[1]).isFile()) return false;
        return isDisc(new File(g, "cd"));
    }

    void begin() throws IOException {
        delete(part);
        if (!part.mkdirs()) throw new IOException("cannot write to the phone's storage");
    }

    /** path comes from outside: it must stay inside the import folder */
    void add(String path, InputStream in) throws IOException {
        File f = target(path);
        try (OutputStream out = new FileOutputStream(f)) {
            for (int n; (n = in.read(buf)) > 0; ) { out.write(buf, 0, n); count(f, n); }
        }
    }

    private File target(String path) throws IOException {
        File f = new File(part, path);
        if (!f.getCanonicalPath().startsWith(part.getCanonicalPath() + File.separator)) throw new IOException("bad file name " + path);
        File d = f.getParentFile();
        if (!d.isDirectory() && !d.mkdirs()) throw new IOException("cannot create " + d.getName());
        return f;
    }

    private void count(File f, int n) { total += n; progress.at(f.getName(), total); }

    /** false: not a disc image */
    boolean addDiscImage(FileChannel ch) throws IOException {
        IsoReader iso = new IsoReader(ch);
        if (!iso.open()) return false;
        iso.walk((path, e) -> {
            File f = target(path);
            try (OutputStream out = new FileOutputStream(f)) {
                for (int n; (n = e.read(buf)) > 0; ) { out.write(buf, 0, n); count(f, n); }
            }
        });
        return true;
    }

    void addZip(InputStream in) throws IOException {
        try (ZipInputStream z = new ZipInputStream(in)) {
            for (ZipEntry e; (e = z.getNextEntry()) != null; )
                if (!e.isDirectory()) add(e.getName().replace('\\', '/'), z);
        }
        /* a zip around a disc image */
        File image = findImage(part, 0);
        if (findDisc(part, 0) == null && image != null) {
            try (FileInputStream f = new FileInputStream(image)) { addDiscImage(f.getChannel()); }
            image.delete();
        }
    }

    /** checks the copy and puts it in place */
    void finish() throws IOException {
        File disc = findDisc(part, 0);
        if (disc == null) { delete(part); throw new NotTheGame(); }
        delete(base);
        File cd = new File(base, "cd"), hd = new File(base, "hd");
        if (!hd.mkdirs() || !disc.renameTo(cd)) throw new IOException("cannot move the files into place");
        for (String[] f : INSTALL)
            try (InputStream in = new FileInputStream(find(cd, f[0])); OutputStream out = new FileOutputStream(new File(hd, f[1]))) {
                for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
            }
        delete(part);
    }

    void abort() { delete(part); }

    private static File find(File dir, String path) {
        for (String name : path.split("/")) {
            File hit = null;
            File[] l = dir.listFiles();
            if (l != null) for (File f : l) if (f.getName().equalsIgnoreCase(name)) hit = f;
            if (hit == null) return null;
            dir = hit;
        }
        return dir;
    }

    private static boolean isDisc(File d) {
        for (String f : NEEDED) if (find(d, f) == null) return false;
        return true;
    }

    private static File findDisc(File d, int depth) {
        if (isDisc(d)) return d;
        File[] l = d.listFiles();
        if (l != null && depth < 4) for (File f : l) if (f.isDirectory()) { File r = findDisc(f, depth + 1); if (r != null) return r; }
        return null;
    }

    private static File findImage(File d, int depth) {
        File[] l = d.listFiles();
        if (l != null) for (File f : l) {
            String n = f.getName().toLowerCase(java.util.Locale.ROOT);
            if (f.isFile() && (n.endsWith(".iso") || n.endsWith(".bin")) && f.length() > (1 << 20)) return f;
            if (f.isDirectory() && depth < 4) { File r = findImage(f, depth + 1); if (r != null) return r; }
        }
        return null;
    }

    private static void delete(File f) {
        File[] l = f.listFiles();
        if (l != null) for (File c : l) delete(c);
        f.delete();
    }
}
