// CabbyFiles.java -- a file of the app's (or of the phone's, for a file
// browser) handed to another app to open: as a content:// address that
// app's let read (and only it, only that file), with its kind, as Android
// asks now (a file:// one is refused: Android's package installer won't
// take one at all). desktop.open uses it, through CabbyActivity.cabbyOpenFile.
//
// Its addresses are content://AUTHORITY/the/file's/whole/path. It isn't
// exported: no app reaches it but by an address it's been given.
package org.cabby.app;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import android.webkit.MimeTypeMap;
import java.io.File;
import java.io.FileNotFoundException;

public class CabbyFiles extends ContentProvider {
	// (its authority: the app's id, and ".cabbyfiles")
	static String authority(android.content.Context c) {
		return c.getPackageName() + ".cabbyfiles";
	}

	static Uri address(android.content.Context c, String path) {
		return new Uri.Builder().scheme("content").authority(authority(c)).path(path).build();
	}

	// a file's kind, from its name's ending ("application/vnd.android.package-archive" for an .apk)
	static String kind(String path) {
		String name = new File(path).getName().toLowerCase(java.util.Locale.ROOT);
		int dot = name.lastIndexOf('.');
		if (dot < 0)
			return null;
		String ext = name.substring(dot + 1);
		if (ext.equals("apk"))
			return "application/vnd.android.package-archive";
		return MimeTypeMap.getSingleton().getMimeTypeFromExtension(ext);
	}

	@Override
	public boolean onCreate() { return true; }

	@Override
	public String getType(Uri uri) {
		String k = kind(uri.getPath());
		return k != null ? k : "application/octet-stream";
	}

	// the names in a folder's ".coming": files on their way there (fetched
	// by the app), each appearing whole when it's come
	static java.util.List<String> coming(File folder) {
		java.util.ArrayList<String> out = new java.util.ArrayList<>();
		if (folder == null)
			return out;
		File list = new File(folder, ".coming");
		if (!list.isFile())
			return out;
		try {
			for (String line : new String(java.nio.file.Files.readAllBytes(list.toPath()), java.nio.charset.StandardCharsets.UTF_8).split("\n"))
				if (!line.trim().isEmpty())
					out.add(line.trim());
		} catch (Exception e) {
		}
		return out;
	}

	private static synchronized void ask(File f) {
		java.util.List<String> was = CabbyActivity.wanted(f.getParentFile());
		java.util.ArrayList<String> now = new java.util.ArrayList<>();
		now.add(f.getName());
		if (was != null)
			for (String n : was)
				if (!n.equals(f.getName()) && now.size() < 30)
					now.add(n);
		try {
			File tmp = new File(f.getParentFile(), ".wanted.new");
			java.nio.file.Files.write(tmp.toPath(), (String.join("\n", now) + "\n").getBytes(java.nio.charset.StandardCharsets.UTF_8));
			tmp.renameTo(new File(f.getParentFile(), ".wanted"));
		} catch (Exception e) {
		}
	}

	@Override
	public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
		File f = new File(uri.getPath());
		// (one still coming: asked for, at the head of the folder's
		// .wanted (the app fetching them fetches those first, and keeps
		// those asked for lately), and waited for, while it's still said
		// to be, for up to two minutes)
		if (!f.isFile() && coming(f.getParentFile()).contains(f.getName()))
			ask(f);
		long until = System.currentTimeMillis() + 120000;
		while (!f.isFile() && System.currentTimeMillis() < until && coming(f.getParentFile()).contains(f.getName())) {
			try {
				Thread.sleep(250);
			} catch (InterruptedException e) {
				break;
			}
		}
		if (!f.isFile())
			throw new FileNotFoundException(uri.getPath());
		return ParcelFileDescriptor.open(f, ParcelFileDescriptor.MODE_READ_ONLY);
	}

	// its name and size, as an app opening it asks
	@Override
	public Cursor query(Uri uri, String[] columns, String selection, String[] args, String order) {
		File f = new File(uri.getPath());
		if (columns == null)
			columns = new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE };
		MatrixCursor c = new MatrixCursor(columns, 1);
		Object[] row = new Object[columns.length];
		for (int i = 0; i < columns.length; i++) {
			if (OpenableColumns.DISPLAY_NAME.equals(columns[i]))
				row[i] = f.getName();
			else if (OpenableColumns.SIZE.equals(columns[i]))
				row[i] = f.length();
		}
		c.addRow(row);
		return c;
	}

	@Override
	public Uri insert(Uri uri, ContentValues values) { return null; }

	@Override
	public int delete(Uri uri, String selection, String[] args) { return 0; }

	@Override
	public int update(Uri uri, ContentValues values, String selection, String[] args) { return 0; }
}
