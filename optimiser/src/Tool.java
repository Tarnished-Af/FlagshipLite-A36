import java.io.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.security.MessageDigest;
import java.util.*;
import java.util.zip.CRC32;

/**
 * patch IN OUT LIST: copies an APK and changes bytes inside its uncompressed dex files.
 * which APK LIST: prints "changed", "stock" or "other" for those dex files.
 * status APK: prints how Android would run the APK's code.
 */
public class Tool {
    static class Dex {
        String name, before, after;
        List<String[]> edits = new ArrayList<>();
        int central, local, data, size;
    }

    static List<Dex> read(String list) throws IOException {
        List<Dex> all = new ArrayList<>();
        for (String line : Files.readAllLines(Paths.get(list))) {
            String[] w = line.trim().split(" ");
            if (w[0].equals("dex")) {
                Dex d = new Dex();
                d.name = w[1]; d.before = w[2]; d.after = w[3];
                all.add(d);
            } else if (w.length == 3) {
                all.get(all.size() - 1).edits.add(w);
            }
        }
        return all;
    }

    static IOException bad(String why) { return new IOException(why); }

    static void locate(ByteBuffer zip, List<Dex> list) throws IOException {
        int end = zip.capacity() - 22;
        while (end >= 0 && !(zip.getInt(end) == 0x06054b50
                && end + 22 + (zip.getShort(end + 20) & 0xffff) == zip.capacity())) end--;
        if (end < 0) throw bad("no end record");
        int at = zip.getInt(end + 16);
        for (int n = zip.getShort(end + 10) & 0xffff; n > 0; n--) {
            if (zip.getInt(at) != 0x02014b50) throw bad("broken file list");
            int nameLength = zip.getShort(at + 28) & 0xffff;
            byte[] name = new byte[nameLength];
            zip.position(at + 46);
            zip.get(name);
            for (Dex d : list) {
                if (!d.name.equals(new String(name, StandardCharsets.UTF_8))) continue;
                if (zip.getShort(at + 10) != 0) throw bad(d.name + " is compressed");
                if ((zip.getShort(at + 8) & 8) != 0) throw bad(d.name + " has a data descriptor");
                d.central = at;
                d.local = zip.getInt(at + 42);
                d.size = zip.getInt(at + 24);
                if (zip.getInt(d.local) != 0x04034b50) throw bad("broken entry " + d.name);
                d.data = d.local + 30 + (zip.getShort(d.local + 26) & 0xffff) + (zip.getShort(d.local + 28) & 0xffff);
            }
            at += 46 + nameLength + (zip.getShort(at + 30) & 0xffff) + (zip.getShort(at + 32) & 0xffff);
        }
        for (Dex d : list) if (d.size == 0) throw bad("no " + d.name);
    }

    static byte[] hex(String s) {
        byte[] b = new byte[s.length() / 2];
        for (int i = 0; i < b.length; i++) b[i] = (byte) Integer.parseInt(s.substring(2 * i, 2 * i + 2), 16);
        return b;
    }

    static String sha(byte[] b, Dex d) throws Exception {
        MessageDigest m = MessageDigest.getInstance("SHA-256");
        m.update(b, d.data, d.size);
        StringBuilder s = new StringBuilder();
        for (byte x : m.digest()) s.append(String.format("%02x", x));
        return s.toString();
    }

    /** Older Android has getDexFileStatus; Android 17 has only getDexFileOptimizationInfo. */
    static String status(String apk) throws Exception {
        Class<?> dex = Class.forName("dalvik.system.DexFile");
        try {
            Object info = dex.getMethod("getDexFileOptimizationInfo", String.class, String.class)
                    .invoke(null, apk, "arm64");
            return "[status=" + info.getClass().getMethod("getStatus").invoke(info)
                    + "] [reason=" + info.getClass().getMethod("getReason").invoke(info) + "]";
        } catch (NoSuchMethodException e) {
            try {
                return (String) dex.getMethod("getDexFileStatus", String.class, String.class)
                        .invoke(null, apk, "arm64");
            } catch (NoSuchMethodException e2) {
                StringBuilder names = new StringBuilder();
                for (java.lang.reflect.Method m : dex.getDeclaredMethods()) names.append(' ').append(m.getName());
                throw bad("this Android has neither status method, only:" + names);
            }
        }
    }

    public static void main(String[] a) throws Exception {
        try {
            if (a[0].equals("status")) {
                System.out.println(status(a[1]));
                return;
            }
            byte[] apk = Files.readAllBytes(Paths.get(a[1]));
            ByteBuffer zip = ByteBuffer.wrap(apk).order(ByteOrder.LITTLE_ENDIAN);
            List<Dex> list = read(a[a.length - 1]);
            locate(zip, list);
            int stock = 0, changed = 0;
            for (Dex d : list) {
                String sum = sha(apk, d);
                if (sum.equals(d.before)) stock++;
                if (sum.equals(d.after)) changed++;
            }
            String kind = stock == list.size() ? "stock" : changed == list.size() ? "changed" : "other";
            if (a[0].equals("which")) {
                System.out.println(kind);
                return;
            }
            if (!kind.equals("stock")) throw bad("this System UI's code is " + kind + ", not stock");
            for (Dex d : list) {
                for (String[] e : d.edits) {
                    int at = d.data + Integer.parseInt(e[0]);
                    byte[] from = hex(e[1]), to = hex(e[2]);
                    if (from.length != to.length || !Arrays.equals(from, Arrays.copyOfRange(apk, at, at + from.length)))
                        throw bad("unexpected bytes in " + d.name);
                    System.arraycopy(to, 0, apk, at, to.length);
                }
                if (!sha(apk, d).equals(d.after)) throw bad("wrong result in " + d.name);
                CRC32 crc = new CRC32();
                crc.update(apk, d.data, d.size);
                zip.putInt(d.local + 14, (int) crc.getValue());
                zip.putInt(d.central + 16, (int) crc.getValue());
            }
            Files.write(Paths.get(a[2]), apk);
            System.out.println("patched");
        } catch (Throwable t) {
            System.out.println("error: " + (t.getCause() != null ? t.getCause() : t).toString());
            System.exit(1);
        }
    }
}
