package org.arkeyan.launcher;

import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.view.KeyEvent;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.system.ErrnoException;
import android.system.Os;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLConnection;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;

import org.libsdl.app.SDLActivity;

// SDL's activity around the launcher, libmain.so (SDL static in it). StartActivity comes first: the storage access and
// the kit. The places the launcher needs reach it as environment variables, set before libmain.so starts. The built
// games are installed and started from here (androidapp::BeginInstall, StartGame), called from the launcher's threads.
public class LauncherActivity extends SDLActivity {
    // SDL on Android cannot open a folder and returns content URIs for
    // individual files. Keep transfers local to storage the game can read.
    private final Gallery gallery = new Gallery();

    public void buildGallery(String disc, String cache, boolean repair) {
        gallery.start(getApplicationContext(), disc, cache, repair);
    }

    // Recent and Downloads can return media IDs instead of filesystem paths.
    // Resolve only readable local files. A pipe or cloud document is not a disc.
    public String localDiscPath(String document) {
        Uri uri = Uri.parse(document);
        if (!"content".equals(uri.getScheme())) return "";
        try (android.os.ParcelFileDescriptor fd = getContentResolver().openFileDescriptor(uri, "r")) {
            if (fd == null) return "";
            String link = Os.readlink("/proc/self/fd/" + fd.getFd());
            File file = new File(link).getCanonicalFile();
            if (file.getPath().startsWith("/storage/") && file.isFile() && file.canRead())
                return file.getPath();
        } catch (IOException | ErrnoException | RuntimeException ignored) {}
        return "";
    }

    public String galleryProgress() { return gallery.status(); }

    private static final int TRANSFER_REQUEST = 6142;
    private volatile String[] transferResult = new String[0];

    public void startTransferPicker(boolean folder, boolean many, String saveName, String mime) {
        transferResult = null;
        runOnUiThread(() -> {
            try {
                if (isFinishing() || isDestroyed()) {
                    transferResult = new String[0];
                    return;
                }
                Intent pick = new Intent(folder ? Intent.ACTION_OPEN_DOCUMENT_TREE :
                        saveName.isEmpty() ? Intent.ACTION_OPEN_DOCUMENT : Intent.ACTION_CREATE_DOCUMENT);
                pick.putExtra(Intent.EXTRA_LOCAL_ONLY, true);
                if (!folder) {
                    pick.addCategory(Intent.CATEGORY_OPENABLE);
                    pick.setType(mime);
                    if (many) pick.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
                    if (!saveName.isEmpty()) pick.putExtra(Intent.EXTRA_TITLE, saveName);
                }
                File transfers = new File(Environment.getExternalStorageDirectory(), "Arkeyan/Transfers");
                if (transfers.isDirectory() || transfers.mkdirs())
                    pick.putExtra(DocumentsContract.EXTRA_INITIAL_URI, DocumentsContract.buildDocumentUri(
                            "com.android.externalstorage.documents", "primary:Arkeyan/Transfers"));
                startActivityForResult(pick, TRANSFER_REQUEST);
            } catch (RuntimeException e) {
                transferResult = new String[]{""};
            }
        });
    }

    public String[] pollTransferPicker() {
        return transferResult;
    }

    @Override protected void onActivityResult(int request, int status, Intent data) {
        if (request != TRANSFER_REQUEST) {
            super.onActivityResult(request, status, data);
            return;
        }
        try {
            if (status != RESULT_OK || data == null) {
                transferResult = new String[0];
            } else if (data.getData() != null) {
                transferResult = new String[]{data.getData().toString()};
            } else {
                android.content.ClipData items = data.getClipData();
                String[] choices = new String[items.getItemCount()];
                for (int i = 0; i < choices.length; ++i)
                    choices[i] = items.getItemAt(i).getUri().toString();
                transferResult = choices;
            }
        } catch (RuntimeException e) {
            transferResult = new String[]{""};
        }
    }

    @Override protected void onDestroy() {
        transferResult = new String[0];
        gallery.stop();
        super.onDestroy();
    }

    private static final Set<String> cancelledDownloads = ConcurrentHashMap.newKeySet();

    // Use the same SDL text session whether the user picks a key or types with the system IME.
    private android.widget.LinearLayout padKeys;
    private android.view.inputmethod.InputConnection padInput;
    private final String alphabet="1234567890qwertyuiopasdfghjkl-zxcvbnm_ .";
    private int selectedKey=10, swallow=-1;
    private boolean caps;

    private void closePad(){
        if(padKeys!=null)mLayout.removeView(padKeys);
        padKeys=null;
        padInput=null;
    }

    private void paintPad(){
        int selected=selectedKey;
        for(int i=0;i<40;i++){
            android.widget.LinearLayout row=(android.widget.LinearLayout)padKeys.getChildAt(i/10);
            android.widget.TextView key=(android.widget.TextView)row.getChildAt(i%10);
            char ch=alphabet.charAt(i);
            key.setText(ch==' '?"Space":String.valueOf(caps?Character.toUpperCase(ch):ch));
            key.setTextColor(i==selected?0xff091e39:0xfff1f9ff);
            key.setBackgroundColor(i==selected?0xffffd159:0xff153655);
        }
    }

    private void tapKey(int code){
        onNativeKeyDown(code);
        onNativeKeyUp(code);
    }

    private void showPad(){
        android.view.inputmethod.InputMethodManager imm=getSystemService(android.view.inputmethod.InputMethodManager.class);
        imm.hideSoftInputFromWindow(mTextEdit.getWindowToken(),0);
        padInput=mTextEdit.onCreateInputConnection(new android.view.inputmethod.EditorInfo());
        padKeys=new android.widget.LinearLayout(this);
        padKeys.setOrientation(1);
        padKeys.setBackgroundColor(0xff071931);
        int w=getResources().getDisplayMetrics().widthPixels;
        int h=getResources().getDisplayMetrics().heightPixels;
        int gap=Math.max(2,w/640);
        padKeys.setPadding(gap*2,gap*2,gap*2,gap*2);
        for(int y=0;y<4;y++){
            android.widget.LinearLayout row=new android.widget.LinearLayout(this);
            padKeys.addView(row,new android.widget.LinearLayout.LayoutParams(-1,0,1));
            for(int x=0;x<10;x++){
                int n=y*10+x;
                android.widget.TextView key=new android.widget.TextView(this);
                key.setTextSize(0,h*.031f);
                key.setGravity(android.view.Gravity.CENTER);
                key.setOnClickListener(v->{selectedKey=n;padPress(KeyEvent.KEYCODE_BUTTON_A);});
                android.widget.LinearLayout.LayoutParams params=new android.widget.LinearLayout.LayoutParams(0,-1,1);
                params.setMargins(gap,gap,gap,gap);
                row.addView(key,params);
            }
        }
        android.widget.TextView help=new android.widget.TextView(this);
        help.setGravity(android.view.Gravity.CENTER);
        help.setTextSize(0,h*.029f);
        help.setTextColor(0xff9bedff);
        help.setText("A   Type       X   Delete       Y   Shift       B   Close       Start   Done");
        help.setOnClickListener(v->padPress(KeyEvent.KEYCODE_BUTTON_START));
        padKeys.addView(help,-1,h/16);
        android.widget.RelativeLayout.LayoutParams p=new android.widget.RelativeLayout.LayoutParams(w*2/3,h*44/100);
        p.addRule(android.widget.RelativeLayout.CENTER_HORIZONTAL);
        p.addRule(mTextEdit.getTop()>h/2?android.widget.RelativeLayout.ALIGN_PARENT_TOP:android.widget.RelativeLayout.ALIGN_PARENT_BOTTOM);
        mLayout.addView(padKeys,p);
        paintPad();
        padKeys.postDelayed(new Runnable(){
            public void run(){
                if(padKeys==null)return;
                if(!editing()){closePad();return;}
                padKeys.postDelayed(this,150);
            }
        },150);
    }

    public volatile boolean editingField;
    private int hatDirection=0;
    @Override
    public boolean dispatchGenericMotionEvent(android.view.MotionEvent e){
        if(e.isFromSource(android.view.InputDevice.SOURCE_JOYSTICK)){
            float x=e.getAxisValue(android.view.MotionEvent.AXIS_HAT_X);
            float y=e.getAxisValue(android.view.MotionEvent.AXIS_HAT_Y);
            int direction=x<-.5?KeyEvent.KEYCODE_DPAD_LEFT:x>.5?KeyEvent.KEYCODE_DPAD_RIGHT:
                y<-.5?KeyEvent.KEYCODE_DPAD_UP:y>.5?KeyEvent.KEYCODE_DPAD_DOWN:0;
            int previous=hatDirection;
            hatDirection=direction;
            if(editing() && (direction!=0||padKeys!=null)){
                if(direction!=0&&direction!=previous){
                    if(padKeys==null)showPad();
                    padPress(direction);
                }
                return true;
            }
        }
        return super.dispatchGenericMotionEvent(e);
    }
    private boolean editing(){
        return editingField && mTextEdit!=null && mTextEdit.hasFocus() && mTextEdit.getLayoutParams().height>0;
    }
    private void padPress(int k){
        if(padKeys==null)return;
        switch(k){
        case KeyEvent.KEYCODE_DPAD_RIGHT: selectedKey=(selectedKey+1)%40;break;
        case KeyEvent.KEYCODE_DPAD_LEFT: selectedKey=(selectedKey+39)%40;break;
        case KeyEvent.KEYCODE_DPAD_UP: selectedKey=(selectedKey+30)%40;break;
        case KeyEvent.KEYCODE_DPAD_DOWN: selectedKey=(selectedKey+10)%40;break;
        case KeyEvent.KEYCODE_BUTTON_Y: caps=!caps;break;
        case KeyEvent.KEYCODE_BUTTON_X: tapKey(KeyEvent.KEYCODE_DEL);break;
        case KeyEvent.KEYCODE_BUTTON_A:
        case KeyEvent.KEYCODE_ENTER:
        case KeyEvent.KEYCODE_DPAD_CENTER:
            char ch=alphabet.charAt(selectedKey);
            if(padInput!=null)padInput.commitText(String.valueOf(caps?Character.toUpperCase(ch):ch),1);
            break;
        default: closePad();tapKey(k==KeyEvent.KEYCODE_BUTTON_START?KeyEvent.KEYCODE_ENTER:KeyEvent.KEYCODE_ESCAPE);return;
        }
        paintPad();
    }

    // Hardware Back and navigation gestures use the same modal-aware path as controller B.
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        int code=event.getKeyCode();
        if(event.getAction()==KeyEvent.ACTION_UP && code==swallow){swallow=-1;return true;}
        boolean move=code>=KeyEvent.KEYCODE_DPAD_UP && code<=KeyEvent.KEYCODE_DPAD_RIGHT;
        boolean choose=code==KeyEvent.KEYCODE_BUTTON_A||code==KeyEvent.KEYCODE_DPAD_CENTER;
        if(editing() && (move||choose||padKeys!=null && (code==KeyEvent.KEYCODE_BUTTON_B||
            code==KeyEvent.KEYCODE_BUTTON_X||code==KeyEvent.KEYCODE_BUTTON_Y||
            code==KeyEvent.KEYCODE_ENTER||code==KeyEvent.KEYCODE_BUTTON_START||code==KeyEvent.KEYCODE_BACK))){
            if(event.getAction()==KeyEvent.ACTION_DOWN){
                swallow=code;
                if(padKeys==null){showPad();if(choose)return true;}
                if(move||event.getRepeatCount()==0||code==KeyEvent.KEYCODE_BUTTON_X)padPress(code);
            }
            return true;
        }
        if (event.getKeyCode() != KeyEvent.KEYCODE_BACK)
            return super.dispatchKeyEvent(event);
        if (event.getAction() == KeyEvent.ACTION_UP && !event.isCanceled())
            onBackPressed();
        return true;
    }

    @Override
    public void onBackPressed() {
        if (!isFinishing() && !mBrokenLibraries) {
            onNativeKeyDown(KeyEvent.KEYCODE_ESCAPE);
            onNativeKeyUp(KeyEvent.KEYCODE_ESCAPE);
        }
    }

    @Override
    protected void onCreate(Bundle state) {
        // The Arkeyan folder of the shared storage, which the games use too; the app's own storage when it can't be made.
        File data = new File(Environment.getExternalStorageDirectory(), "Arkeyan");
        if (!(data.isDirectory() || data.mkdirs()) || !data.canWrite())
            data = new File(getFilesDir(), "Arkeyan");
        set("ARKEYAN_DATA", data.getAbsolutePath());
        try {
            set("GIANTS_INSTALLED_BUILD", getPackageManager().getPackageInfo(getPackageName(), 0).versionName);
        } catch (android.content.pm.PackageManager.NameNotFoundException ignored) {}
        set("ARKEYAN_ODIN_LOCKS", getFilesDir().getAbsolutePath());
        set("ARKEYAN_ANDROID_LIBS", getApplicationInfo().nativeLibraryDir);
        File kit = StartActivity.kitFolder(this);
        if (kit.isDirectory())
            set("ARKEYAN_LAUNCHER_KIT", kit.getAbsolutePath());
        String managed = getIntent().getStringExtra("RECOMPLAUNCHER");
        if (managed != null)
            set("RECOMPLAUNCHER", managed);
        set("SDL_ORIENTATIONS", "LandscapeLeft LandscapeRight"); // SDL sets it, over the manifest's
        // On an actual launcher crash, start once with passive artwork. Never relaunch a game
        // or roll back a save. Mark the exit consumed before starting the native renderer.
        if (android.os.Build.VERSION.SDK_INT >= 30) {
            try {
                android.app.ActivityManager manager = getSystemService(android.app.ActivityManager.class);
                android.content.SharedPreferences prefs = getSharedPreferences("recovery", MODE_PRIVATE);
                for (android.app.ApplicationExitInfo exit : manager.getHistoricalProcessExitReasons(getPackageName(),0,12)) {
                    if (!android.app.Application.getProcessName().equals(exit.getProcessName())) continue;
                    int reason=exit.getReason();
                    if (exit.getTimestamp()>prefs.getLong("handled",0) &&
                        (reason==android.app.ApplicationExitInfo.REASON_CRASH ||
                         reason==android.app.ApplicationExitInfo.REASON_CRASH_NATIVE ||
                         reason==android.app.ApplicationExitInfo.REASON_ANR)) {
                        prefs.edit().putLong("handled",exit.getTimestamp()).commit();
                        set("GIANTS_RECOVERY","1");
                    }
                    break;
                }
            } catch (RuntimeException ignored) { /* Exit history is optional on vendor builds. */ }
        }
        super.onCreate(state);
    }

    @Override
    protected void onResume() {
        super.onResume();
        InstallResult.resume(this);
    }

    @Override
    protected void onPause() {
        closePad();
        InstallResult.pause(this);
        super.onPause();
    }

    public String powerLabel() {
        android.os.BatteryManager b = getSystemService(android.os.BatteryManager.class);
        int pct = b.getIntProperty(android.os.BatteryManager.BATTERY_PROPERTY_CAPACITY);
        if (pct<0 || pct>100) return "";
        String label=pct+"%";
        if (b.isCharging()) return label+(pct==100?"  Full":"  Charging");
        int left=b.getIntProperty(android.os.BatteryManager.BATTERY_PROPERTY_CHARGE_COUNTER);
        int rate=b.getIntProperty(android.os.BatteryManager.BATTERY_PROPERTY_CURRENT_AVERAGE);
        if(left>0 && rate<-10000 && rate!=Integer.MIN_VALUE){
            long minutes=60L*left/(-(long)rate);
            if(minutes>0 && minutes<1440)
                label+=String.format(java.util.Locale.US,"  ~%dh %02dm",minutes/60,minutes%60);
        }
        return label;
    }

    private final LauncherUpdates updates = new LauncherUpdates(this);
    private volatile long privateVersion;
    private volatile String migration;
    private volatile boolean moving;
    private long checked;
    private String legacy, pad;

    private void refreshDevice() {
        long now = android.os.SystemClock.uptimeMillis();
        if (pad != null && now - checked < 1500) return;
        checked = now;
        pad = Handheld.pad();
        try {
            legacy = getPackageManager().getApplicationInfo(GiantsActivity.GAME,0).sourceDir;
        } catch (PackageManager.NameNotFoundException missing) { legacy = null; }
    }

    public String handheld(String action) {
        switch (action) {
            case "check":
                runOnUiThread(() -> {
                    if (!isFinishing()) new android.app.AlertDialog.Builder(this)
                            .setMessage(new Handheld.Report(this).summary())
                            .setPositiveButton("Done", null).show();
                });
                return "";
            case "game-process":
                android.app.ActivityManager manager = getSystemService(android.app.ActivityManager.class);
                if (manager == null) return "unknown";
                java.util.List<android.app.ActivityManager.RunningAppProcessInfo> processes;
                try { processes = manager.getRunningAppProcesses(); }
                catch (SecurityException unavailable) { return "unknown"; }
                if (processes == null) return "unknown";
                boolean launcher = false;
                for (android.app.ActivityManager.RunningAppProcessInfo process : processes) {
                    if ((getPackageName() + ":game").equals(process.processName)) return "running";
                    if (process.pid == android.os.Process.myPid()) launcher = true;
                }
                return launcher ? "stopped" : "unknown";
            case "pad": refreshDevice(); return pad;
            case "move":
                refreshDevice();
                if (!moving && legacy != null && !PrivateGame.file(this,false).isFile()) {
                    final String source = legacy;
                    moving = true;
                    migration = "Copying and verifying the existing game…";
                    new Thread(() -> {
                        migration = stageGame("G"+source) == 1 ? null :
                                "Unable to verify. Rebuild from your ISO. Your old installation is unchanged.";
                        moving = false;
                    }, "GiantsMigration").start();
                }
                return "";
            case "remove":
                if (!moving && PrivateGame.file(this,false).isFile())
                    runOnUiThread(() -> uninstallGame(GiantsActivity.GAME));
                return "";
            case "migration":
                refreshDevice();
                if (legacy == null) return "";
                if (moving) return "busy";
                if (PrivateGame.file(this,false).isFile()) return "ready";
                return migration == null ? "legacy" : migration;
            default: return updates.command(action);
        }
    }

    public long stageGame(String source) {
        boolean movies = source.startsWith("M");
        if (!PrivateGame.stage(this, source.substring(1), movies)) return 0;
        if (!movies) privateVersion = 0;
        return 1;
    }

    public long installedVersion(String packageName) {
        if (GiantsActivity.GAME.equals(packageName)) {
            if (privateVersion == 0) {
                PackageInfo game = PrivateGame.inspect(this, PrivateGame.file(this, false));
                privateVersion = game == null ? -1 : game.getLongVersionCode();
            }
            if (privateVersion > 0) return privateVersion;
        }
        try {
            return getPackageManager().getPackageInfo(packageName, 0).getLongVersionCode();
        } catch (PackageManager.NameNotFoundException e) {
            return -1;
        }
    }

    public long apkVersion(String path) {
        PackageInfo info = getPackageManager().getPackageArchiveInfo(path, 0);
        return info != null ? info.getLongVersionCode() : -1;
    }

    public int createInstallSession() {
        try {
            int id = getPackageManager().getPackageInstaller().createSession(
                new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL));
            InstallResult.forget(this, id);
            return id;
        } catch (IOException | RuntimeException e) {
            android.util.Log.w("ArkeyanInstaller", "Couldn't create an install session", e);
            return -1;
        }
    }

    public boolean installApk(int id, String path) {
        PackageInstaller installer = getPackageManager().getPackageInstaller();
        try (PackageInstaller.Session session = installer.openSession(id)) {
            File apk = new File(path);
            try (InputStream in = new FileInputStream(apk);
                 OutputStream out = session.openWrite("game.apk", 0, apk.length())) {
                byte[] buffer = new byte[1 << 20];
                for (int n; (n = in.read(buffer)) > 0;)
                    out.write(buffer, 0, n);
                session.fsync(out);
            }
            session.commit(InstallResult.callback(this, id, true).getIntentSender());
            return true;
        } catch (IOException | RuntimeException e) {
            abandonInstall(id);
            InstallResult.record(this, id, InstallResult.FAILED, String.valueOf(e.getMessage()));
            return false;
        }
    }

    public int installStatus(int id) {
        return InstallResult.status(this, id);
    }

    public String installMessage(int id) {
        return InstallResult.message(this, id);
    }

    public void forgetInstall(int id) {
        InstallResult.forget(this, id);
        runOnUiThread(() -> InstallResult.discardConfirmation(id));
    }

    public void abandonInstall(int id) {
        try {
            getPackageManager().getPackageInstaller().abandonSession(id);
        } catch (RuntimeException e) {
            android.util.Log.d("ArkeyanInstaller", "Install session already closed: " + id);
        }
    }

    // Downloads url into path (androidapp::HttpGet; Android has no curl): "" when done, else why not. Android's client
    // follows a redirect only within the same scheme, so an https download never goes to plain http.
    public String httpGet(String url, String path, String agent) {
        cancelledDownloads.remove(path);
        URLConnection connection = null;
        try {
            connection = new URL(url).openConnection();
            connection.setConnectTimeout(15000);
            connection.setReadTimeout(60000);
            connection.setRequestProperty("User-Agent", agent);
            connection.setRequestProperty("Accept", "application/vnd.github+json");
            if (connection instanceof HttpURLConnection) {
                int code = ((HttpURLConnection) connection).getResponseCode();
                if (code / 100 != 2)
                    return "HTTP " + code;
            }
            try (InputStream in = connection.getInputStream(); OutputStream out = new FileOutputStream(path)) {
                byte[] buffer = new byte[1 << 16];
                for (int n; (n = in.read(buffer)) > 0;) {
                    if (cancelledDownloads.remove(path))
                        return "cancelled";
                    out.write(buffer, 0, n);
                }
            }
            return "";
        } catch (IOException | RuntimeException e) {
            return String.valueOf(e.getMessage());
        } finally {
            if (connection instanceof HttpURLConnection)
                ((HttpURLConnection) connection).disconnect();
        }
    }

    public void cancelHttpGet(String path) {
        cancelledDownloads.add(path);
    }

    // Giants exits its native process directly. Keep its activity above the launcher in the same task.
    public boolean startGame(String packageName, String[] arguments, String[] environment, String exitFile) {
        if (!GiantsActivity.GAME.equals(packageName)) return false;
        Intent game = new Intent(this, GiantsActivity.class)
            .putExtra("arguments", arguments)
            .putExtra("environment", environment)
            .putExtra("exit_file", exitFile);
        try {
            startActivity(game);
            return true;
        } catch (RuntimeException e) {
            return false;
        }
    }

    // Android's own prompt to remove a game's app (the launcher's Remove game).
    public boolean uninstallGame(String packageName) {
        try {
            startActivity(new Intent(Intent.ACTION_DELETE, Uri.parse("package:" + packageName))
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            return true;
        } catch (RuntimeException e) {
            return false;
        }
    }

    // The Files app on a folder of the shared storage (a file:// URI is refused since Android 7), from its document ID.
    public boolean openFolder(String documentId) {
        Uri folder = DocumentsContract.buildDocumentUri("com.android.externalstorage.documents", documentId);
        try {
            startActivity(new Intent(Intent.ACTION_VIEW)
                .setDataAndType(folder, DocumentsContract.Document.MIME_TYPE_DIR)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_GRANT_READ_URI_PERMISSION));
            return true;
        } catch (RuntimeException e) {
            return false;
        }
    }

    @Override
    protected String[] getLibraries() {
        return new String[] { "main" };
    }

    private static void set(String name, String value) {
        try {
            Os.setenv(name, value, true);
        } catch (ErrnoException ignored) {
        }
    }
}
