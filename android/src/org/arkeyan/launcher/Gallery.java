package org.arkeyan.launcher;

import android.content.Context;
import android.util.Log;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

// The activity only submits a verified disc and polls a short status line.
// Keep executable tools and intermediate files in app-private storage.
final class Gallery {
    private volatile String status = "";
    private Thread thread;
    private Process child;
    private boolean closed;
    private String requested;

    String status() { return status; }

    synchronized void start(Context context, String iso, String cache, boolean repair) {
        if (closed || iso == null || !new File(iso).isFile()) return;
        if (thread != null && thread.isAlive()) {
            if (iso.equals(requested)) return;
            if (child != null) child.destroy();
        }
        Thread previous = thread;
        requested = iso;
        status = "Preparing gallery…";
        thread = new Thread(() -> {
            try {
                if (previous != null) previous.join();
                run(context, iso, cache, repair);
            } catch (Exception e) {
                Log.e("GiantsGallery", "Gallery preparation failed", e);
                update("Gallery paused · Retry in General");
            }
        }, "Giants gallery");
        thread.start();
    }

    synchronized void stop() {
        closed = true;
        if (child != null) child.destroy();
    }

    private synchronized void update(String line) {
        if (!closed && thread == Thread.currentThread()) status = line;
    }

    private static void clear(File dir) throws IOException {
        File[] files = dir.listFiles();
        if (files != null) for (File entry : files) clear(entry);
        Files.deleteIfExists(dir.toPath());
    }

    private static File prepare(Context app, File root) throws Exception {
        long version = app.getPackageManager().getPackageInfo(app.getPackageName(), 0).lastUpdateTime;
        File home = new File(root, "runtime");
        String marker = "installed-" + version;
        if (new File(home, marker).isFile()) return home;
        clear(home);
        byte[] block = new byte[65536];
        try (ZipInputStream zip = new ZipInputStream(app.getAssets().open("gallery.zip"))) {
            for (ZipEntry item; (item = zip.getNextEntry()) != null;) {
                if (item.isDirectory()) continue;
                File target = new File(home, item.getName());
                if (!target.getCanonicalPath().startsWith(home.getCanonicalPath() + File.separator))
                    throw new IOException("Invalid gallery tool path");
                File parent = target.getParentFile();
                if (!parent.isDirectory() && !parent.mkdirs()) throw new IOException("Gallery storage unavailable");
                try (FileOutputStream out = new FileOutputStream(target)) {
                    for (int n; (n = zip.read(block)) > 0;) out.write(block, 0, n);
                }
                if (!target.setReadOnly()) throw new IOException("Could not protect gallery tools");
            }
        }
        if (!new File(home, marker).createNewFile()) throw new IOException("Gallery tools unavailable");
        return home;
    }

    private void run(Context app, String iso, String cache, boolean repair) throws Exception {
        File root = new File(app.getFilesDir(), "gallery");
        if (app.getFilesDir().getUsableSpace() < 256L * 1024 * 1024) {
            update("Storage low · Free space and reopen Giants");
            return;
        }
        File home = prepare(app, root);
        String bin = app.getApplicationInfo().nativeLibraryDir;
        ProcessBuilder job = new ProcessBuilder(bin + "/libgallery.so", "-BsPu",
                new File(home, "tools/extract.py").getPath(), iso, cache);
        if (repair) job.command().add("--repair");
        job.directory(root).redirectErrorStream(true);
        Map<String, String> env = job.environment();
        env.keySet().removeIf(k -> k.startsWith("PYTHON") || k.startsWith("LD_"));
        env.put("LD_LIBRARY_PATH", new File(home, "native").getPath());
        env.put("PYTHONHOME", home.getPath());
        env.put("TMPDIR", root.getPath());
        env.put("OPENBLAS_NUM_THREADS", "1");
        env.put("GIANTS_GALLERY_BIN", bin);
        Process process;
        synchronized (this) {
            if (closed || thread != Thread.currentThread()) return;
            child = process = job.start();
        }
        try (BufferedReader lines = new BufferedReader(new InputStreamReader(
                process.getInputStream(), StandardCharsets.UTF_8))) {
            for (String line; (line = lines.readLine()) != null;) {
                if (line.startsWith("GALLERY ")) update(line.substring(8));
                if (line.startsWith("GALLERY ") || line.contains("Error")) Log.d("GiantsGallery", line);
            }
            int code = process.waitFor();
            if (code != 0 && code != 3) update("Gallery incomplete · Retry in General");
        } finally {
            if (process.isAlive()) process.destroy();
            synchronized (this) { if (child == process) child = null; }
        }
    }
}
