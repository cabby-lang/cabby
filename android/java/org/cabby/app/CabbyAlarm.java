// An alarm going off (desktop.set_alarm: Android's alarm clock), as the
// phone's own alarm clock rings one: a notification that rings with the
// phone's alarm tone, on the alarm volume, again and again till it's
// answered, and opens the app over the lock screen (its full-screen
// intent: at once if the phone's locked or asleep, as a card at the top
// if it's in use). Its Stop button, or the program (desktop.stop_alarm),
// puts it away.
package org.cabby.app;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.media.AudioAttributes;
import android.media.RingtoneManager;
import android.net.Uri;

public class CabbyAlarm extends BroadcastReceiver {
	static final String CHANNEL = "cabby-alarms";
	static final String STOP = "org.cabby.ALARM_STOP";
	static volatile int shown;

	@Override
	public void onReceive(Context ctx, Intent intent) {
		NotificationManager nm = (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
		if (nm == null)
			return;
		if (STOP.equals(intent.getAction())) {
			nm.cancel(intent.getIntExtra("notice", 0));
			return;
		}
		String id = intent.getStringExtra("id");
		String title = intent.getStringExtra("title");
		if (id == null)
			return;
		android.util.Log.i("cabby", "alarm going off: " + id);
		ctx.getSharedPreferences("cabby-alarms", Context.MODE_PRIVATE).edit().remove(id).apply();
		// (the program, if it's running, told: desktop.alarm_ringing)
		CabbyActivity.alarmRang(id);
		if (nm.getNotificationChannel(CHANNEL) == null) {
			NotificationChannel ch = new NotificationChannel(CHANNEL, "Alarms", NotificationManager.IMPORTANCE_HIGH);
			Uri tone = RingtoneManager.getActualDefaultRingtoneUri(ctx, RingtoneManager.TYPE_ALARM);
			if (tone == null)
				tone = RingtoneManager.getDefaultUri(RingtoneManager.TYPE_ALARM);
			ch.setSound(tone, new AudioAttributes.Builder()
				    .setUsage(AudioAttributes.USAGE_ALARM)
				    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build());
			ch.enableVibration(true);
			ch.setBypassDnd(true);
			ch.setLockscreenVisibility(Notification.VISIBILITY_PUBLIC);
			nm.createNotificationChannel(ch);
		}
		int notice = 9000 + (id.hashCode() & 0x3ff);
		Intent open = new Intent(ctx, CabbyActivity.class);
		open.setAction(CabbyActivity.ALARM);
		open.setData(Uri.parse("cabby-alarm:" + Uri.encode(id)));
		open.putExtra("id", id);
		open.putExtra("title", title);
		open.putExtra("notice", notice);
		open.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
		PendingIntent show = PendingIntent.getActivity(ctx, notice, open, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
		Intent stop = new Intent(ctx, CabbyAlarm.class);
		stop.setAction(STOP);
		stop.putExtra("notice", notice);
		PendingIntent stopping = PendingIntent.getBroadcast(ctx, notice, stop, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
		Notification n = new Notification.Builder(ctx, CHANNEL)
			.setSmallIcon(ctx.getApplicationInfo().icon)
			.setContentTitle(title == null || title.isEmpty() ? "Alarm" : title)
			.setContentText("Alarm")
			.setCategory(Notification.CATEGORY_ALARM)
			.setFullScreenIntent(show, true)
			.setContentIntent(show)
			.setOngoing(true)
			.setAutoCancel(false)
			.setTimeoutAfter(10 * 60 * 1000)
			.addAction(new Notification.Action.Builder(null, "Stop", stopping).build())
			.build();
		// (rung again and again, as an alarm clock's is, till it's answered)
		n.flags |= Notification.FLAG_INSISTENT;
		try {
			nm.notify(notice, n);
			shown = notice;
		} catch (SecurityException e) {
			android.util.Log.w("cabby", "the alarm's notification wasn't allowed: " + e);
		}
	}
}
