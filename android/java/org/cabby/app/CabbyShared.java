package org.cabby.app;

// A few words an app shares with the other Cabby apps on the phone
// (desktop.publish): CabLife's next event, for Cabpatch Home's clock. Each
// is a file in the app's own folder (files/cabby-shared/NAME); another app
// asks for it at content://ID.cabbyshared/NAME. Only an app signed with
// the same key gets an answer: the Cabby apps built on the same computer.

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.Binder;
import android.os.Process;
import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;

public class CabbyShared extends ContentProvider {
	@Override
	public boolean onCreate() { return true; }

	@Override
	public Cursor query(Uri uri, String[] columns, String where, String[] args, String order) {
		// (only to the apps signed as this one is)
		PackageManager pm = getContext().getPackageManager();
		if (pm.checkSignatures(Binder.getCallingUid(), Process.myUid()) != PackageManager.SIGNATURE_MATCH)
			return null;
		String name = uri.getLastPathSegment();
		if (name == null || name.contains("/") || name.startsWith("."))
			return null;
		File f = new File(new File(getContext().getFilesDir(), "cabby-shared"), name);
		MatrixCursor out = new MatrixCursor(new String[] { "text" });
		try {
			out.addRow(new Object[] { new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8) });
		} catch (Exception e) {
			// (nothing shared by that name: no row)
		}
		return out;
	}

	@Override
	public String getType(Uri uri) { return "text/plain"; }

	@Override
	public Uri insert(Uri uri, ContentValues v) { return null; }

	@Override
	public int delete(Uri uri, String w, String[] a) { return 0; }

	@Override
	public int update(Uri uri, ContentValues v, String w, String[] a) { return 0; }
}
