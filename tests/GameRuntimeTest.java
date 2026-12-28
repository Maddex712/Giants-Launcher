package org.arkeyan.launcher;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.zip.CRC32;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

// Host-side tests. No Android SDK or game files required.
public final class GameRuntimeTest {
    private static final String ABC = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";

    private static void entry(ZipOutputStream out, String name, String text, boolean stored) throws IOException {
        ZipEntry e = new ZipEntry(name);
        byte[] bytes = text.getBytes(java.nio.charset.StandardCharsets.UTF_8);
        if (stored) {
            CRC32 crc = new CRC32();
            crc.update(bytes);
            e.setMethod(ZipEntry.STORED);
            e.setSize(bytes.length);
            e.setCrc(crc.getValue());
        }
        out.putNextEntry(e);
        out.write(bytes);
        out.closeEntry();
    }

    private static void check(boolean expected, String game, boolean stored, String extra) throws IOException {
        Path apk = Files.createTempFile("runtime-test", ".apk");
        try {
            try (ZipOutputStream out = new ZipOutputStream(Files.newOutputStream(apk))) {
                if (game != null) entry(out, GameRuntime.LIB, game, stored);
                entry(out, extra, "unrelated", true);
            }
            if (GameRuntime.matches(apk.toString(), 3, ABC) != expected)
                throw new AssertionError("Unexpected runtime decision for " + game + " with " + extra);
        } finally {
            Files.deleteIfExists(apk);
        }
    }

    public static void main(String[] args) throws IOException {
        check(true, "abc", true, "classes.dex");
        check(true, "abc", true, "META-INF/OTHER.EC");
        check(false, "abd", true, "classes.dex");
        check(false, "abcd", true, "classes.dex");
        check(false, "abc", false, "classes.dex");
        check(false, null, true, "classes.dex");
        check(false, "abc", true, "lib/arm64-v8a/libother.so");
        check(false, "abc", true, "../other");
    }
}
