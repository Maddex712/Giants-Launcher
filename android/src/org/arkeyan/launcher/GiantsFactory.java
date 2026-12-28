package org.arkeyan.launcher;

import android.app.Activity;
import android.app.AppComponentFactory;
import android.app.Application;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.util.Log;
import dalvik.system.PathClassLoader;
import java.io.File;
import java.io.IOException;

// Android 9+. Give only the private :game activity a native search path containing
// the installed runtime. Loading the overlay first keeps its menu overrides active.
// The game's Java code is never part of this class loader.
public final class GiantsFactory extends AppComponentFactory {
    private Application app;
    private ClassLoader loader;
    private String verified;

    @Override public Application instantiateApplication(ClassLoader cl, String name)
            throws InstantiationException, IllegalAccessException, ClassNotFoundException {
        app = super.instantiateApplication(cl, name);
        return app;
    }

    @Override public Activity instantiateActivity(ClassLoader cl, String name, Intent intent)
            throws InstantiationException, IllegalAccessException, ClassNotFoundException {
        if (!GiantsActivity.class.getName().equals(name)) return super.instantiateActivity(cl, name, intent);
        try {
            String apk = app.getPackageManager().getApplicationInfo(GiantsActivity.GAME, 0).sourceDir;
            if (!apk.equals(verified) && GameRuntime.matches(apk, RuntimeBuild.SIZE, RuntimeBuild.SHA256)) {
                String libs = app.getApplicationInfo().nativeLibraryDir + File.pathSeparator
                        + apk + "!/" + GameRuntime.DIR;
                loader = new PathClassLoader(app.getPackageCodePath(), libs, cl.getParent());
                verified = apk;
            }
            if (apk.equals(verified)) {
                intent.putExtra("verifiedGame", apk);
                return super.instantiateActivity(loader, name, intent);
            }
        } catch (PackageManager.NameNotFoundException | IOException | SecurityException e) {
            Log.w("GiantsUI", "Cannot verify the installed runtime", e);
        }
        Log.i("GiantsUI", "Using standalone Giants for a different runtime");
        return new Standalone();
    }

    // Leave other versions in their own Android sandbox, using Arkeyan's standard
    // launch contract. Never inject the menu into an incompatible game.
    public static final class Standalone extends Activity {
        @Override protected void onCreate(android.os.Bundle state) {
            super.onCreate(state);
            Intent source = getIntent();
            String exit = source.getStringExtra("exit_file");
            try {
                startActivity(new Intent().setClassName(GiantsActivity.GAME, "org.arkeyan.game.StartActivity")
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                        .putExtra("arguments", source.getStringArrayExtra("arguments"))
                        .putExtra("environment", source.getStringArrayExtra("environment"))
                        .putExtra("exit_file", exit));
                android.widget.Toast.makeText(this, "This Giants version uses its own in-game menus.",
                        android.widget.Toast.LENGTH_LONG).show();
            } catch (android.content.ActivityNotFoundException | SecurityException e) {
                Log.w("GiantsUI", "Standalone Giants unavailable", e);
                android.widget.Toast.makeText(this, "Install Giants through Arkeyan first.",
                        android.widget.Toast.LENGTH_LONG).show();
                if (exit != null) try { new File(exit).createNewFile(); } catch (IOException ignored) {}
            }
            finish();
        }
    }
}
