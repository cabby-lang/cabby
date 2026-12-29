// CabbyLink -- a phone's texts and calls, reached from a computer on the
// same Wi-Fi (the link library: CabMessage and CabCall on the desktop).
//
// A service of its own, in the foreground (its notification: "Linked to
// your computer"), so Android keeps it while the app's closed. It listens
// on the Wi-Fi (port 47913), and answers only computers on the same
// network (a private address), and only those that know its key.
//
// Linking: the phone shows its address and a code (nine digits), and the
// computer's asked for them. It asks "PAIR <its name>"; the phone, while
// it's linking (five minutes), answers with its key, locked with the code
// (secrets.lock's form: PBKDF2-HMAC-SHA256, AES-256-GCM), which the
// computer unlocks with the code typed. From then on each request is a
// line locked with the key (secrets.lock_with_key's form: "CBK1", a nonce,
// AES-256-GCM), its time, a number, what's asked and what with, a tab
// between; and each answer the number and what it is, locked the same.
// What may be asked is only the texts', the calls', the contacts' and
// their photos: nothing else on the phone.

package org.cabby.app;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ServiceInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.IBinder;
import android.telephony.PhoneStateListener;
import android.telephony.TelephonyManager;
import android.util.Base64;
import java.io.BufferedReader;
import java.io.File;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.net.ServerSocket;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.Collections;
import javax.crypto.Cipher;
import javax.crypto.SecretKeyFactory;
import javax.crypto.spec.GCMParameterSpec;
import javax.crypto.spec.PBEKeySpec;
import javax.crypto.spec.SecretKeySpec;

public class CabbyLink extends Service {
	static final int PORT = 47913;
	static final String CHANNEL = "cabby-link";
	static volatile boolean running;
	static volatile String ringing = "";     // the number ringing now ("": none)
	static volatile long ringingSince;
	private ServerSocket server;
	private PhoneStateListener listener;

	// ---- its state: the key, the computer linked, and a linking's code

	static SharedPreferences prefs(Context c) {
		return c.getSharedPreferences("cabby-link", Context.MODE_PRIVATE);
	}

	// what the app asks (the link library, on the phone): "link start",
	// "link stop", "link state" ("on" or "off", the address, the code
	// while linking, the computer linked), "link pair" (a new code, for
	// five minutes), "link forget"
	static String ask(Context c, String what, String arg) {
		SharedPreferences p = prefs(c);
		switch (what) {
		case "link start": {
			// (the calls: their list, a call ringing, and calls made, once
			// the person allows them; the texts the app asked for itself)
			if (c instanceof android.app.Activity && Build.VERSION.SDK_INT >= 23) {
				java.util.ArrayList<String> want = new java.util.ArrayList<>();
				for (String perm : new String[] { "android.permission.READ_PHONE_STATE", "android.permission.READ_CALL_LOG",
						"android.permission.CALL_PHONE", "android.permission.READ_CONTACTS",
						"android.permission.POST_NOTIFICATIONS" })
					if (c.checkSelfPermission(perm) != android.content.pm.PackageManager.PERMISSION_GRANTED)
						want.add(perm);
				if (!want.isEmpty())
					((android.app.Activity) c).requestPermissions(want.toArray(new String[0]), 4792);
			}
			Intent i = new Intent(c, CabbyLink.class);
			if (Build.VERSION.SDK_INT >= 26)
				c.startForegroundService(i);
			else
				c.startService(i);
			p.edit().putBoolean("on", true).apply();
			return "1";
		}
		case "link stop":
			c.stopService(new Intent(c, CabbyLink.class));
			p.edit().putBoolean("on", false).apply();
			return "1";
		case "link pair": {
			// (nine digits; a new key, so a computer linked before is let go)
			SecureRandom r = new SecureRandom();
			StringBuilder code = new StringBuilder();
			for (int i = 0; i < 9; i++)
				code.append(r.nextInt(10));
			byte[] key = new byte[32];
			r.nextBytes(key);
			p.edit().putString("code", code.toString()).putLong("until", System.currentTimeMillis() + 300000)
				.putString("pending", Base64.encodeToString(key, Base64.NO_WRAP)).apply();
			return code.toString();
		}
		case "link forget":
			p.edit().remove("key").remove("computer").remove("code").remove("pending").apply();
			return "1";
		case "link state": {
			boolean linking = p.getLong("until", 0) > System.currentTimeMillis() && p.getString("code", "").length() > 0;
			return (running ? "on" : "off") + "\t" + address() + "\t" + (linking ? p.getString("code", "") : "") + "\t"
				+ p.getString("computer", "");
		}
		}
		return "";
	}

	// the phone's address on the Wi-Fi ("": none)
	static String address() {
		try {
			for (NetworkInterface n : Collections.list(NetworkInterface.getNetworkInterfaces())) {
				if (!n.isUp() || n.isLoopback())
					continue;
				for (InetAddress a : Collections.list(n.getInetAddresses()))
					if (a instanceof Inet4Address && a.isSiteLocalAddress())
						return a.getHostAddress();
			}
		} catch (Exception e) {
		}
		return "";
	}

	@Override
	public IBinder onBind(Intent i) {
		return null;
	}

	@Override
	public int onStartCommand(Intent intent, int flags, int id) {
		NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
		if (Build.VERSION.SDK_INT >= 26 && nm.getNotificationChannel(CHANNEL) == null)
			nm.createNotificationChannel(new NotificationChannel(CHANNEL, "Linked to your computer", NotificationManager.IMPORTANCE_LOW));
		Intent open = getPackageManager().getLaunchIntentForPackage(getPackageName());
		PendingIntent tap = open != null ? PendingIntent.getActivity(this, 0, open, PendingIntent.FLAG_IMMUTABLE) : null;
		Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(this, CHANNEL) : new Notification.Builder(this);
		b.setContentTitle("Linked to your computer").setContentText("Your texts and calls, on your computer, over the Wi-Fi")
			.setSmallIcon(getApplicationInfo().icon).setOngoing(true);
		if (tap != null)
			b.setContentIntent(tap);
		if (Build.VERSION.SDK_INT >= 34)
			startForeground(4791, b.build(), ServiceInfo.FOREGROUND_SERVICE_TYPE_REMOTE_MESSAGING);
		else
			startForeground(4791, b.build());
		if (!running)
			begin();
		return START_STICKY;
	}

	private void begin() {
		running = true;
		watchCalls();
		new Thread(new Runnable() {
			public void run() {
				try {
					server = new ServerSocket(PORT);
					while (running) {
						final Socket s = server.accept();
						new Thread(new Runnable() {
							public void run() {
								serve(s);
							}
						}, "cabby-link-one").start();
					}
				} catch (Exception e) {
					android.util.Log.i("cabby", "link: " + e);
				}
			}
		}, "cabby-link").start();
	}

	@Override
	public void onDestroy() {
		running = false;
		try {
			if (server != null)
				server.close();
		} catch (Exception e) {
		}
		if (listener != null) {
			TelephonyManager tm = (TelephonyManager) getSystemService(Context.TELEPHONY_SERVICE);
			tm.listen(listener, PhoneStateListener.LISTEN_NONE);
		}
		super.onDestroy();
	}

	// (the phone ringing: its number, for the computer to show)
	@SuppressWarnings("deprecation")
	private void watchCalls() {
		if (checkSelfPermission("android.permission.READ_PHONE_STATE") != android.content.pm.PackageManager.PERMISSION_GRANTED)
			return;
		try {
			TelephonyManager tm = (TelephonyManager) getSystemService(Context.TELEPHONY_SERVICE);
			listener = new PhoneStateListener() {
				@Override
				public void onCallStateChanged(int state, String number) {
					if (state == TelephonyManager.CALL_STATE_RINGING) {
						ringing = number == null || number.isEmpty() ? "?" : number;
						ringingSince = System.currentTimeMillis();
					} else {
						ringing = "";
					}
				}
			};
			tm.listen(listener, PhoneStateListener.LISTEN_CALL_STATE);
		} catch (Exception e) {
			android.util.Log.i("cabby", "link: no calls: " + e);
		}
	}

	// ---- a computer connected

	private void serve(Socket s) {
		try {
			InetAddress from = s.getInetAddress();
			// (only the same network's: a private address)
			if (!(from.isSiteLocalAddress() || from.isLinkLocalAddress() || from.isLoopbackAddress())) {
				s.close();
				return;
			}
			s.setSoTimeout(120000);
			BufferedReader in = new BufferedReader(new InputStreamReader(s.getInputStream(), StandardCharsets.UTF_8));
			OutputStream out = s.getOutputStream();
			SharedPreferences p = prefs(this);
			String line;
			while ((line = in.readLine()) != null) {
				String reply;
				if (line.startsWith("PAIR ")) {
					reply = pair(p, line.substring(5).trim());
				} else {
					reply = answer(p, line.trim());
				}
				out.write((reply + "\n").getBytes(StandardCharsets.UTF_8));
				out.flush();
			}
		} catch (Exception e) {
		} finally {
			try {
				s.close();
			} catch (Exception e) {
			}
		}
	}

	// "KEY <the key, locked with the code>", while linking; "NO" if not
	private String pair(SharedPreferences p, String computer) {
		String code = p.getString("code", "");
		String pending = p.getString("pending", "");
		if (code.isEmpty() || pending.isEmpty() || p.getLong("until", 0) < System.currentTimeMillis())
			return "NO";
		p.edit().putString("asked", computer).apply();
		return "KEY " + lockPassword(pending, code);
	}

	// a request, unlocked, answered, and the answer locked ("NO": it
	// couldn't be unlocked, or it's too old)
	private String answer(SharedPreferences p, String locked) {
		String key = p.getString("key", "");
		String got = key.isEmpty() ? null : unlockKey(locked, key);
		// (the first from a computer linking: the key it was given, now
		// its own, and the linking done)
		boolean first = false;
		if (got == null && !p.getString("pending", "").isEmpty()) {
			got = unlockKey(locked, p.getString("pending", ""));
			if (got != null) {
				key = p.getString("pending", "");
				first = true;
			}
		}
		if (got == null)
			return "NO";
		String[] f = got.split("\t", 4);
		if (f.length < 3)
			return "NO";
		try {
			long when = Long.parseLong(f[0]);
			if (Math.abs(System.currentTimeMillis() / 1000 - when) > 300)
				return "NO";
		} catch (NumberFormatException e) {
			return "NO";
		}
		if (first)
			p.edit().putString("key", key).putString("computer", p.getString("asked", "a computer")).remove("pending")
				.remove("code").remove("until").apply();
		String result = dispatch(f[2], f.length > 3 ? f[3] : "");
		return lockKey(f[1] + "\t" + (result == null ? "" : result), key);
	}

	// what may be asked: the texts', the calls', the contacts', their photos
	private String dispatch(String what, String arg) {
		try {
			if (what.equals("link name"))
				return Build.MANUFACTURER + " " + Build.MODEL;
			if (what.equals("calls ringing")) {
				String r = ringing;
				return r.isEmpty() ? "" : r + "\t" + CabbyMessages.nameOf(this, r);
			}
			if (what.equals("file")) {
				// (a contact's photo, kept in the app's own cache)
				File f = new File(arg).getCanonicalFile();
				if (!f.getPath().startsWith(getCacheDir().getCanonicalPath() + "/") || !f.isFile() || f.length() > 4000000)
					return "";
				return Base64.encodeToString(java.nio.file.Files.readAllBytes(f.toPath()), Base64.NO_WRAP);
			}
			if (what.startsWith("sms "))
				return CabbyMessages.serve(this, what, arg);
			if (what.startsWith("calls "))
				return CabbyCalls.serve(this, what, arg);
			// (a call on the phone, answered, declined or hung up from the
			// computer: the phone's own call app's, if it's this one)
			if (what.startsWith("incall "))
				return CabbyInCall.ask(this, what, arg);
		} catch (Exception e) {
			android.util.Log.i("cabby", "link: " + what + ": " + e);
		}
		return "";
	}

	// ---- locking, as Cabby's secrets library does

	private static final SecureRandom RANDOM = new SecureRandom();

	static String lockKey(String text, String keyText) {
		try {
			byte[] key = Base64.decode(keyText, Base64.DEFAULT);
			byte[] nonce = new byte[12];
			RANDOM.nextBytes(nonce);
			Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
			c.init(Cipher.ENCRYPT_MODE, new SecretKeySpec(key, "AES"), new GCMParameterSpec(128, nonce));
			byte[] sealed = c.doFinal(text.getBytes(StandardCharsets.UTF_8));
			byte[] out = new byte[4 + 12 + sealed.length];
			System.arraycopy("CBK1".getBytes(StandardCharsets.US_ASCII), 0, out, 0, 4);
			System.arraycopy(nonce, 0, out, 4, 12);
			System.arraycopy(sealed, 0, out, 16, sealed.length);
			return Base64.encodeToString(out, Base64.NO_WRAP);
		} catch (Exception e) {
			return "";
		}
	}

	static String unlockKey(String locked, String keyText) {
		try {
			byte[] in = Base64.decode(locked, Base64.DEFAULT);
			if (in.length < 32 || in[0] != 'C' || in[1] != 'B' || in[2] != 'K' || in[3] != '1')
				return null;
			byte[] key = Base64.decode(keyText, Base64.DEFAULT);
			Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
			c.init(Cipher.DECRYPT_MODE, new SecretKeySpec(key, "AES"), new GCMParameterSpec(128, in, 4, 12));
			return new String(c.doFinal(in, 16, in.length - 16), StandardCharsets.UTF_8);
		} catch (Exception e) {
			return null;
		}
	}

	// secrets.lock's form: "CBY1", a salt, a nonce, it, GCM's tag; the key
	// from the password by PBKDF2-HMAC-SHA256, 200,000 rounds
	static String lockPassword(String text, String password) {
		try {
			byte[] salt = new byte[16], nonce = new byte[12];
			RANDOM.nextBytes(salt);
			RANDOM.nextBytes(nonce);
			SecretKeyFactory f = SecretKeyFactory.getInstance("PBKDF2WithHmacSHA256");
			byte[] key = f.generateSecret(new PBEKeySpec(password.toCharArray(), salt, 200000, 256)).getEncoded();
			Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
			c.init(Cipher.ENCRYPT_MODE, new SecretKeySpec(key, "AES"), new GCMParameterSpec(128, nonce));
			byte[] sealed = c.doFinal(text.getBytes(StandardCharsets.UTF_8));
			byte[] out = new byte[4 + 16 + 12 + sealed.length];
			System.arraycopy("CBY1".getBytes(StandardCharsets.US_ASCII), 0, out, 0, 4);
			System.arraycopy(salt, 0, out, 4, 16);
			System.arraycopy(nonce, 0, out, 20, 12);
			System.arraycopy(sealed, 0, out, 32, sealed.length);
			return Base64.encodeToString(out, Base64.NO_WRAP);
		} catch (Exception e) {
			return "";
		}
	}
}
