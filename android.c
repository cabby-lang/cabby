/* android.c — cabby -c prog.cby --android: an Android app (prog.apk).
 *
 * The program is built as a library, libmain.so, for each kind of
 * processor Cabby's runtime has been built for (lib/android/<abi>, from
 * `make android`): arm64-v8a, as phones are, and x86_64, as the emulator
 * is. SDL 3's activity (its Java, with Cabby's own small part, in
 * lib/android/classes.dex) starts it, as a program's main, and draws its
 * windows. The app is put together with the Android SDK's own tools
 * (aapt2, zipalign and apksigner) and signed with the computer's debug
 * key (~/.android/debug.keystore, made with keytool if there isn't one, as
 * Android Studio does). android/README.md says what's needed. */

#include "codegen.h"
#include "version.h"
#include "diag.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int run_quietly(char *const argv[], bool quiet)
{
	pid_t pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		if (quiet) {
			FILE *n = freopen("/dev/null", "w", stdout);
			(void)n;
		}
		execvp(argv[0], argv);
		_exit(127);
	}
	int status;
	if (waitpid(pid, &status, 0) < 0)
		return -1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static bool is_dir(const char *p)
{
	struct stat st;
	return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool is_file(const char *p)
{
	struct stat st;
	return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

/* numbers in names compared as numbers: build-tools 35.0.0 after 9.0.0 */
static int version_cmp(const char *a, const char *b)
{
	while (*a && *b) {
		if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
			long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
			if (x != y)
				return x < y ? -1 : 1;
		} else {
			if (*a != *b)
				return (unsigned char)*a < (unsigned char)*b ? -1 : 1;
			a++, b++;
		}
	}
	return *a ? 1 : *b ? -1 : 0;
}

/* the newest entry of dir starting with prefix (and, if want is given,
 * having that file in it): its path in out */
static bool newest_in(const char *dir, const char *prefix, const char *want, char *out, size_t size)
{
	DIR *d = opendir(dir);
	if (!d)
		return false;
	char best[256] = "";
	struct dirent *e;
	while ((e = readdir(d))) {
		if (e->d_name[0] == '.' || strncmp(e->d_name, prefix, strlen(prefix)) != 0)
			continue;
		if (want) {
			char p[4096];
			snprintf(p, sizeof p, "%s/%s/%s", dir, e->d_name, want);
			if (access(p, F_OK) != 0)
				continue;
		}
		if (!*best || version_cmp(e->d_name, best) > 0)
			snprintf(best, sizeof best, "%s", e->d_name);
	}
	closedir(d);
	if (!*best)
		return false;
	snprintf(out, size, "%s/%s", dir, best);
	return true;
}

/* the Android SDK: $ANDROID_HOME, $ANDROID_SDK_ROOT, or ~/Android/Sdk
 * (Android Studio's), or Debian's /usr/lib/android-sdk */
static bool find_sdk(char *out, size_t size)
{
	const char *tries[] = { getenv("ANDROID_HOME"), getenv("ANDROID_SDK_ROOT"), NULL, "/usr/lib/android-sdk", "/opt/android-sdk" };
	char home_sdk[4096] = "";
	const char *home = getenv("HOME");
	if (home && *home) {
		snprintf(home_sdk, sizeof home_sdk, "%s/Android/Sdk", home);
		tries[2] = home_sdk;
	}
	for (size_t i = 0; i < sizeof tries / sizeof *tries; i++)
		if (tries[i] && *tries[i] && is_dir(tries[i])) {
			snprintf(out, size, "%s", tries[i]);
			return true;
		}
	return false;
}

#define NDK_CLANG "toolchains/llvm/prebuilt/linux-x86_64/bin/clang"

/* the NDK: $ANDROID_NDK_HOME, $ANDROID_NDK_ROOT, $ANDROID_NDK, or the
 * newest in the SDK's ndk folder */
static bool find_ndk(const char *sdk, char *out, size_t size)
{
	const char *tries[] = { getenv("ANDROID_NDK_HOME"), getenv("ANDROID_NDK_ROOT"), getenv("ANDROID_NDK"),
				getenv("ANDROID_NDK_LATEST_HOME") };
	char p[4096];
	for (size_t i = 0; i < sizeof tries / sizeof *tries; i++) {
		if (!tries[i] || !*tries[i])
			continue;
		snprintf(p, sizeof p, "%s/" NDK_CLANG, tries[i]);
		if (access(p, X_OK) == 0) {
			snprintf(out, size, "%s", tries[i]);
			return true;
		}
	}
	if (*sdk) {
		snprintf(p, sizeof p, "%s/ndk", sdk);
		if (newest_in(p, "", NDK_CLANG, out, size))
			return true;
		snprintf(p, sizeof p, "%s/ndk-bundle/" NDK_CLANG, sdk);
		if (access(p, X_OK) == 0) {
			snprintf(out, size, "%s/ndk-bundle", sdk);
			return true;
		}
	}
	return false;
}

/* ---- a zip file (an .apk is one): what aapt2 made, with the program's
 * libraries and the activity's code added, stored as they are */

static uint32_t crc_table[256];

static uint32_t crc32_of(const unsigned char *d, size_t n)
{
	if (!crc_table[1])
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++)
				c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			crc_table[i] = c;
		}
	uint32_t c = 0xFFFFFFFFu;
	for (size_t i = 0; i < n; i++)
		c = crc_table[(c ^ d[i]) & 0xFF] ^ (c >> 8);
	return c ^ 0xFFFFFFFFu;
}

static unsigned char *slurp(const char *path, size_t *len)
{
	FILE *f = fopen(path, "rb");
	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	unsigned char *d = malloc(n > 0 ? (size_t)n : 1);
	if (n > 0 && fread(d, 1, (size_t)n, f) != (size_t)n) {
		free(d);
		fclose(f);
		return NULL;
	}
	fclose(f);
	*len = (size_t)n;
	return d;
}

static uint16_t get16(const unsigned char *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t get32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put16(FILE *f, unsigned v) { fputc(v & 0xFF, f), fputc((v >> 8) & 0xFF, f); }
static void put32(FILE *f, uint32_t v) { put16(f, v & 0xFFFF), put16(f, v >> 16); }

typedef struct {
	char *name;
	uint32_t crc, csize, usize, offset;
	uint16_t method, time, date, flags;
} ZipEntry;

/* base (aapt2's) and the files (name in the zip, path here), as out */
static bool zip_with(const char *base, const char *const *names, const char *const *paths, int n, const char *out)
{
	size_t blen;
	unsigned char *b = slurp(base, &blen);
	if (!b || blen < 22)
		return false;
	/* (the end of the central directory: the last 22 bytes, or before a comment) */
	size_t eocd = blen - 22;
	while (eocd > 0 && get32(b + eocd) != 0x06054b50)
		eocd--;
	if (get32(b + eocd) != 0x06054b50) {
		free(b);
		return false;
	}
	unsigned count = get16(b + eocd + 10);
	uint32_t cd = get32(b + eocd + 16);
	FILE *f = fopen(out, "wb");
	if (!f) {
		free(b);
		return false;
	}
	ZipEntry *es = calloc((size_t)count + (size_t)n, sizeof *es);
	int ne = 0;
	uint32_t at = 0;
	size_t p = cd;
	for (unsigned i = 0; i < count; i++) {
		if (p + 46 > blen || get32(b + p) != 0x02014b50)
			break;
		ZipEntry e = { 0 };
		e.flags = get16(b + p + 8);
		e.method = get16(b + p + 10);
		e.time = get16(b + p + 12);
		e.date = get16(b + p + 14);
		e.crc = get32(b + p + 16);
		e.csize = get32(b + p + 20);
		e.usize = get32(b + p + 24);
		unsigned nl = get16(b + p + 28), xl = get16(b + p + 30), cl = get16(b + p + 32);
		uint32_t local = get32(b + p + 42);
		e.name = strndup((const char *)b + p + 46, nl);
		p += 46 + nl + xl + cl;
		/* its local header, written again from what the directory says
		 * (sizes in it: no data descriptor after), and its data as it is */
		unsigned lnl = get16(b + local + 26), lxl = get16(b + local + 28);
		e.flags &= (uint16_t)~8u;
		e.offset = at;
		put32(f, 0x04034b50);
		put16(f, 20);
		put16(f, e.flags);
		put16(f, e.method);
		put16(f, e.time);
		put16(f, e.date);
		put32(f, e.crc);
		put32(f, e.csize);
		put32(f, e.usize);
		put16(f, nl);
		put16(f, 0);
		fwrite(e.name, 1, nl, f);
		fwrite(b + local + 30 + lnl + lxl, 1, e.csize, f);
		at += 30 + nl + e.csize;
		es[ne++] = e;
	}
	for (int i = 0; i < n; i++) {
		size_t len;
		unsigned char *d = slurp(paths[i], &len);
		if (!d) {
			fclose(f);
			free(b);
			return false;
		}
		ZipEntry e = { .name = strdup(names[i]), .crc = crc32_of(d, len), .csize = (uint32_t)len,
			       .usize = (uint32_t)len, .offset = at, .method = 0, .time = 0, .date = (1 << 5) | 1 };
		put32(f, 0x04034b50);
		put16(f, 20);
		put16(f, 0);
		put16(f, 0);
		put16(f, e.time);
		put16(f, e.date);
		put32(f, e.crc);
		put32(f, e.csize);
		put32(f, e.usize);
		put16(f, (unsigned)strlen(e.name));
		put16(f, 0);
		fwrite(e.name, 1, strlen(e.name), f);
		fwrite(d, 1, len, f);
		at += 30 + (uint32_t)strlen(e.name) + (uint32_t)len;
		free(d);
		es[ne++] = e;
	}
	uint32_t cd_at = at;
	for (int i = 0; i < ne; i++) {
		ZipEntry *e = &es[i];
		put32(f, 0x02014b50);
		put16(f, 20);
		put16(f, 20);
		put16(f, e->flags);
		put16(f, e->method);
		put16(f, e->time);
		put16(f, e->date);
		put32(f, e->crc);
		put32(f, e->csize);
		put32(f, e->usize);
		put16(f, (unsigned)strlen(e->name));
		put16(f, 0);
		put16(f, 0);
		put16(f, 0);
		put16(f, 0);
		put32(f, 0);
		put32(f, e->offset);
		fwrite(e->name, 1, strlen(e->name), f);
		at += 46 + (uint32_t)strlen(e->name);
	}
	put32(f, 0x06054b50);
	put16(f, 0);
	put16(f, 0);
	put16(f, (unsigned)ne);
	put16(f, (unsigned)ne);
	put32(f, at - cd_at);
	put32(f, cd_at);
	put16(f, 0);
	bool ok = fclose(f) == 0;
	for (int i = 0; i < ne; i++)
		free(es[i].name);
	free(es);
	free(b);
	return ok;
}

/* ---- the app */

static const char *const ABIS[] = { "arm64-v8a", "x86_64" };
static const char *const TRIPLES[] = { "aarch64-linux-android", "x86_64-linux-android" };
#define MIN_SDK "28"

/* text for XML: & < > " written as entities */
static void xml_text(FILE *f, const char *s)
{
	for (; *s; s++) {
		if (*s == '&')
			fputs("&amp;", f);
		else if (*s == '<')
			fputs("&lt;", f);
		else if (*s == '>')
			fputs("&gt;", f);
		else if (*s == '"')
			fputs("&quot;", f);
		else
			fputc(*s, f);
	}
}

static void rm_tree(const char *dir)
{
	char *argv[] = { "rm", "-rf", (char *)dir, NULL };
	run_quietly(argv, true);
}

int compile_android(Sema *S, const char *src_path, const CompileOptions *opt, const char *out_name)
{
	/* what Cabby built for Android (make android): lib/android */
	char kit[4096] = "";
	for (const char *const *d = opt->lib_dirs; d && *d; d++) {
		snprintf(kit, sizeof kit, "%s/android/classes.dex", *d);
		if (is_file(kit)) {
			snprintf(kit, sizeof kit, "%s/android", *d);
			break;
		}
		kit[0] = '\0';
	}
	if (!*kit) {
		fprintf(stderr, "cabby: --android needs Cabby's runtime built for Android (lib/android), and it isn't there.\n"
			"  'make android' in the cabby folder builds it (with the Android SDK and NDK: android/README.md)\n");
		return 1;
	}
	char sdk[4096] = "", ndk[4096] = "";
	if (!find_sdk(sdk, sizeof sdk)) {
		fprintf(stderr, "cabby: --android needs the Android SDK: set ANDROID_HOME to it (android/README.md)\n");
		return 1;
	}
	if (!find_ndk(sdk, ndk, sizeof ndk)) {
		fprintf(stderr, "cabby: --android needs the Android NDK: install it with the SDK's sdkmanager "
			"(sdkmanager \"ndk;27.2.12479018\"), or set ANDROID_NDK_HOME to it\n");
		return 1;
	}
	char bt_dir[4096], tool_dir[4096], platform[4096];
	snprintf(tool_dir, sizeof tool_dir, "%s/build-tools", sdk);
	if (!newest_in(tool_dir, "", "aapt2", bt_dir, sizeof bt_dir)) {
		fprintf(stderr, "cabby: --android needs the SDK's build tools (sdkmanager \"build-tools;35.0.0\")\n");
		return 1;
	}
	snprintf(tool_dir, sizeof tool_dir, "%s/platforms", sdk);
	if (!newest_in(tool_dir, "android-", "android.jar", platform, sizeof platform)) {
		fprintf(stderr, "cabby: --android needs an Android platform in the SDK (sdkmanager \"platforms;android-35\")\n");
		return 1;
	}

	/* the program's names: its file's (hello), its app's (Hello, or
	 * --app-name), and the app's id (org.cabby.hello, or --app-id) */
	const char *base = strrchr(src_path, '/');
	base = base ? base + 1 : src_path;
	char stem[256];
	snprintf(stem, sizeof stem, "%s", base);
	char *dot = strrchr(stem, '.');
	if (dot)
		*dot = '\0';
	char label[256], id[300];
	if (opt->app_name && *opt->app_name)
		snprintf(label, sizeof label, "%s", opt->app_name);
	else {
		snprintf(label, sizeof label, "%s", stem);
		label[0] = (char)toupper((unsigned char)label[0]);
	}
	if (opt->app_id && *opt->app_id)
		snprintf(id, sizeof id, "%s", opt->app_id);
	else {
		char simple[256];
		size_t k = 0;
		for (const char *c = stem; *c && k < sizeof simple - 1; c++)
			if (isalnum((unsigned char)*c))
				simple[k++] = (char)tolower((unsigned char)*c);
		simple[k] = 0;
		snprintf(id, sizeof id, "org.cabby.%s%s", isdigit((unsigned char)simple[0]) || !k ? "app" : "", simple);
	}

	char work[] = "/tmp/cabby-android-XXXXXX";
	if (!mkdtemp(work)) {
		fprintf(stderr, "cabby: can't make a temporary folder\n");
		return 1;
	}
	int rc = 1;
	const char *zip_names[40];
	const char *zip_paths[40];
	char *owned[40];
	int nzip = 0, nowned = 0, built = 0;
	char ll[4200];
	snprintf(ll, sizeof ll, "%s/prog.ll", work);
	FILE *f = fopen(ll, "w");
	if (!f)
		goto out;
	codegen_emit(S, f);
	fclose(f);

	/* libmain.so, for each processor there's a runtime for */
	char olevel[8];
	snprintf(olevel, sizeof olevel, "-O%d", opt->opt_level);
	char cc[4300];
	snprintf(cc, sizeof cc, "%s/" NDK_CLANG, ndk);
	for (size_t a = 0; a < sizeof ABIS / sizeof *ABIS; a++) {
		char abi_dir[4400], rt[4500];
		snprintf(abi_dir, sizeof abi_dir, "%s/%s", kit, ABIS[a]);
		snprintf(rt, sizeof rt, "%s/libcabbyrt.a", abi_dir);
		if (!is_file(rt))
			continue;
		char out_dir[4400], so[4500], target[64], sdl[4500];
		snprintf(out_dir, sizeof out_dir, "%s/lib/%s", work, ABIS[a]);
		char lib_dir[4400];
		snprintf(lib_dir, sizeof lib_dir, "%s/lib", work);
		mkdir(lib_dir, 0755);
		mkdir(out_dir, 0755);
		snprintf(so, sizeof so, "%s/libmain.so", out_dir);
		snprintf(target, sizeof target, "--target=%s" MIN_SDK, TRIPLES[a]);
		snprintf(sdl, sizeof sdl, "%s/libSDL3.so", abi_dir);
		char *argv[200];
		int argc = 0;
		argv[argc++] = cc;
		argv[argc++] = target;
		argv[argc++] = olevel;
		argv[argc++] = "-Wno-override-module";
		argv[argc++] = "-shared";
		argv[argc++] = "-fPIC";
		argv[argc++] = ll;
		Program *prog = S->prog;
		for (int i = 0; i < prog->natives.len && argc < 170; i++) {
			NativeLib *nl = &prog->natives.items[i];
			char path[4600];
			if (nl->c_lib)
				continue;   /* (a C library of the computer's: not on a phone) */
			if (nl->source) {
				argv[argc++] = (char *)nl->source;
				continue;
			}
			snprintf(path, sizeof path, "%s/libcabby%s.a", abi_dir, nl->name);
			if (is_file(path))
				argv[argc++] = strdup(path);
		}
		argv[argc++] = rt;
		argv[argc++] = sdl;
		char rpath[4500];
		snprintf(rpath, sizeof rpath, "-L%s", abi_dir);
		argv[argc++] = rpath;
		argv[argc++] = "-llog";
		/* (the cameras, for a program that uses them: needed only then) */
		argv[argc++] = "-Wl,--as-needed";
		argv[argc++] = "-lcamera2ndk";
		argv[argc++] = "-lmediandk";
		argv[argc++] = "-Wl,--no-as-needed";
		argv[argc++] = "-landroid";
		argv[argc++] = "-lm";
		argv[argc++] = "-ldl";
		argv[argc++] = "-Wl,-soname,libmain.so";
		argv[argc++] = "-Wl,-z,max-page-size=16384";   /* (phones with 16 KB pages) */
		argv[argc++] = "-Wl,--gc-sections";
		argv[argc++] = "-s";
		argv[argc++] = "-o";
		argv[argc++] = so;
		argv[argc] = NULL;
		if (run_quietly(argv, false) != 0) {
			fprintf(stderr, "cabby: building the program for Android (%s) with '%s' failed (see the messages above)\n",
				ABIS[a], cc);
			goto out;
		}
		/* OpenSSL and libcurl, for a program that connects (they're
		 * loaded when they're first needed, from the app's own) */
		bool connects = false;
		for (int i = 0; i < prog->natives.len; i++) {
			const char *nm = prog->natives.items[i].name;
			if (nm && (strcmp(nm, "networks") == 0 || strcmp(nm, "emails") == 0 || strcmp(nm, "secrets") == 0))
				connects = true;
		}
		/* SQLite, for one that keeps databases (Android's own isn't for apps) */
		bool keeps = false;
		for (int i = 0; i < prog->natives.len; i++) {
			const char *nm = prog->natives.items[i].name;
			if (nm && strcmp(nm, "databases") == 0)
				keeps = true;
		}
		/* libsmb2, for one that reaches network drives (the shares library) */
		bool shares = false;
		for (int i = 0; i < prog->natives.len; i++) {
			const char *nm = prog->natives.items[i].name;
			if (nm && strcmp(nm, "shares") == 0)
				shares = true;
		}
		static const char *const net_libs[] = { "libssl.so", "libcrypto.so", "libcurl.so", "libsqlite3.so", "libsmb2.so" };
		for (size_t k = 0; k < 5 && nzip < 32; k++) {
			if (k < 3 ? !connects : k == 3 ? !keeps : !shares)
				continue;
			char *from = malloc(4600), *in = malloc(64);
			snprintf(from, 4600, "%s/%s", abi_dir, net_libs[k]);
			snprintf(in, 64, "lib/%s/%s", ABIS[a], net_libs[k]);
			if (!is_file(from)) {
				free(from);
				free(in);
				continue;
			}
			owned[nowned++] = in;
			zip_names[nzip] = in;
			zip_paths[nzip++] = from;
		}
		char *n1 = malloc(64), *n2 = malloc(64);
		snprintf(n1, 64, "lib/%s/libmain.so", ABIS[a]);
		snprintf(n2, 64, "lib/%s/libSDL3.so", ABIS[a]);
		owned[nowned++] = n1;
		owned[nowned++] = n2;
		zip_names[nzip] = n1;
		zip_paths[nzip++] = strdup(so);
		zip_names[nzip] = n2;
		zip_paths[nzip++] = strdup(sdl);
		built++;
	}
	if (!built) {
		fprintf(stderr, "cabby: lib/android has no runtime built for any processor (make android)\n");
		goto out;
	}
	char dex[4400];
	snprintf(dex, sizeof dex, "%s/classes.dex", kit);
	zip_names[nzip] = "classes.dex";
	zip_paths[nzip++] = dex;

	/* the app's description, and its icon: the program's own (hello.png
	 * beside hello.cby), or Cabby's */
	/* its version: 1.2.3 as it's shown, and 10203 as Android compares them
	 * (each a higher number than the last, for one to install over it) */
	char version_name[64];
	snprintf(version_name, sizeof version_name, "%s", opt->app_version && *opt->app_version ? opt->app_version : "1.0.0");
	long version_code = 0;
	{
		long part[3] = { 0, 0, 0 };
		const char *v = version_name;
		for (int k = 0; k < 3 && *v; k++) {
			part[k] = strtol(v, (char **)&v, 10);
			if (*v == '.')
				v++;
			else
				break;
		}
		version_code = part[0] * 10000 + part[1] * 100 + part[2];
		if (version_code < 1)
			version_code = 1;
	}
	char manifest[4400];
	bool alarms_used = false;
	snprintf(manifest, sizeof manifest, "%s/AndroidManifest.xml", work);
	f = fopen(manifest, "w");
	if (!f)
		goto out;
	fprintf(f, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
		"<manifest xmlns:android=\"http://schemas.android.com/apk/res/android\" package=\"%s\"\n"
		"    android:versionCode=\"%ld\" android:versionName=\"%s\" android:installLocation=\"auto\">\n"
		"  <uses-feature android:glEsVersion=\"0x00020000\" />\n"
		"  <uses-feature android:name=\"android.hardware.touchscreen\" android:required=\"false\" />\n"
		"  <uses-permission android:name=\"android.permission.VIBRATE\" />\n"
		"  <uses-permission android:name=\"android.permission.POST_NOTIFICATIONS\" />\n", id, version_code,
		version_name);
	/* (the network, for every app but an installer: one that could fetch
	 * an app and install it is what Play Protect blocks, so it can't) */
	if (!opt->app_installer)
		fprintf(f, "  <uses-permission android:name=\"android.permission.INTERNET\" />\n"
			"  <uses-permission android:name=\"android.permission.ACCESS_NETWORK_STATE\" />\n");
	/* what Android asks the person about, only for programs that use it:
	 * the camera (the camera library, and pages' video calls), the
	 * microphone and where the phone is (pages'), and saving downloads */
	{
		bool camera = false, pages = false, sound = false;
		for (int i = 0; i < S->prog->natives.len; i++) {
			const char *nm = S->prog->natives.items[i].name;
			if (nm && strcmp(nm, "camera") == 0)
				camera = true;
			if (nm && strcmp(nm, "guiweb") == 0)
				pages = true;
		}
		/* (the microphone only for a program that records, in its own
		 * files: one that only plays sound (CabRider's previews) asks for
		 * nothing, and Play Protect frowns on an app from outside the Play
		 * Store with the microphone and every file) */
		for (int i = 0; i < S->prog->files.len && !sound; i++) {
			const char *src = S->prog->files.items[i].src;
			const char *path = S->prog->files.items[i].path;
			if (src && path && !strstr(path, ".hby") && (strstr(src, "sound.record") || strstr(src, "speech.start_hearing")))
				sound = true;
		}
		if (camera || pages)
			fprintf(f, "  <uses-permission android:name=\"android.permission.CAMERA\" />\n"
				"  <uses-feature android:name=\"android.hardware.camera\" android:required=\"false\" />\n");
		/* (the sound library's recordings: the microphone, asked for as one starts) */
		if (pages || sound)
			fprintf(f, "  <uses-permission android:name=\"android.permission.RECORD_AUDIO\" />\n"
				"  <uses-permission android:name=\"android.permission.MODIFY_AUDIO_SETTINGS\" />\n");
		if (pages)
			fprintf(f,
				"  <uses-permission android:name=\"android.permission.ACCESS_COARSE_LOCATION\" />\n"
				"  <uses-permission android:name=\"android.permission.ACCESS_FINE_LOCATION\" />\n"
				"  <uses-permission android:name=\"android.permission.WRITE_EXTERNAL_STORAGE\" "
				"android:maxSdkVersion=\"28\" />\n");
	}
	/* alarms (desktop.set_alarm, in the program's own files, not a
	 * library's): Android's alarm clock, which an alarm or calendar app may
	 * use with nothing asked (USE_EXACT_ALARM; before Android 13,
	 * SCHEDULE_EXACT_ALARM) */
	{
		bool alarms = false;
		for (int i = 0; i < S->prog->files.len && !alarms; i++) {
			const char *src = S->prog->files.items[i].src;
			const char *path = S->prog->files.items[i].path;
			if (src && path && !strstr(path, ".hby") && strstr(src, "desktop.set_alarm"))
				alarms = true;
		}
		if (alarms)
			fprintf(f, "  <uses-permission android:name=\"android.permission.USE_EXACT_ALARM\" />\n"
				"  <uses-permission android:name=\"android.permission.SCHEDULE_EXACT_ALARM\" "
				"android:maxSdkVersion=\"32\" />\n"
				"  <uses-permission android:name=\"android.permission.USE_FULL_SCREEN_INTENT\" />\n");
		alarms_used = alarms;
	}
	/* the phone's own lock, asked for (secrets.begin_login_check): its
	 * fingerprint or face, with nothing asked of the person to allow it */
	for (int i = 0; i < S->prog->files.len; i++) {
		const char *src = S->prog->files.items[i].src;
		const char *path = S->prog->files.items[i].path;
		if (src && path && !strstr(path, ".hby") && (strstr(src, "begin_login_check") || strstr(src, "login_password_right"))) {
			fprintf(f, "  <uses-permission android:name=\"android.permission.USE_BIOMETRIC\" />\n");
			break;
		}
	}
	/* --app-all-files: every file on the phone (a file browser), Android
	 * asking the person in its settings (CabbyActivity opens them) */
	if (opt->app_all_files)
		fprintf(f, "  <uses-permission android:name=\"android.permission.MANAGE_EXTERNAL_STORAGE\" />\n"
			"  <uses-permission android:name=\"android.permission.READ_EXTERNAL_STORAGE\" "
			"android:maxSdkVersion=\"32\" />\n");
	/* (not REQUEST_INSTALL_PACKAGES, for an .apk opened from it: Play
	 * Protect blocks an app from outside the Play Store that asks for
	 * it, with no way past; an .apk is opened in the phone's own Files
	 * app instead, which installs it) */
	/* --app-home: a home screen. It sees every app that can be opened
	 * (Android 11's package visibility: those with a launcher's intent),
	 * takes one off the phone (asked), pulls the status bar down, and
	 * reads whether Wi-Fi and Bluetooth are on */
	bool lists_apps = opt->app_home;
	for (int i = 0; i < S->prog->files.len && !lists_apps; i++) {
		const char *src = S->prog->files.items[i].src;
		const char *path = S->prog->files.items[i].path;
		if (src && path && !strstr(path, ".hby") && (strstr(src, "desktop.apps") || strstr(src, "desktop.published")))
			lists_apps = true;
	}
	/* (an .apk opened from it, desktop.open: handed to CabInstall, or
	 * shown in the phone's own Files app, which it must see to) */
	fprintf(f, "  <queries>\n"
		"    <package android:name=\"org.cabby.cabinstall\" />\n"
		"    <package android:name=\"com.sec.android.app.myfiles\" />\n"
		"    <package android:name=\"com.google.android.documentsui\" />\n"
		"    <package android:name=\"com.android.documentsui\" />\n"
		"    <package android:name=\"com.google.android.apps.nbu.files\" />\n"
		/* (the speech library: the phone's speech engines, to say and to hear) */
		"    <intent>\n"
		"      <action android:name=\"android.intent.action.TTS_SERVICE\" />\n"
		"    </intent>\n"
		"    <intent>\n"
		"      <action android:name=\"android.speech.RecognitionService\" />\n"
		"    </intent>\n"
		"  </queries>\n");
	/* --app-installer: it may install an .apk, Android's own installer
	 * asking the person (and, the first time, whether this app may) */
	if (opt->app_installer)
		fprintf(f, "  <uses-permission android:name=\"android.permission.REQUEST_INSTALL_PACKAGES\" />\n");
	/* (any app that lists them, desktop.apps: it sees them all) */
	if (lists_apps)
		fprintf(f, "  <queries>\n"
			"    <intent>\n"
			"      <action android:name=\"android.intent.action.MAIN\" />\n"
			"      <category android:name=\"android.intent.category.LAUNCHER\" />\n"
			"    </intent>\n"
			"  </queries>\n");
	bool uses_contacts = false;
	/* (the phone's texts, the messages library: read and sent, once the
	 * person allows it, and the contacts' names and photos) */
	for (int i = 0; i < S->prog->files.len; i++) {
		const char *src = S->prog->files.items[i].src;
		const char *path = S->prog->files.items[i].path;
		if (src && path && !strstr(path, ".hby") && strstr(src, "use messages")) {
			fprintf(f, "  <uses-feature android:name=\"android.hardware.telephony\" android:required=\"false\" />\n"
				"  <uses-permission android:name=\"android.permission.READ_SMS\" />\n"
				"  <uses-permission android:name=\"android.permission.SEND_SMS\" />\n");
			uses_contacts = true;
			break;
		}
	}
	/* (the phone's calls, the calls library: read and made, once the person
	 * allows it, the contacts read, and starred; tel: links opened in it) */
	bool uses_calls = false;
	for (int i = 0; i < S->prog->files.len; i++) {
		const char *src = S->prog->files.items[i].src;
		const char *path = S->prog->files.items[i].path;
		if (src && path && !strstr(path, ".hby") && strstr(src, "use calls")) {
			if (!uses_contacts)
				fprintf(f, "  <uses-feature android:name=\"android.hardware.telephony\" android:required=\"false\" />\n");
			fprintf(f, "  <uses-permission android:name=\"android.permission.READ_CALL_LOG\" />\n"
				"  <uses-permission android:name=\"android.permission.CALL_PHONE\" />\n"
				"  <uses-permission android:name=\"android.permission.WRITE_CONTACTS\" />\n");
			uses_contacts = true;
			uses_calls = true;
			break;
		}
	}
	/* --app-link: a computer on the same Wi-Fi reaches its texts and calls
	 * (CabbyLink, a service kept in the foreground): the calls read and
	 * made, one ringing told of, the contacts read */
	if (opt->app_link) {
		fprintf(f, "  <uses-permission android:name=\"android.permission.FOREGROUND_SERVICE\" />\n"
			"  <uses-permission android:name=\"android.permission.FOREGROUND_SERVICE_REMOTE_MESSAGING\" />\n"
			"  <uses-permission android:name=\"android.permission.READ_PHONE_STATE\" />\n");
		if (!uses_calls)
			fprintf(f, "  <uses-permission android:name=\"android.permission.READ_CALL_LOG\" />\n"
				"  <uses-permission android:name=\"android.permission.CALL_PHONE\" />\n");
		uses_contacts = true;
	}
	/* --app-dialer: the phone's default phone app, if it's chosen, Android
	 * handing it each call (CabbyInCall, an InCallService): a ringing one
	 * shown full screen over the lock screen, and the screen off near the ear */
	if (opt->app_dialer) {
		fprintf(f, "  <uses-permission android:name=\"android.permission.USE_FULL_SCREEN_INTENT\" />\n"
			"  <uses-permission android:name=\"android.permission.WAKE_LOCK\" />\n"
			"  <uses-permission android:name=\"android.permission.READ_PHONE_STATE\" />\n");
		if (!uses_calls && !opt->app_link)
			fprintf(f, "  <uses-permission android:name=\"android.permission.READ_CALL_LOG\" />\n"
				"  <uses-permission android:name=\"android.permission.CALL_PHONE\" />\n");
		uses_contacts = true;
	}
	if (uses_contacts)
		fprintf(f, "  <uses-permission android:name=\"android.permission.READ_CONTACTS\" />\n");
	/* (an app that opens pictures: the phone's pictures read where they
	 * are, Android asking once, so one opened is seen with those beside it) */
	if (opt->app_opens && strstr(opt->app_opens, "image/") && !opt->app_all_files)
		fprintf(f, "  <uses-permission android:name=\"android.permission.READ_MEDIA_IMAGES\" />\n"
			"  <uses-permission android:name=\"android.permission.READ_EXTERNAL_STORAGE\" "
			"android:maxSdkVersion=\"32\" />\n");
	/* --app-sms: the phone's default messages app, if the person makes it
	 * so: it receives texts first, keeps them, and tells of them */
	if (opt->app_sms)
		fprintf(f, "  <uses-permission android:name=\"android.permission.RECEIVE_SMS\" />\n"
			"  <uses-permission android:name=\"android.permission.RECEIVE_MMS\" />\n"
			"  <uses-permission android:name=\"android.permission.RECEIVE_WAP_PUSH\" />\n"
			"  <uses-permission android:name=\"android.permission.POST_NOTIFICATIONS\" />\n");
	if (opt->app_home)
		fprintf(f, "  <uses-permission android:name=\"android.permission.REQUEST_DELETE_PACKAGES\" />\n"
			"  <uses-permission android:name=\"android.permission.EXPAND_STATUS_BAR\" />\n"
			"  <uses-permission android:name=\"android.permission.ACCESS_WIFI_STATE\" />\n"
			"  <uses-permission android:name=\"android.permission.BLUETOOTH\" android:maxSdkVersion=\"30\" />\n"
			"  <uses-permission android:name=\"android.permission.WRITE_SETTINGS\" />\n");
	fprintf(f, "  <application android:label=\"");
	xml_text(f, label);
	fprintf(f, "\"%s android:icon=\"@mipmap/ic_launcher\" android:hasCode=\"true\"\n",
		opt->app_all_files ? " android:requestLegacyExternalStorage=\"true\"" : "");
	fprintf(f, "      android:extractNativeLibs=\"true\" android:hardwareAccelerated=\"true\" android:allowBackup=\"false\"\n"
		"      android:theme=\"@android:style/Theme.DeviceDefault.NoActionBar\">\n"
		"%s"
		"    <activity android:name=\"org.cabby.app.CabbyActivity\" android:exported=\"true\"\n"
		"        android:label=\"",
		opt->app_all_files ? "    <meta-data android:name=\"org.cabby.all_files\" android:value=\"true\" />\n" : "");
	xml_text(f, label);
	fprintf(f, "\" android:launchMode=\"singleInstance\" android:alwaysRetainTaskState=\"true\"\n"
		"        android:windowSoftInputMode=\"adjustResize\"\n"
		"        android:configChanges=\"layoutDirection|locale|orientation|uiMode|screenLayout|screenSize|"
		"smallestScreenSize|keyboard|keyboardHidden|navigation\">\n"
		"      <intent-filter>\n"
		"        <action android:name=\"android.intent.action.MAIN\" />\n"
		"        <category android:name=\"android.intent.category.LAUNCHER\" />\n"
		"      </intent-filter>\n");
	/* (a home screen: offered when Home's pressed, and chosen as the
	 * phone's own in its settings) */
	if (opt->app_home)
		fprintf(f, "      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.MAIN\" />\n"
			"        <category android:name=\"android.intent.category.HOME\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"      </intent-filter>\n");
	/* --app-opens: offered in "Open with" for those kinds of file (the file
	 * comes to the program as its first argument: CabbyActivity) */
	if (opt->app_opens && *opt->app_opens) {
		fprintf(f, "      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.VIEW\" />\n"
			"        <action android:name=\"android.intent.action.SEND\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"        <category android:name=\"android.intent.category.BROWSABLE\" />\n"
			"        <data android:scheme=\"content\" />\n"
			"        <data android:scheme=\"file\" />\n");
		char type[128];
		for (const char *p = opt->app_opens; *p;) {
			while (*p == ' ' || *p == ',')
				p++;
			size_t n = strcspn(p, " ,");
			if (!n)
				break;
			snprintf(type, sizeof type, "%.*s", (int)(n < sizeof type ? n : sizeof type - 1), p);
			p += n;
			bool fine = strchr(type, '/') != NULL;
			for (char *c = type; *c; c++)
				if (!(isalnum((unsigned char)*c) || strchr("/*.+-_", *c)))
					fine = false;
			if (!fine) {
				fprintf(stderr, "cabby: --app-opens takes kinds of file such as application/pdf or image/*: not '%s'\n", type);
				fclose(f);
				goto out;
			}
			fprintf(f, "        <data android:mimeType=\"%s\" />\n", type);
		}
		fprintf(f, "      </intent-filter>\n");
	}
	/* --app-installer: offered for an .apk, opened or shared */
	if (opt->app_installer)
		fprintf(f, "      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.VIEW\" />\n"
			"        <action android:name=\"android.intent.action.SEND\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"        <data android:scheme=\"content\" />\n"
			"        <data android:scheme=\"file\" />\n"
			"        <data android:mimeType=\"application/vnd.android.package-archive\" />\n"
			"      </intent-filter>\n");
	/* --app-assist: an assistant, opened by the phone's own way of asking
	 * for one (holding Home, or the assistant's button or gesture), once
	 * it's chosen as the phone's digital assistant app */
	if (opt->app_assist)
		fprintf(f, "      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.ASSIST\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"      </intent-filter>\n"
			"      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.VOICE_COMMAND\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"      </intent-filter>\n");
	/* --app-browser: a web browser, offered for web addresses, and one the
	 * phone can make its default (the address: its first argument) */
	if (opt->app_browser)
		fprintf(f, "      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.VIEW\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"        <category android:name=\"android.intent.category.BROWSABLE\" />\n"
			"        <data android:scheme=\"http\" />\n"
			"        <data android:scheme=\"https\" />\n"
			"      </intent-filter>\n"
			"      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.WEB_SEARCH\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"      </intent-filter>\n");
	/* --app-sms: a text to write, from another app (sms:, smsto:), as its
	 * first argument; and a text shared to it */
	if (opt->app_sms)
		fprintf(f, "      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.SENDTO\" />\n"
			"        <action android:name=\"android.intent.action.VIEW\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"        <category android:name=\"android.intent.category.BROWSABLE\" />\n"
			"        <data android:scheme=\"sms\" />\n"
			"        <data android:scheme=\"smsto\" />\n"
			"        <data android:scheme=\"mms\" />\n"
			"        <data android:scheme=\"mmsto\" />\n"
			"      </intent-filter>\n");
	/* (the calls library: a number to call, from another app or a tel:
	 * link, as its first argument, "tel:..."; and the phone's own Call
	 * button's dialler, offered) */
	if (uses_calls)
		fprintf(f, "      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.DIAL\" />\n"
			"        <action android:name=\"android.intent.action.VIEW\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"        <category android:name=\"android.intent.category.BROWSABLE\" />\n"
			"        <data android:scheme=\"tel\" />\n"
			"      </intent-filter>\n"
			"      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.DIAL\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"      </intent-filter>\n");
	/* --app-shared: offered in Android's Share list for those kinds of
	 * file, one or several at once (each comes to the program as an
	 * argument: CabbyActivity) */
	if (opt->app_shared && *opt->app_shared) {
		fprintf(f, "      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.SEND\" />\n"
			"        <action android:name=\"android.intent.action.SEND_MULTIPLE\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n");
		char type[128];
		for (const char *p = opt->app_shared; *p;) {
			while (*p == ' ' || *p == ',')
				p++;
			size_t n = strcspn(p, " ,");
			if (!n)
				break;
			snprintf(type, sizeof type, "%.*s", (int)(n < sizeof type ? n : sizeof type - 1), p);
			p += n;
			bool fine = strchr(type, '/') != NULL;
			for (char *c = type; *c; c++)
				if (!(isalnum((unsigned char)*c) || strchr("/*.+-_", *c)))
					fine = false;
			if (!fine) {
				fprintf(stderr, "cabby: --app-shared takes kinds of file such as image/* or */*: not '%s'\n", type);
				fclose(f);
				goto out;
			}
			fprintf(f, "        <data android:mimeType=\"%s\" />\n", type);
		}
		fprintf(f, "      </intent-filter>\n");
	}
	fprintf(f, "    </activity>\n");
	/* (a file handed to another app to open, by desktop.open: CabbyFiles,
	 * which no other app reaches but by an address it's given) */
	fprintf(f, "    <provider android:name=\"org.cabby.app.CabbyFiles\" android:authorities=\"%s.cabbyfiles\"\n"
		"        android:exported=\"false\" android:grantUriPermissions=\"true\" />\n", id);
	/* (the phone's notifications, for a home screen: CabbyNotices, once
	 * the person's given it notification access; and a few words shared
	 * with the other Cabby apps, desktop.publish: CabbyShared, which
	 * answers only apps signed with the same key) */
	{
		bool notices = opt->app_home, shares = false;
		for (int i = 0; i < S->prog->files.len; i++) {
			const char *src = S->prog->files.items[i].src;
			const char *path = S->prog->files.items[i].path;
			if (!src || !path || strstr(path, ".hby"))
				continue;
			notices |= strstr(src, "desktop.notices") != NULL;
			shares |= strstr(src, "desktop.publish") != NULL;
		}
		if (notices)
			fprintf(f, "    <service android:name=\"org.cabby.app.CabbyNotices\" android:exported=\"true\"\n"
				"        android:permission=\"android.permission.BIND_NOTIFICATION_LISTENER_SERVICE\">\n"
				"      <intent-filter>\n"
				"        <action android:name=\"android.service.notification.NotificationListenerService\" />\n"
				"      </intent-filter>\n"
				"    </service>\n");
		if (shares)
			fprintf(f, "    <provider android:name=\"org.cabby.app.CabbyShared\" android:authorities=\"%s.cabbyshared\"\n"
				"        android:exported=\"true\" />\n", id);
	}
	/* --app-sms: what Android asks of a default messages app: texts
	 * received (CabbySmsReceiver: kept, and told of), picture messages'
	 * notices (CabbyMmsReceiver), and "respond with a message" to a call
	 * turned down (CabbyRespond) */
	if (opt->app_sms)
		fprintf(f, "    <receiver android:name=\"org.cabby.app.CabbySmsReceiver$Answer\" android:exported=\"false\" />\n"
			"    <receiver android:name=\"org.cabby.app.CabbySmsReceiver\" android:exported=\"true\"\n"
			"        android:permission=\"android.permission.BROADCAST_SMS\">\n"
			"      <intent-filter>\n"
			"        <action android:name=\"android.provider.Telephony.SMS_DELIVER\" />\n"
			"      </intent-filter>\n"
			"    </receiver>\n"
			"    <receiver android:name=\"org.cabby.app.CabbyMmsReceiver\" android:exported=\"true\"\n"
			"        android:permission=\"android.permission.BROADCAST_WAP_PUSH\">\n"
			"      <intent-filter>\n"
			"        <action android:name=\"android.provider.Telephony.WAP_PUSH_DELIVER\" />\n"
			"        <data android:mimeType=\"application/vnd.wap.mms-message\" />\n"
			"      </intent-filter>\n"
			"    </receiver>\n"
			"    <service android:name=\"org.cabby.app.CabbyRespond\" android:exported=\"true\"\n"
			"        android:permission=\"android.permission.SEND_RESPOND_VIA_MESSAGE\">\n"
			"      <intent-filter>\n"
			"        <action android:name=\"android.intent.action.RESPOND_VIA_MESSAGE\" />\n"
			"        <category android:name=\"android.intent.category.DEFAULT\" />\n"
			"        <data android:scheme=\"sms\" />\n"
			"        <data android:scheme=\"smsto\" />\n"
			"        <data android:scheme=\"mms\" />\n"
			"        <data android:scheme=\"mmsto\" />\n"
			"      </intent-filter>\n"
			"    </service>\n");
	/* (an alarm going off: rung by CabbyAlarm, as a notification that opens the app) */
	if (alarms_used)
		fprintf(f, "    <receiver android:name=\"org.cabby.app.CabbyAlarm\" android:exported=\"false\" />\n");
	/* (--app-link: the link to a computer, a service in the foreground) */
	if (opt->app_link)
		fprintf(f, "    <service android:name=\"org.cabby.app.CabbyLink\" android:exported=\"false\"\n"
			"        android:foregroundServiceType=\"remoteMessaging\" />\n");
	/* (--app-dialer: Android's calls handed to it, and a ringing one's Decline) */
	if (opt->app_dialer)
		fprintf(f, "    <service android:name=\"org.cabby.app.CabbyInCall\" android:exported=\"true\"\n"
			"        android:permission=\"android.permission.BIND_INCALL_SERVICE\">\n"
			"      <meta-data android:name=\"android.telecom.IN_CALL_SERVICE_UI\" android:value=\"true\" />\n"
			"      <meta-data android:name=\"android.telecom.IN_CALL_SERVICE_RINGING\" android:value=\"true\" />\n"
			"      <intent-filter>\n"
			"        <action android:name=\"android.telecom.InCallService\" />\n"
			"      </intent-filter>\n"
			"    </service>\n"
			"    <receiver android:name=\"org.cabby.app.CabbyInCall$Action\" android:exported=\"false\" />\n");
	fprintf(f, "  </application>\n"
		"</manifest>\n");
	fclose(f);

	char res[4400], icon_dir[4500], icon[4600], own_icon[4200];
	snprintf(res, sizeof res, "%s/res", work);
	snprintf(icon_dir, sizeof icon_dir, "%s/mipmap", res);
	mkdir(res, 0755);
	mkdir(icon_dir, 0755);
	snprintf(icon, sizeof icon, "%s/ic_launcher.png", icon_dir);
	snprintf(own_icon, sizeof own_icon, "%.*s.png", (int)(strlen(src_path) - (strrchr(src_path, '.') ? strlen(strrchr(src_path, '.')) : 0)), src_path);
	const char *icon_from = own_icon;
	char cabby_icon[4400];
	snprintf(cabby_icon, sizeof cabby_icon, "%s/icon.png", kit);
	if (!is_file(icon_from))
		icon_from = cabby_icon;
	{
		size_t n;
		unsigned char *d = slurp(icon_from, &n);
		FILE *g = d ? fopen(icon, "wb") : NULL;
		if (g) {
			fwrite(d, 1, n, g);
			fclose(g);
		}
		free(d);
	}
	char aapt2[4400], flat[4400], compiled[4500];
	snprintf(aapt2, sizeof aapt2, "%s/aapt2", bt_dir);
	snprintf(flat, sizeof flat, "%s/flat", work);
	mkdir(flat, 0755);
	snprintf(compiled, sizeof compiled, "%s/mipmap_ic_launcher.png.flat", flat);
	{
		char *argv[] = { aapt2, "compile", icon, "-o", flat, NULL };
		if (run_quietly(argv, false) != 0) {
			fprintf(stderr, "cabby: the SDK's aapt2 couldn't take the app's icon (%s)\n", icon_from);
			goto out;
		}
	}
	char jar[4400], base_apk[4400], with_apk[4400], aligned[4400];
	snprintf(jar, sizeof jar, "%s/android.jar", platform);
	snprintf(base_apk, sizeof base_apk, "%s/base.apk", work);
	snprintf(with_apk, sizeof with_apk, "%s/with.apk", work);
	snprintf(aligned, sizeof aligned, "%s/aligned.apk", work);
	{
		char *argv[] = { aapt2, "link", "-I", jar, "--manifest", manifest, "--min-sdk-version", MIN_SDK,
				 "--target-sdk-version", "35", "-o", base_apk, compiled, NULL };
		if (run_quietly(argv, false) != 0) {
			fprintf(stderr, "cabby: the SDK's aapt2 couldn't make the app (see the messages above)\n");
			goto out;
		}
	}
	if (!zip_with(base_apk, zip_names, zip_paths, nzip, with_apk)) {
		fprintf(stderr, "cabby: couldn't put the app's parts together\n");
		goto out;
	}
	char zipalign[4400], apksigner[4400];
	snprintf(zipalign, sizeof zipalign, "%s/zipalign", bt_dir);
	snprintf(apksigner, sizeof apksigner, "%s/apksigner", bt_dir);
	{
		char *argv[] = { zipalign, "-f", "-p", "4", with_apk, aligned, NULL };
		if (run_quietly(argv, false) != 0) {
			fprintf(stderr, "cabby: the SDK's zipalign failed\n");
			goto out;
		}
	}
	/* signed: with the debug key (made, if there isn't one), or for a
	 * release, with a key of one's own ($CABBY_ANDROID_KEYSTORE, its key
	 * $CABBY_ANDROID_KEY_ALIAS or "release"), apksigner asking for its
	 * password at the terminal */
	char ks[4096];
	const char *home = getenv("HOME");
	const char *ks_given = getenv("CABBY_ANDROID_KEYSTORE");
	if (opt->release) {
		if (!ks_given || !*ks_given || !is_file(ks_given)) {
			fprintf(stderr, "cabby: --release signs the app with your own key: set CABBY_ANDROID_KEYSTORE to its keystore.\n"
				"  To make one (keep it, and its password, safe: every later version must be signed with it):\n"
				"    keytool -genkeypair -keystore ~/android-release.keystore -alias release -keyalg RSA -keysize 4096 -validity 10000\n");
			goto out;
		}
		const char *alias = getenv("CABBY_ANDROID_KEY_ALIAS");
		char *argv[] = { apksigner, "sign", "--ks", (char *)ks_given, "--ks-key-alias", (char *)(alias && *alias ? alias : "release"),
				 "--out", (char *)out_name, aligned, NULL };
		if (run_quietly(argv, false) != 0) {
			fprintf(stderr, "cabby: the SDK's apksigner couldn't sign the app with %s\n", ks_given);
			goto out;
		}
		goto signed_it;
	}
	if (ks_given && *ks_given)
		snprintf(ks, sizeof ks, "%s", ks_given);
	else {
		snprintf(ks, sizeof ks, "%s/.android", home ? home : ".");
		mkdir(ks, 0755);
		snprintf(ks + strlen(ks), sizeof ks - strlen(ks), "/debug.keystore");
	}
	if (!is_file(ks)) {
		char *argv[] = { "keytool", "-genkeypair", "-keystore", ks, "-storepass", "android", "-alias", "androiddebugkey",
				 "-keypass", "android", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname",
				 "CN=Android Debug,O=Android,C=US", "-storetype", "PKCS12", NULL };
		if (run_quietly(argv, true) != 0) {
			fprintf(stderr, "cabby: couldn't make a debug key with keytool (it comes with Java: on Debian, default-jdk-headless)\n");
			goto out;
		}
	}
	{
		char ks_arg[4200];
		snprintf(ks_arg, sizeof ks_arg, "%s", ks);
		char *argv[] = { apksigner, "sign", "--ks", ks_arg, "--ks-pass", "pass:android", "--key-pass", "pass:android",
				 "--ks-key-alias", "androiddebugkey", "--out", (char *)out_name, aligned, NULL };
		if (run_quietly(argv, false) != 0) {
			fprintf(stderr, "cabby: the SDK's apksigner couldn't sign the app (it needs Java)\n");
			goto out;
		}
	}
signed_it:;
	char idsig[4300];
	snprintf(idsig, sizeof idsig, "%s.idsig", out_name);
	unlink(idsig);   /* (for installing over the network, which needs none) */
	rc = 0;
out:
	for (int i = 0; i < nowned; i++)
		free(owned[i]);
	rm_tree(work);
	return rc;
}
