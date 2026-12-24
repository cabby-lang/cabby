/* webview_mac.m — the web library for gui windows on a Mac (`use web` after
 * `use gui`, lib/guiweb.hby), with the Mac's own WebKit (WKWebView, the
 * engine Safari is) in place of WPE WebKit (runtime/webview.c, on Linux).
 *
 * Each web.view is a WKWebView laid over the gui window's own view, where
 * the window has its page (the gui library tells it, through
 * page_source.h's place, each time it's drawn), as Android's WebView is
 * (runtime/webview_android.c). It draws itself and takes the mouse and
 * the keys itself. A window run by a test script, which has no window on
 * the screen, keeps its pages in a window of their own, never shown.
 *
 * Everything happens on the program's thread (a Mac's main one, AppKit's):
 * what WebKit says (a page loaded, its title, a script's message) comes in
 * as the run loop turns, is kept, and is handed to the program's handlers
 * as the window looks for them (pump), as on Android.
 *
 * What a Mac's WKWebView doesn't do, as WPE does: a session's proxy (its
 * own needs macOS 14 and a Network framework proxy: not yet), keeping other
 * sites' cookies or not (Safari's tracking prevention decides), knowing
 * whether a page plays sound, sharing the screen; a page's mute is its
 * media elements muted. */

#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>

#include "page_source.h"

#include <objc/runtime.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
	void *obj;
	void *fn;
} Handler;

/* ------------------------------------------------------------- gui.c's */

static int64_t (*host_window_of)(int64_t vid);
static void (*host_call)(void *obj, void *fn, int64_t win);
static int64_t (*host_add_page)(int64_t box, void *page);
static int64_t (*host_add_page_beside)(int64_t vid, void *page);
static void (*host_remove_page)(int64_t vid);
static void (*host_focus)(int64_t vid);
static void *(*host_native)(int64_t win);

static void find_host(void)
{
	if (host_call)
		return;
	host_add_page = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gui_add_page");
	host_add_page_beside = (int64_t (*)(int64_t, void *))dlsym(RTLD_DEFAULT, "cby_gui_add_page_beside");
	host_remove_page = (void (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_remove_page");
	host_focus = (void (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_focus_item");
	host_window_of = (int64_t (*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_window_of");
	host_call = (void (*)(void *, void *, int64_t))dlsym(RTLD_DEFAULT, "cby_gui_call");
	host_native = (void *(*)(int64_t))dlsym(RTLD_DEFAULT, "cby_gui_window_native");
	if (!host_add_page || !host_add_page_beside || !host_remove_page || !host_focus || !host_window_of || !host_call ||
	    !host_native) {
		fprintf(stderr, "web: the gui library isn't loaded (a web view goes in a gui window: use gui)\n");
		exit(1);
	}
}

/* ------------------------------------------------------------- what's kept of a view */

@class CabbyWebHost;

typedef struct View {
	CbyPageSource src;
	int64_t gid;                  /* the gui window's page item */
	int64_t session;
	void *host;                   /* (CabbyWebHost, retained) */
	Handler changed, loaded, open, ask, message, opened_view, closing;
	char *address, *title, *wanted, *message_text, *asked, *asked_by, *icon;
	int64_t last_opened;
	double progress, zoom;
	int loading, can_back, can_forward, insecure, crashed, found, finding;
	int using_camera, using_microphone, muted;
	int px, py, pw, ph, placed;   /* where it was last said to be, in the screen's pixels */
	int shown, closed, focused;
	int dirty;                    /* its on_change, at the end of this look */
} View;

static View **views;
static int nviews;

static View *view(int64_t vid)
{
	if (vid < 1 || vid > nviews) {
		fprintf(stderr, "web: a view used before it was added to a window\n");
		exit(1);
	}
	return views[vid - 1];
}

static void set_str(char **p, const char *s)
{
	free(*p);
	*p = strdup(s ? s : "");
}

static int64_t calling;

static void call(int64_t vid, Handler h)
{
	if (!h.fn)
		return;
	int64_t was = calling;
	calling = vid;
	host_call(h.obj, h.fn, host_window_of(view(vid)->gid));
	calling = was;
}

int cby_page_is_calling(int64_t vid) { return calling == vid; }

/* what WebKit said, kept for pump: the handler to call, for which view */
typedef struct Event {
	int64_t vid;
	int what;                     /* EV_ below */
	struct Event *next;
} Event;

enum { EV_LOADED = 1, EV_OPEN, EV_ASK, EV_MESSAGE, EV_OPENED, EV_CLOSE, EV_DOWNLOAD };

static Event *queue_first, *queue_last;

static void queue(int64_t vid, int what)
{
	Event *e = calloc(1, sizeof *e);
	e->vid = vid;
	e->what = what;
	if (queue_last)
		queue_last->next = e;
	else
		queue_first = e;
	queue_last = e;
}

static int view_focused(int64_t vid) { return vid >= 1 && vid <= nviews && views[vid - 1]->focused; }

/* ---- downloads */

typedef struct Download {
	char *name, *path, *address;
	long long received, size;
	int done, failed, cancelled;
	void *download;               /* (WKDownload, retained) */
} Download;

static Download *downloads;
static int ndownloads;
static Handler on_download;

static int64_t new_view(WKWebView *web, int64_t sess, int64_t box, int64_t beside);

/* ------------------------------------------------------------- the sessions */

static WKWebsiteDataStore *private_stores[64];   /* [i]: session i's, if it's private */
static int nsessions = 1;

/* a session's store: the Mac's own (kept between runs), or one kept in
 * memory alone (a private session) */
static WKWebsiteDataStore *store_of(int64_t sess)
{
	if (sess > 0 && sess < nsessions && private_stores[sess])
		return private_stores[sess];
	return [WKWebsiteDataStore defaultDataStore];
}

/* ------------------------------------------------------------- the web view itself

 * A WKWebView takes the keys itself (as the window's first responder),
 * where gui doesn't see it happen: a page clicked, or a page's script
 * focusing a field as it loads. Clicked, it tells gui (the window's keys
 * are the page's: EV_FOCUS), and otherwise it takes them only when gui
 * gave them, so a page loading doesn't take them from an address bar
 * being typed into. */

enum { EV_FOCUS_FIRST = 100 };
static void queue(int64_t vid, int what);
static int view_focused(int64_t vid);

@interface CabbyWKWebView : WKWebView
@property int64_t vid;
@end

@implementation CabbyWKWebView
- (BOOL)becomeFirstResponder
{
	NSEvent *e = NSApp.currentEvent;
	BOOL clicked = e && (e.type == NSEventTypeLeftMouseDown || e.type == NSEventTypeRightMouseDown ||
			     e.type == NSEventTypeOtherMouseDown);
	if (!view_focused(self.vid)) {
		if (!clicked)
			return NO;
		queue(self.vid, EV_FOCUS_FIRST);
	}
	return [super becomeFirstResponder];
}
@end

/* ------------------------------------------------------------- the view's host: WebKit's delegate */

@interface CabbyWebHost : NSObject <WKNavigationDelegate, WKUIDelegate, WKScriptMessageHandler, WKDownloadDelegate>
@property(strong) WKWebView *web;
@property(strong) NSWindow *ownWindow;          /* (a test script's: never shown) */
@property(copy) void (^askDone)(WKPermissionDecision);
@property int64_t vid;
@end

static void observe(CabbyWebHost *h);

@implementation CabbyWebHost

- (void)observeValueForKeyPath:(NSString *)key ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
	(void)object, (void)change, (void)context;
	int64_t vid = self.vid;
	if (vid < 1 || vid > nviews || views[vid - 1]->closed)
		return;
	View *v = views[vid - 1];
	WKWebView *w = self.web;
	if ([key isEqualToString:@"title"]) {
		set_str(&v->title, w.title.UTF8String);
	} else if ([key isEqualToString:@"URL"]) {
		NSString *a = w.URL.absoluteString;
		if (a && ![a hasPrefix:@"data:"] && ![a isEqualToString:@"about:blank"])
			set_str(&v->address, a.UTF8String);
	} else if ([key isEqualToString:@"estimatedProgress"]) {
		v->progress = w.estimatedProgress;
	} else if ([key isEqualToString:@"canGoBack"] || [key isEqualToString:@"canGoForward"]) {
		v->can_back = w.canGoBack;
		v->can_forward = w.canGoForward;
	} else if ([key isEqualToString:@"loading"]) {
		v->loading = w.loading;
	} else if ([key isEqualToString:@"hasOnlySecureContent"]) {
		v->insecure = !w.hasOnlySecureContent;
	} else if ([key isEqualToString:@"cameraCaptureState"]) {
		v->using_camera = w.cameraCaptureState == WKMediaCaptureStateActive;
	} else if ([key isEqualToString:@"microphoneCaptureState"]) {
		v->using_microphone = w.microphoneCaptureState == WKMediaCaptureStateActive;
	}
	v->dirty = 1;
}

/* ---- going places */

- (void)webView:(WKWebView *)w didStartProvisionalNavigation:(WKNavigation *)nav
{
	(void)nav;
	int64_t vid = self.vid;
	if (vid < 1 || vid > nviews)
		return;
	View *v = views[vid - 1];
	v->loading = 1;
	v->crashed = 0;
	v->insecure = 0;
	v->using_camera = v->using_microphone = 0;
	NSString *a = w.URL.absoluteString;
	if (a && ![a hasPrefix:@"data:"])
		set_str(&v->address, a.UTF8String);
	v->dirty = 1;
}

- (void)webView:(WKWebView *)w didFinishNavigation:(WKNavigation *)nav
{
	(void)nav;
	int64_t vid = self.vid;
	if (vid < 1 || vid > nviews)
		return;
	View *v = views[vid - 1];
	v->loading = 0;
	v->progress = 1;
	v->can_back = w.canGoBack;
	v->can_forward = w.canGoForward;
	queue(vid, EV_LOADED);
	[self findIcon];
}

- (void)failed:(NSError *)error
{
	int64_t vid = self.vid;
	if (vid < 1 || vid > nviews)
		return;
	View *v = views[vid - 1];
	v->loading = 0;
	/* (stopped, or turned into a download: not a page that failed) */
	if (!([error.domain isEqualToString:NSURLErrorDomain] && error.code == NSURLErrorCancelled) &&
	    !([error.domain isEqualToString:@"WebKitErrorDomain"] && error.code == 102))
		queue(vid, EV_LOADED);
	v->dirty = 1;
}

- (void)webView:(WKWebView *)w didFailProvisionalNavigation:(WKNavigation *)nav withError:(NSError *)error
{
	(void)w, (void)nav;
	[self failed:error];
}

- (void)webView:(WKWebView *)w didFailNavigation:(WKNavigation *)nav withError:(NSError *)error
{
	(void)w, (void)nav;
	[self failed:error];
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w
{
	(void)w;
	int64_t vid = self.vid;
	if (vid < 1 || vid > nviews)
		return;
	views[vid - 1]->crashed = 1;
	views[vid - 1]->loading = 0;
	views[vid - 1]->dirty = 1;
}

- (void)webView:(WKWebView *)w
	decidePolicyForNavigationAction:(WKNavigationAction *)action
			decisionHandler:(void (^)(WKNavigationActionPolicy))decide
{
	(void)w;
	/* (a link that wants a tab or window of its own, where the program
	 * makes its tabs (on_open), and doesn't link it to this page
	 * (on_new_view): asked here, before WebKit's pop-up blocking) */
	int64_t vid = self.vid;
	if (!action.targetFrame && vid >= 1 && vid <= nviews && !views[vid - 1]->opened_view.fn) {
		View *v = views[vid - 1];
		if (v->open.fn) {
			NSString *a = action.request.URL.absoluteString;
			set_str(&v->wanted, a ? a.UTF8String : "");
			queue(vid, EV_OPEN);
		}
		decide(WKNavigationActionPolicyCancel);
		return;
	}
	decide(action.shouldPerformDownload ? WKNavigationActionPolicyDownload : WKNavigationActionPolicyAllow);
}

- (void)webView:(WKWebView *)w
	decidePolicyForNavigationResponse:(WKNavigationResponse *)response
			  decisionHandler:(void (^)(WKNavigationResponsePolicy))decide
{
	(void)w;
	/* (what a page can't show, saved: a download) */
	BOOL attachment = NO;
	if ([response.response isKindOfClass:[NSHTTPURLResponse class]]) {
		NSString *cd = [(NSHTTPURLResponse *)response.response valueForHTTPHeaderField:@"Content-Disposition"];
		attachment = cd && [cd.lowercaseString hasPrefix:@"attachment"];
	}
	decide(!response.canShowMIMEType || attachment ? WKNavigationResponsePolicyDownload : WKNavigationResponsePolicyAllow);
}

- (void)webView:(WKWebView *)w navigationAction:(WKNavigationAction *)a didBecomeDownload:(WKDownload *)d
{
	(void)w, (void)a;
	d.delegate = self;
}

- (void)webView:(WKWebView *)w navigationResponse:(WKNavigationResponse *)r didBecomeDownload:(WKDownload *)d
{
	(void)w, (void)r;
	d.delegate = self;
}

/* ---- downloads: into the Downloads folder, a name already there numbered */

- (void)download:(WKDownload *)d
	decideDestinationUsingResponse:(NSURLResponse *)response
		     suggestedFilename:(NSString *)name
		     completionHandler:(void (^)(NSURL *))done
{
	const char *home = getenv("HOME");
	NSString *folder = [(home && *home ? [NSString stringWithUTF8String:home] : NSHomeDirectory()) stringByAppendingPathComponent:@"Downloads"];
	[[NSFileManager defaultManager] createDirectoryAtPath:folder withIntermediateDirectories:YES attributes:nil error:nil];
	NSString *base = name.length ? name : @"download";
	NSString *path = [folder stringByAppendingPathComponent:base];
	for (int n = 1; [[NSFileManager defaultManager] fileExistsAtPath:path]; n++) {
		NSString *ext = base.pathExtension;
		NSString *stem = base.stringByDeletingPathExtension;
		NSString *numbered = ext.length ? [NSString stringWithFormat:@"%@ (%d).%@", stem, n, ext]
						: [NSString stringWithFormat:@"%@ (%d)", stem, n];
		path = [folder stringByAppendingPathComponent:numbered];
	}
	downloads = realloc(downloads, sizeof *downloads * (size_t)(ndownloads + 1));
	Download *x = &downloads[ndownloads++];
	memset(x, 0, sizeof *x);
	x->name = strdup(path.lastPathComponent.UTF8String);
	x->path = strdup(path.UTF8String);
	x->address = strdup(response.URL.absoluteString.UTF8String ? response.URL.absoluteString.UTF8String : "");
	x->size = response.expectedContentLength > 0 ? response.expectedContentLength : 0;
	x->download = (__bridge_retained void *)d;
	queue(0, EV_DOWNLOAD);
	done([NSURL fileURLWithPath:path]);
}

static Download *download_of(WKDownload *d)
{
	for (int i = 0; i < ndownloads; i++)
		if (downloads[i].download == (__bridge void *)d)
			return &downloads[i];
	return NULL;
}

- (void)downloadDidFinish:(WKDownload *)d
{
	Download *x = download_of(d);
	if (x) {
		x->done = 1;
		x->received = x->size > 0 ? x->size : x->received;
		queue(0, EV_DOWNLOAD);
	}
}

- (void)download:(WKDownload *)d didFailWithError:(NSError *)error resumeData:(NSData *)resume
{
	(void)error, (void)resume;
	Download *x = download_of(d);
	if (x) {
		if (!x->cancelled)
			x->failed = 1;
		queue(0, EV_DOWNLOAD);
	}
}

/* ---- what pages ask */

- (WKWebView *)webView:(WKWebView *)w
	createWebViewWithConfiguration:(WKWebViewConfiguration *)config
		   forNavigationAction:(WKNavigationAction *)action
			windowFeatures:(WKWindowFeatures *)features
{
	(void)features;
	int64_t vid = self.vid;
	if (vid < 1 || vid > nviews || views[vid - 1]->closed)
		return nil;
	View *v = views[vid - 1];
	if (v->opened_view.fn) {
		/* a view of its own, still this page's to talk to (a sign-in's pop-up) */
		CabbyWKWebView *made = [[CabbyWKWebView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300) configuration:config];
		int64_t nid = new_view(made, v->session, 0, v->gid);
		view(vid)->last_opened = nid;
		queue(vid, EV_OPENED);
		return made;
	}
	if (v->open.fn) {
		NSString *a = action.request.URL.absoluteString;
		set_str(&v->wanted, a ? a.UTF8String : "");
		queue(vid, EV_OPEN);
	}
	(void)w;
	return nil;
}

- (void)webViewDidClose:(WKWebView *)w
{
	(void)w;
	queue(self.vid, EV_CLOSE);
}

- (void)webView:(WKWebView *)w
	requestMediaCapturePermissionForOrigin:(WKSecurityOrigin *)origin
				  initiatedByFrame:(WKFrameInfo *)frame
				              type:(WKMediaCaptureType)type
				   decisionHandler:(void (^)(WKPermissionDecision))decide
{
	(void)w, (void)frame;
	int64_t vid = self.vid;
	if (vid < 1 || vid > nviews || !views[vid - 1]->ask.fn) {
		decide(WKPermissionDecisionDeny);   /* (no one to ask: no) */
		return;
	}
	if (self.askDone)
		self.askDone(WKPermissionDecisionDeny);   /* (one asked before, not answered: no) */
	self.askDone = decide;
	View *v = views[vid - 1];
	set_str(&v->asked, type == WKMediaCaptureTypeCamera ? "camera"
			 : type == WKMediaCaptureTypeMicrophone ? "microphone"
								  : "camera and microphone");
	set_str(&v->asked_by, origin.host.UTF8String);
	queue(vid, EV_ASK);
}

- (void)webView:(WKWebView *)w
	runJavaScriptAlertPanelWithMessage:(NSString *)message
			  initiatedByFrame:(WKFrameInfo *)frame
			 completionHandler:(void (^)(void))done
{
	(void)frame;
	if (!self.ownWindow && w.window) {
		NSAlert *a = [[NSAlert alloc] init];
		a.messageText = message;
		[a runModal];
	}
	done();
}

- (void)webView:(WKWebView *)w
	runJavaScriptConfirmPanelWithMessage:(NSString *)message
			    initiatedByFrame:(WKFrameInfo *)frame
			   completionHandler:(void (^)(BOOL))done
{
	(void)frame;
	if (self.ownWindow || !w.window) {
		done(NO);
		return;
	}
	NSAlert *a = [[NSAlert alloc] init];
	a.messageText = message;
	[a addButtonWithTitle:@"OK"];
	[a addButtonWithTitle:@"Cancel"];
	done([a runModal] == NSAlertFirstButtonReturn);
}

- (void)webView:(WKWebView *)w
	runJavaScriptTextInputPanelWithPrompt:(NSString *)prompt
				  defaultText:(NSString *)text
			     initiatedByFrame:(WKFrameInfo *)frame
			    completionHandler:(void (^)(NSString *))done
{
	(void)frame;
	if (self.ownWindow || !w.window) {
		done(nil);
		return;
	}
	NSAlert *a = [[NSAlert alloc] init];
	a.messageText = prompt;
	NSTextField *field = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 260, 24)];
	field.stringValue = text ? text : @"";
	a.accessoryView = field;
	[a addButtonWithTitle:@"OK"];
	[a addButtonWithTitle:@"Cancel"];
	done([a runModal] == NSAlertFirstButtonReturn ? field.stringValue : nil);
}

- (void)webView:(WKWebView *)w
	runOpenPanelWithParameters:(WKOpenPanelParameters *)params
		  initiatedByFrame:(WKFrameInfo *)frame
		 completionHandler:(void (^)(NSArray<NSURL *> *))done
{
	(void)frame;
	if (self.ownWindow || !w.window) {
		done(nil);
		return;
	}
	NSOpenPanel *p = [NSOpenPanel openPanel];
	p.allowsMultipleSelection = params.allowsMultipleSelection;
	p.canChooseDirectories = params.allowsDirectories;
	done([p runModal] == NSModalResponseOK ? p.URLs : nil);
}

/* ---- a script's message: window.webkit.messageHandlers.cabby.postMessage(...) */

- (void)userContentController:(WKUserContentController *)ucc didReceiveScriptMessage:(WKScriptMessage *)msg
{
	(void)ucc;
	int64_t vid = self.vid;
	if (vid < 1 || vid > nviews || views[vid - 1]->closed)
		return;
	NSString *text = [msg.body isKindOfClass:[NSString class]] ? msg.body : [msg.body description];
	/* (each kept for its own call: a page can send several before the program looks) */
	View *v = views[vid - 1];
	set_str(&v->message_text, text.UTF8String);
	if (v->message.fn) {
		int64_t was = calling;
		calling = vid;
		host_call(v->message.obj, v->message.fn, host_window_of(v->gid));
		calling = was;
	}
}

/* ---- the site's icon: the page's <link rel=icon>, or /favicon.ico, as a PNG */

- (void)findIcon
{
	int64_t vid = self.vid;
	NSString *js = @"(function(){var l=document.querySelector(\"link[rel~='icon'],link[rel='apple-touch-icon']\");"
		       @"return l?l.href:location.origin+'/favicon.ico'})()";
	[self.web evaluateJavaScript:js
		   completionHandler:^(id result, NSError *error) {
			   if (error || ![result isKindOfClass:[NSString class]])
				   return;
			   NSURL *u = [NSURL URLWithString:result];
			   if (!u || !([u.scheme isEqualToString:@"https"] || [u.scheme isEqualToString:@"http"]))
				   return;
			   [[[NSURLSession sharedSession]
				   dataTaskWithURL:u
				 completionHandler:^(NSData *data, NSURLResponse *r, NSError *e) {
					 (void)r;
					 if (e || data.length == 0)
						 return;
					 NSImage *img = [[NSImage alloc] initWithData:data];
					 if (!img)
						 return;
					 CGImageRef cg = [img CGImageForProposedRect:NULL context:nil hints:nil];
					 if (!cg)
						 return;
					 NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithCGImage:cg];
					 NSData *png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
					 NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:@"cabby-web-icons"];
					 [[NSFileManager defaultManager] createDirectoryAtPath:dir
								   withIntermediateDirectories:YES
										    attributes:nil
											 error:nil];
					 NSString *path = [dir stringByAppendingPathComponent:[NSString stringWithFormat:@"%lu.png", (unsigned long)u.absoluteString.hash]];
					 if (![png writeToFile:path atomically:YES])
						 return;
					 dispatch_async(dispatch_get_main_queue(), ^{
						 if (vid >= 1 && vid <= nviews && !views[vid - 1]->closed) {
							 set_str(&views[vid - 1]->icon, path.UTF8String);
							 views[vid - 1]->dirty = 1;
						 }
					 });
				 }] resume];
		   }];
}

@end

static void observe(CabbyWebHost *h)
{
	for (NSString *k in @[ @"title", @"URL", @"estimatedProgress", @"canGoBack", @"canGoForward", @"loading", @"hasOnlySecureContent",
			       @"cameraCaptureState", @"microphoneCaptureState" ])
		[h.web addObserver:h forKeyPath:k options:0 context:NULL];
}

static void unobserve(CabbyWebHost *h)
{
	for (NSString *k in @[ @"title", @"URL", @"estimatedProgress", @"canGoBack", @"canGoForward", @"loading", @"hasOnlySecureContent",
			       @"cameraCaptureState", @"microphoneCaptureState" ])
		[h.web removeObserver:h forKeyPath:k];
}

static CabbyWebHost *host_of(View *v) { return (__bridge CabbyWebHost *)v->host; }
static WKWebView *web_of(int64_t vid) { return host_of(view(vid)).web; }


/* ------------------------------------------------------------- pump: WebKit's word handed on */

static void download_progress(void)
{
	int changed = 0;
	for (int i = 0; i < ndownloads; i++) {
		Download *d = &downloads[i];
		if (d->done || d->failed || d->cancelled || !d->download)
			continue;
		WKDownload *w = (__bridge WKDownload *)d->download;
		long long got = w.progress.completedUnitCount, size = w.progress.totalUnitCount;
		if (got != d->received || (size > 0 && size != d->size)) {
			d->received = got;
			if (size > 0)
				d->size = size;
			changed = 1;
		}
	}
	if (changed && on_download.fn)
		host_call(on_download.obj, on_download.fn, 0);
}

static void pump(void)
{
	/* (the run loop turned: WebKit's word comes in as it does) */
	for (int i = 0; i < 4; i++)
		if (CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true) != kCFRunLoopRunHandledSource)
			break;
	Event *e = queue_first;
	queue_first = queue_last = NULL;
	while (e) {
		Event *next = e->next;
		if (e->what == EV_DOWNLOAD) {
			if (on_download.fn)
				host_call(on_download.obj, on_download.fn, 0);
		} else if (e->vid >= 1 && e->vid <= nviews && !views[e->vid - 1]->closed) {
			View *v = views[e->vid - 1];
			switch (e->what) {
			case EV_LOADED:
				call(e->vid, v->loaded);
				view(e->vid)->dirty = 1;
				break;
			case EV_OPEN:
				call(e->vid, v->open);
				break;
			case EV_ASK:
				call(e->vid, v->ask);
				break;
			case EV_OPENED:
				call(e->vid, v->opened_view);
				break;
			case EV_CLOSE:
				call(e->vid, v->closing);
				break;
			case EV_FOCUS_FIRST:
				v->focused = 1;   /* (WebKit has the keys already) */
				host_focus(v->gid);
				break;
			}
		}
		free(e);
		e = next;
	}
	for (int64_t vid = 1; vid <= nviews; vid++)
		if (views[vid - 1]->dirty && !views[vid - 1]->closed) {
			views[vid - 1]->dirty = 0;
			call(vid, views[vid - 1]->changed);
		}
	static int every;
	if (++every % 30 == 0)
		download_progress();
}

/* ------------------------------------------------------------- what gui.c asks of a page (page_source.h) */

static const uint8_t *src_picture(void *self, int *w, int *h)
{
	(void)self;
	*w = *h = 0;
	return NULL;   /* (the WKWebView shows itself) */
}

static int64_t src_serial(void *self)
{
	(void)self;
	return 0;
}

static void src_resize(void *self, int w, int h, double scale) { (void)self, (void)w, (void)h, (void)scale; }

static void src_shown(void *self, int on)
{
	View *v = self;
	v->shown = on;
	if (!v->closed)
		host_of(v).web.hidden = !on;
}

/* the window's keys given to the page, or taken back */
static void src_focus(void *self, int in)
{
	View *v = self;
	if (v->closed || v->focused == in)
		return;
	v->focused = in;
	WKWebView *w = host_of(v).web;
	NSWindow *win = w.window;
	if (!win)
		return;
	if (in)
		[win makeFirstResponder:w];
	else if (win.firstResponder == w || ([win.firstResponder isKindOfClass:[NSView class]] &&
						     [(NSView *)win.firstResponder isDescendantOf:w])) {
		/* (the keys back to SDL's: its field editor, where typed text comes
		 * from, which SDL makes the first responder only as it's first
		 * added: so it's given back here, or the address bar got no text) */
		NSView *editor = nil;
		for (NSView *sub in win.contentView.subviews)
			if ([NSStringFromClass([sub class]) hasSuffix:@"TranslatorResponder"])
				editor = sub;
		[win makeFirstResponder:editor ? editor : win.contentView];
	}
}

/* where it goes: the window's own view (or, run by a script, a window of
 * its own, never shown), at the place the window says, in its pixels */
static void src_place(void *self, int x, int y, int w, int h)
{
	View *v = self;
	if (v->closed)
		return;
	CabbyWebHost *hst = host_of(v);
	WKWebView *web = hst.web;
	NSWindow *win = (__bridge NSWindow *)host_native(host_window_of(v->gid));
	if (!win) {
		if (!hst.ownWindow) {
			hst.ownWindow = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1024, 768)
								    styleMask:NSWindowStyleMaskBorderless
								      backing:NSBackingStoreBuffered
									defer:NO];
			hst.ownWindow.releasedWhenClosed = NO;
		}
		win = hst.ownWindow;
	}
	NSView *content = win.contentView;
	if (web.superview != content) {
		[web removeFromSuperview];
		[content addSubview:web];
		v->placed = 0;
	}
	if (v->placed && x == v->px && y == v->py && w == v->pw && h == v->ph)
		return;
	v->placed = 1;
	v->px = x, v->py = y, v->pw = w, v->ph = h;
	double scale = win.backingScaleFactor > 0 ? win.backingScaleFactor : 1;
	double px = x / scale, py = y / scale, pw = w / scale, ph = h / scale;
	NSRect b = content.bounds;
	web.frame = NSMakeRect(px, content.isFlipped ? py : b.size.height - py - ph, pw, ph);
}

/* (the mouse, the keys and the window's own dialogs: the WKWebView has its own) */
static void src_pointer(void *self, int what, double x, double y, int button, unsigned mods, int clicks)
{
	(void)self, (void)what, (void)x, (void)y, (void)button, (void)mods, (void)clicks;
}
static void src_scroll(void *self, double x, double y, double dx, double dy, unsigned mods)
{
	(void)self, (void)x, (void)y, (void)dx, (void)dy, (void)mods;
}
static void src_key(void *self, int down, uint32_t keysym, uint32_t keycode, unsigned mods)
{
	(void)self, (void)down, (void)keysym, (void)keycode, (void)mods;
}
static void src_chosen(void *self, int index) { (void)self, (void)index; }
static void src_answered(void *self, int yes) { (void)self, (void)yes; }
static void src_file(void *self, const char *path) { (void)self, (void)path; }
static void src_prompted(void *self, const char *text) { (void)self, (void)text; }
static void src_insert(void *self, const char *text) { (void)self, (void)text; }

/* a view, for a WKWebView (made here, or by WebKit for a page that opened it) */
static int64_t new_view(WKWebView *web, int64_t sess, int64_t box, int64_t beside)
{
	find_host();
	View *v = calloc(1, sizeof *v);
	v->session = sess;
	v->zoom = 1;
	v->shown = 1;
	v->src = (CbyPageSource){ .magic = CBY_PAGE_MAGIC, .self = v, .pump = pump, .picture = src_picture,
				  .serial = src_serial, .resize = src_resize, .shown = src_shown, .focus = src_focus,
				  .pointer = src_pointer, .scroll = src_scroll, .key = src_key, .chosen = src_chosen,
				  .answered = src_answered, .file = src_file, .prompted = src_prompted, .insert = src_insert,
				  .place = src_place };
	views = realloc(views, sizeof *views * (size_t)(nviews + 1));
	views[nviews++] = v;
	int64_t vid = nviews;
	CabbyWebHost *h = [[CabbyWebHost alloc] init];
	if ([web isKindOfClass:[CabbyWKWebView class]])
		((CabbyWKWebView *)web).vid = vid;
	h.web = web;
	h.vid = vid;
	web.navigationDelegate = h;
	web.UIDelegate = h;
	web.allowsBackForwardNavigationGestures = YES;
	web.allowsMagnification = YES;
	if (@available(macOS 13.3, *))
		web.inspectable = YES;
	/* (its scripts' messages: the "cabby" handler, once for its configuration) */
	WKUserContentController *ucc = web.configuration.userContentController;
	[ucc removeScriptMessageHandlerForName:@"cabby"];
	[ucc addScriptMessageHandler:h name:@"cabby"];
	v->host = (__bridge_retained void *)h;
	observe(h);
	v->gid = beside ? host_add_page_beside(beside, &v->src) : host_add_page(box, &v->src);
	return vid;
}

/* ------------------------------------------------------------- sessions, for the program */

void cby_page_set_storage(const char *name) { (void)name; }   /* (the Mac's own store, kept for the app) */

int64_t cby_page_private_session(void)
{
	if (nsessions >= 64)
		return 1;
	private_stores[nsessions] = [WKWebsiteDataStore nonPersistentDataStore];
	return nsessions++;
}

void cby_page_session_set_proxy(int64_t vid, const char *proxy) { (void)vid, (void)proxy; }
int cby_page_session_private(int64_t vid) { return vid > 0 && vid < nsessions && private_stores[vid] != nil; }
void cby_page_session_set_other_sites_cookies(int64_t vid, int allow) { (void)vid, (void)allow; }

void cby_page_session_forget(int64_t vid)
{
	WKWebsiteDataStore *s = store_of(vid);
	[s removeDataOfTypes:[WKWebsiteDataStore allWebsiteDataTypes]
	       modifiedSince:[NSDate distantPast]
	   completionHandler:^{
	   }];
}

/* ------------------------------------------------------------- views, for the program */

int64_t cby_page_add_view(int64_t box, int64_t sess)
{
	find_host();
	[NSApplication sharedApplication];
	WKWebViewConfiguration *c = [[WKWebViewConfiguration alloc] init];
	c.websiteDataStore = store_of(sess);
	c.userContentController = [[WKUserContentController alloc] init];
	c.preferences.javaScriptCanOpenWindowsAutomatically = YES;
	if (@available(macOS 12.3, *))
		c.preferences.elementFullscreenEnabled = YES;
	CabbyWKWebView *web = [[CabbyWKWebView alloc] initWithFrame:NSMakeRect(0, 0, 400, 300) configuration:c];
	return new_view(web, sess, box, 0);
}

void cby_page_close(int64_t vid)
{
	View *v = view(vid);
	if (v->closed)
		return;
	v->changed = v->loaded = v->open = v->ask = v->message = v->opened_view = v->closing = (Handler){ NULL, NULL };
	CabbyWebHost *h = host_of(v);
	[h.web stopLoading];
	unobserve(h);
	[h.web.configuration.userContentController removeScriptMessageHandlerForName:@"cabby"];
	h.web.navigationDelegate = nil;
	h.web.UIDelegate = nil;
	[h.web removeFromSuperview];
	if (h.askDone) {
		h.askDone(WKPermissionDecisionDeny);
		h.askDone = nil;
	}
	h.ownWindow = nil;
	v->closed = 1;
	host_remove_page(v->gid);
}

int64_t cby_page_widget(int64_t vid) { return view(vid)->gid; }

void cby_page_go(int64_t vid, const char *address)
{
	View *v = view(vid);
	set_str(&v->address, address);
	v->loading = 1;
	NSString *a = [NSString stringWithUTF8String:address];
	NSURL *u = [NSURL URLWithString:a];
	if (!u)
		u = [NSURL URLWithString:[a stringByAddingPercentEncodingWithAllowedCharacters:NSCharacterSet.URLQueryAllowedCharacterSet]];
	if (!u)
		return;
	if (u.isFileURL)
		[web_of(vid) loadFileURL:u allowingReadAccessToURL:u.URLByDeletingLastPathComponent];
	else
		[web_of(vid) loadRequest:[NSURLRequest requestWithURL:u]];
}

void cby_page_show_html(int64_t vid, const char *html, const char *base)
{
	View *v = view(vid);
	set_str(&v->address, base && *base ? base : "about:blank");   /* (at once, as WebKit has it) */
	NSURL *b = base && *base ? [NSURL URLWithString:[NSString stringWithUTF8String:base]] : nil;
	[web_of(vid) loadHTMLString:[NSString stringWithUTF8String:html] baseURL:b];
}

void cby_page_back(int64_t vid) { [web_of(vid) goBack]; }
void cby_page_forward(int64_t vid) { [web_of(vid) goForward]; }
void cby_page_reload(int64_t vid) { [web_of(vid) reload]; }
void cby_page_reload_fresh(int64_t vid) { [web_of(vid) reloadFromOrigin]; }
void cby_page_stop(int64_t vid)
{
	view(vid)->loading = 0;
	[web_of(vid) stopLoading];
}
int cby_page_can_go_back(int64_t vid) { return view(vid)->can_back; }
int cby_page_can_go_forward(int64_t vid) { return view(vid)->can_forward; }
int cby_page_loading(int64_t vid) { return view(vid)->loading; }
double cby_page_progress(int64_t vid) { return view(vid)->progress; }
int cby_page_crashed(int64_t vid) { return view(vid)->crashed; }
int64_t cby_page_session_of(int64_t vid) { return view(vid)->session; }
void cby_page_set_zoom(int64_t vid, double z)
{
	view(vid)->zoom = z;
	web_of(vid).pageZoom = z;
}
double cby_page_zoom(int64_t vid) { return view(vid)->zoom; }
void cby_page_focus(int64_t vid) { host_focus(view(vid)->gid); }
int cby_page_secure(int64_t vid)
{
	View *v = view(vid);
	return v->address && !strncmp(v->address, "https://", 8) && !v->insecure;
}
int cby_page_playing_sound(int64_t vid) { (void)vid; return 0; }

void cby_page_set_muted(int64_t vid, int on)
{
	view(vid)->muted = on;
	NSString *js = [NSString stringWithFormat:@"document.querySelectorAll('video,audio').forEach(function(e){e.muted=%s})",
						  on ? "true" : "false"];
	[web_of(vid) evaluateJavaScript:js completionHandler:nil];
}
int cby_page_muted(int64_t vid) { return view(vid)->muted; }
int cby_page_sharing_screen(int64_t vid) { (void)vid; return 0; }
int cby_page_using_camera(int64_t vid) { return view(vid)->using_camera; }
int cby_page_using_microphone(int64_t vid) { return view(vid)->using_microphone; }

void cby_page_stop_sharing(int64_t vid)
{
	WKWebView *w = web_of(vid);
	if (@available(macOS 12.0, *)) {
		[w setCameraCaptureState:WKMediaCaptureStateNone completionHandler:nil];
		[w setMicrophoneCaptureState:WKMediaCaptureStateNone completionHandler:nil];
	}
	view(vid)->using_camera = view(vid)->using_microphone = 0;
}

/* a picture of what's showing, Width pixels across, saved as a PNG a moment later */
void cby_page_snapshot(int64_t vid, const char *path, int64_t width)
{
	WKSnapshotConfiguration *c = [[WKSnapshotConfiguration alloc] init];
	if (width > 0)
		c.snapshotWidth = @((double)width / (web_of(vid).window.backingScaleFactor > 0 ? web_of(vid).window.backingScaleFactor : 1));
	NSString *to = [NSString stringWithUTF8String:path];
	[web_of(vid) takeSnapshotWithConfiguration:c
				completionHandler:^(NSImage *img, NSError *error) {
					if (error || !img)
						return;
					CGImageRef cg = [img CGImageForProposedRect:NULL context:nil hints:nil];
					if (!cg)
						return;
					NSBitmapImageRep *rep = [[NSBitmapImageRep alloc] initWithCGImage:cg];
					NSData *png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
					[png writeToFile:to atomically:YES];
					if (vid >= 1 && vid <= nviews)
						views[vid - 1]->dirty = 1;
				}];
}

void cby_page_answer(int64_t vid, int yes)
{
	CabbyWebHost *h = host_of(view(vid));
	if (h.askDone) {
		h.askDone(yes ? WKPermissionDecisionGrant : WKPermissionDecisionDeny);
		h.askDone = nil;
	}
}

/* ---- finding words: marked by WebKit, counted by a script */

void cby_page_find(int64_t vid, const char *text)
{
	View *v = view(vid);
	v->finding = text && *text;
	v->found = 0;
	v->dirty = 1;
	if (!v->finding)
		return;
	NSString *t = [NSString stringWithUTF8String:text];
	WKWebView *w = web_of(vid);
	if (@available(macOS 13.0, *)) {
		WKFindConfiguration *c = [[WKFindConfiguration alloc] init];
		c.caseSensitive = NO;
		c.wraps = YES;
		[w findString:t withConfiguration:c completionHandler:^(WKFindResult *r) { (void)r; }];
	}
	/* (how many: the page's text, counted, any case) */
	NSData *json = [NSJSONSerialization dataWithJSONObject:@[ t ] options:0 error:nil];
	NSString *arg = [[NSString alloc] initWithData:json encoding:NSUTF8StringEncoding];
	NSString *js = [NSString stringWithFormat:@"(function(w){w=w[0].toLowerCase();var t=(document.body?document.body.innerText:'').toLowerCase();"
						  @"var n=0,i=0;while(w.length&&(i=t.indexOf(w,i))>=0){n++;i+=w.length}return n})(%@)",
						  arg];
	[w evaluateJavaScript:js
	    completionHandler:^(id result, NSError *error) {
		    if (error || ![result isKindOfClass:[NSNumber class]] || vid < 1 || vid > nviews)
			    return;
		    View *x = views[vid - 1];
		    if (x->finding) {
			    x->found = [result intValue];
			    x->dirty = 1;
		    }
	    }];
	objc_setAssociatedObject(w, "cabby-finding", t, OBJC_ASSOCIATION_COPY);
}

static void find_again(int64_t vid, BOOL back)
{
	WKWebView *w = web_of(vid);
	NSString *t = objc_getAssociatedObject(w, "cabby-finding");
	if (!t.length)
		return;
	if (@available(macOS 13.0, *)) {
		WKFindConfiguration *c = [[WKFindConfiguration alloc] init];
		c.caseSensitive = NO;
		c.wraps = YES;
		c.backwards = back;
		[w findString:t withConfiguration:c completionHandler:^(WKFindResult *r) { (void)r; }];
	}
}

void cby_page_find_next(int64_t vid) { find_again(vid, NO); }
void cby_page_find_previous(int64_t vid) { find_again(vid, YES); }
int cby_page_found(int64_t vid) { return view(vid)->found; }

void cby_page_add_script(int64_t vid, const char *js)
{
	WKUserScript *s = [[WKUserScript alloc] initWithSource:[NSString stringWithUTF8String:js]
						  injectionTime:WKUserScriptInjectionTimeAtDocumentEnd
					       forMainFrameOnly:NO];
	[web_of(vid).configuration.userContentController addUserScript:s];
}

void cby_page_run_script(int64_t vid, const char *js)
{
	[web_of(vid) evaluateJavaScript:[NSString stringWithUTF8String:js] completionHandler:nil];
}

int cby_page_save_icon(int64_t vid, const char *path)
{
	View *v = view(vid);
	if (!v->icon || !*v->icon)
		return 0;
	NSData *d = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:v->icon]];
	return d && [d writeToFile:[NSString stringWithUTF8String:path] atomically:YES];
}

void cby_page_on_change(int64_t vid, void *obj, void *fn) { view(vid)->changed = (Handler){ obj, fn }; }
void cby_page_on_loaded(int64_t vid, void *obj, void *fn) { view(vid)->loaded = (Handler){ obj, fn }; }
void cby_page_on_open(int64_t vid, void *obj, void *fn) { view(vid)->open = (Handler){ obj, fn }; }
void cby_page_on_ask(int64_t vid, void *obj, void *fn) { view(vid)->ask = (Handler){ obj, fn }; }
void cby_page_on_message(int64_t vid, void *obj, void *fn) { view(vid)->message = (Handler){ obj, fn }; }
void cby_page_on_new_view(int64_t vid, void *obj, void *fn) { view(vid)->opened_view = (Handler){ obj, fn }; }
void cby_page_on_close(int64_t vid, void *obj, void *fn) { view(vid)->closing = (Handler){ obj, fn }; }
int64_t cby_page_last_opened(int64_t vid) { return view(vid)->last_opened; }

/* ------------------------------------------------------------- text out */

static char *out;

static int64_t give(const char *s)
{
	free(out);
	out = strdup(s ? s : "");
	return (int64_t)strlen(out);
}

int64_t cby_page_text(int64_t vid, const char *what)
{
	View *v = view(vid);
	if (!strcmp(what, "address"))
		return give(v->address);
	if (!strcmp(what, "title"))
		return give(v->title);
	if (!strcmp(what, "wanted"))
		return give(v->wanted);
	if (!strcmp(what, "message"))
		return give(v->message_text);
	if (!strcmp(what, "asked"))
		return give(v->asked);
	if (!strcmp(what, "asked_by"))
		return give(v->asked_by);
	return give("");
}

char cby_page_char(int64_t i) { return out[i]; }

/* ------------------------------------------------------------- downloads, for the program */

static Download *dl(int64_t i)
{
	if (i < 0 || i >= ndownloads) {
		fprintf(stderr, "web: no download %lld\n", (long long)i);
		exit(1);
	}
	return &downloads[i];
}

void cby_page_on_download(void *obj, void *fn) { on_download = (Handler){ obj, fn }; }
int cby_page_downloads(void) { return ndownloads; }
int64_t cby_page_download_name(int64_t i) { return give(dl(i)->name); }
int64_t cby_page_download_path(int64_t i) { return give(dl(i)->path); }
double cby_page_download_progress(int64_t i)
{
	Download *d = dl(i);
	return d->done ? 1.0 : d->size > 0 ? (double)d->received / (double)d->size : 0.0;
}
int cby_page_download_done(int64_t i) { return dl(i)->done; }
int cby_page_download_failed(int64_t i) { return dl(i)->failed; }
void cby_page_download_cancel(int64_t i)
{
	Download *d = dl(i);
	d->cancelled = 1;
	if (d->download)
		[(__bridge WKDownload *)d->download cancel:^(NSData *resume) { (void)resume; }];
}
int cby_page_download_cancelled(int64_t i) { return dl(i)->cancelled; }
int64_t cby_page_download_address(int64_t i) { return give(dl(i)->address); }
int64_t cby_page_download_received(int64_t i) { return dl(i)->received; }
int64_t cby_page_download_size(int64_t i) { return dl(i)->size; }
