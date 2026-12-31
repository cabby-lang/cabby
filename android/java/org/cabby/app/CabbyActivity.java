// The activity every Cabby app starts with: SDL 3's (which opens the
// window, and hands on touches, keys and the keyboard on the screen),
// starting the program's own main in libmain.so. Before that, the
// program's folders: $HOME is the app's own files folder, where
// files.write and the rest keep things; $TMPDIR, $XDG_CACHE_HOME and
// $XDG_RUNTIME_DIR its cache, which Android may empty.
package org.cabby.app;

import android.app.Activity;
import android.app.KeyguardManager;
import android.app.Notification;
import android.hardware.biometrics.BiometricManager;
import android.hardware.biometrics.BiometricPrompt;
import android.os.CancellationSignal;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.view.KeyEvent;
import android.system.Os;
import org.libsdl.app.SDLActivity;

public class CabbyActivity extends SDLActivity {
	@Override
	protected String[] getLibraries() {
		return new String[] { "SDL3", "main" };
	}

	@Override
	protected String getMainFunction() {
		return "main";
	}

	// ---- a file opened with the app ("Open with", cabby -c --app-opens):
	// copied into the cache (another app's file is lent, not a path), and
	// the program's first argument, as a file named on a command line is

	@Override
	protected String[] getArguments() {
		String[] paths = opened(getIntent());
		return paths == null ? new String[0] : paths;
	}

	// what it was opened with, or shared to it: each a path (a file given
	// as content:// copied in first, its name kept), or a web address; null
	// for none. Several, from Share (SEND_MULTIPLE).
	private String[] opened(Intent intent) {
		if (intent == null)
			return null;
		// (copied already, before it started again)
		String[] again = intent.getStringArrayExtra("org.cabby.opened_all");
		if (again != null)
			return again;
		String copied = intent.getStringExtra("org.cabby.opened");
		if (copied != null)
			return new String[] { copied };
		java.util.ArrayList<Uri> uris = new java.util.ArrayList<>();
		if (Intent.ACTION_VIEW.equals(intent.getAction()) || Intent.ACTION_SENDTO.equals(intent.getAction()) ||
		    Intent.ACTION_DIAL.equals(intent.getAction())) {
			if (intent.getData() != null)
				uris.add(intent.getData());
		} else if (Intent.ACTION_SEND.equals(intent.getAction())) {
			Uri u = intent.getParcelableExtra(Intent.EXTRA_STREAM);
			if (u != null)
				uris.add(u);
		} else if (Intent.ACTION_SEND_MULTIPLE.equals(intent.getAction())) {
			java.util.ArrayList<Uri> many = intent.getParcelableArrayListExtra(Intent.EXTRA_STREAM);
			if (many != null)
				uris.addAll(many);
		}
		if (uris.isEmpty())
			return null;
		// (each opening's own folder, and those before it let go: a viewer
		// going through the pictures beside one opened saw those opened
		// before it, from other folders; and a share's two files of the
		// same name don't take each other's place)
		File top = new File(getCacheDir(), "opened");
		String mine = "o-" + System.currentTimeMillis();
		File[] old = top.listFiles();
		if (old != null)
			for (File o : old)
				if (!o.getName().equals(mine))
					removeAll(o);
		File dir = new File(top, mine);
		java.util.ArrayList<String> out = new java.util.ArrayList<>();
		for (Uri uri : uris) {
			String path = copied(uri, dir);
			if (path != null)
				out.add(path);
		}
		// (a picture opened with those beside it lent too, by another Cabby
		// app: copied in with it, into its folder, so a viewer goes
		// through them; not when it's read where it is, its own folder
		// beside it)
		android.content.ClipData clip = intent.getClipData();
		if (Intent.ACTION_VIEW.equals(intent.getAction()) && clip != null && clip.getItemCount() > 1 &&
		    out.size() == 1 && out.get(0).startsWith(dir.getPath() + "/")) {
			// (on demand, as a viewer goes through them: their names in the
			// folder's ".coming", so it lists them all at once; those it
			// wants now (around the one it shows, nearest first) in its
			// ".wanted", which are fetched, each whole as it appears, and
			// those it's gone past taken away again. A viewer that doesn't
			// say: all of them, in order, kept)
			final java.util.LinkedHashMap<String, Uri> byName = new java.util.LinkedHashMap<>();
			byName.put(new File(out.get(0)).getName(), intent.getData());
			for (int k = 0; k < clip.getItemCount(); k++) {
				Uri u = clip.getItemAt(k).getUri();
				if (u == null || u.equals(intent.getData()))
					continue;
				String n = u.getLastPathSegment();
				if (n != null && !n.startsWith(".") && !byName.containsKey(n))
					byName.put(n, u);
			}
			final File into = dir;
			try {
				java.nio.file.Files.write(new File(into, ".coming").toPath(),
					(String.join("\n", byName.keySet()) + "\n").getBytes(java.nio.charset.StandardCharsets.UTF_8));
			} catch (Exception e) {
			}
			new Thread(new Runnable() {
				public void run() {
					fetchOnDemand(into, byName);
				}
			}, "cabby-opened").start();
		}
		return out.isEmpty() ? null : out.toArray(new String[0]);
	}

	// the names a viewer wants now, in a folder's .wanted (null: it hasn't said)
	static java.util.List<String> wanted(File folder) {
		File w = new File(folder, ".wanted");
		if (!w.isFile())
			return null;
		java.util.ArrayList<String> out = new java.util.ArrayList<>();
		try {
			for (String line : new String(java.nio.file.Files.readAllBytes(w.toPath()), java.nio.charset.StandardCharsets.UTF_8).split("\n"))
				if (!line.trim().isEmpty())
					out.add(line.trim());
		} catch (Exception e) {
		}
		return out;
	}

	// pictures lent with one opened, fetched into its folder as the viewer
	// wants them (its .wanted, read again after each), and those it no
	// longer wants taken away; while the folder's there (a new opening
	// takes it away)
	private void fetchOnDemand(File into, java.util.LinkedHashMap<String, Uri> byName) {
		File parts = new File(into, ".parts");
		while (into.isDirectory()) {
			java.util.List<String> want = wanted(into);
			java.util.List<String> order = want != null ? want : new java.util.ArrayList<>(byName.keySet());
			String next = null;
			for (String n : order)
				if (byName.containsKey(n) && !new File(into, n).isFile()) {
					next = n;
					break;
				}
			if (want != null) {
				File[] here = into.listFiles();
				if (here != null)
					for (File f : here)
						if (f.isFile() && !f.getName().startsWith(".") && byName.containsKey(f.getName()) && !want.contains(f.getName()))
							f.delete();
			}
			if (next == null) {
				if (want == null)
					break;
				try {
					Thread.sleep(250);
				} catch (InterruptedException e) {
					break;
				}
				continue;
			}
			String got = copied(byName.get(next), parts);
			if (got != null && !got.startsWith(parts.getPath() + "/"))
				got = null;
			if (got != null) {
				File f = new File(got);
				if (!into.isDirectory() || !f.renameTo(new File(into, next)))
					f.delete();
			} else {
				// (it couldn't be: not asked for again)
				byName.remove(next);
			}
		}
		removeAll(parts);
	}

	// a file chosen in Android's own picker (gui's ask_open_file on a
	// phone): copied into the cache, its name kept, for the program to read
	// a file the program wrote, written to where the person chose it in
	// Android's picker (a content:// address): true if it was
	public static boolean cabbyCopiedOut(String path, String uri) {
		CabbyActivity me = (CabbyActivity) mSingleton;
		if (me == null)
			return false;
		try (InputStream in = new java.io.FileInputStream(path);
		     OutputStream o = me.getContentResolver().openOutputStream(Uri.parse(uri), "wt")) {
			if (o == null)
				return false;
			byte[] buf = new byte[65536];
			int n;
			while ((n = in.read(buf)) > 0)
				o.write(buf, 0, n);
			return true;
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't write " + uri + ": " + e);
			return false;
		}
	}

	// the name the person gave in Android's picker (for the copy's name)
	public static String cabbyNameOf(String uri) {
		CabbyActivity me = (CabbyActivity) mSingleton;
		if (me == null)
			return null;
		try (Cursor c = me.getContentResolver().query(Uri.parse(uri), new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
			if (c != null && c.moveToFirst())
				return c.getString(0);
		} catch (Exception e) {
		}
		return null;
	}

	public static String cabbyCopiedIn(String uri) {
		CabbyActivity me = (CabbyActivity) mSingleton;
		if (me == null || uri == null)
			return null;
		File dir = new File(me.getCacheDir(), "chosen/" + System.currentTimeMillis());
		return me.copied(Uri.parse(uri), dir);
	}

	// one opened or shared: a file's path, a web address, or a content://
	// file copied into dir (null if it couldn't be)
	private static void removeAll(File f) {
		File[] in = f.listFiles();
		if (in != null)
			for (File c : in)
				removeAll(c);
		f.delete();
	}

	private String copied(Uri uri, File dir) {
		if ("file".equals(uri.getScheme()))
			return uri.getPath();
		// (a file another Cabby app handed over (CabbyFiles: its address is
		// its path), that this one may read where it is: that path, so a
		// viewer sees the pictures beside it, in its own folder)
		if ("content".equals(uri.getScheme()) && uri.getAuthority() != null && uri.getAuthority().endsWith(".cabbyfiles")
				&& uri.getPath() != null) {
			File real = new File(uri.getPath());
			if (real.isFile() && real.canRead())
				return real.getPath();
		}
		// (a web address: itself, as a page on the home screen gives it)
		if ("http".equals(uri.getScheme()) || "https".equals(uri.getScheme()))
			return uri.toString();
		// (a text to write, from another app: sms:, smsto:, as it's given)
		if (uri.getScheme() != null && uri.getScheme().matches("sms|smsto|mms|mmsto|tel"))
			return uri.toString();
		String name = null;
		try (Cursor c = getContentResolver().query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
			if (c != null && c.moveToFirst())
				name = c.getString(0);
		} catch (Exception e) {
			// (no name given)
		}
		if (name == null || name.isEmpty())
			name = uri.getLastPathSegment() == null ? "opened" : uri.getLastPathSegment();
		name = name.replace('/', '_');
		dir.mkdirs();
		File out = new File(dir, name);
		try (InputStream in = getContentResolver().openInputStream(uri); OutputStream o = new FileOutputStream(out)) {
			byte[] buf = new byte[65536];
			int n;
			while ((n = in.read(buf)) > 0)
				o.write(buf, 0, n);
		} catch (Exception e) {
			return null;
		}
		return out.getAbsolutePath();
	}

	// a file opened while the program runs: it starts again with it (its
	// arguments are given once, as it starts)
	@Override
	protected void onNewIntent(Intent intent) {
		super.onNewIntent(intent);
		// (a ringing call's Answer, from its notification)
		CabbyInCall.opened(this, intent);
		// (a notification's tap or button: the program told)
		noticeChosen(intent);
		// (a home screen, Home pressed while it's shown: the program told,
		// as the Home key, to go back to its first page)
		if (Intent.ACTION_MAIN.equals(intent.getAction()) && intent.hasCategory(Intent.CATEGORY_HOME)) {
			onNativeKeyDown(KeyEvent.KEYCODE_MOVE_HOME);
			onNativeKeyUp(KeyEvent.KEYCODE_MOVE_HOME);
			return;
		}
		// (an alarm, while it runs: rung, and the program told)
		if (alarmGoesOff(intent))
			return;
		String[] paths = opened(intent);
		if (paths == null)
			return;
		String path = paths[0];
		// (a program that listens for what's opened while it runs: told,
		// not started again: desktop.next_opened)
		android.util.Log.i("cabby", "opened while running: " + path + (listening ? " (told)" : " (started again)"));
		if (listening) {
			for (String one : paths)
				cabbyOpened(one);
			return;
		}
		Intent again = new Intent(this, getClass());
		again.putExtra("org.cabby.opened_all", paths);
		again.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
		PendingIntent p = PendingIntent.getActivity(this, 7100, again,
							    PendingIntent.FLAG_CANCEL_CURRENT | PendingIntent.FLAG_IMMUTABLE);
		android.app.AlarmManager alarms = (android.app.AlarmManager) getSystemService(ALARM_SERVICE);
		if (alarms != null)
			alarms.set(android.app.AlarmManager.RTC, System.currentTimeMillis() + 400, p);
		finishAndRemoveTask();
		Runtime.getRuntime().exit(0);
	}

	@Override
	protected void onCreate(Bundle state) {
		try {
			String files = getFilesDir().getAbsolutePath();
			String cache = getCacheDir().getAbsolutePath();
			Os.setenv("HOME", files, true);
			Os.setenv("XDG_CONFIG_HOME", files + "/.config", true);
			Os.setenv("XDG_DATA_HOME", files + "/.local/share", true);
			Os.setenv("XDG_CACHE_HOME", cache, true);
			Os.setenv("TMPDIR", cache, true);
			// (what a desktop keeps in /run/user/<id>: Android has no /tmp either)
			Os.setenv("XDG_RUNTIME_DIR", cache, true);
			Os.setenv("CABBY_APP_NAME", getApplicationInfo().loadLabel(getPackageManager()).toString(), true);
			// (a program's test hooks, from what started it: am start -e
			// CABREAD_TELL 1; only names ending in _TELL or _PRINT, which say
			// what it does, so nothing else can be changed from outside)
			Bundle extras = getIntent() == null ? null : getIntent().getExtras();
			if (extras != null)
				for (String k : extras.keySet())
					if (k.matches("[A-Z][A-Z0-9_]*_(TELL|PRINT)") && extras.get(k) instanceof String)
						Os.setenv(k, extras.getString(k), true);
		} catch (Exception e) {
			// (none of these is needed to start)
		}
		super.onCreate(state);
		alarmGoesOff(getIntent());
		noticeChosen(getIntent());
		CabbyInCall.opened(this, getIntent());
		// (a file given to another app as file://, as desktop.open gives
		// one: allowed, as it was before Android 7)
		try {
			android.os.StrictMode.setVmPolicy(new android.os.StrictMode.VmPolicy.Builder().build());
		} catch (Exception e) {
			// (it opens through a content:// address, or not at all)
		}
		askForAllFiles();
		askForPictures();
		saidWhyItStopped();
	}

	// (a call going, or ringing: the window shown over the lock screen, and
	// the screen turned on for it; none, as usual)
	@Override
	protected void onResume() {
		super.onResume();
		if (Build.VERSION.SDK_INT >= 27) {
			boolean call = CabbyInCall.busy();
			setShowWhenLocked(call);
			setTurnScreenOn(call);
		}
	}

	// ---- why the app stopped last time (a panic: the runtime keeps what
	// it said in .cabby-last-panic), shown once as it's opened again, for
	// on a phone no one sees Android's log; and kept, beside, to send
	private void saidWhyItStopped() {
		try {
			File f = new File(getFilesDir(), ".cabby-last-panic");
			if (!f.exists())
				return;
			byte[] b = new byte[(int) Math.min(f.length(), 4000)];
			java.io.FileInputStream in = new java.io.FileInputStream(f);
			int n = in.read(b);
			in.close();
			f.renameTo(new File(getFilesDir(), ".cabby-panic-before"));
			final String said = n > 0 ? new String(b, 0, n, "UTF-8").trim() : "";
			final String name = getApplicationInfo().loadLabel(getPackageManager()).toString();
			new android.app.AlertDialog.Builder(this)
				.setTitle(name + " stopped last time")
				.setMessage(said + "\n\nCopy puts it on the clipboard, to send to whoever's fixing it.")
				.setPositiveButton("OK", null)
				.setNeutralButton("Copy", new android.content.DialogInterface.OnClickListener() {
					@Override
					public void onClick(android.content.DialogInterface d, int which) {
						android.content.ClipboardManager clip = (android.content.ClipboardManager) getSystemService(CLIPBOARD_SERVICE);
						if (clip != null)
							clip.setPrimaryClip(android.content.ClipData.newPlainText(name, said));
					}
				})
				.show();
		} catch (Exception e) {
			// (nothing said, then)
		}
	}

	// an app that opens pictures (--app-opens image/*): the phone's
	// pictures readable where they are (Android asks the person once), so
	// one opened from a file browser is seen in its own folder, with those
	// beside it
	private void askForPictures() {
		try {
			String want = Build.VERSION.SDK_INT >= 33 ? "android.permission.READ_MEDIA_IMAGES" : "android.permission.READ_EXTERNAL_STORAGE";
			String[] asked = getPackageManager().getPackageInfo(getPackageName(), android.content.pm.PackageManager.GET_PERMISSIONS).requestedPermissions;
			boolean listed = false;
			if (asked != null)
				for (String a : asked)
					listed |= want.equals(a);
			if (listed && checkSelfPermission(want) != android.content.pm.PackageManager.PERMISSION_GRANTED)
				requestPermissions(new String[] { want }, 7320);
		} catch (Exception e) {
			// (opened pictures are copied in, then)
		}
	}

	// --app-all-files: every file on the phone, for a file browser.
	// Android asks the person in its own settings, the first time (and
	// each time it starts till it's allowed).
	private void askForAllFiles() {
		try {
			android.content.pm.ApplicationInfo ai = getPackageManager().getApplicationInfo(getPackageName(), android.content.pm.PackageManager.GET_META_DATA);
			if (ai.metaData == null || !ai.metaData.getBoolean("org.cabby.all_files", false))
				return;
			if (Build.VERSION.SDK_INT >= 30) {
				if (!android.os.Environment.isExternalStorageManager()) {
					Intent ask = new Intent(android.provider.Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
								Uri.parse("package:" + getPackageName()));
					startActivity(ask);
				}
			} else if (checkSelfPermission("android.permission.READ_EXTERNAL_STORAGE") != PackageManager.PERMISSION_GRANTED) {
				requestPermissions(new String[] { "android.permission.READ_EXTERNAL_STORAGE", "android.permission.WRITE_EXTERNAL_STORAGE" }, 7002);
			}
		} catch (Exception e) {
			// (its own folder, then)
		}
	}

	// ---- notifications (desktop.notify, through the runtime's JNI):
	// shown in a channel of the app's own; the first time, Android asks
	// whether the app may (from Android 13)

	private static final String CHANNEL = "cabby";
	private static int lastNumber = 1000;
	private boolean asked;

	// ---- a notification's tap and buttons (desktop.notify_with): each
	// opens the app with which it was, kept here till the program asks
	// (desktop.next_action: cabbyNextAction)
	private static final java.util.ArrayDeque<String> noticeActions = new java.util.ArrayDeque<>();

	public static String cabbyNextAction() {
		synchronized (noticeActions) {
			String a = noticeActions.poll();
			return a == null ? "" : a;
		}
	}

	private static void noticeChosen(Intent i) {
		String a = i == null ? null : i.getStringExtra("org.cabby.notice");
		if (a == null)
			return;
		i.removeExtra("org.cabby.notice");
		synchronized (noticeActions) {
			noticeActions.add(a);
		}
	}

	public int cabbyNotify(String title, String body, int replaces, String actions) {
		try {
			NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
			if (nm == null)
				return 0;
			if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission("android.permission.POST_NOTIFICATIONS") != PackageManager.PERMISSION_GRANTED) {
				if (!asked) {
					asked = true;
					runOnUiThread(() -> requestPermissions(new String[] { "android.permission.POST_NOTIFICATIONS" }, 7001));
				}
				return 0;
			}
			if (nm.getNotificationChannel(CHANNEL) == null) {
				CharSequence name = getApplicationInfo().loadLabel(getPackageManager());
				nm.createNotificationChannel(new NotificationChannel(CHANNEL, name, NotificationManager.IMPORTANCE_DEFAULT));
			}
			int id = replaces > 0 ? replaces : ++lastNumber;
			Intent open = new Intent(this, CabbyActivity.class);
			open.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
			String[] parts = actions == null || actions.isEmpty() ? new String[0] : actions.split("\u001f");
			boolean hasDefault = false;
			for (int k = 0; k + 1 < parts.length; k += 2)
				hasDefault = hasDefault || parts[k].equals("default");
			if (hasDefault)
				open.putExtra("org.cabby.notice", id + "\tdefault");
			int flags = PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT;
			PendingIntent tap = PendingIntent.getActivity(this, id * 16, open, flags);
			Notification.Builder b = new Notification.Builder(this, CHANNEL)
				.setSmallIcon(getApplicationInfo().icon)
				.setContentTitle(title)
				.setContentText(body)
				.setStyle(new Notification.BigTextStyle().bigText(body))
				.setContentIntent(tap)
				.setAutoCancel(true);
			// (its buttons: each opens the app, told which; at most three, as Android shows)
			int shown = 0;
			for (int k = 0; k + 1 < parts.length && shown < 3; k += 2) {
				if (parts[k].equals("default"))
					continue;
				Intent act = new Intent(this, CabbyActivity.class);
				act.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
				act.putExtra("org.cabby.notice", id + "\t" + parts[k]);
				PendingIntent pi = PendingIntent.getActivity(this, id * 16 + 1 + shown, act, flags);
				b.addAction(new Notification.Action.Builder(null, parts[k + 1], pi).build());
				shown++;
			}
			nm.notify(id, b.build());
			return id;
		} catch (Exception e) {
			return 0;
		}
	}

	// ---- web pages (`use web` with `use gui`: CabbyWeb.java, through
	// runtime/webview_android.c's JNI)

	private CabbyWeb web;

	private synchronized CabbyWeb web() {
		if (web == null)
			web = new CabbyWeb(this);
		return web;
	}

	public int cabbyWebMake(boolean privateOne) {
		return web().make(privateOne);
	}

	public String cabbyWebCall(int id, String what, String a, String b, double n) {
		return web().call(id, what, a, b, n);
	}

	// (what a WebView says: the C side registers it, and queues it for the
	// program's thread)
	static native void cabbyWebEvent(int id, String what, String a, String b, double n);

	// (the window's own view given the keys back, when a page has them and
	// the program moves them elsewhere: the address bar, a text box)
	static void focusWindow() {
		if (mSurface != null)
			mSurface.requestFocus();
	}

	// a page with the keys: what the program's shortcuts are made of (Ctrl,
	// Alt or Meta held; Escape) goes to the program, as it does on a
	// computer before the page has them; the modifier keys themselves to
	// both, so neither thinks one's still held
	@Override
	public boolean dispatchKeyEvent(KeyEvent event) {
		if (web != null && web.pageHasFocus()) {
			int k = event.getKeyCode();
			boolean modifier = KeyEvent.isModifierKey(k);
			if (modifier) {
				handleKeyEvent(null, k, event, null);
				return super.dispatchKeyEvent(event);
			}
			if (event.isCtrlPressed() || event.isAltPressed() || event.isMetaPressed() || k == KeyEvent.KEYCODE_ESCAPE)
				return handleKeyEvent(null, k, event, null);
		}
		return super.dispatchKeyEvent(event);
	}

	@Override
	public void onRequestPermissionsResult(int code, String[] permissions, int[] results) {
		if (web != null && web.permissionAnswered(code))
			return;
		super.onRequestPermissionsResult(code, permissions, results);
	}

	// ---- use pdfs (CabbyPdf.java, through runtime/pdfs_android.h): found
	// from the activity's class, which any thread's JNI can reach

	// a file opened in the app Android chooses for its kind (or asks which,
	// if there's more than one, or none's chosen): handed over as a
	// content:// address it may read (CabbyFiles), with its kind. An .apk:
	// Android's package installer (once the person's allowed this app to
	// install apps, which Android asks about). False if no app opens it.
	// the files of that kind beside one in its folder, by name: up to Most
	// of them, the nearest first (not it)
	static java.util.List<String> beside(String path, String kind, int most) {
		java.util.ArrayList<String> out = new java.util.ArrayList<>();
		File me = new File(path);
		File[] all = me.getParentFile() != null ? me.getParentFile().listFiles() : null;
		if (all == null)
			return out;
		java.util.ArrayList<String> names = new java.util.ArrayList<>();
		for (File f : all) {
			String k = f.isFile() ? CabbyFiles.kind(f.getPath()) : null;
			if (k != null && k.startsWith(kind))
				names.add(f.getName());
		}
		// (and those still coming: named in its ".coming", as CabRider
		// fetches a network drive's photos behind the one opened; each is
		// lent now, and read as it comes)
		for (String n : CabbyFiles.coming(me.getParentFile())) {
			String k = CabbyFiles.kind(n);
			if (k != null && k.startsWith(kind) && !names.contains(n))
				names.add(n);
		}
		java.util.Collections.sort(names, String.CASE_INSENSITIVE_ORDER);
		int at = names.indexOf(me.getName());
		if (at < 0)
			return out;
		for (int d = 1; out.size() < most && (at - d >= 0 || at + d < names.size()); d++) {
			if (at + d < names.size())
				out.add(new File(me.getParentFile(), names.get(at + d)).getPath());
			if (at - d >= 0 && out.size() < most)
				out.add(new File(me.getParentFile(), names.get(at - d)).getPath());
		}
		return out;
	}

	// whether this app asked to install apps (--app-installer)
	boolean mayInstall() {
		try {
			String[] asked = getPackageManager().getPackageInfo(getPackageName(), PackageManager.GET_PERMISSIONS).requestedPermissions;
			if (asked != null)
				for (String p : asked)
					if ("android.permission.REQUEST_INSTALL_PACKAGES".equals(p))
						return true;
		} catch (Exception e) {
		}
		return false;
	}

	// an .apk handed to CabInstall, if it's on the phone: an app of its own
	// that may install apps, and does nothing else (an app from outside
	// the Play Store that sees every file and may install apps is what
	// Play Protect blocks). False if it isn't there.
	boolean toInstaller(String path) {
		try {
			Intent i = new Intent(Intent.ACTION_VIEW);
			i.setDataAndType(CabbyFiles.address(this, path), "application/vnd.android.package-archive");
			i.setPackage("org.cabby.cabinstall");
			i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
			startActivity(i);
			android.util.Log.i("cabby", "handed to CabInstall: " + path);
			return true;
		} catch (Exception e) {
			return false;
		}
	}

	// else its folder opened in the phone's own Files app, the .apk tapped
	// there: Samsung's My Files (at the folder), Android's Files, or
	// Google's Files. False if none opens.
	boolean filesAppAt(String path) {
		String dir = new File(path).getParent();
		if (dir == null)
			return false;
		try {
			Intent s = new Intent("samsung.myfiles.intent.action.LAUNCH_MY_FILES");
			s.setPackage("com.sec.android.app.myfiles");
			s.putExtra("samsung.myfiles.intent.extra.START_PATH", dir);
			s.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
			startActivity(s);
			android.util.Log.i("cabby", "opening " + dir + " in My Files, for " + path);
			return true;
		} catch (Exception e) {
		}
		String root = android.os.Environment.getExternalStorageDirectory().getPath();
		if ((dir + "/").startsWith(root + "/")) {
			String rel = dir.length() > root.length() ? dir.substring(root.length() + 1) : "";
			Uri u = android.provider.DocumentsContract.buildDocumentUri("com.android.externalstorage.documents", "primary:" + rel);
			for (String pkg : new String[] { "com.google.android.documentsui", "com.android.documentsui" }) {
				try {
					Intent i = new Intent(Intent.ACTION_VIEW);
					i.setDataAndType(u, android.provider.DocumentsContract.Document.MIME_TYPE_DIR);
					i.setPackage(pkg);
					i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
					startActivity(i);
					android.util.Log.i("cabby", "opening " + dir + " in " + pkg + ", for " + path);
					return true;
				} catch (Exception e) {
				}
			}
		}
		try {
			Intent g = getPackageManager().getLaunchIntentForPackage("com.google.android.apps.nbu.files");
			if (g != null) {
				g.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
				startActivity(g);
				return true;
			}
		} catch (Exception e) {
		}
		android.util.Log.i("cabby", "no Files app opens " + path + "'s folder");
		return false;
	}

	public boolean cabbyOpenFile(String path) {
		try {
			String kind = CabbyFiles.kind(path);
			// (an .apk: handed to CabInstall, or shown in the Files app, unless
			// this one may install apps itself)
			if ("application/vnd.android.package-archive".equals(kind) && !mayInstall()
					&& (toInstaller(path) || filesAppAt(path)))
				return true;
			Intent i = new Intent(Intent.ACTION_VIEW);
			Uri main = CabbyFiles.address(this, path);
			i.setDataAndType(main, kind != null ? kind : "*/*");
			i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
			// (a picture: those beside it in its folder lent too, so a
			// viewer can go through them: a Cabby app keeps them with it)
			if (kind != null && kind.startsWith("image/")) {
				java.util.List<String> near = beside(path, "image/", 1000);
				if (!near.isEmpty()) {
					android.content.ClipData clip = android.content.ClipData.newRawUri("", main);
					for (String n : near)
						clip.addItem(new android.content.ClipData.Item(CabbyFiles.address(this, n)));
					i.setClipData(clip);
				}
			}
			android.util.Log.i("cabby", "opening " + path + " as " + kind);
			startActivity(kind != null ? i : Intent.createChooser(i, null));
			return true;
		} catch (Exception e) {
			android.util.Log.i("cabby", "nothing opens " + path + ": " + e);
			return false;
		}
	}

	// a file handed to an app the person chooses, to send or keep (Android's
	// share sheet: an email, a message, Drive, the printer), as a content://
	// address it may read (CabbyFiles), with its kind. False if it can't be.
	public boolean cabbyShareFile(String path, String title) {
		try {
			String kind = CabbyFiles.kind(path);
			Uri u = CabbyFiles.address(this, path);
			Intent i = new Intent(Intent.ACTION_SEND);
			i.setType(kind != null ? kind : "application/octet-stream");
			i.putExtra(Intent.EXTRA_STREAM, u);
			if (title != null && title.length() > 0) {
				i.putExtra(Intent.EXTRA_SUBJECT, title);
				i.putExtra(Intent.EXTRA_TITLE, title);
			}
			i.setClipData(android.content.ClipData.newRawUri(title, u));
			i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
			Intent chooser = Intent.createChooser(i, title != null && title.length() > 0 ? title : null);
			chooser.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
			android.util.Log.i("cabby", "sharing " + path + " as " + kind);
			startActivity(chooser);
			return true;
		} catch (Exception e) {
			android.util.Log.i("cabby", "can't share " + path + ": " + e);
			return false;
		}
	}

	// a picture read by Android (images, on a phone): at a fraction of its
	// size when a little one's wanted (want 0, 0: whole), as [width,
	// height, then each pixel as ARGB]; null if it can't be read
	public static int[] cabbyDecodeImage(String path, int wantW, int wantH) {
		try {
			android.graphics.BitmapFactory.Options o = new android.graphics.BitmapFactory.Options();
			o.inJustDecodeBounds = true;
			android.graphics.BitmapFactory.decodeFile(path, o);
			if (o.outWidth <= 0 || o.outHeight <= 0)
				return null;
			int sample = 1;
			if (wantW > 0 && wantH > 0)
				while (o.outWidth / (sample * 2) >= wantW && o.outHeight / (sample * 2) >= wantH)
					sample *= 2;
			android.graphics.BitmapFactory.Options r = new android.graphics.BitmapFactory.Options();
			r.inSampleSize = sample;
			r.inPreferredConfig = android.graphics.Bitmap.Config.ARGB_8888;
			android.graphics.Bitmap b = android.graphics.BitmapFactory.decodeFile(path, r);
			if (b == null)
				return null;
			int w = b.getWidth(), h = b.getHeight();
			if ((long) w * h > 40000000L) {
				b.recycle();
				return null;
			}
			int[] out = new int[w * h + 2];
			out[0] = w;
			out[1] = h;
			b.getPixels(out, 2, w, 0, 0, w, h);
			b.recycle();
			return out;
		} catch (Throwable e) {
			android.util.Log.i("cabby", "can't read the picture " + path + ": " + e);
			return null;
		}
	}

	public static int cabbyPdfOpen(String path) { return CabbyPdf.open(path); }
	public static String cabbyPdfProblem() { return CabbyPdf.problem; }
	public static void cabbyPdfClose(int id) { CabbyPdf.close(id); }
	public static int cabbyPdfPages(int id) { return CabbyPdf.pages(id); }
	public static float[] cabbyPdfSizes(int id) { return CabbyPdf.sizes(id); }
	public static int[] cabbyPdfDraw(int id, int page, int w, int h) { return CabbyPdf.draw(id, page, w, h); }
	public static String cabbyPdfText(int id, int page) { return CabbyPdf.text(id, page); }
	public static String cabbyPdfFind(int id, int page, String words) { return CabbyPdf.find(id, page, words); }
	public static String cabbyPdfLinks(int id, int page) { return CabbyPdf.links(id, page); }

	public static int cabbyVideoOpen(String path) { return CabbyVideo.open(path); }
	public static String cabbyVideoProblem() { return CabbyVideo.problem; }
	public static void cabbyVideoClose(int id) { CabbyVideo.close(id); }
	public static float[] cabbyVideoFacts(int id) { return CabbyVideo.facts(id); }
	public static String cabbyVideoText(int id, int what) { return CabbyVideo.text(id, what); }
	public static int[] cabbyVideoPicture(int id, float seconds, int w, int h) { return CabbyVideo.picture(id, seconds, w, h); }

	// ---- a page on the home screen (desktop.add_to_home): a shortcut
	// pinned there, which opens the app with its address

	public boolean cabbyAddToHome(String name, String address, String icon) {
		try {
			android.content.pm.ShortcutManager sm = getSystemService(android.content.pm.ShortcutManager.class);
			if (sm == null || !sm.isRequestPinShortcutSupported())
				return false;
			Intent open = new Intent(Intent.ACTION_VIEW, Uri.parse(address));
			open.setClass(this, getClass());
			android.graphics.drawable.Icon pic = null;
			if (icon != null && !icon.isEmpty()) {
				android.graphics.Bitmap b = android.graphics.BitmapFactory.decodeFile(icon);
				if (b != null)
					pic = android.graphics.drawable.Icon.createWithBitmap(b);
			}
			if (pic == null)
				pic = android.graphics.drawable.Icon.createWithResource(this, getApplicationInfo().icon);
			android.content.pm.ShortcutInfo info = new android.content.pm.ShortcutInfo.Builder(this, "page-" + Integer.toHexString(address.hashCode()))
				.setShortLabel(name.isEmpty() ? address : name)
				.setIcon(pic)
				.setIntent(open)
				.build();
			return sm.requestPinShortcut(info, null);
		} catch (Exception e) {
			return false;
		}
	}

	// ---- alarms (desktop.set_alarm): Android's alarm clock, its alarm
	// shown in the status bar; at its time CabbyAlarm rings it (a
	// notification with the alarm tone, opening the app over the lock
	// screen), till the program stops it, or ten minutes go by. Those set
	// are kept in the app's preferences, as Android forgets them when the
	// phone starts again... and the app sets them again as it starts.

	static final String ALARM = "org.cabby.ALARM";
	private static volatile String ringing = "";

	private android.content.SharedPreferences alarmsKept() {
		return getSharedPreferences("cabby-alarms", MODE_PRIVATE);
	}

	// (at its time it goes to CabbyAlarm, which rings it: an app can't
	// open itself from the background, but an alarm's notification can)
	private PendingIntent alarmIntent(String id, String title, int flags) {
		Intent at = new Intent(this, CabbyAlarm.class);
		at.setAction(ALARM);
		at.setData(Uri.parse("cabby-alarm:" + Uri.encode(id)));
		at.putExtra("id", id);
		at.putExtra("title", title);
		return PendingIntent.getBroadcast(this, id.hashCode(), at, flags | PendingIntent.FLAG_IMMUTABLE);
	}

	// (CabbyAlarm: one going off, while the program runs)
	static void alarmRang(String id) {
		ringing = id;
	}

	public boolean cabbySetAlarm(String id, long at, String title) {
		try {
			android.app.AlarmManager am = (android.app.AlarmManager) getSystemService(ALARM_SERVICE);
			if (am == null)
				return false;
			if (Build.VERSION.SDK_INT >= 31 && !am.canScheduleExactAlarms())
				return false;
			// (it rings as a notification: Android 13 and later ask first)
			if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission("android.permission.POST_NOTIFICATIONS") != PackageManager.PERMISSION_GRANTED && !asked) {
				asked = true;
				runOnUiThread(() -> requestPermissions(new String[] { "android.permission.POST_NOTIFICATIONS" }, 7001));
			}
			Intent show = new Intent(this, getClass());
			PendingIntent shown = PendingIntent.getActivity(this, 7200, show, PendingIntent.FLAG_IMMUTABLE);
			am.setAlarmClock(new android.app.AlarmManager.AlarmClockInfo(at, shown),
					 alarmIntent(id, title, PendingIntent.FLAG_UPDATE_CURRENT));
			alarmsKept().edit().putString(id, at + "\t" + title).apply();
			return true;
		} catch (Exception e) {
			android.util.Log.w("cabby", "alarm not set: " + e);
			return false;
		}
	}

	public boolean cabbyCancelAlarm(String id) {
		try {
			android.app.AlarmManager am = (android.app.AlarmManager) getSystemService(ALARM_SERVICE);
			PendingIntent p = alarmIntent(id, "", PendingIntent.FLAG_NO_CREATE);
			if (am != null && p != null)
				am.cancel(p);
			boolean had = alarmsKept().contains(id);
			alarmsKept().edit().remove(id).apply();
			return had || p != null;
		} catch (Exception e) {
			return false;
		}
	}

	// "id<TAB>at" a line each (at in seconds), those still to ring
	public String cabbyAlarms() {
		StringBuilder out = new StringBuilder();
		long now = System.currentTimeMillis();
		for (java.util.Map.Entry<String, ?> e : alarmsKept().getAll().entrySet()) {
			String v = String.valueOf(e.getValue());
			int tab = v.indexOf('\t');
			long at = 0;
			try {
				at = Long.parseLong(tab > 0 ? v.substring(0, tab) : v);
			} catch (NumberFormatException x) {
				continue;
			}
			if (at < now - 60000)
				continue;
			out.append(e.getKey().replace('\t', ' ')).append('\t').append(at / 1000).append('\n');
		}
		return out.toString();
	}

	public String cabbyAlarmRinging() {
		String r = ringing;
		ringing = "";
		return r;
	}

	public String cabbyStopAlarm() {
		NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
		if (nm != null && CabbyAlarm.shown != 0)
			nm.cancel(CabbyAlarm.shown);
		CabbyAlarm.shown = 0;
		return "";
	}

	// an intent that's an alarm going off: the tone, over the lock screen,
	// and the program told (desktop.alarm_ringing)
	private boolean alarmGoesOff(Intent intent) {
		if (intent == null || !ALARM.equals(intent.getAction()))
			return false;
		String id = intent.getStringExtra("id");
		if (id == null)
			return false;
		android.util.Log.i("cabby", "alarm: " + id);
		ringing = id;
		if (Build.VERSION.SDK_INT >= 27) {
			setShowWhenLocked(true);
			setTurnScreenOn(true);
		} else {
			getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_SHOW_WHEN_LOCKED
					     | android.view.WindowManager.LayoutParams.FLAG_TURN_SCREEN_ON);
		}
		getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
		// (its tone is the notification's, ringing till desktop.stop_alarm)
		int notice = intent.getIntExtra("notice", 0);
		if (notice != 0)
			CabbyAlarm.shown = notice;
		return true;
	}

	// ---- what's opened while the program runs (desktop.next_opened):
	// listened for once it's asked; the C side registers cabbyOpened

	private static volatile boolean listening;

	public static void cabbyListenOpened() {
		listening = true;
	}

	static native void cabbyOpened(String what);

	// ---- the phone's own lock, asked for (secrets.begin_login_check: on a
	// phone there's no login password to check, so its lock screen asks,
	// a fingerprint, face, PIN, pattern or password, as it's set up). The
	// answer: -1 still asking, 1 it's them, 0 not (or put away)

	private static volatile int lockAnswer = 0;
	private static final int LOCK_ASKED = 7731;

	public static boolean cabbyAskLock(final String title) {
		final CabbyActivity me = (CabbyActivity) mSingleton;
		if (me == null)
			return false;
		final KeyguardManager km = (KeyguardManager) me.getSystemService(KEYGUARD_SERVICE);
		if (km == null)
			return false;
		// (no lock set: nothing to ask, and nothing kept from whoever has it)
		if (!km.isDeviceSecure()) {
			lockAnswer = 1;
			return true;
		}
		lockAnswer = -1;
		me.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				try {
					if (Build.VERSION.SDK_INT >= 30) {
						BiometricPrompt p = new BiometricPrompt.Builder(me).setTitle(title)
							.setAllowedAuthenticators(BiometricManager.Authenticators.BIOMETRIC_WEAK
								| BiometricManager.Authenticators.DEVICE_CREDENTIAL)
							.build();
						p.authenticate(new CancellationSignal(), me.getMainExecutor(),
							new BiometricPrompt.AuthenticationCallback() {
								@Override
								public void onAuthenticationSucceeded(BiometricPrompt.AuthenticationResult r) {
									lockAnswer = 1;
								}

								// (a finger not known: it asks again; put away, or too many: no)
								@Override
								public void onAuthenticationError(int code, CharSequence said) {
									lockAnswer = 0;
								}
							});
					} else {
						Intent i = km.createConfirmDeviceCredentialIntent(title, null);
						if (i == null)
							lockAnswer = 1;
						else
							me.startActivityForResult(i, LOCK_ASKED);
					}
				} catch (Exception e) {
					lockAnswer = 0;
				}
			}
		});
		return true;
	}

	// ---- what a home screen asks of the phone (desktop.apps and the
	// rest): CabbyPhone answers

	public static String cabbyPhone(String what, String arg) {
		Activity a = mSingleton;
		return a == null ? "" : CabbyPhone.ask(a, what, arg == null ? "" : arg);
	}

	public static int cabbyLockAnswer() {
		return lockAnswer;
	}

	@Override
	protected void onActivityResult(int request, int result, Intent data) {
		if (request == LOCK_ASKED) {
			lockAnswer = result == RESULT_OK ? 1 : 0;
			return;
		}
		super.onActivityResult(request, result, data);
	}

	// ---- the keyboard's own copy of what's typed, emptied (gui's
	// canvas.fresh_typing): SDL's keyboard bridge keeps one for the whole
	// window and sends what changes in it, so a canvas drawing several
	// boxes, moving from one to the next, had the last box's text replayed
	// into it by the keyboard's suggestions and corrections. Restarted, the
	// keyboard starts on an empty one.
	// (and the kind of keyboard, for what's typed into next: a password's,
	// with no suggestions or capitals; 0 leaves it as it is)
	public static void cabbyFreshTyping(final int inputType) {
		if (mSingleton == null)
			return;
		mSingleton.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				if (mTextEdit == null)
					return;
				if (inputType != 0)
					mTextEdit.setInputType(inputType);
				android.view.inputmethod.InputMethodManager imm = (android.view.inputmethod.InputMethodManager)
					mSingleton.getSystemService(android.content.Context.INPUT_METHOD_SERVICE);
				if (imm != null)
					imm.restartInput(mTextEdit);
			}
		});
	}
}
