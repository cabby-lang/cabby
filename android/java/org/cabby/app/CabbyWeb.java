// The web library for gui windows on Android (`use web` after `use gui`):
// each web.view is one of Android's own WebViews, laid over SDL's surface
// where the gui window has the page's place (runtime/webview_android.c
// says where). The program runs on SDL's thread, and a WebView is only to
// be touched on Android's own (the UI thread), so what the program asks
// for is posted there, and what the WebView says comes back as events
// (cabbyWebEvent), which the C side queues and hands the program as the
// window looks for them.
package org.cabby.app;

import android.Manifest;
import android.app.Activity;
import android.app.DownloadManager;
import android.content.Context;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.net.http.SslError;
import android.net.Uri;
import android.os.Environment;
import android.os.Message;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.CookieManager;
import android.webkit.GeolocationPermissions;
import android.webkit.JavascriptInterface;
import android.webkit.PermissionRequest;
import android.webkit.RenderProcessGoneDetail;
import android.webkit.SslErrorHandler;
import android.webkit.URLUtil;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebStorage;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.RelativeLayout;
import java.io.File;
import java.io.FileOutputStream;
import java.util.ArrayList;
import java.util.HashMap;

class CabbyWeb {
	// what the page's script sends with window.webkit.messageHandlers.cabby.postMessage
	// (as in WebKit, where the desktop's pages are drawn), and Cabby's own
	// window.cabby.postMessage
	private static final String SHIM =
		"(function(){if(window.__cabby_shim)return;window.__cabby_shim=1;var c=window.cabbyAndroid;"
		+ "var h={postMessage:function(m){c.postMessage(typeof m==='string'?m:JSON.stringify(m));}};"
		+ "window.webkit=window.webkit||{};window.webkit.messageHandlers=window.webkit.messageHandlers||{};"
		+ "window.webkit.messageHandlers.cabby=h;})();";

	static final int ASK_MEDIA = 8101, ASK_PLACE = 8102;

	final Activity activity;
	private final HashMap<Integer, Page> pages = new HashMap<>();
	private int lastId;

	CabbyWeb(Activity a) {
		activity = a;
	}

	class Page {
		final int id;
		WebView w;
		boolean privateOne, newViews, openHandler, crashed;
		int x, y, width = 1, height = 1;
		boolean shown;
		final ArrayList<String> scripts = new ArrayList<>();
		PermissionRequest pending;
		GeolocationPermissions.Callback pendingPlace;
		String pendingOrigin;
		String lastUrl = "";
		// (a program's own page given before the view had its size: given
		// again once it has it, as a page made at no width is shown zoomed
		// in, far too big)
		String earlyHtml, earlyBase;

		Page(int id) {
			this.id = id;
		}
	}

	// ---- from the program (SDL's thread): each posted to the UI thread

	// a new view's number, its WebView made on the UI thread a moment later
	int make(final boolean privateOne) {
		final int id;
		synchronized (this) {
			id = ++lastId;
		}
		activity.runOnUiThread(() -> {
			Page p = new Page(id);
			p.privateOne = privateOne;
			pages.put(id, p);
			build(p, null);
		});
		return id;
	}

	// the program's word for a view: what, then its words and number
	String call(final int id, final String what, final String a, final String b, final double n) {
		if (what.equals("download_state"))
			return downloadState((long) n);
		if (what.equals("download_cancel")) {
			DownloadManager dm = (DownloadManager) activity.getSystemService(Context.DOWNLOAD_SERVICE);
			if (dm != null)
				dm.remove((long) n);
			return "";
		}
		if (what.equals("forget")) {
			activity.runOnUiThread(() -> {
				CookieManager.getInstance().removeAllCookies(null);
				WebStorage.getInstance().deleteAllData();
				for (Page p : pages.values())
					if (p.w != null)
						p.w.clearCache(true);
			});
			return "";
		}
		activity.runOnUiThread(() -> {
			Page p = pages.get(id);
			if (p == null)
				return;
			try {
				act(p, what, a, b, n);
			} catch (Exception e) {
				// (a view gone, or a word it didn't understand: nothing done)
			}
		});
		return "";
	}

	private void act(Page p, String what, String a, String b, double n) {
		WebView w = p.w;
		switch (what) {
		case "place": {
			// its place on the screen, in pixels: "x y width height"
			String[] v = a.split(" ");
			p.x = Integer.parseInt(v[0]);
			p.y = Integer.parseInt(v[1]);
			p.width = Math.max(1, Integer.parseInt(v[2]));
			p.height = Math.max(1, Integer.parseInt(v[3]));
			place(p);
			return;
		}
		case "shown":
			p.shown = n != 0;
			place(p);
			return;
		case "new_views":
			p.newViews = n != 0;
			return;
		case "open_handler":
			p.openHandler = n != 0;
			return;
		case "script":
			p.scripts.add(a);
			return;
		}
		if (w == null)
			return;
		switch (what) {
		case "go":
			if (p.crashed)
				build(p, null);
			p.w.loadUrl(a);
			break;
		case "html":
			// (no base: at about:blank, as WebKit has it, which is how a
			// program tells its own pages' messages from a site's)
			w.loadDataWithBaseURL(b.isEmpty() ? "about:blank" : b, withShim(a), "text/html", "utf-8",
					      b.isEmpty() ? "about:blank" : b);
			if (w.getWidth() == 0) {
				p.earlyHtml = a;
				p.earlyBase = b;
			} else
				p.earlyHtml = null;
			break;
		case "back":
			w.goBack();
			break;
		case "forward":
			w.goForward();
			break;
		case "reload":
			if (p.crashed) {
				String url = p.lastUrl;
				build(p, null);
				p.w.loadUrl(url);
			} else
				w.reload();
			break;
		case "reload_fresh":
			w.clearCache(false);
			w.reload();
			break;
		case "stop":
			w.stopLoading();
			break;
		case "zoom":
			w.getSettings().setTextZoom((int) Math.round(n * 100));
			break;
		case "focus":
			w.requestFocus();
			break;
		case "unfocus":
			if (w.hasFocus()) {
				keyboard_away(w);
				w.clearFocus();
				CabbyActivity.focusWindow();
			}
			break;
		case "muted":
			w.evaluateJavascript("document.querySelectorAll('video,audio').forEach(function(e){e.muted=" + (n != 0) + "})", null);
			break;
		case "answer":
			answer(p, n != 0);
			break;
		case "find":
			if (a.isEmpty()) {
				w.clearMatches();
				event(p.id, "found", "", "", 0);
			} else
				w.findAllAsync(a);
			break;
		case "find_next":
			w.findNext(true);
			break;
		case "find_previous":
			w.findNext(false);
			break;
		case "run":
			w.evaluateJavascript(a, null);
			break;
		case "snapshot":
			snapshot(p, a, (int) n);
			break;
		case "close":
			ViewGroup parent = (ViewGroup) w.getParent();
			if (parent != null)
				parent.removeView(w);
			w.stopLoading();
			w.destroy();
			p.w = null;
			pages.remove(p.id);
			break;
		}
	}

	// (the program's own page, with the shim in it before its own scripts:
	// a page from a site has it as it starts, which is usually before
	// them, but Android has no way to be sure without AndroidX)
	private static String withShim(String html) {
		String lower = html.toLowerCase();
		int at = lower.indexOf("<head");
		if (at < 0)
			at = lower.indexOf("<body");
		int end = at >= 0 ? html.indexOf('>', at) : -1;
		String tag = "<script>" + SHIM + "</script>";
		if (end < 0)
			return tag + html;
		return html.substring(0, end + 1) + tag + html.substring(end + 1);
	}

	// ---- the WebView, and what it says

	private void build(final Page p, WebView given) {
		if (p.w != null) {
			ViewGroup parent = (ViewGroup) p.w.getParent();
			if (parent != null)
				parent.removeView(p.w);
			p.w.destroy();
		}
		p.crashed = false;
		final WebView w = given != null ? given : new WebView(activity);
		p.w = w;
		w.addOnLayoutChangeListener(new View.OnLayoutChangeListener() {
			@Override
			public void onLayoutChange(View v, int l, int t, int r, int b2, int ol, int ot, int or, int ob) {
				if (r - l > 0 && p.earlyHtml != null) {
					String html = p.earlyHtml, base = p.earlyBase;
					p.earlyHtml = null;
					w.post(new Runnable() {
						@Override
						public void run() {
							w.loadDataWithBaseURL(base.isEmpty() ? "about:blank" : base, withShim(html), "text/html", "utf-8",
									      base.isEmpty() ? "about:blank" : base);
						}
					});
				}
			}
		});
		WebSettings s = w.getSettings();
		s.setJavaScriptEnabled(true);
		s.setDomStorageEnabled(true);
		s.setDatabaseEnabled(true);
		s.setSupportMultipleWindows(true);
		s.setJavaScriptCanOpenWindowsAutomatically(false);
		s.setMediaPlaybackRequiresUserGesture(false);
		s.setBuiltInZoomControls(true);
		s.setDisplayZoomControls(false);
		s.setLoadWithOverviewMode(true);
		s.setUseWideViewPort(true);
		s.setGeolocationEnabled(true);
		if (p.privateOne) {
			// (Android's WebViews share one store of cookies in an app: a
			// private view keeps nothing new in its cache, at least)
			s.setCacheMode(WebSettings.LOAD_NO_CACHE);
		}
		CookieManager.getInstance().setAcceptThirdPartyCookies(w, false);
		w.addJavascriptInterface(new Object() {
			@JavascriptInterface
			public void postMessage(String m) {
				event(p.id, "message", m == null ? "" : m, "", 0);
			}
		}, "cabbyAndroid");
		// (touched, it has the keys: the window's told, so that a touch on
		// the window's own things after takes them back)
		w.setOnFocusChangeListener((v, has) -> {
			if (has)
				event(p.id, "focused", "", "", 0);
		});
		w.setFindListener((active, count, done) -> {
			if (done)
				event(p.id, "found", "", "", count);
		});
		w.setDownloadListener((url, agent, disposition, mime, length) -> download(p, url, agent, disposition, mime));
		w.setWebViewClient(new WebViewClient() {
			@Override
			public void onPageStarted(WebView v, String url, Bitmap icon) {
				v.evaluateJavascript(SHIM, null);
				p.lastUrl = url == null ? "" : url;
				event(p.id, "started", p.lastUrl, "", 0);
				state(p);
			}

			@Override
			public void onPageFinished(WebView v, String url) {
				v.evaluateJavascript(SHIM, null);
				for (String js : p.scripts)
					v.evaluateJavascript(js, null);
				state(p);
				event(p.id, "loaded", "", "", 0);
			}

			@Override
			public void doUpdateVisitedHistory(WebView v, String url, boolean reload) {
				if (url != null)
					p.lastUrl = url;
				state(p);
			}

			@Override
			public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) {
				String scheme = r.getUrl().getScheme();
				if (scheme == null || scheme.equals("http") || scheme.equals("https") || scheme.equals("about")
				    || scheme.equals("data") || scheme.equals("file") || scheme.equals("blob") || scheme.equals("javascript"))
					return false;
				// (mailto:, tel:, intent: — the phone's own apps)
				try {
					activity.startActivity(new android.content.Intent(android.content.Intent.ACTION_VIEW, r.getUrl()));
				} catch (Exception e) {
					// (nothing that opens it)
				}
				return true;
			}

			@Override
			public void onReceivedSslError(WebView v, SslErrorHandler h, SslError e) {
				h.cancel();
				event(p.id, "insecure", "", "", 0);
			}

			@Override
			public boolean onRenderProcessGone(WebView v, RenderProcessGoneDetail d) {
				p.crashed = true;
				ViewGroup parent = (ViewGroup) v.getParent();
				if (parent != null)
					parent.removeView(v);
				v.destroy();
				if (p.w == v)
					p.w = null;
				event(p.id, "crashed", "", "", 0);
				return true;
			}
		});
		w.setWebChromeClient(new WebChromeClient() {
			@Override
			public void onProgressChanged(WebView v, int percent) {
				event(p.id, "progress", "", "", percent / 100.0);
			}

			@Override
			public void onReceivedTitle(WebView v, String title) {
				event(p.id, "title", title == null ? "" : title, "", 0);
			}

			@Override
			public void onReceivedIcon(WebView v, Bitmap icon) {
				try {
					File f = new File(activity.getCacheDir(), "cabby-web-icon-" + p.id + ".png");
					FileOutputStream o = new FileOutputStream(f);
					icon.compress(Bitmap.CompressFormat.PNG, 100, o);
					o.close();
					event(p.id, "icon", f.getAbsolutePath(), "", 0);
				} catch (Exception e) {
					// (no icon, then)
				}
			}

			@Override
			public boolean onCreateWindow(WebView v, boolean dialog, boolean gesture, Message result) {
				if (p.newViews) {
					// a view of its own, still the opener's (a sign-in's pop-up)
					final int nid;
					synchronized (CabbyWeb.this) {
						nid = ++lastId;
					}
					Page np = new Page(nid);
					np.privateOne = p.privateOne;
					pages.put(nid, np);
					build(np, null);
					((WebView.WebViewTransport) result.obj).setWebView(np.w);
					result.sendToTarget();
					event(p.id, "opened", "", "", nid);
					return true;
				}
				if (!p.openHandler || !gesture)
					return false;
				// (its address, for the program to open as it likes: the
				// address a WebView of no use is asked to go to, first)
				final WebView catcher = new WebView(activity);
				catcher.setWebViewClient(new WebViewClient() {
					boolean told;

					@Override
					public boolean shouldOverrideUrlLoading(WebView c, WebResourceRequest r) {
						tell(r.getUrl().toString());
						return true;
					}

					@Override
					public void onPageStarted(WebView c, String url, Bitmap icon) {
						tell(url);
					}

					void tell(String url) {
						if (told || url == null || url.equals("about:blank"))
							return;
						told = true;
						event(p.id, "wanted", url, "", 0);
						catcher.post(catcher::destroy);
					}
				});
				((WebView.WebViewTransport) result.obj).setWebView(catcher);
				result.sendToTarget();
				return true;
			}

			@Override
			public void onCloseWindow(WebView v) {
				event(p.id, "close", "", "", 0);
			}

			@Override
			public void onPermissionRequest(PermissionRequest r) {
				boolean camera = false, microphone = false;
				for (String res : r.getResources()) {
					if (res.equals(PermissionRequest.RESOURCE_VIDEO_CAPTURE))
						camera = true;
					else if (res.equals(PermissionRequest.RESOURCE_AUDIO_CAPTURE))
						microphone = true;
				}
				if (!camera && !microphone) {
					r.deny();
					return;
				}
				if (p.pending != null)
					p.pending.deny();
				p.pending = r;
				String what = camera && microphone ? "camera and microphone" : camera ? "camera" : "microphone";
				event(p.id, "ask", what, r.getOrigin().getHost() == null ? r.getOrigin().toString() : r.getOrigin().getHost(), 0);
			}

			@Override
			public void onPermissionRequestCanceled(PermissionRequest r) {
				if (p.pending == r)
					p.pending = null;
			}

			@Override
			public void onGeolocationPermissionsShowPrompt(String origin, GeolocationPermissions.Callback cb) {
				if (p.pendingPlace != null)
					p.pendingPlace.invoke(p.pendingOrigin, false, false);
				p.pendingPlace = cb;
				p.pendingOrigin = origin;
				Uri u = Uri.parse(origin);
				event(p.id, "ask", "location", u.getHost() == null ? origin : u.getHost(), 0);
			}
		});
		ViewGroup layout = (ViewGroup) org.libsdl.app.SDLActivity.getContentView();
		if (layout != null)
			layout.addView(w, new RelativeLayout.LayoutParams(p.width, p.height));
		place(p);
	}

	private void place(Page p) {
		if (p.w == null)
			return;
		ViewGroup.LayoutParams lp = p.w.getLayoutParams();
		if (lp != null && (lp.width != p.width || lp.height != p.height)) {
			lp.width = p.width;
			lp.height = p.height;
			p.w.setLayoutParams(lp);
		}
		p.w.setX(p.x);
		p.w.setY(p.y);
		int vis = p.shown ? View.VISIBLE : View.INVISIBLE;
		if (p.w.getVisibility() != vis) {
			if (!p.shown && p.w.hasFocus()) {
				keyboard_away(p.w);
				p.w.clearFocus();
				CabbyActivity.focusWindow();
			}
			p.w.setVisibility(vis);
		}
	}

	// the phone's keyboard put away (a page's, which stays up on its own
	// when the page it was typing into is hidden)
	private void keyboard_away(View v) {
		android.view.inputmethod.InputMethodManager im =
			(android.view.inputmethod.InputMethodManager) activity.getSystemService(Context.INPUT_METHOD_SERVICE);
		if (im != null)
			im.hideSoftInputFromWindow(v.getWindowToken(), 0);
	}

	// what the program asks about a view, as it is now (sent, not asked:
	// the program's thread can't ask a WebView)
	private void state(Page p) {
		WebView w = p.w;
		if (w == null)
			return;
		String url = w.getUrl();
		event(p.id, "address", url == null ? "" : url, "", 0);
		event(p.id, "history", "", "", (w.canGoBack() ? 1 : 0) | (w.canGoForward() ? 2 : 0));
	}

	// ---- permissions: the program's answer, then Android's own question
	// (whether the app may use the camera at all), the first time

	private void answer(Page p, boolean yes) {
		if (p.pendingPlace != null) {
			GeolocationPermissions.Callback cb = p.pendingPlace;
			String origin = p.pendingOrigin;
			p.pendingPlace = null;
			if (yes && !allowed(Manifest.permission.ACCESS_FINE_LOCATION)) {
				waiting = () -> cb.invoke(origin, allowed(Manifest.permission.ACCESS_FINE_LOCATION)
								   || allowed(Manifest.permission.ACCESS_COARSE_LOCATION), false);
				activity.requestPermissions(new String[] { Manifest.permission.ACCESS_FINE_LOCATION,
									   Manifest.permission.ACCESS_COARSE_LOCATION }, ASK_PLACE);
			} else
				cb.invoke(origin, yes, false);
			return;
		}
		final PermissionRequest r = p.pending;
		p.pending = null;
		if (r == null)
			return;
		if (!yes) {
			r.deny();
			return;
		}
		ArrayList<String> need = new ArrayList<>();
		for (String res : r.getResources()) {
			if (res.equals(PermissionRequest.RESOURCE_VIDEO_CAPTURE) && !allowed(Manifest.permission.CAMERA))
				need.add(Manifest.permission.CAMERA);
			if (res.equals(PermissionRequest.RESOURCE_AUDIO_CAPTURE) && !allowed(Manifest.permission.RECORD_AUDIO))
				need.add(Manifest.permission.RECORD_AUDIO);
		}
		final int page = p.id;
		Runnable grant = () -> {
			ArrayList<String> ok = new ArrayList<>();
			for (String res : r.getResources()) {
				if (res.equals(PermissionRequest.RESOURCE_VIDEO_CAPTURE) && allowed(Manifest.permission.CAMERA))
					ok.add(res);
				if (res.equals(PermissionRequest.RESOURCE_AUDIO_CAPTURE) && allowed(Manifest.permission.RECORD_AUDIO))
					ok.add(res);
			}
			if (ok.isEmpty()) {
				r.deny();
				return;
			}
			r.grant(ok.toArray(new String[0]));
			for (String res : ok)
				event(page, res.equals(PermissionRequest.RESOURCE_VIDEO_CAPTURE) ? "using_camera" : "using_microphone", "", "", 1);
		};
		if (need.isEmpty())
			grant.run();
		else {
			waiting = grant;
			activity.requestPermissions(need.toArray(new String[0]), ASK_MEDIA);
		}
	}

	private Runnable waiting;

	// whether one of the pages has the keys (on the UI thread)
	boolean pageHasFocus() {
		for (Page p : pages.values())
			if (p.w != null && p.w.hasFocus())
				return true;
		return false;
	}

	boolean allowed(String permission) {
		return activity.checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED;
	}

	// (CabbyActivity's onRequestPermissionsResult: true if it was ours)
	boolean permissionAnswered(int code) {
		if (code != ASK_MEDIA && code != ASK_PLACE)
			return false;
		Runnable r = waiting;
		waiting = null;
		if (r != null)
			r.run();
		return true;
	}

	// ---- a picture of what's showing, Width pixels across, as a PNG

	private void snapshot(Page p, String path, int width) {
		WebView w = p.w;
		if (w.getWidth() < 1 || w.getHeight() < 1)
			return;
		try {
			int sw = width > 0 && width < w.getWidth() ? width : w.getWidth();
			float k = (float) sw / w.getWidth();
			int sh = Math.max(1, Math.round(w.getHeight() * k));
			Bitmap b = Bitmap.createBitmap(sw, sh, Bitmap.Config.ARGB_8888);
			Canvas c = new Canvas(b);
			c.scale(k, k);
			c.translate(-w.getScrollX(), -w.getScrollY());
			w.draw(c);
			File part = new File(path + ".part");
			FileOutputStream o = new FileOutputStream(part);
			b.compress(Bitmap.CompressFormat.PNG, 90, o);
			o.close();
			b.recycle();
			part.renameTo(new File(path));
			event(p.id, "changed", "", "", 0);
		} catch (Exception e) {
			// (no picture)
		}
	}

	// ---- downloads: Android's download manager saves them in Downloads

	private void download(Page p, String url, String agent, String disposition, String mime) {
		try {
			String name = URLUtil.guessFileName(url, disposition, mime);
			DownloadManager.Request r = new DownloadManager.Request(Uri.parse(url));
			String cookies = CookieManager.getInstance().getCookie(url);
			if (cookies != null)
				r.addRequestHeader("Cookie", cookies);
			if (agent != null)
				r.addRequestHeader("User-Agent", agent);
			r.setMimeType(mime);
			r.setTitle(name);
			r.setNotificationVisibility(DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED);
			r.setDestinationInExternalPublicDir(Environment.DIRECTORY_DOWNLOADS, name);
			DownloadManager dm = (DownloadManager) activity.getSystemService(Context.DOWNLOAD_SERVICE);
			long n = dm.enqueue(r);
			String path = new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS), name)
					      .getAbsolutePath();
			event(0, "download", name, path + "\n" + url, n);
		} catch (Exception e) {
			// (not saved)
		}
	}

	// "received size status": status 0 going, 1 done, 2 failed, 3 gone (cancelled)
	private String downloadState(long n) {
		DownloadManager dm = (DownloadManager) activity.getSystemService(Context.DOWNLOAD_SERVICE);
		if (dm == null)
			return "0 0 2";
		Cursor c = dm.query(new DownloadManager.Query().setFilterById(n));
		if (c == null)
			return "0 0 3";
		try {
			if (!c.moveToFirst())
				return "0 0 3";
			long got = c.getLong(c.getColumnIndexOrThrow(DownloadManager.COLUMN_BYTES_DOWNLOADED_SO_FAR));
			long size = c.getLong(c.getColumnIndexOrThrow(DownloadManager.COLUMN_TOTAL_SIZE_BYTES));
			int st = c.getInt(c.getColumnIndexOrThrow(DownloadManager.COLUMN_STATUS));
			int s = st == DownloadManager.STATUS_SUCCESSFUL ? 1 : st == DownloadManager.STATUS_FAILED ? 2 : 0;
			return got + " " + size + " " + s;
		} finally {
			c.close();
		}
	}

	private static void event(int id, String what, String a, String b, double n) {
		CabbyActivity.cabbyWebEvent(id, what, a, b, n);
	}
}
