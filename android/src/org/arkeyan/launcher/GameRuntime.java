package org.arkeyan.launcher;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.Properties;
import java.io.InputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Collections;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

// Trust the installed game signed by this launcher's private builder, or the
// exact native library used for linking the drawer. Never run shared-storage code.
final class GameRuntime {
    static final String DIR = "lib/arm64-v8a";
    static final String LIB = DIR + "/libgame.so";

    // Forge stores the DER certificate in hex beside the signing key. Compare only
    // the public certificate with Android's current, verified, single APK signer.
    static boolean localBuild(File key, String version, String signerHex) {
        if (!"0.9.7".equals(version) || signerHex == null || signerHex.isEmpty()
                || !key.isFile() || key.length() > 16384) return false;
        try (InputStream input = Files.newInputStream(key.toPath())) {
            Properties fields = new Properties();
            fields.load(input);
            return "1".equals(fields.getProperty("format"))
                    && signerHex.equalsIgnoreCase(fields.getProperty("certificate"));
        } catch (IOException | IllegalArgumentException unavailable) {
            return false;
        }
    }

    static boolean matches(String path, long size, String sha256, boolean local) throws IOException {
        try (ZipFile apk = new ZipFile(path)) {
            ZipEntry game = null;
            for (ZipEntry entry : Collections.list(apk.entries())) {
                String name = entry.getName();
                if (entry.isDirectory()) continue;
                if (name.contains("../") || name.startsWith("/")) return false;
                if (!name.startsWith("lib/") && !name.endsWith(".so")) continue;
                if (game != null || !LIB.equals(name) || entry.getMethod() != ZipEntry.STORED
                        || entry.getSize() <= 0 || (!local && entry.getSize() != size)) return false;
                game = entry;
            }
            if (game == null) return false;
            if (local) return true;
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
