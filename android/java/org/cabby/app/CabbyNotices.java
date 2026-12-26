package org.cabby.app;

// The phone's notifications, for a home screen (desktop.notices): Android
// tells this service of each, once the person has let the app have
// "notification access" in its settings (desktop.open_system "notification
// access"). Each is "key<TAB>package<TAB>app<TAB>title<TAB>text<TAB>when
// <TAB>1 if it can be cleared", a line each, newest first.

import android.app.Notification;
import android.content.ComponentName;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.provider.Settings;
import android.service.notification.NotificationListenerService;
import android.service.notification.StatusBarNotification;
import java.util.Arrays;
import java.util.Comparator;

public class CabbyNotices extends NotificationListenerService {
	private static volatile CabbyNotices running;

	@Override
	public void onListenerConnected() {
		running = this;
	}

	@Override
	public void onListenerDisconnected() {
		running = null;
	}

	static boolean allowed(Context c) {
		String on = Settings.Secure.getString(c.getContentResolver(), "enabled_notification_listeners");
		ComponentName me = new ComponentName(c, CabbyNotices.class);
		return on != null && (on.contains(me.flattenToString()) || on.contains(me.flattenToShortString()));
	}

	private static String clean(CharSequence s) {
		return s == null ? "" : s.toString().replace('\t', ' ').replace('\n', ' ').replace('\r', ' ').trim();
	}

	static String list(Context c) {
		CabbyNotices me = running;
		if (me == null)
			return "";
		StatusBarNotification[] all;
		try {
			all = me.getActiveNotifications();
		} catch (Exception e) {
			return "";
		}
		if (all == null)
			return "";
		Arrays.sort(all, new Comparator<StatusBarNotification>() {
			@Override
			public int compare(StatusBarNotification a, StatusBarNotification b) {
				return Long.compare(b.getPostTime(), a.getPostTime());
			}
		});
		PackageManager pm = c.getPackageManager();
		StringBuilder out = new StringBuilder();
		for (StatusBarNotification s : all) {
			Notification n = s.getNotification();
			// (a group's summary, or one that's only there while something
			// runs in the background with nothing to say: left out)
			if ((n.flags & Notification.FLAG_GROUP_SUMMARY) != 0)
				continue;
			Bundle x = n.extras;
			String title = clean(x.getCharSequence(Notification.EXTRA_TITLE));
			CharSequence big = x.getCharSequence(Notification.EXTRA_BIG_TEXT);
			String text = clean(big != null ? big : x.getCharSequence(Notification.EXTRA_TEXT));
			if (title.isEmpty() && text.isEmpty())
				continue;
			String app = s.getPackageName();
			try {
				app = clean(pm.getApplicationLabel(pm.getApplicationInfo(s.getPackageName(), 0)));
			} catch (Exception e) {
			}
			out.append(clean(s.getKey())).append('\t').append(s.getPackageName()).append('\t').append(app).append('\t')
				.append(title).append('\t').append(text).append('\t').append(s.getPostTime() / 1000).append('\t')
				.append(s.isClearable() ? "1" : "0").append('\n');
		}
		return out.toString();
	}

	private static StatusBarNotification find(String key) {
		CabbyNotices me = running;
		if (me == null)
			return null;
		try {
			for (StatusBarNotification s : me.getActiveNotifications())
				if (s.getKey().equals(key))
					return s;
		} catch (Exception e) {
		}
		return null;
	}

	// one tapped: what it opens, opened (and it's gone, if it goes when tapped)
	static String open(String key) {
		StatusBarNotification s = find(key);
		if (s == null)
			return "";
		Notification n = s.getNotification();
		try {
			if (n.contentIntent != null)
				n.contentIntent.send();
			if ((n.flags & Notification.FLAG_AUTO_CANCEL) != 0)
				running.cancelNotification(key);
			return "1";
		} catch (Exception e) {
			return "";
		}
	}

	// one cleared, or ("" for the key) every one that can be
	static String dismiss(String key) {
		CabbyNotices me = running;
		if (me == null)
			return "";
		try {
			if (key.isEmpty())
				me.cancelAllNotifications();
			else
				me.cancelNotification(key);
			return "1";
		} catch (Exception e) {
			return "";
		}
	}
}
