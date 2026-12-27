package org.cabby.app;

// A picture message's notice (WAP_PUSH_DELIVER), for the phone's default
// messages app (--app-sms). Android asks that a default messages app take
// these; picture messages aren't fetched yet, so it's only noted.

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

public class CabbyMmsReceiver extends BroadcastReceiver {
	@Override
	public void onReceive(Context c, Intent intent) {
		android.util.Log.i("cabby", "a picture message came (not fetched)");
		CabbyMessages.changed();
	}
}
