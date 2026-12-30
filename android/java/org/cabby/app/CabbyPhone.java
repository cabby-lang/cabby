package org.cabby.app;

// What a home screen asks of the phone (desktop.apps, desktop.launch,
// desktop.open_system, desktop.torch and the rest): its apps, with their
// names and icons; one opened, its settings, or taken off; Android's own
// panels and settings; the torch, the volume and the brightness; and
// whether Wi-Fi, Bluetooth and Do not disturb are on. Each is asked by a
// word, and answered in words (CabbyActivity.cabbyPhone).

import android.app.Activity;
import android.app.NotificationManager;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothManager;
import android.content.ActivityNotFoundException;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.drawable.Drawable;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraManager;
import android.media.AudioManager;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.Uri;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import java.io.File;
import java.io.FileOutputStream;
import java.lang.reflect.Method;
import java.util.List;

class CabbyPhone {
	private static String torchCamera;
	private static volatile boolean torchOn;
	private static boolean torchWatched;

	// an app's file (an .apk), read: "name<TAB>id<TAB>version<TAB>its number
	// <TAB>icon<TAB>the version on the phone<TAB>its number<TAB>signed by the
	// same (1, 0, or ? if it can't be told)"; "" if it isn't one
	private static String packageFile(Activity a, String path) {
		PackageManager pm = a.getPackageManager();
		int flags = PackageManager.GET_SIGNATURES | (Build.VERSION.SDK_INT >= 28 ? PackageManager.GET_SIGNING_CERTIFICATES : 0);
		PackageInfo info = pm.getPackageArchiveInfo(path, flags);
		if (info == null || info.applicationInfo == null)
			return "";
		info.applicationInfo.sourceDir = path;
		info.applicationInfo.publicSourceDir = path;
		CharSequence label = info.applicationInfo.loadLabel(pm);
		String name = label == null ? info.packageName : label.toString();
		long code = Build.VERSION.SDK_INT >= 28 ? info.getLongVersionCode() : info.versionCode;
		String icon = "";
		try {
			File dir = new File(a.getCacheDir(), "package-icons");
			dir.mkdirs();
			File f = new File(dir, info.packageName + "-" + code + ".png");
			if (!f.exists()) {
				Drawable d = info.applicationInfo.loadIcon(pm);
				int size = 192;
				Bitmap b = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
				d.setBounds(0, 0, size, size);
				d.draw(new Canvas(b));
				try (FileOutputStream o = new FileOutputStream(f)) {
					b.compress(Bitmap.CompressFormat.PNG, 100, o);
				}
			}
			icon = f.getPath();
		} catch (Exception e) {
		}
		String had = "", hadCode = "", same = "";
		try {
			PackageInfo on = pm.getPackageInfo(info.packageName, flags);
			had = on.versionName == null ? "" : on.versionName;
			hadCode = String.valueOf(Build.VERSION.SDK_INT >= 28 ? on.getLongVersionCode() : on.versionCode);
			java.util.Set<String> mine = signers(info), theirs = signers(on);
			same = mine.isEmpty() || theirs.isEmpty() ? "?" : (mine.equals(theirs) ? "1" : "0");
		} catch (PackageManager.NameNotFoundException e) {
		}
		return clean(name) + "\t" + info.packageName + "\t" + clean(info.versionName == null ? "" : info.versionName) + "\t" + code
			+ "\t" + icon + "\t" + clean(had) + "\t" + hadCode + "\t" + same;
	}

	private static String clean(String s) {
		return s == null ? "" : s.replace('\t', ' ').replace('\n', ' ').trim();
	}

	// who signed it: each certificate's SHA-256
	@SuppressWarnings("deprecation")
	private static java.util.Set<String> signers(PackageInfo info) {
		java.util.Set<String> out = new java.util.HashSet<>();
		android.content.pm.Signature[] sigs = null;
		if (Build.VERSION.SDK_INT >= 28 && info.signingInfo != null)
			sigs = info.signingInfo.hasMultipleSigners() ? info.signingInfo.getApkContentsSigners()
				: info.signingInfo.getSigningCertificateHistory();
		if (sigs == null || sigs.length == 0)
			sigs = info.signatures;
		if (sigs == null)
			return out;
		try {
			java.security.MessageDigest md = java.security.MessageDigest.getInstance("SHA-256");
			for (android.content.pm.Signature g : sigs) {
				StringBuilder h = new StringBuilder();
				for (byte x : md.digest(g.toByteArray()))
					h.append(String.format("%02x", x));
				out.add(h.toString());
			}
		} catch (Exception e) {
		}
		return out;
	}

	// an .apk handed to Android's own installer, which asks the person
	// (and, the first time, whether this app may install apps): "1" if it was
	private static String install(Activity a, String path) {
		try {
			Intent i = new Intent(Intent.ACTION_VIEW);
			i.setDataAndType(CabbyFiles.address(a, path), "application/vnd.android.package-archive");
			i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
			a.startActivity(i);
			return "1";
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't install " + path + ": " + e);
			return "";
		}
	}

	static String ask(Activity a, String what, String arg) {
		try {
			if (what.startsWith("sms "))
				return CabbyMessages.ask(a, what, arg);
			if (what.startsWith("calls "))
				return CabbyCalls.ask(a, what, arg);
			if (what.startsWith("link "))
				return CabbyLink.ask(a, what, arg);
			if (what.startsWith("incall "))
				return CabbyInCall.ask(a, what, arg);
			if (what.startsWith("speech "))
				return CabbySpeech.ask(a, what, arg);
			switch (what) {
			case "apps": return apps(a);
			case "launch": return launch(a, arg);
			case "launch with": return launchWith(a, arg);
			case "app info": return start(a, new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
				Uri.fromParts("package", pkg(arg), null)));
			case "uninstall": return start(a, new Intent(Intent.ACTION_DELETE, Uri.parse("package:" + pkg(arg))));
			case "system": return system(a, arg);
			case "torch": return torch(a, arg);
			case "volume": return volume(a, arg);
			case "brightness": return brightness(a, arg);
			case "wifi": return wifi(a);
			case "bluetooth": return bluetooth(a);
			case "notices": return CabbyNotices.list(a);
			case "notices allowed": return CabbyNotices.allowed(a) ? "1" : "0";
			case "open notice": return CabbyNotices.open(arg);
			case "dismiss notice": return CabbyNotices.dismiss(arg);
			case "is default": return isDefault(a, arg) ? "1" : "0";
			case "ask default": return askDefault(a, arg);
			case "package file": return packageFile(a, arg);
			case "install": return install(a, arg);
			case "publish": return publish(a, arg);
			case "published": return published(a, arg);
			case "do not disturb": {
				NotificationManager nm = (NotificationManager) a.getSystemService(Context.NOTIFICATION_SERVICE);
				return nm != null && nm.getCurrentInterruptionFilter() > NotificationManager.INTERRUPTION_FILTER_ALL ? "1" : "0";
			}
			}
		} catch (Exception e) {
			return "";
		}
		return "";
	}

	// ---- the phone's default apps: "browser", "sms", "home", "dialer"
	// (desktop.is_default, desktop.ask_default)

	private static String role(String name) {
		switch (name) {
		case "browser": return "android.app.role.BROWSER";
		case "sms": return "android.app.role.SMS";
		case "home": return "android.app.role.HOME";
		case "dialer": return "android.app.role.DIALER";
		case "assistant": return "android.app.role.ASSISTANT";
		}
		return null;
	}

	private static boolean isDefault(Activity a, String name) {
		String r = role(name);
		if (r == null || Build.VERSION.SDK_INT < 29)
			return false;
		android.app.role.RoleManager rm = a.getSystemService(android.app.role.RoleManager.class);
		return rm != null && rm.isRoleAvailable(r) && rm.isRoleHeld(r);
	}

	// Android's question (or, for a role it won't ask about, its page of
	// default apps); "1" if it's already the default
	private static String askDefault(final Activity a, String name) {
		final String r = role(name);
		if (r == null)
			return "";
		if (isDefault(a, name))
			return "1";
		a.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				try {
					android.app.role.RoleManager rm = Build.VERSION.SDK_INT >= 29 ? a.getSystemService(android.app.role.RoleManager.class) : null;
					if (rm != null && rm.isRoleAvailable(r) && !r.endsWith("ASSISTANT"))
						a.startActivityForResult(rm.createRequestRoleIntent(r), 7310);
					else
						a.startActivity(new Intent(Settings.ACTION_MANAGE_DEFAULT_APPS_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
					if (r.endsWith("SMS") && Build.VERSION.SDK_INT >= 33)
						a.requestPermissions(new String[] { "android.permission.POST_NOTIFICATIONS" }, 7302);
				} catch (Exception e) {
					android.util.Log.i("cabby", "can't ask to be the default: " + e);
				}
			}
		});
		return "0";
	}

	private static String pkg(String id) {
		int slash = id.indexOf('/');
		return slash < 0 ? id : id.substring(0, slash);
	}

	private static String start(Activity a, Intent i) {
		i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
		try {
			a.startActivity(i);
			return "1";
		} catch (ActivityNotFoundException | SecurityException e) {
			return "";
		}
	}

	// ---- the apps that can be opened: "name<TAB>package/activity<TAB>icon"
	// a line each, the icons drawn once into PNGs in the cache (again when
	// the app's updated)

	// (the last list, and Android's count of package changes then: asked
	// again with nothing installed, updated or taken off since, the same
	// list at once, not every app's name and icon looked up again, which
	// took a home screen half a second)
	private static String appsKept;
	private static int appsSequence = -1;

	// (and kept in a file, with that count and the phone's count of its
	// starts: a home screen started again (Android ends it, behind a big
	// app) has the list at once, not after every app's looked up, a black
	// screen meanwhile)
	private static File appsFile(Activity a) {
		return new File(a.getCacheDir(), "apps-list");
	}

	private static int boots(Activity a) {
		try {
			return Settings.Global.getInt(a.getContentResolver(), Settings.Global.BOOT_COUNT);
		} catch (Exception e) {
			return -1;
		}
	}

	private static void appsFromFile(Activity a) {
		if (appsKept != null || Build.VERSION.SDK_INT < 26)
			return;
		try {
			byte[] all = java.nio.file.Files.readAllBytes(appsFile(a).toPath());
			String text = new String(all, java.nio.charset.StandardCharsets.UTF_8);
			int nl = text.indexOf('\n');
			if (nl < 0)
				return;
			String[] head = text.substring(0, nl).split(" ");
			if (head.length < 2 || Integer.parseInt(head[1]) != boots(a) || boots(a) < 0)
				return;
			appsSequence = Integer.parseInt(head[0]);
			appsKept = text.substring(nl + 1);
		} catch (Exception e) {
			appsKept = null;
			appsSequence = -1;
		}
	}

	private static String apps(Activity a) {
		PackageManager pm = a.getPackageManager();
		appsFromFile(a);
		if (appsKept != null && Build.VERSION.SDK_INT >= 26 && appsSequence >= 0) {
			try {
				android.content.pm.ChangedPackages changed = pm.getChangedPackages(appsSequence);
				if (changed == null)
					return appsKept;
			} catch (Exception e) {
				// (looked up again)
			}
		}
		int sequence = -1;
		if (Build.VERSION.SDK_INT >= 26) {
			try {
				android.content.pm.ChangedPackages now = pm.getChangedPackages(0);
				sequence = now == null ? 0 : now.getSequenceNumber();
			} catch (Exception e) {
				sequence = -1;
			}
		}
		Intent main = new Intent(Intent.ACTION_MAIN);
		main.addCategory(Intent.CATEGORY_LAUNCHER);
		List<ResolveInfo> found = pm.queryIntentActivities(main, 0);
		File dir = new File(a.getCacheDir(), "app-icons");
		dir.mkdirs();
		int size = (int) (72 * a.getResources().getDisplayMetrics().density);
		size = size < 96 ? 96 : (size > 256 ? 256 : size);
		StringBuilder out = new StringBuilder();
		String me = a.getPackageName();
		for (ResolveInfo r : found) {
			if (r.activityInfo == null)
				continue;
			String p = r.activityInfo.packageName;
			String id = p + "/" + r.activityInfo.name;
			CharSequence label = r.loadLabel(pm);
			String name = label == null ? p : label.toString().replace('\t', ' ').replace('\n', ' ').trim();
			long updated = 0;
			try {
				PackageInfo info = pm.getPackageInfo(p, 0);
				updated = info.lastUpdateTime;
			} catch (Exception e) {
			}
			File icon = new File(dir, (id.replace('/', '_') + "-" + updated + ".png"));
			if (!icon.exists()) {
				try {
					Drawable d = r.loadIcon(pm);
					Bitmap b = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
					Canvas c = new Canvas(b);
					d.setBounds(0, 0, size, size);
					d.draw(c);
					File tmp = new File(dir, icon.getName() + ".new");
					FileOutputStream f = new FileOutputStream(tmp);
					b.compress(Bitmap.CompressFormat.PNG, 100, f);
					f.close();
					tmp.renameTo(icon);
				} catch (Exception e) {
					icon = null;
				}
			}
			if (p.equals(me))
				continue;
			out.append(name).append('\t').append(id).append('\t').append(icon == null ? "" : icon.getPath()).append('\n');
		}
		appsKept = out.toString();
		appsSequence = sequence;
		if (sequence >= 0) {
			try {
				File tmp = new File(appsFile(a).getPath() + ".new");
				java.nio.file.Files.write(tmp.toPath(), (sequence + " " + boots(a) + "\n" + appsKept).getBytes(java.nio.charset.StandardCharsets.UTF_8));
				tmp.renameTo(appsFile(a));
			} catch (Exception e) {
			}
		}
		return appsKept;
	}

	private static String launch(Activity a, String id) {
		ComponentName c = ComponentName.unflattenFromString(id);
		Intent i;
		if (c != null) {
			i = new Intent(Intent.ACTION_MAIN);
			i.addCategory(Intent.CATEGORY_LAUNCHER);
			i.setComponent(c);
		} else {
			i = a.getPackageManager().getLaunchIntentForPackage(id);
			if (i == null)
				return "";
		}
		i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED);
		return start(a, i);
	}

	// an app opened with something: "ID<tab>WHAT", a web address (or any
	// address it opens) viewed in that app; if it doesn't take it, in
	// whatever Android opens it with
	private static String launchWith(Activity a, String arg) {
		int tab = arg.indexOf('\t');
		if (tab < 0)
			return "";
		String id = arg.substring(0, tab), what = arg.substring(tab + 1);
		ComponentName c = ComponentName.unflattenFromString(id);
		Intent i = new Intent(Intent.ACTION_VIEW, Uri.parse(what));
		i.addCategory(Intent.CATEGORY_BROWSABLE);
		i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
		i.setPackage(c != null ? c.getPackageName() : id);
		String done = start(a, i);
		if (!done.equals("1")) {
			i.setPackage(null);
			done = start(a, i);
		}
		return done;
	}

	// ---- Android's own panels and settings, by a word

	private static String system(Activity a, String which) {
		boolean q = Build.VERSION.SDK_INT >= 29;
		switch (which) {
		case "notifications":
		case "quick settings":
			try {
				Object bar = a.getSystemService("statusbar");
				Method m = bar.getClass().getMethod(which.equals("notifications") ? "expandNotificationsPanel" : "expandSettingsPanel");
				m.invoke(bar);
				return "1";
			} catch (Exception e) {
				return start(a, new Intent(Settings.ACTION_SETTINGS));
			}
		case "wifi": return start(a, new Intent(q ? Settings.Panel.ACTION_WIFI : Settings.ACTION_WIFI_SETTINGS));
		case "internet": return start(a, new Intent(q ? Settings.Panel.ACTION_INTERNET_CONNECTIVITY : Settings.ACTION_WIRELESS_SETTINGS));
		case "bluetooth": return start(a, new Intent(Settings.ACTION_BLUETOOTH_SETTINGS));
		case "display": return start(a, new Intent(Settings.ACTION_DISPLAY_SETTINGS));
		case "sound": return start(a, new Intent(q ? Settings.Panel.ACTION_VOLUME : Settings.ACTION_SOUND_SETTINGS));
		case "battery": return start(a, new Intent(Intent.ACTION_POWER_USAGE_SUMMARY));
		case "do not disturb": {
			String r = start(a, new Intent("android.settings.ZEN_MODE_SETTINGS"));
			return r.length() > 0 ? r : start(a, new Intent(Settings.ACTION_SOUND_SETTINGS));
		}
		case "wallpaper": return start(a, Intent.createChooser(new Intent(Intent.ACTION_SET_WALLPAPER), "Wallpaper"));
		case "home": return start(a, new Intent(Settings.ACTION_HOME_SETTINGS));
		case "notification access": {
			if (Build.VERSION.SDK_INT >= 30) {
				Intent i = new Intent(Settings.ACTION_NOTIFICATION_LISTENER_DETAIL_SETTINGS);
				i.putExtra(Settings.EXTRA_NOTIFICATION_LISTENER_COMPONENT_NAME,
					new ComponentName(a, CabbyNotices.class).flattenToString());
				if (start(a, i).length() > 0)
					return "1";
			}
			return start(a, new Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS));
		}
		case "apps": return start(a, new Intent(Settings.ACTION_APPLICATION_SETTINGS));
		case "brightness": return start(a, new Intent(Settings.ACTION_MANAGE_WRITE_SETTINGS,
			Uri.parse("package:" + a.getPackageName())));
		default: return start(a, new Intent(Settings.ACTION_SETTINGS));
		}
	}

	// ---- a few words shared with the other Cabby apps: "NAME<TAB>text" to
	// publish ("" text: no longer); "APP<TAB>NAME" to read another's
	// (CabbyShared answers it)

	private static String publish(Activity a, String arg) throws Exception {
		// (the app's own name first: on a phone, its own folder's)
		int first = arg.indexOf('\t');
		arg = first < 0 ? "" : arg.substring(first + 1);
		int tab = arg.indexOf('\t');
		String name = tab < 0 ? arg : arg.substring(0, tab);
		String text = tab < 0 ? "" : arg.substring(tab + 1);
		if (name.isEmpty() || name.contains("/") || name.startsWith("."))
			return "";
		File dir = new File(a.getFilesDir(), "cabby-shared");
		dir.mkdirs();
		File f = new File(dir, name);
		if (text.isEmpty()) {
			f.delete();
			return "1";
		}
		File tmp = new File(dir, "." + name + ".new");
		FileOutputStream o = new FileOutputStream(tmp);
		o.write(text.getBytes(java.nio.charset.StandardCharsets.UTF_8));
		o.close();
		return tmp.renameTo(f) ? "1" : "";
	}

	private static String published(Activity a, String arg) {
		int tab = arg.indexOf('\t');
		if (tab < 0)
			return "";
		String app = arg.substring(0, tab);
		if (!app.contains("."))
			app = "org.cabby." + app;
		Uri u = Uri.parse("content://" + app + ".cabbyshared/" + Uri.encode(arg.substring(tab + 1)));
		try (android.database.Cursor c = a.getContentResolver().query(u, null, null, null, null)) {
			if (c != null && c.moveToFirst())
				return c.getString(0);
		} catch (Exception e) {
		}
		return "";
	}

	// ---- the torch: "on", "off", or "" to ask ("1" on, "0" off, "" none)

	private static String torch(Activity a, String arg) throws Exception {
		CameraManager cm = (CameraManager) a.getSystemService(Context.CAMERA_SERVICE);
		if (cm == null)
			return "";
		if (torchCamera == null) {
			for (String id : cm.getCameraIdList()) {
				Boolean flash = cm.getCameraCharacteristics(id).get(CameraCharacteristics.FLASH_INFO_AVAILABLE);
				if (flash != null && flash) {
					torchCamera = id;
					break;
				}
			}
			if (torchCamera == null)
				return "";
		}
		if (!torchWatched) {
			torchWatched = true;
			cm.registerTorchCallback(new CameraManager.TorchCallback() {
				@Override
				public void onTorchModeChanged(String id, boolean on) {
					if (id.equals(torchCamera))
						torchOn = on;
				}
			}, new Handler(Looper.getMainLooper()));
		}
		if (arg.equals("on") || arg.equals("off")) {
			cm.setTorchMode(torchCamera, arg.equals("on"));
			torchOn = arg.equals("on");
		}
		return torchOn ? "1" : "0";
	}

	// ---- the media volume, 0 to 100: arg "" asks, a number sets it

	private static String volume(Activity a, String arg) {
		AudioManager am = (AudioManager) a.getSystemService(Context.AUDIO_SERVICE);
		if (am == null)
			return "";
		int max = am.getStreamMaxVolume(AudioManager.STREAM_MUSIC);
		if (arg.length() > 0 && max > 0) {
			int v = Math.max(0, Math.min(100, Integer.parseInt(arg)));
			am.setStreamVolume(AudioManager.STREAM_MUSIC, Math.round(v * max / 100.0f), 0);
		}
		int now = am.getStreamVolume(AudioManager.STREAM_MUSIC);
		return max > 0 ? String.valueOf(Math.round(now * 100.0f / max)) : "";
	}

	// ---- the screen's brightness, 0 to 100: set only where the person's
	// let the app change system settings ("0" if not: Android's page for
	// it is shown then)

	private static String brightness(Activity a, String arg) throws Exception {
		if (arg.length() > 0) {
			if (!Settings.System.canWrite(a)) {
				system(a, "brightness");
				return "0";
			}
			int v = Math.max(0, Math.min(100, Integer.parseInt(arg)));
			Settings.System.putInt(a.getContentResolver(), Settings.System.SCREEN_BRIGHTNESS_MODE,
				Settings.System.SCREEN_BRIGHTNESS_MODE_MANUAL);
			Settings.System.putInt(a.getContentResolver(), Settings.System.SCREEN_BRIGHTNESS, Math.round(v * 255 / 100.0f));
			return "1";
		}
		int b = Settings.System.getInt(a.getContentResolver(), Settings.System.SCREEN_BRIGHTNESS);
		return String.valueOf(Math.round(b * 100.0f / 255));
	}

	// ---- Wi-Fi: "off", "on" (not connected), or "connected"

	private static String wifi(Activity a) {
		WifiManager wm = (WifiManager) a.getApplicationContext().getSystemService(Context.WIFI_SERVICE);
		if (wm == null)
			return "";
		if (!wm.isWifiEnabled())
			return "off";
		ConnectivityManager cm = (ConnectivityManager) a.getSystemService(Context.CONNECTIVITY_SERVICE);
		if (cm != null) {
			Network n = cm.getActiveNetwork();
			NetworkCapabilities c = n == null ? null : cm.getNetworkCapabilities(n);
			if (c != null && c.hasTransport(NetworkCapabilities.TRANSPORT_WIFI))
				return "connected";
		}
		return "on";
	}

	private static String bluetooth(Activity a) {
		try {
			BluetoothManager bm = (BluetoothManager) a.getSystemService(Context.BLUETOOTH_SERVICE);
			BluetoothAdapter ad = bm == null ? null : bm.getAdapter();
			if (ad == null)
				return "";
			return ad.isEnabled() ? "on" : "off";
		} catch (SecurityException e) {
			return "";
		}
	}
}
