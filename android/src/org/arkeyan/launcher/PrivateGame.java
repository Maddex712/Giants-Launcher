package org.arkeyan.launcher;

import android.content.Context;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.util.Log;
import com.android.apksig.ApkVerifier;
import java.io.*;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;

// A game built from the user's disc is data for our SDL host. Only the host
// needs an Android installation. Never execute a file from shared storage.
final class PrivateGame {
    static File file(Context context, boolean movies) {
        return new File(context.getNoBackupFilesDir(), movies ? "movies.apk" : "giants.apk");
    }

    static boolean movies(String[] env) {
        if (env != null) for (String value : env)
            if ("ARKEYAN_HEADLESS=1".equals(value)) return true;
        return false;
    }

    static PackageInfo inspect(Context context, File apk) {
        if (!apk.isFile()) return null;
        PackageInfo info = context.getPackageManager().getPackageArchiveInfo(apk.getPath(), 0);
        return info != null && GiantsActivity.GAME.equals(info.packageName) ? info : null;
    }

    static boolean supported(Context context, String path, String version, Signature[] signatures) throws IOException {
        boolean local = signatures != null && signatures.length == 1 && GameRuntime.localBuild(
                new File(context.getFilesDir(), "keys/apk.key"), version, signatures[0].toCharsString());
        return GameRuntime.matches(path, RuntimeBuild.SIZE, RuntimeBuild.SHA256, local);
    }

    // Stage on the same filesystem, mark read-only before writing and verify the
    // actual staged bytes. A cancelled rebuild never overwrites the working game.
    static synchronized boolean stage(Context context, String source, boolean movies) {
        File dir = context.getNoBackupFilesDir();
        File temp = new File(dir, "pending.apk");
        try {
            Files.deleteIfExists(temp.toPath());
            try (InputStream in = new FileInputStream(source);
                 FileOutputStream out = new FileOutputStream(temp)) {
                if (!temp.setReadOnly()) throw new IOException("Cannot seal the runtime");
                byte[] buf = new byte[256 * 1024];
                long total = 0;
                for (int n; (n = in.read(buf)) >= 0;) {
                    if ((total += n) > 512L * 1024 * 1024) throw new IOException("Runtime too large");
                    out.write(buf, 0, n);
                }
                out.getFD().sync();
            }
            PackageInfo info = inspect(context, temp);
            if (info == null) throw new IOException("Not a Giants game");
            ApkVerifier.Result result = new ApkVerifier.Builder(temp)
                    .setMinCheckedPlatformVersion(28).setMaxCheckedPlatformVersion(34).build().verify();
            if (!result.isVerified() || result.getSignerCertificates().size() != 1)
                throw new IOException("Game signature invalid");
            Signature signer = new Signature(result.getSignerCertificates().get(0).getEncoded());
            if (!supported(context, temp.getPath(), info.versionName, new Signature[]{signer}))
                throw new IOException("Unrecognized game");
            Files.move(temp.toPath(), file(context, movies).toPath(), StandardCopyOption.ATOMIC_MOVE,
                    StandardCopyOption.REPLACE_EXISTING);
            if (!movies) file(context, true).delete();
            Log.i("GiantsUI", movies ? "Movie runtime verified" : "Private game verified");
            return true;
        } catch (Exception | LinkageError error) {
            Log.e("GiantsUI", "Game verification failed", error);
            return false;
        } finally {
            temp.delete();
        }
    }
}
