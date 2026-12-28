package org.arkeyan.launcher;

import android.app.Activity;
import android.app.AppComponentFactory;
import android.app.Application;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.content.pm.PackageInfo;
import android.content.pm.Signature;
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
            File runtime = PrivateGame.file(app, PrivateGame.movies(intent.getStringArrayExtra("environment")));
            String apk;
            if (runtime.isFile()) {
                apk = runtime.getPath(); // only PrivateGame.stage can publish here
                if (runtime.canWrite() || PrivateGame.inspect(app, runtime) == null) return new Incompatible();
            } else {
                PackageInfo game = app.getPackageManager().getPackageInfo(GiantsActivity.GAME,
                        PackageManager.GET_SIGNING_CERTIFICATES);
                apk = game.applicationInfo.sourceDir;
                Signature[] signers = game.signingInfo == null ? null : game.signingInfo.getApkContentsSigners();
                if ((game.splitNames != null && game.splitNames.length != 0) ||
                    (!apk.equals(verified) && !PrivateGame.supported(app, apk, game.versionName, signers)))
                    return new Incompatible();
            }
            if (!apk.equals(verified)) {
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
        return new Incompatible();
    }

    // Signal the waiting launcher, including during the installer's movie pass.
    public static final class Incompatible extends Activity {
        @Override protected void onCreate(android.os.Bundle state) {
            super.onCreate(state);
            String exit = getIntent().getStringExtra("exit_file");
            if (exit != null) try { new File(exit).createNewFile(); } catch (IOException ignored) {}
            Log.w("GiantsUI", "Unsupported Giants installation");
            android.widget.Toast.makeText(this,
                    "This game cannot use the Giants menu. Rebuild Giants from your ISO in Giants Launcher.",
                    android.widget.Toast.LENGTH_LONG).show();
            finish();
        }
    }
}
