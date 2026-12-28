package org.arkeyan.launcher;

import android.content.pm.PackageManager;
import android.os.Bundle;
import android.os.FileObserver;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.nio.charset.StandardCharsets;
import android.system.ErrnoException;
import android.system.Os;
import android.view.KeyEvent;
import java.io.File;
import java.io.IOException;
import org.libsdl.app.SDLActivity;

// A private SDL host for the player's installed Giants runtime. Run in :game so SDL and
// the game's environment, graphics and shutdown all stay separate from the launcher.
public final class GiantsActivity extends SDLActivity {
    static final String GAME = "org.arkeyan.game.giants";
    private String library;
    private String exit;
    private FileObserver chapter;
    // The runtime atomically replaces presence.txt. Keep the last actual level even
    // when a player returns to the title screen before quitting.
    private void watchChapter() {
        String folder = Os.getenv("ARKEYAN_ODIN_PROGRESS");
        if (folder == null || folder.isEmpty()) return;
        File dir = new File(folder);
        if (!dir.isDirectory() && !dir.mkdirs()) return;
        chapter = new FileObserver(folder, FileObserver.MOVED_TO | FileObserver.CLOSE_WRITE) {
            @Override public void onEvent(int event, String name) {
                if (!"presence.txt".equals(name)) return;
                try {
                    for (String line : Files.readAllLines(new File(dir, name).toPath(), StandardCharsets.UTF_8)) {
                        if (!line.matches("level=level_[0-9]{3}[a-zA-Z0-9_]*")) continue;
                        new File(dir, "odin-visited-" + line.substring(12,15)).createNewFile();
                        File temp = new File(dir, "odin-last-level.tmp");
                        Files.write(temp.toPath(), line.substring(6).getBytes(StandardCharsets.UTF_8));
                        Files.move(temp.toPath(), new File(dir, "odin-last-level.txt").toPath(),
                            StandardCopyOption.REPLACE_EXISTING);
                        break;
                    }
                } catch (IOException e) { android.util.Log.w("GiantsUI", "Level unavailable", e); }
            }
        };
        chapter.startWatching();
    }
    private File cinema;
    private boolean ending;
    private void endMovie(){
        if(ending)return;
        ending=true;
        try{
            Files.write(new File(cinema.getParentFile(),"commands.txt").toPath(),"quit\n".getBytes(StandardCharsets.UTF_8),java.nio.file.StandardOpenOption.APPEND);
        }catch(IOException ignored){}
        getWindow().getDecorView().postDelayed(()->{if(!isFinishing())finish();},1400);
    }
    private void watchMovie(){
        final long start=android.os.SystemClock.uptimeMillis();
        getWindow().getDecorView().postDelayed(new Runnable(){
            public void run(){
                if(isFinishing()||ending||isDestroyed())return;
                try(java.io.RandomAccessFile file=new java.io.RandomAccessFile(cinema,"r")){
                    int n=(int)Math.min(file.length(),65536);
                    file.seek(file.length()-n);
                    byte[] buf=new byte[n];file.readFully(buf);
                    String lines=new String(buf,StandardCharsets.UTF_8);
                    if(lines.contains("[bink] open atvinewlogo_640"))dismissLoading();
                    if(lines.contains("tfb_logo_640x456.mov") || lines.contains("[bink] invalid movie")){endMovie();return;}
                }catch(IOException ignored){}
                if(android.os.SystemClock.uptimeMillis()-start>75000){endMovie();return;}
                getWindow().getDecorView().postDelayed(this,100);
            }
        },350);
    }
    private boolean linked, customMenu;
    private int consumedKey=-1;
    private static native boolean quickPanel(int request);
    private static native boolean bindMenu(String library);
    private static native boolean postBack();

    @Override protected void onCreate(Bundle state) {
        String[] variables = getIntent().getStringArrayExtra("environment");
        if (variables != null) for (String v : variables) {
            int eq = v.indexOf('=');
            if (eq > 0 && (v.startsWith("ARKEYAN_") || v.startsWith("SDL_"))) {
                try { Os.setenv(v.substring(0, eq), v.substring(eq + 1), true); }
                catch (ErrnoException e) { android.util.Log.w("Giants", "Environment unavailable", e); }
            }
        }
        exit = getIntent().getStringExtra("exit_file");
        String theater=Os.getenv("ARKEYAN_ODIN_THEATER");
        if(theater!=null)cinema=new File(theater);
        else watchChapter();
        super.onCreate(state);
        if (!mBrokenLibraries) { loadingScreen(); if(cinema!=null)watchMovie(); }
    }

    private android.widget.LinearLayout loading;
    private void dismissLoading() {
        if (loading==null) return;
        android.view.ViewGroup parent=(android.view.ViewGroup) loading.getParent();
        if(parent!=null)parent.removeView(loading);
        loading=null;
    }
    private void loadingScreen() {
        File root=new File(android.os.Environment.getExternalStorageDirectory(),"Arkeyan/Giants");
        File cache=new File(root,"launcher-cache");
        android.graphics.Bitmap wall=android.graphics.BitmapFactory.decodeFile(new File(cache,"scenes/fullscreen_213.png").getPath());
        if(wall==null)return;
        loading=new android.widget.LinearLayout(this);
        loading.setGravity(android.view.Gravity.CENTER);
        loading.setOrientation(android.widget.LinearLayout.VERTICAL);
        android.graphics.drawable.BitmapDrawable bg=new android.graphics.drawable.BitmapDrawable(getResources(),wall);
        bg.setColorFilter(0x74051b36,android.graphics.PorterDuff.Mode.SRC_ATOP);
        loading.setBackground(bg);
        android.widget.ImageView logo=new android.widget.ImageView(this);
        logo.setImageBitmap(android.graphics.BitmapFactory.decodeFile(new File(cache,"logo.png").getPath()));
        loading.addView(logo,-1,getResources().getDisplayMetrics().heightPixels*2/5);
        android.widget.TextView status=new android.widget.TextView(this);
        status.setTextSize(22);
        status.setGravity(android.view.Gravity.CENTER);
        status.setShadowLayer(6,1,3,0xff07182f);
        status.setTextColor(0xffffffff);
        status.setPadding(0,42,0,0);
        status.setText(cinema == null ? "Opening Giants…" : "Loading Soul Gem…");
        loading.addView(status);
        addContentView(loading,new android.view.ViewGroup.LayoutParams(-1,-1));
        final long start=android.os.SystemClock.uptimeMillis();
        final File log=cinema!=null?cinema:new File(root,"Arkeyan.log");
        loading.postDelayed(new Runnable(){
            public void run(){
                if(loading==null||isFinishing())return;
                long seconds=(android.os.SystemClock.uptimeMillis()-start)/1000;
                if(seconds>36){dismissLoading();return;}
                String stage=cinema!=null?"Loading Soul Gem":"Opening Giants";
                try(java.io.RandomAccessFile f=new java.io.RandomAccessFile(log,"r")){
                    int size=(int)Math.min(65536,f.length());
                    f.seek(f.length()-size);
                    byte[] bytes=new byte[size];f.readFully(bytes);
                    String text=new String(bytes,StandardCharsets.UTF_8);
                    if(text.contains("pipelines ready after")||text.contains("title.bld ->")||text.contains("[gamemenu] opened")){
                        dismissLoading();return;
                    }
                    if(text.contains("pipeline list:"))stage="Preparing graphics";
                    else if(text.contains("[gpu]"))stage="Starting the renderer";
                }catch(IOException ignored){}
                status.setText(stage+"   ·   "+seconds+"s"+(cinema==null?"":"    ·    B to close"));
                status.postDelayed(this,450);
            }
        },800);
    }

    @Override public void loadLibraries() {
        try {
            PackageManager pm = getPackageManager();
            String apk = pm.getApplicationInfo(GAME, 0).sourceDir;
            if (!apk.equals(getIntent().getStringExtra("verifiedGame")))
                throw new IllegalStateException("Giants was updated. Please launch it again.");
            library = apk + "!/" + GameRuntime.LIB;
            try {
                System.loadLibrary("giantsui");
                customMenu=true;
                android.util.Log.i("GiantsUI", "Loaded Giants menu");
            } catch (UnsatisfiedLinkError e) {
                android.util.Log.e("GiantsUI", "Menu unavailable", e);
            }
            System.load(library);
            System.loadLibrary("giantsback");
            linked = bindMenu(library);
            android.util.Log.i("GiantsUI", "Game menu linked=" + linked + " custom=" + customMenu);
            if (!linked || !customMenu) {
                android.util.Log.w("Giants", "Menu support differs from the installed game");
                runOnUiThread(() -> android.widget.Toast.makeText(this,
                    "Menu version mismatch. Use the game menu key to open, B to close. Rebuild with this game version.",
                    android.widget.Toast.LENGTH_LONG).show());
            }
        } catch (PackageManager.NameNotFoundException e) {
            throw new IllegalStateException("Install Giants first.", e);
        }
    }
    @Override protected String getMainSharedObject() { return library; }
    @Override protected String[] getArguments() { return getIntent().getStringArrayExtra("arguments"); }

    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        int code=e.getKeyCode();
        if(cinema!=null && (code==KeyEvent.KEYCODE_BUTTON_B||code==KeyEvent.KEYCODE_BACK||code==KeyEvent.KEYCODE_ESCAPE)){
            if(e.getAction()==KeyEvent.ACTION_UP)endMovie();
            return true;
        }
        if(code==consumedKey){
            if(e.getAction()==KeyEvent.ACTION_UP)consumedKey=-1;
            return true;
        }
        if(customMenu && (code==KeyEvent.KEYCODE_BUTTON_B||code==KeyEvent.KEYCODE_ESCAPE)
                && e.getAction()==KeyEvent.ACTION_DOWN && e.getRepeatCount()==0 && quickPanel(4)){
            consumedKey=code;return true;
        }
        int panel=(code==KeyEvent.KEYCODE_BUTTON_Y||code==KeyEvent.KEYCODE_F8)?3:(code==KeyEvent.KEYCODE_BUTTON_THUMBR||code==KeyEvent.KEYCODE_F6)?1:
                (code==KeyEvent.KEYCODE_BUTTON_THUMBL||code==KeyEvent.KEYCODE_F7)?2:0;
        if(customMenu && panel!=0 && quickPanel(e.getAction()==KeyEvent.ACTION_DOWN&&e.getRepeatCount()==0?panel:0))
            return true;
        if (e.getKeyCode() != KeyEvent.KEYCODE_BACK) return super.dispatchKeyEvent(e);
        if (e.getAction() == KeyEvent.ACTION_UP && !e.isCanceled()) onBackPressed();
        return true;
    }

    @Override public void onBackPressed() {
        if(cinema!=null){endMovie();return;}
        dismissLoading();
        if (!isFinishing() && !mBrokenLibraries) {
            if (customMenu && quickPanel(4)) return;
            if (linked && postBack()) return;
            // Without menu state, F3 can open Search inside a submenu.
            android.widget.Toast.makeText(this, "Use the game menu key to open, B to go back.",
                android.widget.Toast.LENGTH_SHORT).show();
        }
    }

    @Override protected void onDestroy() {
        dismissLoading();
        if (chapter != null) chapter.stopWatching();
        super.onDestroy();
        if (exit != null && isFinishing()) {
            try { new File(exit).createNewFile(); }
            catch (IOException ignored) { /* GameSession also watches the running marker. */ }
        }
    }
}
