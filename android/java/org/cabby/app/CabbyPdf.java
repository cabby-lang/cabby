// use pdfs on Android (runtime/pdfs_android.h): Android's own PDF
// renderer in Poppler's place, which phones don't have. A page drawn, its
// size, and (where the phone's Android has them, from 15 on) its text,
// where words are and its links. Every document is used by one thread at a
// time (its methods hold it), and the renderer opens one page at a time.
package org.cabby.app;

import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.Matrix;
import android.graphics.RectF;
import android.graphics.pdf.PdfRenderer;
import android.os.ParcelFileDescriptor;
import java.io.File;
import java.lang.reflect.Method;
import java.util.HashMap;
import java.util.List;

class CabbyPdf {
	private static final HashMap<Integer, PdfRenderer> docs = new HashMap<>();
	private static int last;
	static String problem = "";

	private static synchronized PdfRenderer doc(int id) {
		return docs.get(id);
	}

	// a document opened: its number, or 0 (problem says why)
	static int open(String path) {
		try {
			ParcelFileDescriptor fd = ParcelFileDescriptor.open(new File(path), ParcelFileDescriptor.MODE_READ_ONLY);
			PdfRenderer r = new PdfRenderer(fd);
			synchronized (CabbyPdf.class) {
				docs.put(++last, r);
				problem = "";
				return last;
			}
		} catch (java.io.FileNotFoundException e) {
			problem = path + " isn't there";
		} catch (SecurityException e) {
			problem = path + " is locked with a password";
		} catch (Exception e) {
			problem = path + " isn't a PDF that can be read (" + e.getMessage() + ")";
		}
		return 0;
	}

	static void close(int id) {
		PdfRenderer r;
		synchronized (CabbyPdf.class) {
			r = docs.remove(id);
		}
		if (r != null)
			synchronized (r) {
				r.close();
			}
	}

	static int pages(int id) {
		PdfRenderer r = doc(id);
		if (r == null)
			return 0;
		synchronized (r) {
			return r.getPageCount();
		}
	}

	// every page's width and height, in points: w0, h0, w1, h1...
	static float[] sizes(int id) {
		PdfRenderer r = doc(id);
		if (r == null)
			return new float[0];
		synchronized (r) {
			int n = r.getPageCount();
			float[] s = new float[n * 2];
			for (int i = 0; i < n; i++) {
				PdfRenderer.Page p = r.openPage(i);
				s[i * 2] = p.getWidth();
				s[i * 2 + 1] = p.getHeight();
				p.close();
			}
			return s;
		}
	}

	// a page drawn on white, w by h pixels: its pixels, ARGB, a row at a time
	static int[] draw(int id, int page, int w, int h) {
		PdfRenderer r = doc(id);
		if (r == null)
			return new int[0];
		Bitmap b = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
		b.eraseColor(Color.WHITE);
		synchronized (r) {
			PdfRenderer.Page p = r.openPage(page);
			Matrix m = new Matrix();
			m.setScale((float) w / Math.max(1, p.getWidth()), (float) h / Math.max(1, p.getHeight()));
			p.render(b, null, m, PdfRenderer.Page.RENDER_MODE_FOR_DISPLAY);
			p.close();
		}
		int[] px = new int[w * h];
		b.getPixels(px, 0, w, 0, 0, w, h);
		b.recycle();
		return px;
	}

	// ---- what Android 15 added (asked for by name: older phones have none)

	private static Object call(Object o, String method, Object... args) {
		try {
			for (Method m : o.getClass().getMethods())
				if (m.getName().equals(method) && m.getParameterTypes().length == args.length)
					return m.invoke(o, args);
		} catch (Exception e) {
			// (none)
		}
		return null;
	}

	static String text(int id, int page) {
		PdfRenderer r = doc(id);
		if (r == null)
			return "";
		synchronized (r) {
			PdfRenderer.Page p = r.openPage(page);
			StringBuilder out = new StringBuilder();
			Object contents = call(p, "getTextContents");
			if (contents instanceof List)
				for (Object c : (List<?>) contents) {
					Object t = call(c, "getText");
					if (t != null) {
						if (out.length() > 0)
							out.append('\n');
						out.append(t);
					}
				}
			p.close();
			return out.toString();
		}
	}

	private static void box(StringBuilder o, Object rect) {
		if (!(rect instanceof RectF))
			return;
		RectF b = (RectF) rect;
		o.append(String.format(java.util.Locale.ROOT, "\"x\":%.2f,\"y\":%.2f,\"width\":%.2f,\"height\":%.2f",
				       Math.min(b.left, b.right), Math.min(b.top, b.bottom), Math.abs(b.width()), Math.abs(b.height())));
	}

	private static String quoted(String s) {
		StringBuilder o = new StringBuilder("\"");
		for (char c : s.toCharArray()) {
			if (c == '"' || c == '\\')
				o.append('\\').append(c);
			else if (c < 32)
				o.append(String.format("\\u%04x", (int) c));
			else
				o.append(c);
		}
		return o.append('"').toString();
	}

	// where the words are: [{"x", "y", "width", "height"}...]
	static String find(int id, int page, String words) {
		PdfRenderer r = doc(id);
		StringBuilder o = new StringBuilder("[");
		if (r == null || words.isEmpty())
			return "[]";
		synchronized (r) {
			PdfRenderer.Page p = r.openPage(page);
			Object found = call(p, "searchText", words);
			if (found instanceof List)
				for (Object match : (List<?>) found) {
					Object bounds = call(match, "getBounds");
					if (bounds instanceof List)
						for (Object b : (List<?>) bounds) {
							o.append(o.length() > 1 ? ",{" : "{");
							box(o, b);
							o.append('}');
						}
				}
			p.close();
		}
		return o.append(']').toString();
	}

	// its links: [{"x", "y", "width", "height", "page", "address"}...]
	static String links(int id, int page) {
		PdfRenderer r = doc(id);
		StringBuilder o = new StringBuilder("[");
		if (r == null)
			return "[]";
		synchronized (r) {
			PdfRenderer.Page p = r.openPage(page);
			Object web = call(p, "getLinkContents");
			if (web instanceof List)
				for (Object l : (List<?>) web) {
					Object uri = call(l, "getUri");
					Object bounds = call(l, "getBounds");
					if (uri == null || !(bounds instanceof List))
						continue;
					for (Object b : (List<?>) bounds) {
						o.append(o.length() > 1 ? ",{" : "{");
						box(o, b);
						o.append(",\"page\":-1,\"address\":").append(quoted(uri.toString())).append('}');
					}
				}
			Object inside = call(p, "getGotoLinks");
			if (inside instanceof List)
				for (Object l : (List<?>) inside) {
					Object dest = call(l, "getDestination");
					Object to = dest == null ? null : call(dest, "getPageNumber");
					Object bounds = call(l, "getBounds");
					if (!(to instanceof Integer) || !(bounds instanceof List))
						continue;
					for (Object b : (List<?>) bounds) {
						o.append(o.length() > 1 ? ",{" : "{");
						box(o, b);
						o.append(",\"page\":").append((int) (Integer) to).append(",\"address\":\"\"}");
					}
				}
			p.close();
		}
		return o.append(']').toString();
	}
}
