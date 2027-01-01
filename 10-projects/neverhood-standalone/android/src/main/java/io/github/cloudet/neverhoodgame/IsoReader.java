package io.github.cloudet.neverhoodgame;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;

/** Reads the files of an ISO 9660 image: plain .iso (2048-byte sectors) or raw .bin (2352). */
final class IsoReader {
    interface Sink {
        /** path uses '/'; size is the file's length. Call read() on the entry to get the data. */
        void file(String path, Entry e) throws IOException;
    }

    final class Entry {
        final long size;
        private final long lba;
        private long pos;
        Entry(long lba, long size) { this.lba = lba; this.size = size; }

        /** next bytes of the file, or -1 at its end */
        int read(byte[] buf) throws IOException {
            if (pos >= size) return -1;
            int n = 0;
            while (n + 2048 <= buf.length && pos < size) {
                /* consecutive sectors of a plain image in one go */
                int sectors = sectorSize == 2048 ? (int) Math.min((buf.length - n) / 2048, (size - pos + 2047) / 2048) : 1;
                int want = (int) Math.min(sectors * 2048L, size - pos);
                readAt((lba + pos / 2048) * sectorSize + dataOffset, buf, n, want);
                n += want;
                pos += want;
            }
            return n;
        }
    }

    private final FileChannel ch;
    private int sectorSize, dataOffset;

    IsoReader(FileChannel ch) { this.ch = ch; }

    private void readAt(long at, byte[] b, int off, int n) throws IOException {
        ByteBuffer d = ByteBuffer.wrap(b, off, n);
        while (d.hasRemaining()) {
            int k = ch.read(d, at);
            if (k <= 0) throw new IOException("the disc image is cut short");
            at += k;
        }
    }

    /** finds the sector layout; false if this is not a disc image */
    boolean open() throws IOException {
        int[][] layouts = { { 2048, 0 }, { 2352, 16 }, { 2352, 24 }, { 2336, 8 } };
        byte[] b = new byte[6];
        for (int[] l : layouts) {
            long at = 16L * l[0] + l[1];
            if (ch.size() < at + 2048) continue;
            readAt(at, b, 0, 6);
            if (b[0] == 1 && new String(b, 1, 5, StandardCharsets.US_ASCII).equals("CD001")) {
                sectorSize = l[0];
                dataOffset = l[1];
                return true;
            }
        }
        return false;
    }

    void walk(Sink sink) throws IOException {
        byte[] pvd = new byte[2048];
        readAt(16L * sectorSize + dataOffset, pvd, 0, 2048);
        ByteBuffer d = ByteBuffer.wrap(pvd).order(ByteOrder.LITTLE_ENDIAN);
        dir("", d.getInt(156 + 2) & 0xffffffffL, d.getInt(156 + 10) & 0xffffffffL, 0, sink);
    }

    private void dir(String prefix, long lba, long size, int depth, Sink sink) throws IOException {
        if (depth > 8 || size > (4 << 20)) throw new IOException("the disc image is damaged");
        byte[] sector = new byte[2048];
        for (long s = 0; s * 2048 < size; s++) {
            readAt((lba + s) * sectorSize + dataOffset, sector, 0, 2048);
            ByteBuffer d = ByteBuffer.wrap(sector).order(ByteOrder.LITTLE_ENDIAN);
            for (int p = 0; p < 2048 - 33; ) {
                int len = sector[p] & 0xff;
                if (len == 0) break;                         /* records do not cross sectors */
                int nameLen = sector[p + 32] & 0xff;
                if (len < 34 || p + len > 2048 || 33 + nameLen > len) throw new IOException("the disc image is damaged");
                String name = new String(sector, p + 33, nameLen, StandardCharsets.ISO_8859_1);
                long at = d.getInt(p + 2) & 0xffffffffL, n = d.getInt(p + 10) & 0xffffffffL;
                boolean isDir = (sector[p + 25] & 2) != 0;
                p += len;
                if (name.equals("\0") || name.equals("\1")) continue;
                int semi = name.indexOf(';');
                if (semi >= 0) name = name.substring(0, semi);
                if (name.endsWith(".")) name = name.substring(0, name.length() - 1);
                if (isDir) dir(prefix + name + "/", at, n, depth + 1, sink);
                else sink.file(prefix + name, new Entry(at, n));
            }
        }
    }
}
