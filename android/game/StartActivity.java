package org.arkeyan.game;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.os.Bundle;
import android.widget.Toast;

// Both manifest activities in a generated Giants APK return to the launcher.
// Never forward caller-supplied arguments, environment or file paths.
public class StartActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        try {
            startActivity(new Intent(Intent.ACTION_MAIN)
                    .setClassName("dev.maddex.giants", "org.arkeyan.launcher.StartActivity")
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        } catch (ActivityNotFoundException | SecurityException unavailable) {
            Toast.makeText(this, "Install Giants Launcher to play.", Toast.LENGTH_LONG).show();
        }
        finish();
    }
}
