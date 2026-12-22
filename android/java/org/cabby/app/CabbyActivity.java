// The activity every Cabby app starts with: SDL 3's (which opens the
// window, and hands on touches, keys and the keyboard on the screen),
// starting the program's own main in libmain.so. Before that, the
// program's folders: $HOME is the app's own files folder, where
// files.write and the rest keep things; $TMPDIR and $XDG_CACHE_HOME its
// cache, which Android may empty.
package org.cabby.app;

import android.os.Bundle;
import android.system.Os;
import org.libsdl.app.SDLActivity;

public class CabbyActivity extends SDLActivity {
	@Override
	protected String[] getLibraries() {
		return new String[] { "SDL3", "main" };
	}

	@Override
	protected String getMainFunction() {
		return "main";
	}

	@Override
	protected void onCreate(Bundle state) {
		try {
			String files = getFilesDir().getAbsolutePath();
			String cache = getCacheDir().getAbsolutePath();
			Os.setenv("HOME", files, true);
			Os.setenv("XDG_CONFIG_HOME", files + "/.config", true);
			Os.setenv("XDG_DATA_HOME", files + "/.local/share", true);
			Os.setenv("XDG_CACHE_HOME", cache, true);
			Os.setenv("TMPDIR", cache, true);
			Os.setenv("CABBY_APP_NAME", getApplicationInfo().loadLabel(getPackageManager()).toString(), true);
		} catch (Exception e) {
			// (none of these is needed to start)
		}
		super.onCreate(state);
	}
}
