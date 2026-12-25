package io.github.tarnishedaf.dexbutton;

import android.app.Activity;
import android.app.ActivityOptions;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.ComponentName;
import android.content.Intent;
import android.net.wifi.WifiManager;
import android.os.Bundle;
import android.provider.Settings;
import android.view.Display;
import android.widget.Toast;

/** Has no screen of its own: it opens Samsung's list of wireless screens, or a small menu while DeX is on. */
public class DexActivity extends Activity {
    private static final ComponentName SCREENS = new ComponentName(
            "com.sec.android.app.launcher",
            "com.sec.android.desktopmode.activity.connectivity.ConnectivityDialogHostActivity");

    private AlertDialog menu;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (Dex.isOn(this)) {
            menu = new AlertDialog.Builder(this)
                    .setTitle(R.string.running)
                    .setPositiveButton(R.string.touchpad, (d, w) -> Dex.ask(this, "touchpad"))
                    .setNegativeButton(R.string.screens, (d, w) -> openScreens())
                    .setOnDismissListener(d -> finish())
                    .show();
        } else {
            connect();
            finish();
        }
    }

    @Override
    protected void onDestroy() {
        if (menu != null) menu.dismiss();
        super.onDestroy();
    }

    private void connect() {
        if (!getSystemService(WifiManager.class).isWifiEnabled()) {
            Toast.makeText(this, R.string.wifi, Toast.LENGTH_LONG).show();
            startActivity(new Intent(Settings.Panel.ACTION_WIFI));
            return;
        }
        if (openScreens()) Dex.ask(this, "connect");
    }

    private boolean openScreens() {
        Intent intent = new Intent().setComponent(SCREENS).putExtra("fromTile", true)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        // The list belongs on the phone, even when this app is opened inside DeX.
        Bundle onPhone = ActivityOptions.makeBasic().setLaunchDisplayId(Display.DEFAULT_DISPLAY).toBundle();
        try {
            startActivity(intent, onPhone);
            return true;
        } catch (ActivityNotFoundException | SecurityException e) {
            Toast.makeText(this, R.string.missing, Toast.LENGTH_LONG).show();
            return false;
        }
    }
}
