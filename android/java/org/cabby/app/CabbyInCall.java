package org.cabby.app;

// The phone's calls, shown and handled by the app itself (the calls
// library's calls.in_call, calls.answer, calls.hang_up...): an app built
// with --app-dialer is an InCallService, so once it's the phone's default
// phone app, Android hands it each call, ringing or made, and shows no call
// screen of its own. The app polls "incall state" and draws its own.
//
// A call ringing: the app's window brought up (over the lock screen, the
// screen turned on), and a notification with Answer and Decline, which
// Android shows full screen when the phone's locked. While a call's going
// and it isn't on the speaker, the screen goes off near the ear.

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.PowerManager;
import android.provider.ContactsContract;
import android.telecom.Call;
import android.telecom.CallAudioState;
import android.telecom.InCallService;
import android.telecom.VideoProfile;

public class CabbyInCall extends InCallService {
	static volatile CabbyInCall self;
	static final java.util.List<Call> calls = new java.util.ArrayList<>();
	private static final int NOTICE = 4711;
	private static final String CHANNEL = "cabby-calls";
	private static final String ACTION = "org.cabby.app.INCALL";
	private PowerManager.WakeLock near;

	private final Call.Callback watcher = new Call.Callback() {
		@Override
		public void onStateChanged(Call c, int state) {
			changed();
		}
	};

	@Override
	public void onCreate() {
		super.onCreate();
		self = this;
	}

	@Override
	public void onDestroy() {
		if (self == this)
			self = null;
		releaseNear();
		super.onDestroy();
	}

	@Override
	public void onCallAdded(Call c) {
		synchronized (calls) {
			calls.add(c);
		}
		c.registerCallback(watcher);
		if (stateOf(c) == Call.STATE_RINGING)
			ring(c);
		else
			bringUp();
		changed();
	}

	@Override
	public void onCallRemoved(Call c) {
		c.unregisterCallback(watcher);
		synchronized (calls) {
			calls.remove(c);
		}
		changed();
	}

	@Override
	public void onCallAudioStateChanged(CallAudioState s) {
		changed();
	}

	// ---- what's going on, and what's done about it

	private static int stateOf(Call c) {
		if (Build.VERSION.SDK_INT >= 31)
			return c.getDetails().getState();
		return c.getState();
	}

	// the call to show: one ringing, if there is, else the first
	private static Call current() {
		synchronized (calls) {
			for (Call c : calls)
				if (stateOf(c) == Call.STATE_RINGING)
					return c;
			return calls.isEmpty() ? null : calls.get(0);
		}
	}

	// a second call (one waiting while another's going): its number
	private static Call other(Call shown) {
		synchronized (calls) {
			for (Call c : calls)
				if (c != shown)
					return c;
		}
		return null;
	}

	private static String word(int state) {
		switch (state) {
		case Call.STATE_RINGING: return "ringing";
		case Call.STATE_DIALING: return "dialling";
		case Call.STATE_CONNECTING: return "dialling";
		case Call.STATE_ACTIVE: return "active";
		case Call.STATE_HOLDING: return "held";
		case Call.STATE_DISCONNECTING: return "ending";
		case Call.STATE_DISCONNECTED: return "ended";
		default: return "dialling";
		}
	}

	private static String number(Call c) {
		Uri h = c.getDetails().getHandle();
		return h == null ? "" : h.getSchemeSpecificPart();
	}

	// the contact's name, if the number's one's
	private static String name(Context x, Call c) {
		if (Build.VERSION.SDK_INT >= 30) {
			String n = c.getDetails().getContactDisplayName();
			if (n != null && !n.isEmpty())
				return n;
		}
		String num = number(c);
		if (num.isEmpty() || x.checkSelfPermission("android.permission.READ_CONTACTS") != android.content.pm.PackageManager.PERMISSION_GRANTED)
			return "";
		Uri u = Uri.withAppendedPath(ContactsContract.PhoneLookup.CONTENT_FILTER_URI, Uri.encode(num));
		try (Cursor cur = x.getContentResolver().query(u, new String[] { ContactsContract.PhoneLookup.DISPLAY_NAME }, null, null, null)) {
			if (cur != null && cur.moveToFirst())
				return cur.getString(0);
		} catch (Exception e) {
		}
		return "";
	}

	// asked by a word, through CabbyPhone (and CabbyLink, from a computer)
	static String ask(Context x, String what, String arg) {
		CabbyInCall s = self;
		Call c = current();
		if (what.equals("incall state")) {
			if (c == null || s == null)
				return "";
			int st = stateOf(c);
			CallAudioState a = s.getCallAudioState();
			boolean muted = a != null && a.isMuted();
			boolean speaker = a != null && a.getRoute() == CallAudioState.ROUTE_SPEAKER;
			long since = c.getDetails().getConnectTimeMillis();
			boolean canHold = c.getDetails().can(Call.Details.CAPABILITY_HOLD) || st == Call.STATE_HOLDING;
			Call o = other(c);
			String waiting = o == null ? "" : number(o);
			return word(st) + "\t" + number(c) + "\t" + name(x, c) + "\t" + since + "\t" + (muted ? "1" : "0") + "\t" +
				(speaker ? "1" : "0") + "\t" + (canHold ? "1" : "0") + "\t" + waiting + "\t" + (o == null ? "" : name(x, o));
		}
		if (c == null)
			return "";
		switch (what) {
		case "incall answer":
			c.answer(VideoProfile.STATE_AUDIO_ONLY);
			return "1";
		case "incall decline":
			c.reject(false, null);
			return "1";
		case "incall hang up":
			// (a call waiting, while another's going: this one, the one shown)
			c.disconnect();
			return "1";
		case "incall mute":
			if (s != null)
				s.setMuted(arg.equals("1"));
			return "1";
		case "incall speaker":
			if (s != null)
				s.setAudioRoute(arg.equals("1") ? CallAudioState.ROUTE_SPEAKER : CallAudioState.ROUTE_WIRED_OR_EARPIECE);
			return "1";
		case "incall hold":
			if (arg.equals("1"))
				c.hold();
			else
				c.unhold();
			return "1";
		case "incall key":
			if (arg.length() == 1) {
				c.playDtmfTone(arg.charAt(0));
				c.stopDtmfTone();
			}
			return "1";
		case "incall swap": {
			// (two calls: the one going held, the held one taken up)
			Call o = other(c);
			if (o != null) {
				if (stateOf(c) == Call.STATE_ACTIVE) {
					c.hold();
					o.unhold();
				} else {
					o.hold();
					c.unhold();
				}
			}
			return "1";
		}
		}
		return "";
	}

	// whether there's a call (the window shown over the lock screen)
	static boolean busy() {
		synchronized (calls) {
			return !calls.isEmpty();
		}
	}

	// ---- the app brought up, a ringing call's notification

	private void bringUp() {
		try {
			Intent i = getPackageManager().getLaunchIntentForPackage(getPackageName());
			if (i == null)
				return;
			i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_REORDER_TO_FRONT);
			startActivity(i);
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't bring the call screen up: " + e);
		}
	}

	private void ring(Call c) {
		NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
		if (nm == null) {
			bringUp();
			return;
		}
		if (Build.VERSION.SDK_INT >= 26) {
			NotificationChannel ch = new NotificationChannel(CHANNEL, "Calls", NotificationManager.IMPORTANCE_HIGH);
			ch.setSound(null, null);   // (the ringtone's Android's own)
			nm.createNotificationChannel(ch);
		}
		Intent open = getPackageManager().getLaunchIntentForPackage(getPackageName());
		if (open == null)
			open = new Intent();
		open.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_REORDER_TO_FRONT);
		int flags = PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE;
		PendingIntent show = PendingIntent.getActivity(this, 1, open, flags);
		Intent ans = new Intent(open).putExtra("org.cabby.incall", "answer");
		PendingIntent answer = PendingIntent.getActivity(this, 2, ans, flags);
		PendingIntent decline = PendingIntent.getBroadcast(this, 3,
			new Intent(this, Action.class).setAction(ACTION).putExtra("what", "decline"), flags);
		String who = name(this, c);
		if (who.isEmpty())
			who = number(c);
		Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(this, CHANNEL) : new Notification.Builder(this);
		b.setSmallIcon(getApplicationInfo().icon)
			.setContentTitle(who)
			.setContentText("Calling you")
			.setCategory(Notification.CATEGORY_CALL)
			.setOngoing(true)
			.setFullScreenIntent(show, true)
			.setContentIntent(show);
		if (Build.VERSION.SDK_INT >= 31) {
			android.app.Person p = new android.app.Person.Builder().setName(who).setImportant(true).build();
			b.setStyle(Notification.CallStyle.forIncomingCall(p, decline, answer));
		} else {
			b.addAction(new Notification.Action.Builder(null, "Decline", decline).build());
			b.addAction(new Notification.Action.Builder(null, "Answer", answer).build());
		}
		try {
			nm.notify(NOTICE, b.build());
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't show the ringing call: " + e);
		}
		// (the window too, if the phone's in use: Android shows the
		// notification over it, full screen only when locked)
		bringUp();
	}

	private void unring() {
		NotificationManager nm = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
		if (nm != null)
			nm.cancel(NOTICE);
	}

	// something changed: the ringing notification gone once nothing rings,
	// and the screen off near the ear while a call's going (not on the speaker)
	private void changed() {
		Call c = current();
		if (c == null || stateOf(c) != Call.STATE_RINGING)
			unring();
		CallAudioState a = getCallAudioState();
		boolean speaker = a != null && a.getRoute() == CallAudioState.ROUTE_SPEAKER;
		boolean going = c != null && (stateOf(c) == Call.STATE_ACTIVE || stateOf(c) == Call.STATE_DIALING);
		if (going && !speaker)
			holdNear();
		else
			releaseNear();
	}

	private void holdNear() {
		if (near != null && near.isHeld())
			return;
		try {
			PowerManager pm = (PowerManager) getSystemService(Context.POWER_SERVICE);
			if (pm != null && pm.isWakeLockLevelSupported(PowerManager.PROXIMITY_SCREEN_OFF_WAKE_LOCK)) {
				near = pm.newWakeLock(PowerManager.PROXIMITY_SCREEN_OFF_WAKE_LOCK, "cabby:near");
				near.acquire(4 * 60 * 60 * 1000L);
			}
		} catch (Exception e) {
		}
	}

	private void releaseNear() {
		try {
			if (near != null && near.isHeld())
				near.release();
		} catch (Exception e) {
		}
		near = null;
	}

	// a notification's Decline (Answer opens the app, which answers)
	public static class Action extends BroadcastReceiver {
		@Override
		public void onReceive(Context x, Intent i) {
			if ("decline".equals(i.getStringExtra("what")))
				ask(x, "incall decline", "");
		}
	}

	// the activity started by a notification's Answer
	static void opened(Activity a, Intent i) {
		if (i != null && "answer".equals(i.getStringExtra("org.cabby.incall"))) {
			i.removeExtra("org.cabby.incall");
			ask(a, "incall answer", "");
		}
	}
}
