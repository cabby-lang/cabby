package org.cabby.app;

// The phone's text messages (the messages library): its conversations, a
// conversation's messages, those found by their words, a text sent, and
// the contacts' names and photos. Asked by a word through
// CabbyActivity.cabbyPhone, answered in lines of fields between tabs.
//
// Any app may read the phone's texts and send them once the person allows
// it (READ_SMS, SEND_SMS, READ_CONTACTS); only the phone's default
// messages app receives them first and saves them, so this one reads them
// from the phone's own store, and its own sent texts are saved there by
// Android.

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.ContentObserver;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.provider.ContactsContract;
import android.telephony.SmsManager;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;

class CabbyMessages {
	private static final Uri SMS = Uri.parse("content://sms");
	private static final String[] NEEDS = { "android.permission.READ_SMS", "android.permission.SEND_SMS",
		"android.permission.READ_CONTACTS" };
	private static volatile long changes;
	private static boolean watching;
	// (a number's contact: "name<TAB>photo", looked up once)
	private static final HashMap<String, String> known = new HashMap<>();

	static String ask(Activity a, String what, String arg) {
		switch (what) {
		case "sms allowed": return allowed(a) ? "1" : "0";
		case "sms ask": return askFor(a);
		case "sms changed": watch(a); return String.valueOf(changes);
		case "sms conversations": return allowed(a) ? conversations(a) : "";
		case "sms thread": return allowed(a) ? thread(a, arg) : "";
		case "sms search": return allowed(a) ? search(a, arg) : "";
		case "sms send": return send(a, arg);
		case "sms contacts": return contacts(a);
		case "sms read": return markRead(a, arg);
		case "sms delete": return delete(a, "_id = ?", arg);
		case "sms delete thread": return delete(a, "thread_id = ?", arg);
		}
		return "";
	}

	// the same, asked by a computer linked to the phone (CabbyLink): what
	// it may ask, with no window to ask the person from
	static String serve(Context c, String what, String arg) {
		switch (what) {
		case "sms allowed": return allowed(c) ? "1" : "0";
		case "sms changed": watch(c); return String.valueOf(changes);
		case "sms conversations": return allowed(c) ? conversations(c) : "";
		case "sms thread": return allowed(c) ? thread(c, arg) : "";
		case "sms search": return allowed(c) ? search(c, arg) : "";
		case "sms send": return send(c, arg);
		case "sms contacts": return contacts(c);
		case "sms read": return markRead(c, arg);
		}
		return "";
	}

	private static boolean allowed(Context c) {
		for (String p : NEEDS)
			if (c.checkSelfPermission(p) != PackageManager.PERMISSION_GRANTED)
				return false;
		return true;
	}

	private static String askFor(final Activity a) {
		if (allowed(a))
			return "1";
		a.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				a.requestPermissions(NEEDS, 7300);
			}
		});
		return "0";
	}

	// (the store watched: a number that goes up when a text comes or goes)
	private static void watch(Context a) {
		if (watching || !allowed(a))
			return;
		watching = true;
		a.getContentResolver().registerContentObserver(SMS, true, new ContentObserver(new Handler(Looper.getMainLooper())) {
			@Override
			public void onChange(boolean self) {
				changes++;
			}
		});
	}

	private static String clean(String s) {
		return s == null ? "" : s.replace('\t', ' ').replace('\n', '\u001e').replace('\r', ' ');
	}

	// a number's contact: its name ("" if none) and its photo, as a PNG in
	// the cache ("" if none)
	private static String contact(Context c, String number) {
		if (number == null || number.isEmpty())
			return "\t";
		String had = known.get(number);
		if (had != null)
			return had;
		String name = "", photo = "";
		if (c.checkSelfPermission("android.permission.READ_CONTACTS") == PackageManager.PERMISSION_GRANTED) {
			Uri u = Uri.withAppendedPath(ContactsContract.PhoneLookup.CONTENT_FILTER_URI, Uri.encode(number));
			try (Cursor k = c.getContentResolver().query(u, new String[] { ContactsContract.PhoneLookup.DISPLAY_NAME,
					ContactsContract.PhoneLookup._ID, ContactsContract.PhoneLookup.PHOTO_THUMBNAIL_URI }, null, null, null)) {
				if (k != null && k.moveToFirst()) {
					name = clean(k.getString(0));
					// (its photo read only if it has one: asked of every
					// contact, each without one was a slow look for nothing)
					photo = k.getString(2) != null ? photo(c, k.getLong(1)) : "";
				}
			} catch (Exception e) {
			}
		}
		String out = name + "\t" + photo;
		known.put(number, out);
		return out;
	}

	static String photo(Context c, long id) {
		File dir = new File(c.getCacheDir(), "contact-photos");
		dir.mkdirs();
		File f = new File(dir, id + ".png");
		if (f.exists())
			return f.getPath();
		Uri person = Uri.withAppendedPath(ContactsContract.Contacts.CONTENT_URI, String.valueOf(id));
		try (InputStream in = ContactsContract.Contacts.openContactPhotoInputStream(c.getContentResolver(), person, true)) {
			if (in == null)
				return "";
			Bitmap b = BitmapFactory.decodeStream(in);
			if (b == null)
				return "";
			try (FileOutputStream o = new FileOutputStream(f)) {
				b.compress(Bitmap.CompressFormat.PNG, 100, o);
			}
			return f.getPath();
		} catch (Exception e) {
			return "";
		}
	}

	// "thread<TAB>number<TAB>name<TAB>photo<TAB>last words<TAB>when<TAB>unread
	// <TAB>1 if the last was mine", newest first
	private static String conversations(Context c) {
		ContentResolver r = c.getContentResolver();
		HashMap<Long, int[]> unread = new HashMap<>();
		try (Cursor k = r.query(SMS, new String[] { "thread_id" }, "read = 0 AND type = 1", null, null)) {
			while (k != null && k.moveToNext()) {
				int[] n = unread.get(k.getLong(0));
				if (n == null)
					unread.put(k.getLong(0), n = new int[1]);
				n[0]++;
			}
		} catch (Exception e) {
		}
		// (each conversation's newest text, as the phone keeps them: quick,
		// however many texts there are; else every text, newest first, the
		// first of each conversation kept: slow with thousands)
		String quick = newest(c, unread);
		if (quick != null)
			return quick;
		StringBuilder out = new StringBuilder();
		HashSet<Long> seen = new HashSet<>();
		try (Cursor k = r.query(SMS, new String[] { "thread_id", "address", "body", "date", "type" }, null, null, "date DESC")) {
			while (k != null && k.moveToNext()) {
				long t = k.getLong(0);
				if (!seen.add(t))
					continue;
				String number = k.getString(1);
				int[] n = unread.get(t);
				out.append(t).append('\t').append(clean(number)).append('\t').append(contact(c, number)).append('\t')
					.append(clean(k.getString(2))).append('\t').append(k.getLong(3) / 1000).append('\t')
					.append(n == null ? 0 : n[0]).append('\t').append(k.getInt(4) == 1 ? "0" : "1").append('\n');
			}
		} catch (Exception e) {
			return "";
		}
		return out.toString();
	}

	// the conversations from the phone's own list of them (each one's newest
	// message), texts only; null if the phone can't give it
	private static String newest(Context c, HashMap<Long, int[]> unread) {
		StringBuilder out = new StringBuilder();
		try (Cursor k = c.getContentResolver().query(Uri.parse("content://mms-sms/conversations"),
				new String[] { "thread_id", "address", "body", "date", "type" }, null, null, "date DESC")) {
			if (k == null)
				return null;
			while (k.moveToNext()) {
				String number = k.getString(1);
				if (number == null || number.isEmpty())
					continue;
				long t = k.getLong(0);
				long when = k.getLong(3);
				// (a picture message's date is in seconds, a text's in ms)
				if (when > 0 && when < 100000000000L)
					when *= 1000;
				int[] n = unread.get(t);
				out.append(t).append('\t').append(clean(number)).append('\t').append(contact(c, number)).append('\t')
					.append(clean(k.getString(2))).append('\t').append(when / 1000).append('\t')
					.append(n == null ? 0 : n[0]).append('\t').append(k.getInt(4) == 1 ? "0" : "1").append('\n');
			}
		} catch (Exception e) {
			android.util.Log.i("cabby", "the phone's list of conversations: " + e);
			return null;
		}
		return out.toString();
	}

	// a message's line: "id<TAB>thread<TAB>number<TAB>words<TAB>when<TAB>1 if
	// mine<TAB>1 if read<TAB>how it went: received, sent, sending, failed"
	private static void line(StringBuilder out, Cursor k) {
		int type = k.getInt(5);
		String how = type == 1 ? "received" : type == 2 ? "sent" : type == 5 ? "failed" : (type == 4 || type == 6) ? "sending" : "sent";
		out.append(k.getLong(0)).append('\t').append(k.getLong(1)).append('\t').append(clean(k.getString(2))).append('\t')
			.append(clean(k.getString(3))).append('\t').append(k.getLong(4) / 1000).append('\t')
			.append(type == 1 ? "0" : "1").append('\t').append(k.getInt(6) == 1 ? "1" : "0").append('\t').append(how).append('\n');
	}

	private static final String[] COLUMNS = { "_id", "thread_id", "address", "body", "date", "type", "read" };

	private static String thread(Context c, String arg) {
		StringBuilder out = new StringBuilder();
		try (Cursor k = c.getContentResolver().query(SMS, COLUMNS, "thread_id = ?", new String[] { arg }, "date ASC")) {
			while (k != null && k.moveToNext())
				line(out, k);
		} catch (Exception e) {
			return "";
		}
		return out.toString();
	}

	private static String search(Context c, String words) {
		if (words.trim().isEmpty())
			return "";
		StringBuilder out = new StringBuilder();
		String like = "%" + words.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_") + "%";
		try (Cursor k = c.getContentResolver().query(SMS, COLUMNS, "body LIKE ? ESCAPE '\\'", new String[] { like }, "date DESC LIMIT 200")) {
			while (k != null && k.moveToNext())
				line(out, k);
		} catch (Exception e) {
			return "";
		}
		return out.toString();
	}

	// "number<TAB>words": sent (as several parts, if it's long)
	private static String send(Context c, String arg) {
		int tab = arg.indexOf('\t');
		if (tab <= 0)
			return "";
		String number = arg.substring(0, tab);
		String words = arg.substring(tab + 1).replace('\u001e', '\n');
		return sendNow(c, number, words) ? "1" : "";
	}

	// a text sent; kept in the phone's store as sent, by this app if it's
	// the default messages app (Android keeps others' itself)
	static boolean sendNow(Context c, String number, String words) {
		if (c.checkSelfPermission("android.permission.SEND_SMS") != PackageManager.PERMISSION_GRANTED)
			return false;
		try {
			SmsManager sms = Build.VERSION.SDK_INT >= 31 ? c.getSystemService(SmsManager.class) : SmsManager.getDefault();
			ArrayList<String> parts = sms.divideMessage(words);
			sms.sendMultipartTextMessage(number, null, parts, null, null);
			if (isDefault(c)) {
				android.content.ContentValues v = new android.content.ContentValues();
				v.put("address", number);
				v.put("body", words);
				v.put("date", System.currentTimeMillis());
				v.put("read", 1);
				v.put("seen", 1);
				v.put("type", 2);
				c.getContentResolver().insert(Uri.parse("content://sms/sent"), v);
			}
			changes++;
			return true;
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't send: " + e);
			return false;
		}
	}

	static void changed() {
		changes++;
	}

	// a number's name, as the contacts have it (or the number)
	static String nameOf(Context c, String number) {
		String k = contact(c, number);
		int tab = k.indexOf('\t');
		String name = tab > 0 ? k.substring(0, tab) : "";
		return name.isEmpty() ? number : name.replace('\u001e', ' ');
	}

	// ---- the phone's default messages app (an app made with --app-sms)

	static boolean isDefault(Context c) {
		try {
			String pkg = android.provider.Telephony.Sms.getDefaultSmsPackage(c);
			return pkg != null && pkg.equals(c.getPackageName());
		} catch (Exception e) {
			return false;
		}
	}

	// a text, or a conversation's, taken out of the phone's store (only the
	// default messages app may)
	private static String delete(Context c, String where, String id) {
		if (!isDefault(c))
			return "";
		try {
			int n = c.getContentResolver().delete(SMS, where, new String[] { id });
			if (n > 0)
				changes++;
			return n > 0 ? "1" : "";
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't delete: " + e);
			return "";
		}
	}

	// a conversation's texts marked read (only the default messages app may)
	private static String markRead(Context c, String thread) {
		if (!isDefault(c))
			return "";
		try {
			android.content.ContentValues v = new android.content.ContentValues();
			v.put("read", 1);
			v.put("seen", 1);
			int n = c.getContentResolver().update(SMS, v, "thread_id = ? AND read = 0", new String[] { thread });
			if (n > 0)
				changes++;
			return "1";
		} catch (Exception e) {
			return "";
		}
	}

	// "name<TAB>number<TAB>photo", A to Z, a line for each number
	private static String contacts(Context c) {
		if (c.checkSelfPermission("android.permission.READ_CONTACTS") != PackageManager.PERMISSION_GRANTED)
			return "";
		StringBuilder out = new StringBuilder();
		try (Cursor k = c.getContentResolver().query(ContactsContract.CommonDataKinds.Phone.CONTENT_URI,
				new String[] { ContactsContract.CommonDataKinds.Phone.DISPLAY_NAME, ContactsContract.CommonDataKinds.Phone.NUMBER,
					ContactsContract.CommonDataKinds.Phone.CONTACT_ID, ContactsContract.CommonDataKinds.Phone.PHOTO_THUMBNAIL_URI },
				null, null, ContactsContract.CommonDataKinds.Phone.DISPLAY_NAME + " COLLATE NOCASE ASC")) {
			while (k != null && k.moveToNext())
				out.append(clean(k.getString(0))).append('\t').append(clean(k.getString(1))).append('\t')
					.append(k.getString(3) != null ? photo(c, k.getLong(2)) : "").append('\n');
		} catch (Exception e) {
			return "";
		}
		return out.toString();
	}
}
