package org.cabby.app;

// "Respond with a message", for the phone's default messages app
// (--app-sms): a call turned down with a text (Android asks the default
// messages app to send it, with no window). Sent as CabbyMessages sends.

import android.app.Service;
import android.content.Intent;
import android.net.Uri;
import android.os.IBinder;

public class CabbyRespond extends Service {
	@Override
	public int onStartCommand(Intent intent, int flags, int startId) {
		try {
			Uri to = intent == null ? null : intent.getData();
			String words = intent == null ? null : intent.getStringExtra(Intent.EXTRA_TEXT);
			if (to != null && words != null && words.length() > 0) {
				String number = to.getSchemeSpecificPart();
				int q = number.indexOf('?');
				if (q >= 0)
					number = number.substring(0, q);
				CabbyMessages.sendNow(this, number, words);
			}
		} catch (Exception e) {
			android.util.Log.i("cabby", "couldn't respond: " + e);
		}
		stopSelf(startId);
		return START_NOT_STICKY;
	}

	@Override
	public IBinder onBind(Intent intent) {
		return null;
	}
}
