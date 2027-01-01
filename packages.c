/* packages.c — what the system needs for Cabby's libraries, and getting it:
 *
 *     cabby --missing [prog.cby]      what's here and what isn't, and the
 *                                     package for each that isn't
 *     cabby --get [prog.cby | name…]  the packages installed with the
 *                                     system's package manager (asked
 *                                     first), then Cabby built again if
 *                                     a library built into it needs it
 *
 * and the same in the interactive session (cabby.missing, cabby.get).
 *
 * There are two kinds of need. Some libraries are built with Cabby, from
 * something's headers (gui from SDL 3, videos from FFmpeg): when that
 * wasn't installed as Cabby was built, the library isn't there, and once
 * it's installed Cabby must be built again. The rest are loaded when a
 * program first uses them (curl for networks, Poppler for pdfs): the
 * package is all they need, from the next run on.
 *
 * Each need has its package's name for each package manager (apt,
 * pacman, dnf, zypper, Homebrew). Where a distribution has renamed a
 * package over the years (Debian's libcurl4 is libcurl4t64 from 13), the
 * names are tried in turn and the first the package manager knows is
 * used. */

#include "packages.h"

#ifdef __wasi__

int packages_missing(const char *prog, const char *const *lib_dirs)
{
	(void)prog, (void)lib_dirs;
	return 0;
}

int packages_get(const char *const *what, int n, const char *const *lib_dirs, int yes)
{
	(void)what, (void)n, (void)lib_dirs, (void)yes;
	return 0;
}

#else

#include <ctype.h>
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

enum { LOADED, BUILT, PROGRAM };

typedef struct {
	const char *name;      /* as it's shown: "SDL 3" */
	const char *libs;      /* Cabby's libraries that need it, " "-separated */
	int kind;
	int optional;          /* they work without it (it makes them better) */
	const char *why;       /* for an optional one: what it does */
	/* how it's found: LOADED, the files dlopen is given (Linux's, then a
	 * Mac's); BUILT, its pkg-config modules; PROGRAM, the command */
	const char *probe;
	const char *mac_probe;
	/* its package, for each: "a|b" tries a, then b; "a b" is both */
	const char *apt, *pacman, *dnf, *zypper, *brew;
} Need;

static const Need needs[] = {
	{ "SDL 3", "gui game world tgame", BUILT, 0, NULL, "sdl3", "sdl3",
	  "libsdl3-dev", "sdl3", "SDL3-devel", "SDL3-devel", "sdl3" },
	{ "GTK 4", "gtk", BUILT, 0, NULL, "gtk4", "gtk4",
	  "libgtk-4-dev", "gtk4", "gtk4-devel", "gtk4-devel", "gtk4" },
	{ "FFmpeg", "videos", BUILT, 0, NULL, "libavformat libavcodec libswscale libswresample libavutil",
	  "libavformat libavcodec libswscale libswresample libavutil",
	  "libavformat-dev libavcodec-dev libswscale-dev libswresample-dev", "ffmpeg", "ffmpeg-free-devel",
	  "ffmpeg-7-libavformat-devel ffmpeg-7-libavcodec-devel ffmpeg-7-libswscale-devel ffmpeg-7-libswresample-devel",
	  "ffmpeg" },
	{ "WebKitGTK 6", "web", BUILT, 0, NULL, "webkitgtk-6.0", "",
	  "libwebkitgtk-6.0-dev", "webkitgtk-6.0", "webkitgtk6.0-devel", "webkitgtk-6_0-devel", "" },
	{ "WPE WebKit 2.52", "guiweb", BUILT, 0, NULL, "wpe-webkit-2.0 wpe-platform-2.0 wpe-platform-headless-2.0", "",
	  "libwpewebkit-2.0-dev", "wpewebkit", "wpewebkit-devel", "wpewebkit-devel", "" },
	{ "curl", "networks emails", LOADED, 0, NULL, "libcurl.so.4 libcurl-gnutls.so.4", "libcurl.4.dylib",
	  "libcurl4t64|libcurl4", "curl", "libcurl", "libcurl4", "curl" },
	{ "OpenSSL", "secrets networks", LOADED, 0, NULL, "libcrypto.so.3 libcrypto.so.4 libcrypto.so.1.1",
	  "/opt/homebrew/opt/openssl@3/lib/libcrypto.3.dylib /usr/local/opt/openssl@3/lib/libcrypto.3.dylib",
	  "libssl3t64|libssl3", "openssl", "openssl-libs", "libopenssl3", "openssl@3" },
	{ "libsecret", "secrets", LOADED, 0, NULL, "libsecret-1.so.0", "",
	  "libsecret-1-0", "libsecret", "libsecret", "libsecret-1-0", "" },
	{ "Poppler", "pdfs", LOADED, 0, NULL, "libpoppler-glib.so.8", "libpoppler-glib.8.dylib "
	  "/opt/homebrew/opt/poppler/lib/libpoppler-glib.8.dylib /usr/local/opt/poppler/lib/libpoppler-glib.8.dylib",
	  "libpoppler-glib8t64|libpoppler-glib8", "poppler-glib", "poppler-glib", "libpoppler-glib8", "poppler" },
	{ "SQLite", "databases", LOADED, 0, NULL, "libsqlite3.so.0", "libsqlite3.dylib",
	  "libsqlite3-0", "sqlite", "sqlite-libs", "libsqlite3-0", "sqlite" },
	{ "PostgreSQL's libpq", "databases", LOADED, 1, "PostgreSQL databases", "libpq.so.5",
	  "/opt/homebrew/opt/libpq/lib/libpq.5.dylib /usr/local/opt/libpq/lib/libpq.5.dylib",
	  "libpq5", "postgresql-libs", "libpq", "libpq5", "libpq" },
	{ "libsmb2", "shares", LOADED, 0, NULL, "libsmb2.so.6 libsmb2.so.4 libsmb2.so.1", "libsmb2.dylib "
	  "/opt/homebrew/lib/libsmb2.dylib /usr/local/lib/libsmb2.dylib",
	  "libsmb2-6|libsmb2-4|libsmb2-1", "libsmb2", "libsmb2", "libsmb2", "" },
	{ "libssh", "ssh", LOADED, 0, NULL, "libssh.so.4", "libssh.4.dylib "
	  "/opt/homebrew/lib/libssh.4.dylib /usr/local/lib/libssh.4.dylib",
	  "libssh-4", "libssh", "libssh", "libssh4", "libssh" },
	{ "xz", "archives", LOADED, 1, ".xz archives", "liblzma.so.5", "liblzma.5.dylib /usr/lib/liblzma.5.dylib "
	  "/opt/homebrew/lib/liblzma.5.dylib",
	  "liblzma5", "xz", "xz-libs", "liblzma5", "xz" },
	{ "TurboJPEG", "images", LOADED, 1, "JPEGs read faster", "libturbojpeg.so.0",
	  "/opt/homebrew/opt/jpeg-turbo/lib/libturbojpeg.dylib /usr/local/opt/jpeg-turbo/lib/libturbojpeg.dylib",
	  "libturbojpeg0", "libjpeg-turbo", "turbojpeg", "libturbojpeg0", "jpeg-turbo" },
	{ "HarfBuzz", "gui", LOADED, 1, "text shaped (Arabic, Indic scripts, ligatures)", "libharfbuzz.so.0",
	  "/opt/homebrew/lib/libharfbuzz.0.dylib /usr/local/lib/libharfbuzz.0.dylib",
	  "libharfbuzz0b", "harfbuzz", "harfbuzz", "libharfbuzz0", "harfbuzz" },
	{ "ALSA", "sound", LOADED, 1, "MIDI keyboards and synthesizers", "libasound.so.2", "",
	  "libasound2t64|libasound2", "alsa-lib", "alsa-lib", "libasound2", "" },
	{ "clang", "cabby -c", PROGRAM, 0, NULL, "clang", "clang",
	  "clang", "clang", "clang", "clang", "llvm" },
};

#define NNEEDS ((int)(sizeof needs / sizeof needs[0]))

/* ------------------------------------------------------------- the system */

typedef enum { PM_NONE, PM_APT, PM_PACMAN, PM_DNF, PM_ZYPPER, PM_BREW } Manager;

static const char *const pm_names[] = { "none", "apt", "pacman", "dnf", "zypper", "Homebrew" };

/* a need with no package for a package manager, built from its source by
 * a script of Cabby's instead (in its source's tools/, and installed in
 * lib/cabby): Homebrew has no libsmb2. What the script builds with is
 * installed first. */
typedef struct {
	const char *need;
	Manager manager;
	const char *script;    /* the script's file name */
	const char *needs;     /* the packages it builds with */
} FromSource;

static const FromSource from_source[] = {
	{ "libsmb2", PM_BREW, "build-libsmb2.sh", "cmake" },
};

static const FromSource *built_from_source(const Need *n, Manager m)
{
	for (size_t i = 0; i < sizeof from_source / sizeof from_source[0]; i++)
		if (from_source[i].manager == m && !strcmp(from_source[i].need, n->name))
			return &from_source[i];
	return NULL;
}

static int on_path(const char *cmd)
{
	const char *path = getenv("PATH");
	if (!path)
		path = "/usr/bin:/bin";
	char buf[PATH_MAX];
	for (const char *p = path; *p;) {
		const char *end = strchr(p, ':');
		size_t n = end ? (size_t)(end - p) : strlen(p);
		snprintf(buf, sizeof buf, "%.*s/%s", (int)n, p, cmd);
		if (access(buf, X_OK) == 0)
			return 1;
		if (!end)
			break;
		p = end + 1;
	}
	return 0;
}

/* the package manager: the system's own, as /etc/os-release says, or the
 * first there is */
static Manager manager(void)
{
	/* (CABBY_PACKAGE_MANAGER: one named, the tests' stand-in's) */
	const char *want = getenv("CABBY_PACKAGE_MANAGER");
	if (want && *want)
		for (int i = 1; i <= PM_BREW; i++)
			if (!strcmp(want, pm_names[i]) || (i == PM_BREW && !strcmp(want, "brew")))
				return (Manager)i;
#ifdef __APPLE__
	return on_path("brew") ? PM_BREW : PM_NONE;
#else
	char ids[512] = "";
	FILE *f = fopen("/etc/os-release", "r");
	if (f) {
		char line[512];
		while (fgets(line, sizeof line, f))
			if (!strncmp(line, "ID=", 3) || !strncmp(line, "ID_LIKE=", 8)) {
				strncat(ids, strchr(line, '=') + 1, sizeof ids - strlen(ids) - 2);
				strcat(ids, " ");
			}
		fclose(f);
	}
	struct { const char *id; Manager m; const char *cmd; } by_id[] = {
		{ "arch", PM_PACMAN, "pacman" }, { "debian", PM_APT, "apt-get" }, { "ubuntu", PM_APT, "apt-get" },
		{ "fedora", PM_DNF, "dnf" }, { "rhel", PM_DNF, "dnf" }, { "suse", PM_ZYPPER, "zypper" },
	};
	for (size_t i = 0; i < sizeof by_id / sizeof by_id[0]; i++)
		if (strstr(ids, by_id[i].id) && on_path(by_id[i].cmd))
			return by_id[i].m;
	if (on_path("pacman"))
		return PM_PACMAN;
	if (on_path("apt-get"))
		return PM_APT;
	if (on_path("dnf"))
		return PM_DNF;
	if (on_path("zypper"))
		return PM_ZYPPER;
	if (on_path("brew"))
		return PM_BREW;
	return PM_NONE;
#endif
}

static const char *package_field(const Need *n, Manager m)
{
	switch (m) {
	case PM_APT: return n->apt;
	case PM_PACMAN: return n->pacman;
	case PM_DNF: return n->dnf;
	case PM_ZYPPER: return n->zypper;
	case PM_BREW: return n->brew;
	default: return "";
	}
}

/* a command's exit status, its output thrown away */
static int quietly(const char *cmd)
{
	char full[1200];
	snprintf(full, sizeof full, "%s >/dev/null 2>&1", cmd);
	int st = system(full);
	return st == -1 ? -1 : WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* whether the package manager knows a package by this name */
static int known_package(Manager m, const char *name)
{
	char cmd[400];
	switch (m) {
	case PM_APT: snprintf(cmd, sizeof cmd, "apt-cache show '%s'", name); break;
	case PM_PACMAN: snprintf(cmd, sizeof cmd, "pacman -Si '%s' || pacman -Qi '%s'", name, name); break;
	case PM_DNF: snprintf(cmd, sizeof cmd, "dnf -q info '%s'", name); break;
	case PM_ZYPPER: snprintf(cmd, sizeof cmd, "zypper -q info '%s'", name); break;
	case PM_BREW: snprintf(cmd, sizeof cmd, "brew info '%s'", name); break;
	default: return 0;
	}
	return quietly(cmd) == 0;
}

/* the packages a need is, for this package manager: "a|b c" -> "a c" (or
 * "b c" if a isn't known); "" if it has none */
static void packages_for(const Need *n, Manager m, int check, char *out, size_t room)
{
	out[0] = 0;
	const char *f = package_field(n, m);
	if (!f || !*f)
		return;
	char word[200];
	for (const char *p = f; *p;) {
		while (*p == ' ')
			p++;
		size_t len = strcspn(p, " ");
		if (!len)
			break;
		snprintf(word, sizeof word, "%.*s", (int)len, p);
		p += len;
		/* (alternatives: the first the package manager knows) */
		char *pick = word, *bar;
		if ((bar = strchr(word, '|'))) {
			pick = NULL;
			for (char *alt = word; alt; alt = bar ? bar + 1 : NULL) {
				bar = strchr(alt, '|');
				if (bar)
					*bar = 0;
				if (!check || known_package(m, alt) || !bar) {
					pick = alt;
					break;
				}
			}
		}
		if (*out)
			strncat(out, " ", room - strlen(out) - 1);
		strncat(out, pick, room - strlen(out) - 1);
	}
}

/* ------------------------------------------------------------- what's here */

typedef enum { HERE, BUILD_AGAIN, MISSING, NOT_ON_THIS_SYSTEM } State;

static int file_in(const char *const *dirs, const char *name)
{
	char buf[PATH_MAX];
	struct stat st;
	for (int i = 0; dirs && dirs[i]; i++) {
		snprintf(buf, sizeof buf, "%s/%s", dirs[i], name);
		if (stat(buf, &st) == 0)
			return 1;
	}
	return 0;
}

static int loads(const char *names)
{
	char word[400];
	for (const char *p = names; *p;) {
		while (*p == ' ')
			p++;
		size_t len = strcspn(p, " ");
		if (!len)
			break;
		snprintf(word, sizeof word, "%.*s", (int)len, p);
		p += len;
		void *h = dlopen(word, RTLD_LAZY | RTLD_LOCAL);
		if (h) {
			dlclose(h);
			return 1;
		}
	}
	return 0;
}

static int pkg_config_has(const Need *n)
{
	const char *mods = n->probe;
#ifdef __APPLE__
	mods = n->mac_probe;
#endif
	if (!mods || !*mods)
		return 0;
	char cmd[600];
	if (strstr(n->name, "WPE"))
		snprintf(cmd, sizeof cmd, "pkg-config --atleast-version=2.52 wpe-webkit-2.0 && pkg-config --exists %s", mods);
	else
		snprintf(cmd, sizeof cmd, "pkg-config --exists %s", mods);
	return quietly(cmd) == 0;
}

/* whether every one of a built need's libraries is in Cabby */
static int built_in(const Need *n, const char *const *lib_dirs)
{
	char word[64], file[96];
	for (const char *p = n->libs; *p;) {
		while (*p == ' ')
			p++;
		size_t len = strcspn(p, " ");
		if (!len)
			break;
		snprintf(word, sizeof word, "%.*s", (int)len, p);
		p += len;
#ifdef __APPLE__
		snprintf(file, sizeof file, "libcabby%s.dylib", word);
		if (file_in(lib_dirs, file))
			continue;
#endif
		snprintf(file, sizeof file, "libcabby%s.so", word);
		if (!file_in(lib_dirs, file))
			return 0;
	}
	return 1;
}

static State state_of(const Need *n, const char *const *lib_dirs)
{
#ifdef __APPLE__
	/* (none of it on a Mac: no Homebrew package, and not built from its
	 * source by a script of Cabby's, as libsmb2 is) */
	if (!*n->brew && n->kind != PROGRAM && !built_from_source(n, PM_BREW))
		return NOT_ON_THIS_SYSTEM;
#endif
	switch (n->kind) {
	case PROGRAM:
		return on_path(n->probe) ? HERE : MISSING;
	case BUILT:
		if (built_in(n, lib_dirs))
			return HERE;
		return pkg_config_has(n) ? BUILD_AGAIN : MISSING;
	default:
#ifdef __APPLE__
		return loads(n->mac_probe) ? HERE : MISSING;
#else
		return loads(n->probe) ? HERE : MISSING;
#endif
	}
}

/* ------------------------------------------------------------- a program's libraries */

/* "gui game" has "game" */
static int has_word(const char *list, const char *w)
{
	size_t n = strlen(w);
	for (const char *p = list; (p = strstr(p, w)); p += n)
		if ((p == list || p[-1] == ' ') && (p[n] == ' ' || !p[n]))
			return 1;
	return 0;
}

/* the libraries a program uses (`use gui`, and its own files' too): " gui web " */
static void uses_of(const char *path, char *out, size_t room, int depth)
{
	FILE *f = fopen(path, "r");
	if (!f || depth > 8) {
		if (f)
			fclose(f);
		return;
	}
	char line[1024];
	while (fgets(line, sizeof line, f)) {
		char *p = line;
		while (*p == ' ' || *p == '\t')
			p++;
		if (strncmp(p, "use ", 4) != 0)
			continue;
		p += 4;
		while (*p == ' ')
			p++;
		if (!strncmp(p, "local ", 6)) {
			/* its own file: "parts.hby", beside it */
			char *q = strchr(p, '"');
			char *e = q ? strchr(q + 1, '"') : NULL;
			if (!e)
				continue;
			char other[PATH_MAX];
			const char *slash = strrchr(path, '/');
			snprintf(other, sizeof other, "%.*s%.*s", slash ? (int)(slash - path + 1) : 0, path, (int)(e - q - 1), q + 1);
			struct stat st;
			if (stat(other, &st) != 0) {
				size_t l = strlen(other);
				if (l > 4 && !strcmp(other + l - 4, ".hby"))
					memcpy(other + l - 4, ".cby", 4);
			}
			uses_of(other, out, room, depth + 1);
			continue;
		}
		char name[64];
		size_t k = 0;
		while ((isalnum((unsigned char)*p) || *p == '_') && k < sizeof name - 1)
			name[k++] = *p++;
		name[k] = 0;
		if (!k)
			continue;
		/* `use web` after `use gui` (and not gtk) is gui's web library */
		if (!strcmp(name, "web") && has_word(out, "gui") && !has_word(out, "gtk"))
			strcpy(name, "guiweb");
		if (!has_word(out, name) && strlen(out) + k + 2 < room) {
			strcat(out, name);
			strcat(out, " ");
		}
	}
	fclose(f);
}

/* whether a need is wanted: by the program's libraries, or asked for by
 * name ("sdl3", "poppler", "pdfs") */
static int wanted(const Need *n, const char *uses, const char *const *names, int nnames)
{
	if (uses) {
		char word[64];
		for (const char *p = n->libs; *p;) {
			while (*p == ' ')
				p++;
			size_t len = strcspn(p, " ");
			if (!len)
				break;
			snprintf(word, sizeof word, "%.*s", (int)len, p);
			p += len;
			if (has_word(uses, word))
				return 1;
		}
		/* (a program built as one, with cabby -c, needs clang; it's
		 * listed with every program) */
		return n->kind == PROGRAM;
	}
	if (!nnames)
		return 1;
	for (int i = 0; i < nnames; i++) {
		char plain[64], mine[64];
		size_t k = 0;
		for (const char *c = names[i]; *c && k < sizeof plain - 1; c++)
			if (isalnum((unsigned char)*c))
				plain[k++] = (char)tolower((unsigned char)*c);
		plain[k] = 0;
		k = 0;
		for (const char *c = n->name; *c && k < sizeof mine - 1; c++)
			if (isalnum((unsigned char)*c))
				mine[k++] = (char)tolower((unsigned char)*c);
		mine[k] = 0;
		if (!strcmp(plain, mine) || !strncmp(mine, plain, strlen(plain) > 3 ? strlen(plain) : 99) ||
		    has_word(n->libs, names[i]) || has_word(n->probe, names[i]))
			return 1;
	}
	return 0;
}

static int is_program_file(const char *s)
{
	size_t n = strlen(s);
	return n > 4 && (!strcmp(s + n - 4, ".cby") || !strcmp(s + n - 4, ".hby"));
}

/* ------------------------------------------------------------- cabby --missing */

int packages_missing(const char *prog, const char *const *lib_dirs)
{
	char uses[2048] = " ";
	if (prog) {
		struct stat st;
		if (stat(prog, &st) != 0) {
			fprintf(stderr, "cabby: can't find %s\n", prog);
			return 2;
		}
		uses_of(prog, uses, sizeof uses, 0);
	}
	Manager m = manager();
	int missing = 0, shown = 0;
	printf("%-20s %-22s %s\n", "Needs", "For", "Here");
	for (int i = 0; i < NNEEDS; i++) {
		const Need *n = &needs[i];
		if (!wanted(n, prog ? uses : NULL, NULL, 0))
			continue;
		State s = state_of(n, lib_dirs);
		char pk[400];
		packages_for(n, m, s != HERE, pk, sizeof pk);
		char where[600];
		switch (s) {
		case HERE:
			snprintf(where, sizeof where, "yes");
			break;
		case BUILD_AGAIN:
			snprintf(where, sizeof where, "installed: Cabby needs building again (cabby --get %s)", n->libs);
			missing++;
			break;
		case NOT_ON_THIS_SYSTEM:
			snprintf(where, sizeof where, "not on this system");
			break;
		default:
			if (*pk)
				snprintf(where, sizeof where, "no: %s (%s)", pk, pm_names[m]);
			else if (built_from_source(n, m))
				snprintf(where, sizeof where, "no: built from its source (%s has no package for it)", pm_names[m]);
			else
				snprintf(where, sizeof where, "no");
			if (n->optional) {
				size_t l = strlen(where);
				snprintf(where + l, sizeof where - l, ", only for %s", n->why);
			} else
				missing++;
		}
		printf("%-20s %-22s %s\n", n->name, n->libs, where);
		shown++;
	}
	if (prog && !shown)
		printf("(%s uses nothing that needs a package)\n", prog);
	if (missing)
		printf("\n%s: cabby --get%s%s\n", missing == 1 ? "To get it" : "To get them", prog ? " " : "", prog ? prog : "");
	return missing ? 1 : 0;
}

/* ------------------------------------------------------------- cabby --get */

static int ask(const char *question, int yes)
{
	if (yes)
		return 1;
	if (!isatty(0)) {
		printf("%s (not asked: no terminal; cabby --get -y says yes)\n", question);
		return 0;
	}
	printf("%s [y/N] ", question);
	fflush(stdout);
	char a[32];
	if (!fgets(a, sizeof a, stdin))
		return 0;
	return a[0] == 'y' || a[0] == 'Y';
}

static int run(const char *cmd)
{
	printf("$ %s\n", cmd);
	fflush(stdout);
	int st = system(cmd);
	return st != -1 && WIFEXITED(st) && WEXITSTATUS(st) == 0;
}

/* where cabby is running from */
static void own_path(char *out, size_t room)
{
	out[0] = 0;
#ifdef __APPLE__
	char here[PATH_MAX];
	uint32_t size = sizeof here;
	if (_NSGetExecutablePath(here, &size) == 0 && !realpath(here, out))
		out[0] = 0;
#else
	ssize_t n = readlink("/proc/self/exe", out, room - 1);
	out[n > 0 ? n : 0] = 0;
#endif
}

static int is_source(const char *dir)
{
	char a[PATH_MAX + 32], b[PATH_MAX + 32];
	struct stat st;
	snprintf(a, sizeof a, "%s/version.h", dir);
	snprintf(b, sizeof b, "%s/runtime/rt.c", dir);
	return stat(a, &st) == 0 && stat(b, &st) == 0;
}

/* Cabby's source folder, to build it again from: $CABBY_SOURCE, the one
 * it was built from (if it's still there), or the folder cabby runs from */
static int source_folder(char *out, size_t room)
{
	const char *env = getenv("CABBY_SOURCE");
	if (env && *env && is_source(env)) {
		snprintf(out, room, "%s", env);
		return 1;
	}
#ifdef CABBY_SOURCE_DIR
	if (is_source(CABBY_SOURCE_DIR)) {
		snprintf(out, room, "%s", CABBY_SOURCE_DIR);
		return 1;
	}
#endif
	char exe[PATH_MAX];
	own_path(exe, sizeof exe);
	char *slash = strrchr(exe, '/');
	if (slash) {
		*slash = 0;
		if (is_source(exe)) {
			snprintf(out, room, "%s", exe);
			return 1;
		}
	}
	return 0;
}

/* Cabby built again, and put where it was: by its package if it came as
 * one, or make install */
static void build_again(const char *libs, int yes)
{
	char src[PATH_MAX], exe[PATH_MAX], cmd[3 * PATH_MAX];
	own_path(exe, sizeof exe);
	int have = source_folder(src, sizeof src);
	Manager m = manager();
	/* (installed by the package manager: a package made again) */
	int packaged = 0;
	if (exe[0] && !strncmp(exe, "/usr/bin/", 9)) {
		if (m == PM_PACMAN) {
			snprintf(cmd, sizeof cmd, "pacman -Qqo '%s'", exe);
			packaged = quietly(cmd) == 0;
		} else if (m == PM_APT) {
			snprintf(cmd, sizeof cmd, "dpkg -S '%s'", exe);
			packaged = quietly(cmd) == 0;
		}
	}
	if (exe[0] && strstr(exe, "/Cellar/"))
		packaged = 1;
	printf("\n%s %s built into Cabby: it must be built again to have %s.\n", libs, strchr(libs, ' ') ? "are" : "is",
	       strchr(libs, ' ') ? "them" : "it");
	if (!have) {
		printf("Cabby's source folder wasn't found (CABBY_SOURCE=folder says where it is). In it:\n");
		if (packaged && m == PM_PACMAN)
			printf("    packaging/arch/build.sh -i\n");
		else if (packaged && m == PM_APT)
			printf("    packaging/debian/build-deb.sh && sudo apt install ./packaging/debian/out/cabby_*.deb\n");
		else if (packaged)
			printf("    packaging/homebrew/build-tap.sh\n");
		else
			printf("    make && sudo make install\n");
		return;
	}
	const char *how;
	if (packaged && m == PM_PACMAN) {
		snprintf(cmd, sizeof cmd, "'%s/packaging/arch/build.sh' -i --noconfirm", src);
		how = "its Arch package made again and installed";
	} else if (packaged && m == PM_APT) {
		snprintf(cmd, sizeof cmd, "'%s/packaging/debian/build-deb.sh' && sudo apt-get install -y \"$(ls -t '%s'/packaging/debian/out/cabby_*.deb | head -1)\"",
			 src, src);
		how = "its Debian package made again and installed";
	} else if (packaged) {
		snprintf(cmd, sizeof cmd, "'%s/packaging/homebrew/build-tap.sh'", src);
		how = "its Homebrew formula built again";
	} else {
#ifdef CABBY_PREFIX
		const char *prefix = CABBY_PREFIX;
#else
		const char *prefix = "/usr/local";
#endif
		/* (cabby run from its source folder, not installed: built there alone) */
		char dir[PATH_MAX];
		snprintf(dir, sizeof dir, "%s", exe);
		char *slash = strrchr(dir, '/');
		if (slash)
			*slash = 0;
		if (!strcmp(dir, src)) {
			snprintf(cmd, sizeof cmd, "make -C '%s' -j\"$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)\"", src);
			how = "built again where it is";
		} else {
			snprintf(cmd, sizeof cmd, "make -C '%s' -j\"$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)\" && %smake -C '%s' install PREFIX='%s'",
				 src, geteuid() == 0 ? "" : "sudo ", src, prefix);
			how = "built again and installed";
		}
	}
	printf("Cabby's source is in %s: %s.\n", src, how);
	char q[200];
	snprintf(q, sizeof q, "Build Cabby again now?");
	if (!ask(q, yes)) {
		printf("Later, then:\n    %s\n", cmd);
		return;
	}
	if (run(cmd))
		printf("\nCabby's built again: cabby --missing says what's here now.\n");
	else
		printf("\nBuilding it didn't finish: the messages above say why.\n");
}

/* one of Cabby's scripts (FromSource's): in its source's tools/, or where
 * it's installed (lib/cabby, beside bin/cabby) */
static int find_script(const char *name, char *out, size_t room)
{
	char dir[PATH_MAX - 64];
	struct stat st;
	if (source_folder(dir, sizeof dir)) {
		snprintf(out, room, "%s/tools/%s", dir, name);
		if (stat(out, &st) == 0)
			return 1;
	}
	char exe[PATH_MAX - 64];
	own_path(exe, sizeof exe);
	char *slash = strrchr(exe, '/');
	if (slash) {
		*slash = 0;
		snprintf(out, room, "%s/../lib/cabby/%s", exe, name);
		if (stat(out, &st) == 0)
			return 1;
	}
	return 0;
}

/* each of a list of packages the package manager knows, the rest said
 * and left out (one it doesn't know stops Homebrew installing any) */
static void only_known(Manager m, const char *need, char *pk)
{
	char kept[400] = "", word[200];
	for (const char *p = pk; *p;) {
		while (*p == ' ')
			p++;
		size_t len = strcspn(p, " ");
		if (!len)
			break;
		snprintf(word, sizeof word, "%.*s", (int)len, p);
		p += len;
		if (!known_package(m, word)) {
			printf("%s: %s doesn't know the package '%s' (left out)\n", need, pm_names[m], word);
			continue;
		}
		if (*kept)
			strncat(kept, " ", sizeof kept - strlen(kept) - 1);
		strncat(kept, word, sizeof kept - strlen(kept) - 1);
	}
	strcpy(pk, kept);
}

int packages_get(const char *const *what, int nwhat, const char *const *lib_dirs, int yes)
{
	Manager m = manager();
	if (m == PM_NONE) {
		fprintf(stderr, "cabby: no package manager Cabby knows was found (apt, pacman, dnf, zypper or Homebrew)\n");
		packages_missing(NULL, lib_dirs);
		return 2;
	}
	/* a program's libraries, or the needs named; nothing named, all of
	 * them (the optional ones only by name) */
	char uses[2048] = " ";
	const char *prog = nwhat == 1 && is_program_file(what[0]) ? what[0] : NULL;
	if (prog)
		uses_of(prog, uses, sizeof uses, 0);
	char install[2000] = "";
	char rebuild[300] = "";
	char scripts[4][PATH_MAX + 64];   /* (built from source after the packages: FromSource's) */
	int nscripts = 0;
	int any = 0, known = 0;
	for (int i = 0; i < NNEEDS; i++) {
		const Need *n = &needs[i];
		if (!wanted(n, prog ? uses : NULL, prog ? NULL : what, prog ? 0 : nwhat))
			continue;
		known++;
		if (n->optional && !prog && !nwhat)
			continue;
		State s = state_of(n, lib_dirs);
		if (s == HERE || s == NOT_ON_THIS_SYSTEM)
			continue;
		if (n->kind == BUILT)
			for (const char *p = n->libs; *p;) {
				while (*p == ' ')
					p++;
				size_t len = strcspn(p, " ");
				if (!len)
					break;
				char w[64];
				snprintf(w, sizeof w, "%.*s", (int)len, p);
				p += len;
				if (prog && !has_word(uses, w))
					continue;
				if (!has_word(rebuild, w) && strlen(rebuild) + len + 2 < sizeof rebuild) {
					if (*rebuild)
						strcat(rebuild, " ");
					strcat(rebuild, w);
				}
			}
		if (s == BUILD_AGAIN)
			continue;
		char pk[400];
		packages_for(n, m, 1, pk, sizeof pk);
		const FromSource *fs = !*pk ? built_from_source(n, m) : NULL;
		if (fs) {
			/* (built from its source, by Cabby's script, once what it
			 * builds with is installed) */
			if (nscripts == 4 || !find_script(fs->script, scripts[nscripts], sizeof scripts[0])) {
				printf("%s: %s has no package for it, and Cabby's %s (which builds it) wasn't found\n", n->name,
				       pm_names[m], fs->script);
				continue;
			}
			printf("%-20s built from its source: %s\n", n->name, scripts[nscripts]);
			nscripts++;
			snprintf(pk, sizeof pk, "%s", fs->needs);
		}
		if (!*pk) {
			printf("%s: %s has no package for it\n", n->name, pm_names[m]);
			continue;
		}
		only_known(m, n->name, pk);
		if (!*pk && !fs)
			continue;
		if (!fs)
			printf("%-20s %s\n", n->name, pk);
		if (*pk && strlen(install) + strlen(pk) + 2 < sizeof install && !has_word(install, pk)) {
			strcat(install, " ");
			strcat(install, pk);
		}
		any = 1;
	}
	if (!known) {
		fprintf(stderr, "cabby: nothing called %s needs a package (cabby --missing lists what does)\n", nwhat ? what[0] : "that");
		return 2;
	}
	if (any) {
		char cmd[2400];
		const char *sudo = geteuid() == 0 ? "" : "sudo ";
		switch (m) {
		case PM_APT: snprintf(cmd, sizeof cmd, "%sapt-get install -y%s", sudo, install); break;
		case PM_PACMAN: snprintf(cmd, sizeof cmd, "%spacman -S --needed --noconfirm%s", sudo, install); break;
		case PM_DNF: snprintf(cmd, sizeof cmd, "%sdnf install -y%s", sudo, install); break;
		case PM_ZYPPER: snprintf(cmd, sizeof cmd, "%szypper install -y%s", sudo, install); break;
		default: snprintf(cmd, sizeof cmd, "brew install%s", install); break;
		}
		if (*install)
			printf("\n    %s\n", cmd);
		for (int i = 0; i < nscripts; i++)
			printf("%s    %s\n", *install || i ? "" : "\n", scripts[i]);
		putchar('\n');
		if (!ask("Install them now?", yes))
			return 1;
		if (*install && !run(cmd)) {
			printf("\nThe package manager didn't finish: the messages above say why.\n");
			return 1;
		}
		for (int i = 0; i < nscripts; i++) {
			char sh[PATH_MAX + 96];
			snprintf(sh, sizeof sh, "'%s'", scripts[i]);
			if (!run(sh)) {
				printf("\n%s didn't finish: the messages above say why.\n", scripts[i]);
				return 1;
			}
		}
	} else if (!*rebuild) {
		if (prog || nwhat == 1)
			printf("Everything %s needs is here.\n", prog ? prog : what[0]);
		else
			printf("Everything %s is here.\n", nwhat ? "asked for" : "Cabby's libraries need");
		return 0;
	}
	/* the built-in ones: whether their packages are here now (one can be
	 * installed and still too old: Debian 13's WPE WebKit), then Cabby
	 * built again */
	for (int i = 0; i < NNEEDS && *rebuild; i++) {
		const Need *n = &needs[i];
		char w[64];
		snprintf(w, sizeof w, "%.*s", (int)strcspn(n->libs, " "), n->libs);
		if (n->kind == BUILT && has_word(rebuild, w) && state_of(n, lib_dirs) == MISSING)
			printf("\n%s still isn't found as Cabby builds with it (pkg-config %s): %s's may be older than %s needs.\n",
			       n->name, n->probe, pm_names[m], n->name);
	}
	if (*rebuild) {
		int ready = 0;
		for (int i = 0; i < NNEEDS; i++)
			if (needs[i].kind == BUILT && state_of(&needs[i], lib_dirs) == BUILD_AGAIN) {
				char w[64];
				snprintf(w, sizeof w, "%.*s", (int)strcspn(needs[i].libs, " "), needs[i].libs);
				if (has_word(rebuild, w))
					ready = 1;
			}
		if (ready)
			build_again(rebuild, yes);
	}
	return 0;
}

#endif
