package org.super7.hiredguns;

import android.app.NativeActivity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.provider.Settings;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;

/** The game itself is native code; this class only asks the system what native code cannot ask directly. */
public class Main extends NativeActivity {
    @Override public void onWindowFocusChanged(boolean has) {
        super.onWindowFocusChanged(has);
        if (has) getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    /** ids of all real game controllers that are connected: buttons and at least one stick */
    public int[] pads() {
        int[] ids = InputDevice.getDeviceIds(), o = new int[ids.length];
        int n = 0;
        for (int id : ids) {
            InputDevice d = InputDevice.getDevice(id);
            if (d == null || d.isVirtual()) continue;
            int s = d.getSources();
            if ((s & InputDevice.SOURCE_GAMEPAD) != InputDevice.SOURCE_GAMEPAD || (s & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) continue;
            if (d.getMotionRange(MotionEvent.AXIS_X, InputDevice.SOURCE_JOYSTICK) == null) continue;
            o[n++] = id;
        }
        return java.util.Arrays.copyOf(o, n);
    }

    /** where the second stick is: bit 0 = RX/RY instead of Z/RZ, bit 1 = the triggers are buttons only */
    public int layout(int id) {
        InputDevice d = InputDevice.getDevice(id);
        if (d == null) return 0;
        int j = InputDevice.SOURCE_JOYSTICK, r = 0;
        if (d.getMotionRange(MotionEvent.AXIS_RX, j) != null && d.getMotionRange(MotionEvent.AXIS_RY, j) != null
            && (d.getMotionRange(MotionEvent.AXIS_Z, j) == null || d.getMotionRange(MotionEvent.AXIS_RZ, j) == null)) r |= 1;
        if (d.getMotionRange(MotionEvent.AXIS_RTRIGGER, j) == null && d.getMotionRange(MotionEvent.AXIS_GAS, j) == null) r |= 2;
        return r;
    }

    /** in a mission the thumbs slide in from the edges all the time: no "back" gesture there; in the menus it works as everywhere */
    public void edges(final boolean ours) {
        if (Build.VERSION.SDK_INT < 29) return;
        runOnUiThread(new Runnable() { @Override public void run() {
            View v = getWindow().getDecorView();
            java.util.List<android.graphics.Rect> all = new java.util.ArrayList<android.graphics.Rect>();
            if (ours) all.add(new android.graphics.Rect(0, 0, v.getWidth(), v.getHeight()));
            v.setSystemGestureExclusionRects(all);
        } });
    }

    /** one POST by HTTPS for wan.c, called in a thread of its own: "status text", "0 " = no answer */
    public static String post(String url, String body) {
        final long end = System.nanoTime() + 12000000000L;
        try {
            java.net.HttpURLConnection c = (java.net.HttpURLConnection) new java.net.URL(url).openConnection();
            c.setConnectTimeout(6000); c.setReadTimeout(8000); c.setRequestMethod("POST"); c.setDoOutput(true); c.setRequestProperty("User-Agent", "SuperHiredGuns"); c.setRequestProperty("Content-Type", "application/x-www-form-urlencoded");
            c.getOutputStream().write(body.getBytes("UTF-8"));
            int st = c.getResponseCode(); java.io.InputStream in = st < 400 ? c.getInputStream() : c.getErrorStream(); java.io.ByteArrayOutputStream o = new java.io.ByteArrayOutputStream(); byte[] b = new byte[4096];
            for (int n; in != null && o.size() < 8192 && System.nanoTime() < end && (n = in.read(b)) > 0;) o.write(b, 0, n);
            c.disconnect(); return st + " " + o.toString("UTF-8");
        } catch (Exception e) { return "0 "; }
    }

    /** options of the test build, see android.c */
    public String args() { return getIntent().getStringExtra("args"); }

    public boolean mayRead() {
        if (Build.VERSION.SDK_INT >= 30) return Environment.isExternalStorageManager();
        return checkSelfPermission(android.Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    public void askRead() {
        runOnUiThread(new Runnable() { @Override public void run() {
            if (Build.VERSION.SDK_INT < 30) { requestPermissions(new String[] { android.Manifest.permission.READ_EXTERNAL_STORAGE }, 1); return; }
            try { startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:" + getPackageName()))); }
            catch (Exception e) { try { startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION)); } catch (Exception f) { } }
        } });
    }
}
