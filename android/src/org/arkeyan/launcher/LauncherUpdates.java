package org.arkeyan.launcher;

import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.provider.Settings;
import com.android.apksig.ApkVerifier;
import java.io.*;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.Arrays;
import org.json.JSONObject;
import org.json.JSONArray;

// Checks never install. Only a player action can start a download and Android
// asks for confirmation. Checksums catch incomplete transfers, the APK signer
// establishes the publisher independently of the release metadata.
final class LauncherUpdates {
    static final String REPO = "Maddex712/Giants-Launcher";
    private volatile String status = "Check GitHub for a newer signed APK.";
    private volatile String url, digest, version;
    private volatile long size;
    private volatile int session = -1;
    private volatile boolean busy;
    private final LauncherActivity app;
    LauncherUpdates(LauncherActivity activity) { app = activity; }

    private void read(String address, long limit, OutputStream out, MessageDigest hash) throws IOException {
        URL next = new URL(address);
        for (int hop = 0; hop < 5; hop++) {
            String host = next.getHost();
            if (!"https".equals(next.getProtocol()) || !(host.equals("api.github.com") ||
                    host.equals("github.com") || host.equals("release-assets.githubusercontent.com") ||
                    host.equals("objects.githubusercontent.com"))) throw new IOException("Unknown redirect");
            HttpURLConnection c = (HttpURLConnection) next.openConnection();
            c.setInstanceFollowRedirects(false);
            c.setRequestProperty("User-Agent", "Giants-Launcher/Android");
            c.setConnectTimeout(15000);
            c.setReadTimeout(30000);
            try {
                int code = c.getResponseCode();
                if (code >= 300 && code < 400) {
                    next = new URL(next, c.getHeaderField("Location"));
                    continue;
                }
                if (code != 200) throw new IOException("GitHub HTTP " + code);
                try (InputStream in = c.getInputStream()) {
                    long count = 0;
                    byte[] data = new byte[65536];
                    for (int n; (n = in.read(data)) != -1;) {
                        count += n;
                        if (count > limit) throw new IOException("Release too large");
                        if (hash != null) {
                            hash.update(data, 0, n);
                            status = "Downloading Giants Launcher   " + (count * 100 / limit) + "%";
                        }
                        out.write(data, 0, n);
                    }
                    if (hash != null && count != limit) throw new IOException("Incomplete APK");
                    return;
                }
            } finally { c.disconnect(); }
        }
        throw new IOException("Too many redirects");
    }

    private void check() throws Exception {
        url = null;
        ByteArrayOutputStream json = new ByteArrayOutputStream();
        read("https://api.github.com/repos/" + REPO + "/releases/latest", 1024*1024, json, null);
        JSONObject release = new JSONObject(json.toString("UTF-8"));
        String tag = release.getString("tag_name");
        if (release.getBoolean("draft") || release.getBoolean("prerelease") ||
                !tag.matches("v[0-9]+[.][0-9]+[.][0-9]+-giants[.][0-9]+")) throw new IOException("Unexpected release");
        String current = app.getPackageManager().getPackageInfo(app.getPackageName(), 0).versionName;
        int build = Integer.parseInt(tag.substring(tag.lastIndexOf('.')+1));
        if (build <= Integer.parseInt(current.substring(current.lastIndexOf('.')+1))) {
            status = "Up to date   ·   " + current;
            return;
        }
        version = tag.substring(1);
        JSONArray assets = release.getJSONArray("assets");
        for (int i = 0; i < assets.length(); i++) {
            JSONObject item = assets.getJSONObject(i);
            String name = "Giants-Launcher-" + version + "-arm64-v8a.apk";
            if (!name.equals(item.getString("name"))) continue;
            digest = item.getString("digest");
            size = item.getLong("size");
            if (!digest.matches("sha256:[0-9a-f]{64}") || size <= 0 || size > 512L*1024*1024)
                throw new IOException("Missing integrity information");
            url = "https://github.com/" + REPO + "/releases/download/" + tag + "/" + name;
            status = "Build " + build + " available   ·   " + (size/1048576) + " MB. Save and quit before updating.";
            return;
        }
        throw new IOException("No ARM64 APK");
    }

    static boolean valid(File apk, PackageInfo current, PackageInfo candidate, String expected) throws Exception {
        if (candidate == null || !current.packageName.equals(candidate.packageName) ||
                !expected.equals(candidate.versionName) || candidate.getLongVersionCode() <= current.getLongVersionCode())
            return false;
        ApkVerifier.Result result = new ApkVerifier.Builder(apk).setMinCheckedPlatformVersion(28)
                .setMaxCheckedPlatformVersion(34).build().verify();
        android.content.pm.Signature[] installed = current.signingInfo.getApkContentsSigners();
        return result.isVerified() && installed.length == 1 && result.getSignerCertificates().size() == 1 &&
                Arrays.equals(installed[0].toByteArray(),result.getSignerCertificates().get(0).getEncoded());
    }

    private void install() throws Exception {
        PackageManager pm = app.getPackageManager();
        if (!pm.canRequestPackageInstalls()) {
            status = "Allow installation, then choose Update again.";
            app.runOnUiThread(() -> {
                try { app.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                        Uri.parse("package:"+app.getPackageName()))); }
                catch (RuntimeException unavailable) { status = "Allow app installs in Android Settings."; }
            });
            return;
        }
        File file = new File(app.getCacheDir(),"launcher-update.apk");
        try {
            MessageDigest sha = MessageDigest.getInstance("SHA-256");
            try (OutputStream out = new FileOutputStream(file)) { read(url, size, out, sha); }
            status = "Verifying the update…";
            StringBuilder hex = new StringBuilder("sha256:");
            for (byte value : sha.digest()) hex.append(String.format("%02x", value & 255));
            if (!digest.contentEquals(hex) || !valid(file, pm.getPackageInfo(app.getPackageName(),
                    PackageManager.GET_SIGNING_CERTIFICATES),pm.getPackageArchiveInfo(file.getPath(),0),version))
                throw new IOException("Package verification failed");
            if (app.isFinishing() || app.isDestroyed()) throw new IOException("Launcher closed");
            int id = app.createInstallSession();
            if (id < 0 || !app.installApk(id,file.getPath())) throw new IOException("Installation unavailable");
            session = id;
            status = "Confirm the update in Android.";
        } finally { file.delete(); }
    }

    synchronized String command(String action) {
        if (session >= 0 && app.installStatus(session) != InstallResult.WAITING) {
            app.forgetInstall(session);
            session = -1;
            status = "Update not applied. Choose Update to retry.";
        }
        if ("button".equals(action)) return busy || session >= 0 ? "Working…" : url == null ? "Check now" : "Update";
        if (!busy && session < 0 && ("auto".equals(action) || "press".equals(action))) {
            boolean download = "press".equals(action) && url != null;
            status = download ? "Starting download…" : "Checking GitHub…";
            busy = true;
            new Thread(() -> {
                try { if (download) install(); else check(); }
                catch (Exception | LinkageError error) {
                    status = download ? "Update stopped. Check space and connection, then retry." :
                            "GitHub unavailable. Check your connection and retry.";
                    android.util.Log.w("GiantsUpdater","Update unavailable",error);
                } finally { busy = false; }
            }, "GiantsUpdate").start();
        }
        return status;
    }
}
