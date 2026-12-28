package org.arkeyan.launcher;

import android.app.ActivityManager;
import android.content.Context;
import android.content.pm.FeatureInfo;
import android.content.pm.PackageManager;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import java.util.Locale;

public final class Handheld {
    static int rank(InputDevice device) {
        if (device == null || device.isVirtual()) return 0;
        boolean stick = device.supportsSource(InputDevice.SOURCE_JOYSTICK) &&
                device.getMotionRange(MotionEvent.AXIS_X, InputDevice.SOURCE_JOYSTICK) != null &&
                device.getMotionRange(MotionEvent.AXIS_Y, InputDevice.SOURCE_JOYSTICK) != null;
        if (stick) return 3;
        if (device.supportsSource(InputDevice.SOURCE_GAMEPAD)) {
            for (boolean key : device.hasKeys(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B,
                    KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_Y))
                if (key) return 2;
        }
        return 0; // SDL's keyboard path still handles D-pads, keyboards and remotes.
    }

    public static boolean isPad(InputDevice device) { return rank(device) != 0; }

    public static int[] devices() {
        int[] ids = InputDevice.getDeviceIds();
        int[] ranks = new int[ids.length];
        for (int i = 0; i < ids.length; i++) {
            int id = ids[i], score = rank(InputDevice.getDevice(id)), j = i;
            while (j > 0 && ranks[j - 1] < score) {
                ranks[j] = ranks[j - 1]; ids[j] = ids[j - 1]; j--;
            }
            ranks[j] = score; ids[j] = id;
        }
        return ids;
    }

    static String pad() {
        for (int id : devices()) {
            InputDevice device = InputDevice.getDevice(id);
            if (isPad(device)) return device.getName();
        }
        return "Touch available · connect a controller to play";
    }

    static final class Report {
        final int vulkan;
        final double free, ram;
        final boolean ok;
        Report(Context context) {
            ActivityManager.MemoryInfo m = new ActivityManager.MemoryInfo();
            context.getSystemService(ActivityManager.class).getMemoryInfo(m);
            free = context.getFilesDir().getUsableSpace() / 1073741824.0;
            ram = m.totalMem / 1073741824.0;
            int version = 0;
            for (FeatureInfo f : context.getPackageManager().getSystemAvailableFeatures())
                if (PackageManager.FEATURE_VULKAN_HARDWARE_VERSION.equals(f.name)) version = f.version;
            vulkan = version;
            ok = version >= 0x401000 && free >= 0.5;
        }
        String summary() {
            String status = vulkan < 0x401000 ? "Giants needs Vulkan 1.1 or newer." :
                    free < 0.5 ? "Free up internal storage to prepare the tools." :
                    free < 6 ? "Low space. Allow 6 GB free for a new build, plus the ISO." :
                    ram < 3.5 ? "Limited memory. Close other apps before building." :
                    "Choose your Xbox 360 Giants ISO on Home.";
            return String.format(Locale.US, "GIANTS   •   DEVICE CHECK\n\nARM64    ·    Vulkan %d.%d    ·    %.1f GB RAM    ·    %.1f GB free\n%s\n\n%s",
                    vulkan >> 22, (vulkan >> 12) & 1023, ram, free, pad(), status);
        }
    }
}
