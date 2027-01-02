import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

/** Puts the player's game files into the APK, uncompressed: Pack <app.apk> <folder with the .blb files> <out.apk>
 *  The result must then go through zipalign and apksigner, see pack.sh. It contains the game: never share it. */
class Pack {
    public static void main(String[] a) throws Exception {
        String[] names = { "a", "c", "hd", "i", "m", "s", "t" };
        Map<String, Path> files = new HashMap<>();
        try (DirectoryStream<Path> d = Files.newDirectoryStream(Paths.get(a[1]))) {
            for (Path p : d) files.put(p.getFileName().toString().toLowerCase(Locale.ROOT), p);
        }
        for (String n : names) if (!files.containsKey(n + ".blb")) throw new FileNotFoundException(n + ".blb in " + a[1]);
        byte[] b = new byte[1 << 20];
        try (ZipFile in = new ZipFile(a[0]); ZipOutputStream out = new ZipOutputStream(new BufferedOutputStream(new FileOutputStream(a[2]), 1 << 20))) {
            for (Enumeration<? extends ZipEntry> e = in.entries(); e.hasMoreElements(); ) {
                ZipEntry o = e.nextElement();
                if (o.getName().startsWith("META-INF/") && o.getName().matches(".*\\.(SF|RSA|DSA|EC|MF)")) continue;   /* old signature */
                ZipEntry n = new ZipEntry(o.getName());
                n.setMethod(o.getMethod());
                if (o.getMethod() == ZipEntry.STORED) { n.setSize(o.getSize()); n.setCrc(o.getCrc()); }
                out.putNextEntry(n);
                try (InputStream i = in.getInputStream(o)) { copy(i, out, null, b); }
                out.closeEntry();
            }
            for (String s : names) {
                Path p = files.get(s + ".blb");
                CRC32 crc = new CRC32();
                try (InputStream i = Files.newInputStream(p)) { copy(i, null, crc, b); }
                ZipEntry n = new ZipEntry("assets/" + s + ".blb");
                n.setMethod(ZipEntry.STORED);
                n.setSize(Files.size(p));
                n.setCrc(crc.getValue());
                out.putNextEntry(n);
                try (InputStream i = Files.newInputStream(p)) { copy(i, out, null, b); }
                out.closeEntry();
                System.out.println("added " + p);
            }
        }
    }

    private static void copy(InputStream i, OutputStream o, CRC32 c, byte[] b) throws IOException {
        for (int n; (n = i.read(b)) > 0; ) { if (o != null) o.write(b, 0, n); if (c != null) c.update(b, 0, n); }
    }
}
