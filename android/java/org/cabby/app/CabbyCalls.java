package org.cabby.app;

// The phone's calls (the calls library): the calls made and taken, the
// contacts with their numbers and who's a favourite, a call made, and a
// contact starred or opened in Android's own editor. Asked by a word
// through CabbyActivity.cabbyPhone, answered in lines of fields between
// tabs.
//
// Any app may read the calls and make them once the person allows it
// (READ_CALL_LOG, CALL_PHONE, READ_CONTACTS, WRITE_CONTACTS for a star); a
// call made goes to Android's own call screen, so the app needn't be the
// phone's default.

import android.app.Activity;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.ContentObserver;
import android.database.Cursor;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.provider.CallLog;
import android.provider.ContactsContract;

class CabbyCalls {
	private static final String[] NEEDS = { "android.permission.READ_CALL_LOG", "android.permission.CALL_PHONE",
		"android.permission.READ_CONTACTS", "android.permission.WRITE_CONTACTS" };
	private static volatile long changes;
	private static boolean watching;

	static String ask(Activity a, String what, String arg) {
		switch (what) {
		case "calls allowed": return allowed(a) ? "1" : "0";
		case "calls ask": return askFor(a);
		case "calls changed": watch(a); return String.valueOf(changes);
		case "calls recent": return allowed(a) ? recent(a, arg) : "";
		case "calls contacts": return contacts(a);
		case "calls place": return place(a, arg);
		case "calls star": return star(a, arg);
		case "calls edit": return edit(a, arg);
		case "calls add": return add(a, arg);
		}
		return "";
	}

	// the same, asked by a computer linked to the phone (CabbyLink)
	static String serve(Context c, String what, String arg) {
		switch (what) {
		case "calls allowed": return allowed(c) ? "1" : "0";
		case "calls changed": watch(c); return String.valueOf(changes);
		case "calls recent": return allowed(c) ? recent(c, arg) : "";
		case "calls contacts": return contacts(c);
		case "calls place": return placeFrom(c, arg);
		case "calls star": return star(c, arg);
		}
		return "";
	}

	// a call started from a computer: through Android's own call screen
	// (TelecomManager), as a service may (it may not open a window)
	private static String placeFrom(Context c, String number) {
		try {
			if (c.checkSelfPermission("android.permission.CALL_PHONE") != PackageManager.PERMISSION_GRANTED)
				return "";
			android.telecom.TelecomManager tm = (android.telecom.TelecomManager) c.getSystemService(Context.TELECOM_SERVICE);
			tm.placeCall(Uri.fromParts("tel", number, null), new android.os.Bundle());
			return "1";
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't call: " + e);
			return "";
		}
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
				a.requestPermissions(NEEDS, 7320);
			}
		});
		return "0";
	}

	// (the calls and the contacts watched: a number that goes up when
	// either changes)
	private static void watch(Context a) {
		if (watching || !allowed(a))
			return;
		watching = true;
		ContentObserver o = new ContentObserver(new Handler(Looper.getMainLooper())) {
			@Override
			public void onChange(boolean self) {
				changes++;
			}
		};
		a.getContentResolver().registerContentObserver(CallLog.Calls.CONTENT_URI, true, o);
		a.getContentResolver().registerContentObserver(ContactsContract.Contacts.CONTENT_URI, true, o);
	}

	private static String clean(String s) {
		return s == null ? "" : s.replace('\t', ' ').replace('\n', ' ').replace('\r', ' ');
	}

	private static String kindOf(int type) {
		switch (type) {
		case CallLog.Calls.INCOMING_TYPE: return "in";
		case CallLog.Calls.OUTGOING_TYPE: return "out";
		case CallLog.Calls.MISSED_TYPE: return "missed";
		case CallLog.Calls.REJECTED_TYPE: return "rejected";
		case CallLog.Calls.BLOCKED_TYPE: return "blocked";
		case CallLog.Calls.VOICEMAIL_TYPE: return "voicemail";
		}
		return "in";
	}

	// "number<TAB>name<TAB>photo<TAB>kind<TAB>when (s)<TAB>seconds", newest
	// first, at most arg of them
	private static String recent(Context c, String most) {
		int n = 300;
		try {
			n = Integer.parseInt(most);
		} catch (Exception e) {
		}
		StringBuilder out = new StringBuilder();
		try (Cursor k = c.getContentResolver().query(CallLog.Calls.CONTENT_URI,
				new String[] { CallLog.Calls.NUMBER, CallLog.Calls.TYPE, CallLog.Calls.DATE, CallLog.Calls.DURATION },
				null, null, CallLog.Calls.DATE + " DESC")) {
			int i = 0;
			// (each number looked up once, not for each of its calls: the
			// same few numbers fill most of a phone's calls)
			java.util.HashMap<String, String[]> known = new java.util.HashMap<>();
			while (k != null && k.moveToNext() && i++ < n) {
				String number = clean(k.getString(0));
				String[] who = known.get(number);
				if (who == null) {
					who = whoIs(c, number);
					known.put(number, who);
				}
				out.append(number).append('\t').append(who[0]).append('\t').append(who[1]).append('\t')
					.append(kindOf(k.getInt(1))).append('\t').append(k.getLong(2) / 1000).append('\t')
					.append(k.getLong(3)).append('\n');
			}
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't read the calls: " + e);
			return "";
		}
		return out.toString();
	}

	// a number's contact's name and photo ({"", ""} if none), in one
	// lookup; the photo read only if the contact has one
	private static String[] whoIs(Context c, String number) {
		String[] none = { "", "" };
		if (number.isEmpty() || c.checkSelfPermission("android.permission.READ_CONTACTS") != PackageManager.PERMISSION_GRANTED)
			return none;
		Uri u = Uri.withAppendedPath(ContactsContract.PhoneLookup.CONTENT_FILTER_URI, Uri.encode(number));
		try (Cursor k = c.getContentResolver().query(u, new String[] { ContactsContract.PhoneLookup._ID,
				ContactsContract.PhoneLookup.DISPLAY_NAME, ContactsContract.PhoneLookup.PHOTO_THUMBNAIL_URI }, null, null, null)) {
			if (k != null && k.moveToFirst())
				return new String[] { clean(k.getString(1)), k.getString(2) != null ? CabbyMessages.photo(c, k.getLong(0)) : "" };
		} catch (Exception e) {
		}
		return none;
	}

	// "id<TAB>name<TAB>number<TAB>label<TAB>photo<TAB>1 if starred", A to Z,
	// a line for each number
	private static String contacts(Context c) {
		if (c.checkSelfPermission("android.permission.READ_CONTACTS") != PackageManager.PERMISSION_GRANTED)
			return "";
		StringBuilder out = new StringBuilder();
		try (Cursor k = c.getContentResolver().query(ContactsContract.CommonDataKinds.Phone.CONTENT_URI,
				new String[] { ContactsContract.CommonDataKinds.Phone.CONTACT_ID, ContactsContract.CommonDataKinds.Phone.DISPLAY_NAME,
					ContactsContract.CommonDataKinds.Phone.NUMBER, ContactsContract.CommonDataKinds.Phone.TYPE,
					ContactsContract.CommonDataKinds.Phone.LABEL, ContactsContract.CommonDataKinds.Phone.STARRED,
					ContactsContract.CommonDataKinds.Phone.PHOTO_THUMBNAIL_URI },
				null, null, ContactsContract.CommonDataKinds.Phone.DISPLAY_NAME + " COLLATE NOCASE ASC")) {
			while (k != null && k.moveToNext()) {
				long id = k.getLong(0);
				CharSequence label = ContactsContract.CommonDataKinds.Phone.getTypeLabel(c.getResources(), k.getInt(3), k.getString(4));
				out.append(id).append('\t').append(clean(k.getString(1))).append('\t').append(clean(k.getString(2))).append('\t')
					.append(clean(label == null ? "" : label.toString())).append('\t').append(k.getString(6) != null ? CabbyMessages.photo(c, id) : "").append('\t')
					.append(k.getInt(5) != 0 ? "1" : "0").append('\n');
			}
		} catch (Exception e) {
			return "";
		}
		return out.toString();
	}

	// a call made: through Android's own call screen (CALL_PHONE allowed),
	// else its dialler, the number typed in for the person to call
	private static String place(Activity a, String number) {
		try {
			Uri u = Uri.fromParts("tel", number, null);
			boolean may = a.checkSelfPermission("android.permission.CALL_PHONE") == PackageManager.PERMISSION_GRANTED;
			Intent i = new Intent(may ? Intent.ACTION_CALL : Intent.ACTION_DIAL, u);
			i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
			a.startActivity(i);
			return "1";
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't call: " + e);
			return "";
		}
	}

	// "id<TAB>1" or "id<TAB>0": a contact made a favourite, or not
	private static String star(Context c, String arg) {
		String[] f = arg.split("\t");
		if (f.length < 2 || c.checkSelfPermission("android.permission.WRITE_CONTACTS") != PackageManager.PERMISSION_GRANTED)
			return "";
		try {
			ContentValues v = new ContentValues();
			v.put(ContactsContract.Contacts.STARRED, f[1].equals("1") ? 1 : 0);
			int n = c.getContentResolver().update(ContactsContract.Contacts.CONTENT_URI, v,
				ContactsContract.Contacts._ID + " = ?", new String[] { f[0] });
			if (n > 0)
				changes++;
			return n > 0 ? "1" : "";
		} catch (Exception e) {
			return "";
		}
	}

	// a contact opened in Android's own editor (its names, numbers, photo)
	private static String edit(Activity a, String id) {
		try {
			Uri u = Uri.withAppendedPath(ContactsContract.Contacts.CONTENT_URI, id);
			Intent i = new Intent(Intent.ACTION_EDIT, u);
			i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
			a.startActivity(i);
			return "1";
		} catch (Exception e) {
			return "";
		}
	}

	// a new contact begun in Android's own editor, with this number
	private static String add(Activity a, String number) {
		try {
			Intent i = new Intent(Intent.ACTION_INSERT, ContactsContract.Contacts.CONTENT_URI);
			i.putExtra(ContactsContract.Intents.Insert.PHONE, number);
			i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
			a.startActivity(i);
			return "1";
		} catch (Exception e) {
			return "";
		}
	}
}
