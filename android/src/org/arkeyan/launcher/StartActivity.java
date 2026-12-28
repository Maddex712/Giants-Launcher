package org.arkeyan.launcher;

import android.Manifest;
import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

// The launcher's entry. First the access to the device's storage (the disc images, and the Arkeyan folder it shares
// with the games): "All files access" from Android 11, the storage permission before. Then the kit the APK carries
// (assets/kit.zip) is unpacked into the app's own storage, once per APK: the shared storage cannot hold it, as its
// headers have names that differ only in case. Then LauncherActivity.
public class StartActivity extends Activity {
    private static final int REQUEST = 1;
    private static final String KIT = "skylanders-kit-android-arm64";
    private boolean asked;
    private boolean started, checking;

    static File kitFolder(Context context) {
        return new File(new File(context.getFilesDir(), "kit"), KIT);
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (hasAccess()) {
            prepare();
            return;
        }
        ask();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (asked && hasAccess())
            prepare();
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (hasAccess())
            prepare();
        else
            explain();
    }

    @Override
    public void onRequestPermissionsResult(int request, String[] permissions, int[] results) {
        if (hasAccess())
            prepare();
        else
            explain();
    }

    private boolean hasAccess() {
        if (Build.VERSION.SDK_INT >= 30)
            return Environment.isExternalStorageManager();
        return checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    private void ask() {
        asked = true;
        if (Build.VERSION.SDK_INT >= 30) {
            Intent settings = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                Uri.parse("package:" + getPackageName()));
            try {
                startActivityForResult(settings, REQUEST);
            } catch (RuntimeException noSuchPage) {
                startActivityForResult(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION), REQUEST);
            }
        } else {
            requestPermissions(new String[] { Manifest.permission.WRITE_EXTERNAL_STORAGE }, REQUEST);
        }
    }

    private void show(String message, String button, Runnable action) {
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setGravity(Gravity.CENTER);
        layout.setPadding(48, 48, 48, 48);
        TextView text = new TextView(this);
        text.setText(message);
        layout.setBackgroundColor(0xff07182f);
        if (hasAccess() && !checking) {
            File cache = new File(Environment.getExternalStorageDirectory(), "Arkeyan/Giants/launcher-cache");
            android.graphics.Bitmap scene = android.graphics.BitmapFactory.decodeFile(new File(cache, "scenes/fullscreen_205.png").getPath());
            if (scene != null) {
                android.graphics.drawable.BitmapDrawable bg = new android.graphics.drawable.BitmapDrawable(getResources(), scene);
                bg.setColorFilter(0x99051b36, android.graphics.PorterDuff.Mode.SRC_ATOP);
                layout.setBackground(bg);
            }
            android.widget.ImageView logo = new android.widget.ImageView(this);
            logo.setImageBitmap(android.graphics.BitmapFactory.decodeFile(new File(cache, "logo.png").getPath()));
            layout.addView(logo, -1, getResources().getDisplayMetrics().heightPixels / 3);
        }
        text.setTextSize(19);
        text.setTextColor(0xffffffff);
        text.setPadding(16,12,16,22);
        text.setGravity(Gravity.CENTER);
        layout.addView(text);
        if (button != null) {
            Button press = new Button(this);
            press.setText(button);
            press.setTextSize(18);
            press.setPadding(44,12,44,12);
            press.setTextColor(0xff07182f);
            press.setBackgroundColor(0xffffd04b);
            press.setOnClickListener(view -> action.run());
            press.setFocusableInTouchMode(true);
            press.setOnKeyListener((view, code, event) -> {
                if (code != android.view.KeyEvent.KEYCODE_BUTTON_A &&
                    code != android.view.KeyEvent.KEYCODE_BUTTON_START) return false;
                if (event.getAction() == android.view.KeyEvent.ACTION_UP && !event.isCanceled()) view.performClick();
                return true;
            });
            layout.addView(press);
            press.requestFocus();
        }
        android.widget.ScrollView scroll = new android.widget.ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(0xff07182f);
        scroll.addView(layout);
        setContentView(scroll);
    }

    private void explain() {
        show("Giants Launcher reads your disc images and keeps the games' files in the Arkeyan folder of this "
            + "device's storage. Allow it to manage all files to go on.", "Allow", this::ask);
    }

    private void prepare() {
        if (started || checking) return;
        if (!getSharedPreferences("setup", MODE_PRIVATE).getBoolean("checked52", false)) {
            checking = true;
            Handheld.Report report = new Handheld.Report(this);
            show(report.summary(), report.ok ? "Continue" : "Check again", () -> {
                if (report.ok) getSharedPreferences("setup", MODE_PRIVATE).edit().putBoolean("checked52", true).apply();
                checking = false;
                prepare();
            });
            return;
        }
        started = true;
        final String stamp = stamp();
        final File kit = kitFolder(this), stampFile = new File(kit.getParentFile(), KIT + ".stamp");
        if (kit.isDirectory() && stamp.equals(read(stampFile))) {
            launch();
            return;
        }
        show("Preparing the game tools…", null, null);
        new Thread(() -> {
            String error = unpackKit(kit, stampFile, stamp);
            runOnUiThread(() -> {
                if (error == null)
                    launch();
                else
                    show("Couldn't prepare the game tools: " + error, null, null);
            });
        }).start();
    }

    private void launch() {
        // Launching the icon during play must bring the whole task forward.
        // Starting the singleTask launcher again would clear the game above it.
        android.app.ActivityManager manager = getSystemService(android.app.ActivityManager.class);
        for (android.app.ActivityManager.AppTask task : manager.getAppTasks()) {
            android.app.ActivityManager.RecentTaskInfo info = task.getTaskInfo();
            if (info != null && info.topActivity != null &&
                    GiantsActivity.class.getName().equals(info.topActivity.getClassName())) {
                task.moveToFront();
                finish();
                return;
            }
        }
        Intent next = new Intent(this, LauncherActivity.class);
        // RecompLauncher's Play: its extra goes on to the launcher (LauncherActivity sets RECOMPLAUNCHER from it).
        String managed = getIntent().getStringExtra("RECOMPLAUNCHER");
        if (managed != null)
            next.putExtra("RECOMPLAUNCHER", managed);
        startActivity(next);
        finish();
    }

    // UI-only updates carry the same builder kit. Reuse it when the packaged bytes match.
    private String stamp() {
        try (java.util.zip.ZipFile apk = new java.util.zip.ZipFile(getApplicationInfo().sourceDir)) {
            java.util.zip.ZipEntry kit = apk.getEntry("assets/kit.zip");
            return KIT + "-" + kit.getSize() + "-" + kit.getCrc();
        } catch (IOException e) {
            return "retry-" + System.nanoTime();
        }
    }

    private static String read(File file) {
        try {
            return new String(Files.readAllBytes(file.toPath()), "UTF-8");
        } catch (IOException e) {
            return null;
        }
    }

    // Unpacked beside, then renamed: a kit cut short by a closed app is never taken for a whole one.
    private String unpackKit(File kit, File stampFile, String stamp) {
        File root = kit.getParentFile(), work = new File(root, "unpacking");
        try {
            delete(work);
            if (!work.mkdirs())
                return "no room in the app's storage";
            byte[] buffer = new byte[1 << 20];
            String workPath = work.getCanonicalPath() + File.separator;
            try (InputStream asset = getAssets().open("kit.zip"); ZipInputStream zip = new ZipInputStream(asset)) {
                for (ZipEntry entry; (entry = zip.getNextEntry()) != null;) {
                    File out = new File(work, entry.getName());
                    if (!out.getCanonicalPath().startsWith(workPath))
                        return "a damaged kit";
                    if (entry.isDirectory()) {
                        out.mkdirs();
                        continue;
                    }
                    out.getParentFile().mkdirs();
                    try (OutputStream file = new FileOutputStream(out)) {
                        for (int n; (n = zip.read(buffer)) > 0;)
                            file.write(buffer, 0, n);
                    }
                }
            }
            delete(kit);
            if (!new File(work, KIT).renameTo(kit))
                return "the kit has no " + KIT + " folder";
            delete(work);
            try (OutputStream file = new FileOutputStream(stampFile)) {
                file.write(stamp.getBytes("UTF-8"));
            }
            return null;
        } catch (IOException e) {
            return e.getMessage();
        }
    }

    private static void delete(File file) {
        File[] children = file.listFiles();
        if (children != null)
            for (File child : children)
                delete(child);
        file.delete();
    }
}
