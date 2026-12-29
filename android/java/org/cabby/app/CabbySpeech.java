package org.cabby.app;

// Text said aloud on a phone (the speech library's speech.say and
// speaker.save): Android's own text-to-speech, with the engine that has
// the language asked for. eSpeak NG's engine (com.reecedunn.espeak, from
// F-Droid or the Play Store) is used first when it's there: it has many
// languages Google's hasn't, Latin and Ancient Greek among them, and says
// them as espeak-ng does on a computer.
//
// Asked from the program's own thread (or a worker's), never Android's
// UI thread: it waits for the engine to start and for what's said to be
// said, and Android tells it both on its UI thread.

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.speech.RecognitionListener;
import android.speech.RecognizerIntent;
import android.speech.SpeechRecognizer;
import android.speech.tts.TextToSpeech;
import android.speech.tts.UtteranceProgressListener;
import java.io.File;
import java.util.ArrayList;
import java.util.Locale;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

class CabbySpeech {
	private static final String ESPEAK = "com.reecedunn.espeak";
	private static TextToSpeech tts;
	private static volatile int started = -99;
	private static long count;

	private static boolean installed(Context c, String pkg) {
		try {
			c.getPackageManager().getPackageInfo(pkg, 0);
			return true;
		} catch (PackageManager.NameNotFoundException e) {
			return false;
		}
	}

	// the engine, started once (eSpeak NG's if it's there)
	private static synchronized TextToSpeech engine(Context c) {
		if (tts != null && started == TextToSpeech.SUCCESS)
			return tts;
		final CountDownLatch up = new CountDownLatch(1);
		TextToSpeech.OnInitListener told = new TextToSpeech.OnInitListener() {
			@Override
			public void onInit(int s) {
				started = s;
				up.countDown();
			}
		};
		Context app = c.getApplicationContext();
		tts = installed(c, ESPEAK) ? new TextToSpeech(app, told, ESPEAK) : new TextToSpeech(app, told);
		try {
			up.await(8, TimeUnit.SECONDS);
		} catch (InterruptedException e) {
		}
		return started == TextToSpeech.SUCCESS ? tts : null;
	}

	private static Locale locale(String code) {
		if (code == null || code.isEmpty())
			return Locale.getDefault();
		String[] parts = code.split("[-_]");
		return parts.length > 1 ? new Locale(parts[0], parts[1].toUpperCase()) : new Locale(parts[0]);
	}

	// whether there's an engine with the language (Code), or any (Code "")
	private static boolean can(Context c, String code) {
		TextToSpeech t = engine(c);
		if (t == null)
			return false;
		if (code.isEmpty())
			return true;
		return t.isLanguageAvailable(locale(code)) >= TextToSpeech.LANG_AVAILABLE;
	}

	// said (or saved, to Path), waiting till it's done: true if it was
	private static boolean say(Context c, String code, String rate, String text, String path) {
		TextToSpeech t = engine(c);
		if (t == null)
			return false;
		final CountDownLatch done = new CountDownLatch(1);
		final boolean[] good = { false };
		String id;
		synchronized (CabbySpeech.class) {
			id = "cabby-" + (++count);
			if (!code.isEmpty())
				t.setLanguage(locale(code));
			try {
				int words = Integer.parseInt(rate);
				if (words > 0)
					t.setSpeechRate(words / 175f);
			} catch (NumberFormatException e) {
			}
			final String mine = id;
			t.setOnUtteranceProgressListener(new UtteranceProgressListener() {
				@Override
				public void onStart(String u) {
				}

				@Override
				public void onDone(String u) {
					if (mine.equals(u)) {
						good[0] = true;
						done.countDown();
					}
				}

				@Override
				public void onError(String u) {
					if (mine.equals(u))
						done.countDown();
				}
			});
			int r = path.isEmpty() ? t.speak(text, TextToSpeech.QUEUE_FLUSH, new Bundle(), id)
				: t.synthesizeToFile(text, new Bundle(), new File(path), id);
			if (r != TextToSpeech.SUCCESS)
				return false;
		}
		try {
			done.await(15 + text.length() / 5, TimeUnit.SECONDS);
		} catch (InterruptedException e) {
		}
		return good[0];
	}

	// ---- hearing: Android's own speech recognizer (the phone's, often
	// without the internet), what's said heard as it's said. Started and
	// told on Android's UI thread; the program asks how it's going
	// ("speech hear state"): "hearing\tWORDS SO FAR", "heard\tWORDS",
	// "none" (nothing was made out), "asking" (the microphone asked for),
	// "error\tWHY", or "" (not started).

	private static SpeechRecognizer recognizer;
	private static volatile String hearing = "";

	private static String hear_start(final Activity a, final String code) {
		if (!SpeechRecognizer.isRecognitionAvailable(a))
			return "0";
		if (a.checkSelfPermission("android.permission.RECORD_AUDIO") != PackageManager.PERMISSION_GRANTED) {
			hearing = "asking";
			a.runOnUiThread(new Runnable() {
				@Override
				public void run() {
					a.requestPermissions(new String[] { "android.permission.RECORD_AUDIO" }, 7320);
				}
			});
			return "1";
		}
		hearing = "hearing\t";
		a.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				try {
					if (recognizer == null) {
						recognizer = SpeechRecognizer.createSpeechRecognizer(a);
						recognizer.setRecognitionListener(new RecognitionListener() {
							@Override public void onReadyForSpeech(Bundle b) {}
							@Override public void onBeginningOfSpeech() {}
							@Override public void onRmsChanged(float db) {}
							@Override public void onBufferReceived(byte[] b) {}
							@Override public void onEndOfSpeech() {}
							@Override public void onEvent(int t, Bundle b) {}
							@Override
							public void onError(int e) {
								boolean none = e == SpeechRecognizer.ERROR_NO_MATCH || e == SpeechRecognizer.ERROR_SPEECH_TIMEOUT;
								String so_far = hearing.startsWith("hearing\t") ? hearing.substring(8) : "";
								hearing = !so_far.isEmpty() ? "heard\t" + so_far : none ? "none" : "error\t" + e;
							}
							@Override
							public void onResults(Bundle b) {
								hearing = "heard\t" + first(b);
							}
							@Override
							public void onPartialResults(Bundle b) {
								String w = first(b);
								if (!w.isEmpty())
									hearing = "hearing\t" + w;
							}
						});
					}
					Intent i = new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH);
					i.putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL, RecognizerIntent.LANGUAGE_MODEL_FREE_FORM);
					i.putExtra(RecognizerIntent.EXTRA_PARTIAL_RESULTS, true);
					if (!code.isEmpty())
						i.putExtra(RecognizerIntent.EXTRA_LANGUAGE, code);
					recognizer.startListening(i);
				} catch (Exception e) {
					hearing = "error\t" + e;
				}
			}
		});
		return "1";
	}

	private static String first(Bundle b) {
		ArrayList<String> got = b == null ? null : b.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION);
		return got == null || got.isEmpty() || got.get(0) == null ? "" : got.get(0).replace("\t", " ");
	}

	private static String hear_stop(Activity a) {
		a.runOnUiThread(new Runnable() {
			@Override
			public void run() {
				if (recognizer != null)
					recognizer.stopListening();
			}
		});
		return "1";
	}

	// asked by a word, through CabbyPhone: "speech can" (a language's code,
	// or ""), "speech say" and "speech save" (language, rate, then the text,
	// and the file's path to save it in, between tabs), "speech stop"
	static String ask(Context c, String what, String arg) {
		String[] f = arg.split("\t", -1);
		switch (what) {
		case "speech can":
			return can(c, arg) ? "1" : "0";
		case "speech say":
			return f.length >= 3 && say(c, f[0], f[1], f[2], "") ? "1" : "0";
		case "speech save":
			return f.length >= 4 && say(c, f[0], f[1], f[2], f[3]) ? "1" : "0";
		case "speech stop":
			if (tts != null)
				tts.stop();
			return "1";
		case "speech espeak":
			return installed(c, ESPEAK) ? "1" : "0";
		case "speech hear can":
			return SpeechRecognizer.isRecognitionAvailable(c) ? "1" : "0";
		case "speech hear start":
			return c instanceof Activity ? hear_start((Activity) c, arg) : "0";
		case "speech hear stop":
			return c instanceof Activity ? hear_stop((Activity) c) : "0";
		case "speech hear state":
			return hearing;
		}
		return "";
	}
}
