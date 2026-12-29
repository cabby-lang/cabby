package org.cabby.app;

// A text received, for an app that's the phone's default messages app
// (--app-sms): Android hands it to that app alone (SMS_DELIVER), which keeps
// it in the phone's store, where every messages app reads it (CabbyMessages
// too), and tells the person, with a notification that opens the app.

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.ContentValues;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.provider.Telephony;
import android.telephony.SmsMessage;

public class CabbySmsReceiver extends BroadcastReceiver {
	private static final String CHANNEL = "cabby-messages";

	@Override
	public void onReceive(Context c, Intent intent) {
		if (!Telephony.Sms.Intents.SMS_DELIVER_ACTION.equals(intent.getAction()))
			return;
		SmsMessage[] parts = Telephony.Sms.Intents.getMessagesFromIntent(intent);
		if (parts == null || parts.length == 0)
			return;
		// (a long text comes in parts: joined, from the first's sender)
		StringBuilder words = new StringBuilder();
		String from = null;
		long when = System.currentTimeMillis();
		for (SmsMessage p : parts) {
			if (p == null)
				continue;
			if (from == null)
				from = p.getDisplayOriginatingAddress();
			if (p.getMessageBody() != null)
				words.append(p.getMessageBody());
			if (p.getTimestampMillis() > 0)
				when = p.getTimestampMillis();
		}
		if (from == null)
			return;
		try {
			ContentValues v = new ContentValues();
			v.put(Telephony.Sms.ADDRESS, from);
			v.put(Telephony.Sms.BODY, words.toString());
			v.put(Telephony.Sms.DATE, System.currentTimeMillis());
			v.put(Telephony.Sms.DATE_SENT, when);
			v.put(Telephony.Sms.READ, 0);
			v.put(Telephony.Sms.SEEN, 0);
			v.put(Telephony.Sms.TYPE, Telephony.Sms.MESSAGE_TYPE_INBOX);
			c.getContentResolver().insert(Uri.parse("content://sms/inbox"), v);
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't keep a text: " + e);
		}
		android.util.Log.i("cabby", "text received from " + from);
		CabbyMessages.changed();
		tell(c, CabbyMessages.nameOf(c, from), words.toString(), from);
	}

	// a notification for it: who it's from, and its words; a tap opens the
	// app at their conversation (sms:NUMBER); Reply, typed in the
	// notification, sends one at once; Mark as read
	static void tell(Context c, String who, String words) {
		tell(c, who, words, "");
	}

	static void tell(Context c, String who, String words, String from) {
		try {
			NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE);
			if (nm == null)
				return;
			if (Build.VERSION.SDK_INT >= 26 && nm.getNotificationChannel(CHANNEL) == null)
				nm.createNotificationChannel(new NotificationChannel(CHANNEL, "Messages", NotificationManager.IMPORTANCE_HIGH));
			Intent open = c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());
			int id = from.isEmpty() ? (int) (System.currentTimeMillis() & 0x7fffffff) : (from.hashCode() & 0x7fffffff);
			if (open != null && !from.isEmpty()) {
				open.setAction(Intent.ACTION_VIEW);
				open.setData(android.net.Uri.parse("sms:" + from));
				open.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
			}
			PendingIntent tap = open == null ? null
				: PendingIntent.getActivity(c, id, open, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
			Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(c, CHANNEL) : new Notification.Builder(c);
			b.setSmallIcon(c.getApplicationInfo().icon)
				.setContentTitle(who)
				.setContentText(words)
				.setStyle(new Notification.BigTextStyle().bigText(words))
				.setCategory(Notification.CATEGORY_MESSAGE)
				.setAutoCancel(true);
			if (tap != null)
				b.setContentIntent(tap);
			if (!from.isEmpty()) {
				// Reply: typed into the notification (RemoteInput), sent by Answer
				Intent r = new Intent(c, Answer.class).setAction("org.cabby.REPLY").putExtra("from", from).putExtra("id", id);
				PendingIntent rp = PendingIntent.getBroadcast(c, id, r, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE);
				android.app.RemoteInput in = new android.app.RemoteInput.Builder("words").setLabel("Reply").build();
				b.addAction(new Notification.Action.Builder(null, "Reply", rp).addRemoteInput(in).setAllowGeneratedReplies(true).build());
				Intent m = new Intent(c, Answer.class).setAction("org.cabby.READ").putExtra("from", from).putExtra("id", id);
				PendingIntent mp = PendingIntent.getBroadcast(c, id + 1, m, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
				b.addAction(new Notification.Action.Builder(null, "Mark as read", mp).build());
			}
			nm.notify(id, b.build());
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't tell of a text: " + e);
		}
	}

	// a text's notification's Reply (what was typed in it, sent) and Mark as read
	public static class Answer extends BroadcastReceiver {
		@Override
		public void onReceive(Context c, Intent i) {
			String from = i.getStringExtra("from");
			int id = i.getIntExtra("id", 0);
			if (from == null)
				return;
			NotificationManager nm = (NotificationManager) c.getSystemService(Context.NOTIFICATION_SERVICE);
			long thread = 0;
			try {
				thread = android.provider.Telephony.Threads.getOrCreateThreadId(c, from);
			} catch (Exception e) {
			}
			if ("org.cabby.REPLY".equals(i.getAction())) {
				android.os.Bundle got = android.app.RemoteInput.getResultsFromIntent(i);
				CharSequence words = got == null ? null : got.getCharSequence("words");
				if (words == null || words.length() == 0)
					return;
				boolean sent = CabbyMessages.sendNow(c, from, words.toString());
				if (thread > 0)
					CabbyMessages.serve(c, "sms read", String.valueOf(thread));
				CabbyMessages.changed();
				// (the notification says so, then goes)
				if (nm != null) {
					Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(c, CHANNEL) : new Notification.Builder(c);
					b.setSmallIcon(c.getApplicationInfo().icon).setContentTitle(CabbyMessages.nameOf(c, from))
						.setContentText(sent ? "Sent: " + words : "Couldn't send it").setTimeoutAfter(4000).setAutoCancel(true);
					nm.notify(id, b.build());
				}
			} else if ("org.cabby.READ".equals(i.getAction())) {
				if (thread > 0)
					CabbyMessages.serve(c, "sms read", String.valueOf(thread));
				CabbyMessages.changed();
				if (nm != null)
					nm.cancel(id);
			}
		}
	}
}
