/* gui_drag_mac.m -- files dragged out of a gui window on a Mac (CabRider's,
 * into Finder, Safari, or another CabRider): AppKit's dragging session,
 * begun from the window SDL made, with the files as file URLs, each shown
 * by its own icon. Built into the gui library on a Mac only; gui_drag.h
 * calls cby_mac_drag_out, and is told how it ended (cby_mac_drag_over). */

#import <AppKit/AppKit.h>
#include <stdint.h>
#include <string.h>

void cby_mac_drag_over(int dropped, int action);   /* gui_drag.h's */

@interface CabbyDragSource : NSObject <NSDraggingSource>
@end

@implementation CabbyDragSource
/* copied or moved, in this program or another (Finder moves on one disk,
 * and copies across disks, as it chooses) */
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context
{
	return NSDragOperationCopy | NSDragOperationMove | NSDragOperationGeneric;
}

- (void)draggingSession:(NSDraggingSession *)session endedAtPoint:(NSPoint)point operation:(NSDragOperation)operation
{
	int action = (operation & NSDragOperationMove) ? 2 : (operation & (NSDragOperationCopy | NSDragOperationGeneric)) ? 1 : 0;
	cby_mac_drag_over(operation != NSDragOperationNone, action);
}
@end

static CabbyDragSource *source;

/* a drag of the files begun from the window: 1 if it began */
int cby_mac_drag_out(void *window, const char **paths, int n)
{
	NSWindow *win = (__bridge NSWindow *)window;
	NSView *view = win ? win.contentView : nil;
	if (!view || n <= 0)
		return 0;
	/* (the mouse's own event, as it's dragged: else one made where it is) */
	NSEvent *event = [NSApp currentEvent];
	if (!event || (event.type != NSEventTypeLeftMouseDragged && event.type != NSEventTypeLeftMouseDown) || event.window != win) {
		NSPoint at = [win mouseLocationOutsideOfEventStream];
		event = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDragged
					   location:at
				      modifierFlags:0
					  timestamp:[[NSProcessInfo processInfo] systemUptime]
				       windowNumber:win.windowNumber
					    context:nil
					eventNumber:0
					 clickCount:1
					   pressure:1.0];
	}
	NSPoint local = [view convertPoint:event.locationInWindow fromView:nil];
	NSMutableArray<NSDraggingItem *> *items = [NSMutableArray arrayWithCapacity:(NSUInteger)n];
	for (int i = 0; i < n; i++) {
		NSString *path = [NSString stringWithUTF8String:paths[i]];
		if (!path)
			continue;
		NSURL *url = [NSURL fileURLWithPath:path];
		NSDraggingItem *item = [[NSDraggingItem alloc] initWithPasteboardWriter:url];
		NSImage *icon = [[NSWorkspace sharedWorkspace] iconForFile:path];
		/* (a little pile: each a few points from the last) */
		double off = (double)(i < 4 ? i : 4) * 6.0;
		[item setDraggingFrame:NSMakeRect(local.x - 24.0 + off, local.y - 24.0 - off, 48.0, 48.0) contents:icon];
		[items addObject:item];
	}
	if (items.count == 0)
		return 0;
	if (!source)
		source = [CabbyDragSource new];
	NSDraggingSession *session = [view beginDraggingSessionWithItems:items event:event source:source];
	if (!session)
		return 0;
	session.animatesToStartingPositionsOnCancelOrFail = YES;
	return 1;
}

/* ---- files on the clipboard (the general pasteboard), as Finder puts them:
 * file URLs, so a copy in CabRider pastes in Finder, in another CabRider,
 * and the other way; a cut marked with Cabby's own kind besides (Finder
 * has no cut: it pastes a copy) */

static NSString *const CabbyCut = @"org.cabby.files-cut";

void cby_mac_set_clipboard_files(const char **paths, int n, int cut)
{
	@autoreleasepool {
		NSMutableArray<NSURL *> *urls = [NSMutableArray arrayWithCapacity:(NSUInteger)(n > 0 ? n : 1)];
		for (int i = 0; i < n; i++) {
			NSString *path = [NSString stringWithUTF8String:paths[i]];
			if (path)
				[urls addObject:[NSURL fileURLWithPath:path]];
		}
		NSPasteboard *pb = [NSPasteboard generalPasteboard];
		[pb clearContents];
		if (urls.count)
			[pb writeObjects:urls];
		if (cut)
			[pb setString:@"cut" forType:CabbyCut];
	}
}

/* "cut" or "copy", then the paths a line each: malloc'd, NULL if the
 * clipboard has no files */
char *cby_mac_clipboard_files(void)
{
	@autoreleasepool {
		NSPasteboard *pb = [NSPasteboard generalPasteboard];
		NSArray<NSURL *> *urls = [pb readObjectsForClasses:@[ [NSURL class] ]
							   options:@{ NSPasteboardURLReadingFileURLsOnlyKey : @YES }];
		if (!urls.count)
			return NULL;
		NSMutableString *out = [NSMutableString stringWithString:([pb stringForType:CabbyCut] ? @"cut" : @"copy")];
		for (NSURL *url in urls) {
			NSString *path = url.filePathURL.path;
			if (path.length)
				[out appendFormat:@"\n%@", path];
		}
		const char *c = out.UTF8String;
		return c ? strdup(c) : NULL;
	}
}
