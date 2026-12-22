/* lib_needs.h -- what a library with C of its own needs when Cabby is built,
 * for when it wasn't built: said by the compiler and the interpreter alike,
 * so "make" missing a package is told in so many words. */
#ifndef CABBY_LIB_NEEDS_H
#define CABBY_LIB_NEEDS_H

#include <stdio.h>
#include <string.h>

/* the libraries whose C is their own (not the runtime's), and what each is
 * built with: "" for nothing outside Cabby */
static const char *const lib_needs[][2] = {
	{ "gui", "SDL3 and SDL3_ttf (sdl3 sdl3_ttf on Arch; libsdl3-dev libsdl3-ttf-dev on Debian; brew install sdl3 sdl3_ttf on a Mac)" },
	{ "gtk", "GTK 4 (gtk4 on Arch; libgtk-4-dev on Debian; brew install gtk4 on a Mac)" },
	{ "tui", "" },
	{ "game", "SDL3 (sdl3 on Arch; libsdl3-dev on Debian; brew install sdl3 on a Mac)" },
	{ "tgame", "" },
	{ "world", "SDL3 (sdl3 on Arch; libsdl3-dev on Debian; brew install sdl3 on a Mac)" },
	{ "videos", "FFmpeg (ffmpeg on Arch; libavformat-dev libavcodec-dev libswscale-dev libswresample-dev on Debian; brew install ffmpeg on a Mac)" },
	{ "sound", "" },
	{ "processes", "" },
	{ "web", "WebKitGTK 6.0 (webkitgtk-6.0 on Arch; libwebkitgtk-6.0-dev on Debian; not on a Mac yet)" },
	/* (`use web` after `use gui`) */
	{ "guiweb", "WPE WebKit 2.52 or later, with its WPE Platform (wpewebkit on Arch; Debian's is older for now: use gtk "
		    "there, with which `use web` is drawn by WebKitGTK)" },
	{ NULL, NULL },
};

/* whether a library has C of its own; *needs set to what it's built with */
static int lib_has_own_c(const char *name, const char **needs)
{
	for (int i = 0; lib_needs[i][0]; i++)
		if (strcmp(lib_needs[i][0], name) == 0) {
			*needs = lib_needs[i][1];
			return 1;
		}
	return 0;
}

/* the library's C wasn't built: what to do about it */
static void lib_not_built(const char *name, const char *missing, const char *needs, const char *version)
{
	fprintf(stderr, "cabby: the %s library isn't here: no %s.\n", name, missing);
	if (needs && *needs)
		fprintf(stderr, "cabby: it's built with Cabby only where %s is installed. Install that, "
			"then build Cabby again (make) and install it (sudo make install): 'cabby --get %s' does it all.\n",
			needs, name);
	else
		fprintf(stderr, "cabby: build Cabby (make) and install it again (sudo make install).\n");
	fprintf(stderr, "cabby: if more than one cabby is installed, `which -a cabby` says which runs first: this one is %s.\n",
		version);
}

#endif
