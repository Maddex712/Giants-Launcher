package org.arkeyan.launcher;

import java.io.IOException;
import java.io.InputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Collections;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

// Only the library the overlay linked against may execute in the launcher.
// Signing a locally built game or moving its APK does not change these bytes.
final class GameRuntime {
    static final String DIR = "lib/arm64-v8a";
    static final String LIB = DIR + "/libgame.so";

    static boolean matches(String path, long size, String sha256) throws IOException {
        try (ZipFile apk = new ZipFile(path)) {
            ZipEntry game = null;
            for (ZipEntry entry : Collections.list(apk.entries())) {
                String name = entry.getName();
                if (entry.isDirectory()) continue;
                if (name.contains("../") || name.startsWith("/")) return false;
                if (!name.startsWith("lib/") && !name.endsWith(".so")) continue;
                if (game != null || !LIB.equals(name) || entry.getMethod() != ZipEntry.STORED
                        || entry.getSize() != size) return false;
                game = entry;
            }
            if (game == null) return false;
            MessageDigest digest;
            try {
                digest = MessageDigest.getInstance("SHA-256");
            } catch (NoSuchAlgorithmException impossible) {
                throw new AssertionError(impossible);
            }
            try (InputStream input = apk.getInputStream(game)) {
                byte[] buffer = new byte[131072];
                int count;
                while ((count = input.read(buffer)) != -1) digest.update(buffer, 0, count);
            }
            StringBuilder hex = new StringBuilder(64);
            for (byte b : digest.digest()) {
                hex.append(Character.forDigit((b & 255) >>> 4, 16));
                hex.append(Character.forDigit(b & 15, 16));
            }
            return sha256.contentEquals(hex);
        }
    }
}
