package org.mn9port.mightyno9;

import android.hardware.input.InputManager;
import android.os.Build;
import android.os.Bundle;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.util.Log;
import android.util.SparseArray;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

/** SDL2 hosts the native game (libmain.so, src/main.c). */
public class MightyNo9Activity extends SDLActivity {
    private native int observeControllerInput(boolean begin);
    private native void setRumbleForeground(boolean foreground);

    private final SparseArray<InputDevice> rumbleDevices = new SparseArray<>();
    private InputManager rumbleInputManager;
    private Vibrator controllerVibrator;
    private int vibratingDeviceId = -1;
    private boolean rumbleResumed, rumbleFocused;

    private final InputManager.InputDeviceListener rumbleDeviceListener = new InputManager.InputDeviceListener() {
        @Override public void onInputDeviceAdded(int id) {}
        @Override public void onInputDeviceRemoved(int id) { invalidateRumbleDevice(id); }
        @Override public void onInputDeviceChanged(int id) { invalidateRumbleDevice(id); }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (mBrokenLibraries) return;
        rumbleInputManager = getSystemService(InputManager.class);
        if (rumbleInputManager != null) rumbleInputManager.registerInputDeviceListener(rumbleDeviceListener, null);
    }

    @Override
    protected void onResume() {
        super.onResume();
        rumbleResumed = true;
        updateRumbleForeground();
    }

    @Override
    protected void onPause() {
        rumbleResumed = false;
        updateRumbleForeground();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        rumbleResumed = false;
        updateRumbleForeground();
        if (rumbleInputManager != null) rumbleInputManager.unregisterInputDeviceListener(rumbleDeviceListener);
        super.onDestroy();
    }

    private void updateRumbleForeground() {
        if (!mBrokenLibraries) setRumbleForeground(rumbleResumed && rumbleFocused);
    }

    private static InputDevice physicalController(InputDevice device) {
        return device != null && !device.isVirtual() && (device.supportsSource(InputDevice.SOURCE_GAMEPAD)
                || device.supportsSource(InputDevice.SOURCE_JOYSTICK)) ? device : null;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (rumbleInputManager == null || event.getAction() != KeyEvent.ACTION_DOWN || event.getRepeatCount() != 0)
            return super.dispatchKeyEvent(event);
        InputDevice device = physicalController(event.getDevice());
        if (device == null) return super.dispatchKeyEvent(event);
        observeControllerInput(true);
        try {
            return super.dispatchKeyEvent(event);
        } finally {
            rememberRumbleDevice(observeControllerInput(false), device);
        }
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        if (rumbleInputManager == null || !event.isFromSource(InputDevice.SOURCE_JOYSTICK)
                || event.getActionMasked() != MotionEvent.ACTION_MOVE)
            return super.dispatchGenericMotionEvent(event);
        InputDevice device = physicalController(event.getDevice());
        if (device == null) return super.dispatchGenericMotionEvent(event);
        observeControllerInput(true);
        try {
            return super.dispatchGenericMotionEvent(event);
        } finally {
            rememberRumbleDevice(observeControllerInput(false), device);
        }
    }

    private synchronized void rememberRumbleDevice(int instance, InputDevice device) {
        if (instance >= 0 && InputDevice.getDevice(device.getId()) == device) rumbleDevices.put(instance, device);
    }

    private synchronized void invalidateRumbleDevice(int deviceId) {
        for (int i = rumbleDevices.size() - 1; i >= 0; i--) {
            if (rumbleDevices.valueAt(i).getId() == deviceId) rumbleDevices.removeAt(i);
        }
        if (vibratingDeviceId == deviceId) controllerRumble(-1, 0, 0);
    }

    @SuppressWarnings("deprecation")  // InputDevice.getVibrator() also works on API 29–30.
    private synchronized boolean controllerRumble(int instance, int amplitude, long durationMs) {
        try {
            if (amplitude == 0) {
                Vibrator vibrator = controllerVibrator;
                controllerVibrator = null;
                vibratingDeviceId = -1;
                if (vibrator != null) vibrator.cancel();
                return true;
            }
            InputDevice device = rumbleDevices.get(instance);
            // Fail closed on a disconnected or changed device, even before its listener runs.
            if (device == null || InputDevice.getDevice(device.getId()) != device) return false;
            Vibrator vibrator = device.getVibrator();
            if (!vibrator.hasVibrator()) return false;
            vibrator.vibrate(VibrationEffect.createOneShot(durationMs,
                    vibrator.hasAmplitudeControl() ? amplitude : VibrationEffect.DEFAULT_AMPLITUDE));
            controllerVibrator = vibrator;
            vibratingDeviceId = device.getId();
            return true;
        } catch (RuntimeException e) {
            Log.w("mn9", "Controller vibration request failed", e);
            return false;
        }
    }

    @SuppressWarnings("deprecation")  // API 29 still uses WindowManager.getDefaultDisplay().
    public int supportedGameFrameRates(int[] limits) {
        Display display = getWindowManager().getDefaultDisplay();
        Display.Mode current = display.getMode();
        int supported = 0;
        for (Display.Mode mode : display.getSupportedModes()) {
            if (!sameResolution(current, mode)) continue;
            for (int i = 0; i < limits.length; i++) {
                if (limits[i] == 0 || supportsFrameRate(mode.getRefreshRate(), limits[i])) supported |= 1 << i;
            }
        }
        Log.i("mn9", "Supported frame rate limit mask: 0x" + Integer.toHexString(supported));
        return supported;
    }

    private static boolean sameResolution(Display.Mode a, Display.Mode b) {
        return a.getPhysicalWidth() == b.getPhysicalWidth() && a.getPhysicalHeight() == b.getPhysicalHeight();
    }

    private static boolean supportsFrameRate(float refresh, int fps) {
        int interval = Math.round(refresh / fps);
        return interval >= 1 && Math.abs(refresh - interval * fps) < 0.6f;
    }

    @SuppressWarnings("deprecation")  // API 29 still uses WindowManager.getDefaultDisplay().
    public void setGameFrameRate(int fps) {
        runOnUiThread(() -> {
            Display display = getWindowManager().getDefaultDisplay();
            Display.Mode current = display.getMode();
            Display.Mode preferred = current;
            float best = modeScore(current.getRefreshRate(), fps);
            for (Display.Mode mode : display.getSupportedModes()) {
                if (!sameResolution(current, mode)) continue;
                float score = modeScore(mode.getRefreshRate(), fps);
                if (score < best) {
                    preferred = mode;
                    best = score;
                }
            }
            WindowManager.LayoutParams attributes = getWindow().getAttributes();
            attributes.preferredDisplayModeId = preferred.getModeId();
            getWindow().setAttributes(attributes);
            Log.i("mn9", "Frame rate limit " + fps + "; requested display mode " + preferred.getRefreshRate() + " Hz");
        });
    }

    private static float modeScore(float refresh, int fps) {
        if (fps == 0) return -refresh;
        float difference = refresh - fps;
        if (Math.abs(difference) < 0.6f) return Math.abs(difference);
        // Prefer even VSync intervals, then the closest mode, without changing resolution.
        if (supportsFrameRate(refresh, fps))
            return 1f + difference / (difference + 1f);
        return 2f + Math.abs(difference);
    }

    /* SDL hides the system bars only when the window is created; Android shows them again after a resume. Right at
       focus the window may not control the bars yet, so ask again shortly after. */
    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        rumbleFocused = hasFocus;
        updateRumbleForeground();
        super.onWindowFocusChanged(hasFocus);
        if (!hasFocus) return;
        hideSystemBars();
        getWindow().getDecorView().postDelayed(this::hideSystemBars, 500);
    }

    @SuppressWarnings("deprecation")
    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.systemBars());
                controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN
                    | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }
}
