// CabbyVideo.java -- the videos library on a phone: what a video file is
// (its size, length, whether it has a picture and sound) and a picture from
// any moment in it, by Android's own MediaMetadataRetriever (a phone has no
// FFmpeg). Reached from runtime/videos_android.c through CabbyActivity's
// static methods, from any thread. A frame comes the right way up (a phone's
// video, recorded on its side, turned as it's played).
package org.cabby.app;

import android.graphics.Bitmap;
import android.media.MediaMetadataRetriever;
import java.io.File;
import java.util.HashMap;

class CabbyVideo {
	private static final HashMap<Integer, MediaMetadataRetriever> open = new HashMap<>();
	private static int last;
	static String problem = "";

	private static synchronized MediaMetadataRetriever of(int id) {
		return open.get(id);
	}

	// a video (or sound) file opened: its number, or 0 (problem says why)
	static int open(String path) {
		if (!new File(path).isFile()) {
			problem = path + " isn't there";
			return 0;
		}
		MediaMetadataRetriever r = new MediaMetadataRetriever();
		try {
			r.setDataSource(path);
			String video = r.extractMetadata(MediaMetadataRetriever.METADATA_KEY_HAS_VIDEO);
			String audio = r.extractMetadata(MediaMetadataRetriever.METADATA_KEY_HAS_AUDIO);
			if (video == null && audio == null) {
				r.release();
				problem = path + " isn't a video or sound file this phone can read";
				return 0;
			}
		} catch (Exception e) {
			try {
				r.release();
			} catch (Exception e2) {
			}
			problem = path + " isn't a video or sound file this phone can read (" + e.getMessage() + ")";
			return 0;
		}
		synchronized (CabbyVideo.class) {
			open.put(++last, r);
			problem = "";
			return last;
		}
	}

	static void close(int id) {
		MediaMetadataRetriever r;
		synchronized (CabbyVideo.class) {
			r = open.remove(id);
		}
		if (r != null)
			synchronized (r) {
				try {
					r.release();
				} catch (Exception e) {
				}
			}
	}

	private static float number(MediaMetadataRetriever r, int key) {
		try {
			String s = r.extractMetadata(key);
			return s == null ? 0 : Float.parseFloat(s);
		} catch (Exception e) {
			return 0;
		}
	}

	// {width, height (as it's shown: turned, if it was recorded on its
	// side), seconds long, has a picture (1/0), has sound (1/0), pictures a
	// second}
	static float[] facts(int id) {
		MediaMetadataRetriever r = of(id);
		if (r == null)
			return new float[6];
		synchronized (r) {
			boolean picture = r.extractMetadata(MediaMetadataRetriever.METADATA_KEY_HAS_VIDEO) != null;
			float w = number(r, MediaMetadataRetriever.METADATA_KEY_VIDEO_WIDTH);
			float h = number(r, MediaMetadataRetriever.METADATA_KEY_VIDEO_HEIGHT);
			float turned = number(r, MediaMetadataRetriever.METADATA_KEY_VIDEO_ROTATION);
			if (turned == 90 || turned == 270) {
				float t = w;
				w = h;
				h = t;
			}
			float seconds = number(r, MediaMetadataRetriever.METADATA_KEY_DURATION) / 1000f;
			float frames = number(r, MediaMetadataRetriever.METADATA_KEY_VIDEO_FRAME_COUNT);
			float rate = seconds > 0 && frames > 0 ? frames / seconds : 0;
			boolean sound = r.extractMetadata(MediaMetadataRetriever.METADATA_KEY_HAS_AUDIO) != null;
			return new float[] { picture ? w : 0, picture ? h : 0, seconds, picture ? 1 : 0, sound ? 1 : 0, picture ? rate : 0 };
		}
	}

	// 0 its kind (its MIME type: "video/mp4"), 2 its title
	static String text(int id, int what) {
		MediaMetadataRetriever r = of(id);
		if (r == null)
			return "";
		synchronized (r) {
			String s = r.extractMetadata(what == 2 ? MediaMetadataRetriever.METADATA_KEY_TITLE : MediaMetadataRetriever.METADATA_KEY_MIMETYPE);
			return s == null ? "" : s;
		}
	}

	// the picture at that time, as big as fits in w by h (0 0: as it is):
	// {width, height, then each pixel, ARGB}; empty if there's none there
	static int[] picture(int id, float seconds, int w, int h) {
		MediaMetadataRetriever r = of(id);
		if (r == null)
			return new int[0];
		Bitmap b = null;
		synchronized (r) {
			long at = (long) (Math.max(0, seconds) * 1000000L);
			try {
				if (w > 0 && h > 0)
					b = r.getScaledFrameAtTime(at, MediaMetadataRetriever.OPTION_CLOSEST_SYNC, w, h);
				else
					b = r.getFrameAtTime(at, MediaMetadataRetriever.OPTION_CLOSEST_SYNC);
			} catch (Exception e) {
				b = null;
			}
		}
		if (b == null)
			return new int[0];
		if (b.getConfig() != Bitmap.Config.ARGB_8888) {
			Bitmap c = b.copy(Bitmap.Config.ARGB_8888, false);
			b.recycle();
			b = c;
		}
		int bw = b.getWidth(), bh = b.getHeight();
		int[] out = new int[2 + bw * bh];
		out[0] = bw;
		out[1] = bh;
		b.getPixels(out, 2, bw, 0, 0, bw, bh);
		b.recycle();
		return out;
	}
}
