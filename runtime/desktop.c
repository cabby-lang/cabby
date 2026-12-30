/* desktop.c — what a desktop does, the same way on Linux and macOS
 * (use desktop, use power).
 *
 * A program says what it wants (a notification, a file opened, the
 * battery's charge) and this file does it each system's own way, so the
 * program needs no #ifs of its own:
 *
 *                      Linux                               macOS
 *   notifications      org.freedesktop.Notifications       osascript's
 *                      (D-Bus: dbus.c)                     "display notification"
 *   opening            xdg-open                            open
 *   the battery        /sys/class/power_supply             pmset -g batt
 *   the volume         wpctl, pactl or amixer              osascript's "volume settings"
 *   Wi-Fi's name       iwgetid or nmcli                    networksetup or ipconfig
 *   the system         /etc/os-release, uname              sw_vers, uname
 *   (and, the same on both: the network's addresses, users and groups,
 *   and what kind of file a file is)
 *
 * For Cabby's tests, the Mac's ways can be tried on Linux too:
 * CABBY_PMSET_OUTPUT names a file of what pmset says, and CABBY_OPENER /
 * CABBY_OSASCRIPT a program to run instead of xdg-open or osascript;
 * CABBY_POWER_SUPPLY a folder to read instead of /sys/class/power_supply;
 * and CABBY_DESKTOP_AS (linux or macos) which system's ways to use, on
 * either. CABBY_TOOLS names a folder of stand-ins for the programs asked
 * (wpctl, networksetup...): with it set, only those are run, and one
 * that isn't there counts as not installed. CABBY_OS_RELEASE is a file to
 * read instead of /etc/os-release.
 */
#include "rt.h"
#include <ctype.h>
#include <dlfcn.h>
#include <pthread.h>
#include <dirent.h>
#include <fcntl.h>
#include <grp.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <pwd.h>
#include <sys/utsname.h>
#include <sys/types.h>
#include <errno.h>
#include <poll.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <signal.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

extern char **environ;

/* dbus.c's, for notifications on Linux */
extern int64_t cby_dbus_try_session(void);
extern void cby_dbus_close(int64_t bus);
extern int64_t cby_dbus_message_new(const char *dest, const char *path, const char *iface, const char *member);
extern void cby_dbus_message_free(int64_t msg);
extern void cby_dbus_add_str(int64_t msg, const char *s);
extern void cby_dbus_add_uint(int64_t msg, int64_t v);
extern void cby_dbus_add_int(int64_t msg, int64_t v);
extern void cby_dbus_begin_list(int64_t msg, const char *t);
extern void cby_dbus_end_list(int64_t msg);
extern void cby_dbus_begin_lookup(int64_t msg, const char *k, const char *v);
extern void cby_dbus_end_lookup(int64_t msg);
extern void cby_dbus_begin_variant(int64_t msg, const char *t);
extern void cby_dbus_end_variant(int64_t msg);
extern int64_t cby_dbus_try_call(int64_t bus, int64_t msg);
extern int64_t cby_dbus_text(int64_t id, int64_t what);
extern int64_t cby_dbus_take_signal(int64_t id);
extern int cby_dbus_ask_for(int64_t id, const char *iface, const char *member);
extern void cby_json_release(int64_t h);
extern int64_t cby_json_length(int64_t h);

#ifdef __APPLE__
#include <sys/sysctl.h>
#define ON_A_MAC 1
#else
#define ON_A_MAC 0
#endif

/* the Mac's ways, or Linux's: this system's, unless the tests say */
static bool as_mac(void)
{
	const char *as = getenv("CABBY_DESKTOP_AS");
	if (as && strcmp(as, "macos") == 0)
		return true;
	if (as && strcmp(as, "linux") == 0)
		return false;
	return ON_A_MAC;
}

/* 1 on a Mac, 0 on Linux */
int cby_desktop_on_a_mac(void) { return as_mac(); }

/* runs a program with its arguments, waiting for it: true if it worked
 * (exit status 0). The lock is let go of meanwhile. */
static bool run(const char *const *argv)
{
	pid_t pid;
	bool was = rt_gil_drop();
	int got = posix_spawnp(&pid, argv[0], NULL, NULL, (char *const *)argv, environ);
	int status = 0;
	if (got == 0)
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
		}
	rt_gil_take(was);
	return got == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static const char *instead(const char *var, const char *usual)
{
	const char *v = getenv(var);
	return v && *v ? v : usual;
}

/* ------------------------------------------------------------ notifications */

/* text in an AppleScript string: " and \ escaped */
static char *apple_quoted(const char *s)
{
	char *q = rt_alloc(strlen(s) * 2 + 3), *p = q;
	*p++ = '"';
	for (; *s; s++) {
		if (*s == '"' || *s == '\\')
			*p++ = '\\';
		*p++ = *s;
	}
	*p++ = '"';
	*p = 0;
	return q;
}

static bool notify_mac(const char *app, const char *title, const char *body)
{
	(void)app;   /* (shown as from Script Editor, whatever it's given) */
	char *t = apple_quoted(title), *b = apple_quoted(body);
	char *script = rt_alloc(strlen(t) + strlen(b) + 64);
	sprintf(script, "display notification %s with title %s", b, t);
	const char *argv[] = { instead("CABBY_OSASCRIPT", "osascript"), "-e", script, NULL };
	bool ok = run(argv);
	free(script);
	free(t);
	free(b);
	return ok;
}

/* the program's own name, as a notification says where it's from: its
 * file's (cabmail), and the name its .desktop file gives it (CabMail)
 * where it has one; "Cabby" only for a program the interpreter runs (and
 * $CABBY_APP_NAME, or desktop.set_app_name, says outright) */
static char own_entry[256], own_name[256];

void cby_desktop_set_app_name(const char *name)
{
	snprintf(own_name, sizeof own_name, "%s", name ? name : "");
}

/* Name= in the [Desktop Entry] part of <entry>.desktop, where the desktop
 * looks for them */
static bool desktop_file_name(const char *entry, char *out, size_t size)
{
	char dirs[4096] = "";
	const char *home = getenv("HOME"), *data = getenv("XDG_DATA_HOME"), *more = getenv("XDG_DATA_DIRS");
	if (data && *data)
		snprintf(dirs, sizeof dirs, "%s:", data);
	else if (home && *home)
		snprintf(dirs, sizeof dirs, "%s/.local/share:", home);
	size_t n = strlen(dirs);
	snprintf(dirs + n, sizeof dirs - n, "%s", more && *more ? more : "/usr/local/share:/usr/share");
	for (char *dir = strtok(dirs, ":"); dir; dir = strtok(NULL, ":")) {
		char path[4400];
		snprintf(path, sizeof path, "%s/applications/%s.desktop", dir, entry);
		FILE *f = fopen(path, "r");
		if (!f)
			continue;
		char line[1024];
		bool in_entry = false, found = false;
		while (!found && fgets(line, sizeof line, f)) {
			line[strcspn(line, "\r\n")] = 0;
			if (line[0] == '[')
				in_entry = strcmp(line, "[Desktop Entry]") == 0;
			else if (in_entry && strncmp(line, "Name=", 5) == 0 && line[5]) {
				snprintf(out, size, "%s", line + 5);
				found = true;
			}
		}
		fclose(f);
		if (found)
			return true;
	}
	return false;
}

static const char *app_name(const char *given)
{
	if (given && *given && strcmp(given, "Cabby") != 0)
		return given;   /* (named by the program) */
	if (*own_name)
		return own_name;
	const char *env = getenv("CABBY_APP_NAME");
	if (env && *env)
		return env;
	static bool looked;
	static char name[256] = "Cabby";
	if (!looked) {
		looked = true;
#ifdef __linux__
		char exe[4096];
		ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
		if (n > 0) {
			exe[n] = 0;
			const char *base = strrchr(exe, '/');
			base = base ? base + 1 : exe;
			if (strcmp(base, "cabby") != 0) {
				snprintf(own_entry, sizeof own_entry, "%s", base);
				if (!desktop_file_name(base, name, sizeof name))
					snprintf(name, sizeof name, "%s", base);
			}
		}
#endif
	}
	return name;
}

/* the desktop's notification server (mako, dunst, a shell's...); its
 * number for it, or 0 if there's no server */
/* (notifications with actions: sent on a bus kept open, so the server
 * knows where to say which was chosen, and its ActionInvoked signals read
 * when the program asks (desktop.next_action); their numbers, ours) */
static int64_t give_text(char *t);
static int64_t action_bus;
static int64_t our_notices[64];
static int nour_notices;

static int64_t notify_linux_with(const char *app, const char *title, const char *body, int64_t replaces, const char *actions);

static int64_t notify_linux(const char *app, const char *title, const char *body, int64_t replaces)
{
	return notify_linux_with(app, title, body, replaces, "");
}

/* Actions: a key and its label, a key and its label..., each after a
 * "\x1f" ("" for none); "default" is a click on it */
static int64_t notify_linux_with(const char *app, const char *title, const char *body, int64_t replaces, const char *actions)
{
	bool acting = actions && actions[0];
	if (acting && !action_bus) {
		action_bus = cby_dbus_try_session();
		if (action_bus && !cby_dbus_ask_for(action_bus, "org.freedesktop.Notifications", "ActionInvoked")) {
			cby_dbus_close(action_bus);
			action_bus = 0;
		}
	}
	int64_t bus = acting && action_bus ? action_bus : cby_dbus_try_session();
	if (!bus)
		return 0;
	int64_t m = cby_dbus_message_new("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
					 "org.freedesktop.Notifications", "Notify");
	cby_dbus_add_str(m, app_name(app));
	cby_dbus_add_uint(m, replaces);
	cby_dbus_add_str(m, "");      /* an icon */
	cby_dbus_add_str(m, title);
	cby_dbus_add_str(m, body);
	cby_dbus_begin_list(m, "s");  /* actions */
	if (acting) {
		char *all = strdup(actions);
		for (char *part = strtok(all, "\x1f"); part; part = strtok(NULL, "\x1f"))
			cby_dbus_add_str(m, part);
		free(all);
	}
	cby_dbus_end_list(m);
	cby_dbus_begin_lookup(m, "s", "v");   /* hints */
	if (*own_entry) {
		/* (its .desktop file's name: where a server finds its icon) */
		cby_dbus_add_str(m, "desktop-entry");
		cby_dbus_begin_variant(m, "s");
		cby_dbus_add_str(m, own_entry);
		cby_dbus_end_variant(m);
	}
	cby_dbus_end_lookup(m);
	cby_dbus_add_int(m, -1);      /* how long: the server's choice */
	int64_t answer = cby_dbus_try_call(bus, m);
	int64_t number = 0;
	if (cby_json_length(answer) > 0) {
		extern int64_t cby_json_at(int64_t h, int64_t i);
		extern double cby_json_double(int64_t h);
		int64_t first = cby_json_at(answer, 0);
		number = (int64_t)cby_json_double(first);
		cby_json_release(first);
		if (number == 0)
			number = 1;   /* (shown, whatever its number) */
	}
	cby_json_release(answer);
	cby_dbus_message_free(m);
	if (bus != action_bus)
		cby_dbus_close(bus);
	if (acting && number > 0) {
		if (nour_notices == 64) {
			memmove(our_notices, our_notices + 1, sizeof our_notices[0] * 63);
			nour_notices--;
		}
		our_notices[nour_notices++] = number;
	}
	return number;
}

/* the next action chosen on one of ours: "number\tkey", or "" if none's
 * been chosen since last asked */
static char *next_action_linux(void)
{
	if (!action_bus)
		return NULL;
	extern int64_t cby_json_at(int64_t h, int64_t i);
	extern double cby_json_double(int64_t h);
	extern int64_t cby_json_length(int64_t h);
	extern int64_t cby_json_text(int64_t h, int64_t what, int64_t i);
	extern void cby_json_take_text(char *dst);
	for (;;) {
		int64_t args = cby_dbus_take_signal(action_bus);
		if (!args)
			return NULL;
		char *out = NULL;
		if (cby_json_length(args) >= 2) {
			int64_t a = cby_json_at(args, 0), b = cby_json_at(args, 1);
			int64_t number = (int64_t)cby_json_double(a);
			char key[256] = "";
			int64_t len = cby_json_text(b, 2, 0);
			if (len > 0 && len < (int64_t)sizeof key) {
				cby_json_take_text(key);
				key[len] = 0;
			}
			bool ours = false;
			for (int i = 0; i < nour_notices; i++)
				ours = ours || our_notices[i] == number;
			if (ours) {
				out = malloc(300);
				snprintf(out, 300, "%lld\t%s", (long long)number, key);
			}
			cby_json_release(a);
			cby_json_release(b);
		}
		cby_json_release(args);
		if (out)
			return out;
	}
}

/* shown: its number (Linux), or 1 (macOS, where they have none); 0: it
 * couldn't be shown */
#ifdef __ANDROID__
/* On a phone: the app's activity (Cabby's, android/java/.../CabbyActivity)
 * shows it, as Android's notifications are shown: through Java, reached
 * with SDL's JNI, from whichever thread this is. Its number, to show it
 * again in its place (0 if it couldn't be shown). */
#include <jni.h>
static int64_t notify_android_with(const char *title, const char *body, int64_t replaces, const char *actions);

static int64_t notify_android(const char *title, const char *body, int64_t replaces)
{
	return notify_android_with(title, body, replaces, "");
}

/* (with actions: each a key and its label, after a "\x1f": its buttons,
 * and "default", a tap on it; chosen, the app's opened and told) */
static int64_t notify_android_with(const char *title, const char *body, int64_t replaces, const char *actions)
{
	void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
	void *(*get_env)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
	void *(*get_activity)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
	if (!get_env || !get_activity)
		return 0;
	JNIEnv *env = get_env();
	jobject activity = get_activity();
	if (!env || !activity)
		return 0;
	jclass cls = (*env)->GetObjectClass(env, activity);
	jmethodID m = (*env)->GetMethodID(env, cls, "cabbyNotify", "(Ljava/lang/String;Ljava/lang/String;ILjava/lang/String;)I");
	int64_t id = 0;
	if (m) {
		jstring t = (*env)->NewStringUTF(env, title ? title : "");
		jstring b = (*env)->NewStringUTF(env, body ? body : "");
		jstring a = (*env)->NewStringUTF(env, actions ? actions : "");
		id = (*env)->CallIntMethod(env, activity, m, t, b, (jint)replaces, a);
		(*env)->DeleteLocalRef(env, t);
		(*env)->DeleteLocalRef(env, b);
		(*env)->DeleteLocalRef(env, a);
	}
	if ((*env)->ExceptionCheck(env))
		(*env)->ExceptionClear(env);
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, activity);
	return id;
}
#endif

int64_t cby_desktop_notify(const char *app, const char *title, const char *body, int64_t replaces)
{
#ifdef __ANDROID__
	(void)app;
	return notify_android(title, body, replaces);
#endif
	if (as_mac())
		return notify_mac(app, title, body) ? 1 : 0;
	return notify_linux(app, title, body, replaces);
}

/* a notification with actions (desktop.notify_with): each a key and its
 * label, after a "\x1f"; "default" is a click on it. (A Mac's: shown,
 * with none: say can't have them) */
int64_t cby_desktop_notify_with(const char *app, const char *title, const char *body, int64_t replaces, const char *actions)
{
#ifdef __ANDROID__
	(void)app;
	return notify_android_with(title, body, replaces, actions);
#endif
	if (as_mac())
		return notify_mac(app, title, body) ? 1 : 0;
	return notify_linux_with(app, title, body, replaces, actions);
}

/* the next action chosen on one of the program's notifications:
 * "number\tkey" ("" if none); on a phone, CabbyActivity's (from the
 * notification's tap or button, which opened the app) */
int64_t cby_desktop_next_action(void)
{
#ifdef __ANDROID__
	void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
	void *(*get_env)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
	void *(*get_activity)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
	JNIEnv *env = get_env ? get_env() : NULL;
	jobject activity = env && get_activity ? get_activity() : NULL;
	if (!env || !activity)
		return give_text(NULL);
	jclass cls = (*env)->GetObjectClass(env, activity);
	jmethodID m = (*env)->GetStaticMethodID(env, cls, "cabbyNextAction", "()Ljava/lang/String;");
	char *got = NULL;
	if (m) {
		jstring r = (jstring)(*env)->CallStaticObjectMethod(env, cls, m);
		if (r) {
			const char *c = (*env)->GetStringUTFChars(env, r, NULL);
			got = c ? strdup(c) : NULL;
			if (c)
				(*env)->ReleaseStringUTFChars(env, r, c);
			(*env)->DeleteLocalRef(env, r);
		}
	}
	if ((*env)->ExceptionCheck(env))
		(*env)->ExceptionClear(env);
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, activity);
	return give_text(got);
#else
	return give_text(next_action_linux());
#endif
}

/* ------------------------------------------------------------ opening things */

/* a file, a folder or a web address, in what the desktop opens it with */
int cby_desktop_open(const char *what)
{
#ifdef __ANDROID__
	/* (on a phone, what Android opens it with: a file handed over with
	 * its kind, as a content:// address the app it goes to may read
	 * (CabbyActivity.cabbyOpenFile: an .apk to the package installer); a
	 * web address by SDL's way of asking, in the app's own SDL) */
	{
		void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
		if (what[0] == '/') {
			void *(*get_env)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
			void *(*get_activity)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
			JNIEnv *env = get_env ? get_env() : NULL;
			jobject activity = env && get_activity ? get_activity() : NULL;
			if (!env || !activity)
				return 0;
			jclass cls = (*env)->GetObjectClass(env, activity);
			jmethodID m = (*env)->GetMethodID(env, cls, "cabbyOpenFile", "(Ljava/lang/String;)Z");
			int ok = 0;
			if (m) {
				jstring p = (*env)->NewStringUTF(env, what);
				ok = (*env)->CallBooleanMethod(env, activity, m, p) ? 1 : 0;
				(*env)->DeleteLocalRef(env, p);
			}
			if ((*env)->ExceptionCheck(env))
				(*env)->ExceptionClear(env);
			(*env)->DeleteLocalRef(env, cls);
			(*env)->DeleteLocalRef(env, activity);
			return ok;
		}
		bool (*open_url)(const char *) = sdl ? (bool (*)(const char *))dlsym(sdl, "SDL_OpenURL") : NULL;
		return open_url ? open_url(what) : 0;
	}
#endif
	const char *argv[] = { instead("CABBY_OPENER", as_mac() ? "open" : "xdg-open"), what, NULL };
	return run(argv);
}

/* a file handed to what the person chooses, to send or keep: on a phone,
 * Android's share sheet (CabbyActivity.cabbyShareFile); on a computer,
 * opened (there's no share sheet: what opens it can send it, or print) */
int cby_desktop_share(const char *path, const char *title)
{
#ifdef __ANDROID__
	{
		void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
		void *(*get_env)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
		void *(*get_activity)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
		JNIEnv *env = get_env ? get_env() : NULL;
		jobject activity = env && get_activity ? get_activity() : NULL;
		if (!env || !activity)
			return 0;
		jclass cls = (*env)->GetObjectClass(env, activity);
		jmethodID m = (*env)->GetMethodID(env, cls, "cabbyShareFile", "(Ljava/lang/String;Ljava/lang/String;)Z");
		int ok = 0;
		if (m) {
			jstring p = (*env)->NewStringUTF(env, path);
			jstring t = (*env)->NewStringUTF(env, title ? title : "");
			ok = (*env)->CallBooleanMethod(env, activity, m, p, t) ? 1 : 0;
			(*env)->DeleteLocalRef(env, p);
			(*env)->DeleteLocalRef(env, t);
		}
		if ((*env)->ExceptionCheck(env))
			(*env)->ExceptionClear(env);
		(*env)->DeleteLocalRef(env, cls);
		(*env)->DeleteLocalRef(env, activity);
		return ok;
	}
#endif
	(void)title;
	{
		const char *sharer = getenv("CABBY_SHARER");
		if (sharer && *sharer) {
			const char *argv[] = { sharer, path, NULL };
			return run(argv);
		}
	}
	return cby_desktop_open(path);
}

/* ------------------------------------------------------------ the battery */

typedef struct {
	bool has_battery;
	int percent;          /* -1: no battery */
	bool charging;        /* being charged now */
	bool plugged_in;      /* on mains power (charging, or full) */
	bool full;
} Power;

/* pmset -g batt says, for example:
 *   Now drawing from 'AC Power'
 *    -InternalBattery-0 (id=4653155)	87%; charging; 0:43 remaining present: true
 * or 'Battery Power', and "discharging", "charged", "finishing charge",
 * "AC attached; not charging". A Mac mini says only the first line. */
static Power read_pmset(const char *text)
{
	Power p = { false, -1, false, false, false };
	p.plugged_in = strstr(text, "'AC Power'") != NULL;
	const char *bat = strstr(text, "InternalBattery");
	if (!bat)
		return p;
	const char *pct = strchr(bat, '%');
	const char *nl = strchr(bat, '\n');
	if (!pct || (nl && pct > nl))
		return p;
	const char *d = pct;
	while (d > bat && d[-1] >= '0' && d[-1] <= '9')
		d--;
	p.has_battery = true;
	p.percent = atoi(d);
	char state[64] = "";
	const char *semi = strchr(pct, ';');
	if (semi) {
		semi++;
		while (*semi == ' ')
			semi++;
		size_t n = strcspn(semi, ";\n");
		snprintf(state, sizeof state, "%.*s", (int)(n < 63 ? n : 63), semi);
	}
	p.charging = strcmp(state, "charging") == 0 || strcmp(state, "finishing charge") == 0;
	p.full = strcmp(state, "charged") == 0 || p.percent >= 100;
	return p;
}

static Power power_mac(void)
{
	const char *file = getenv("CABBY_PMSET_OUTPUT");
	char text[4096] = "";
	size_t n = 0;
	FILE *f = file ? fopen(file, "r") : popen("pmset -g batt 2>/dev/null", "r");
	if (f) {
		n = fread(text, 1, sizeof text - 1, f);
		file ? fclose(f) : pclose(f);
	}
	text[n] = 0;
	return read_pmset(text);
}

/* a small file's first line, or "" */
static void first_line(const char *dir, const char *name, const char *file, char *out, size_t size)
{
	char path[1024];
	snprintf(path, sizeof path, "%s/%s/%s", dir, name, file);
	out[0] = 0;
	FILE *f = fopen(path, "r");
	if (!f)
		return;
	if (fgets(out, (int)size, f))
		out[strcspn(out, "\r\n")] = 0;
	fclose(f);
}

/* each supply in /sys/class/power_supply: a battery (type Battery: its
 * capacity, in percent, and status: Charging, Discharging, Full, Not
 * charging), or the mains (Mains: online 1 when plugged in). With more
 * than one battery, the charge is their average. */
static Power power_linux(void)
{
	Power p = { false, -1, false, false, false };
	const char *dir = instead("CABBY_POWER_SUPPLY", "/sys/class/power_supply");
	DIR *d = opendir(dir);
	if (!d)
		return p;
	int batteries = 0, total = 0, full = 0;
	struct dirent *e;
	while ((e = readdir(d))) {
		if (e->d_name[0] == '.')
			continue;
		char type[64], value[64];
		first_line(dir, e->d_name, "type", type, sizeof type);
		if (strcmp(type, "Mains") == 0 || strcmp(type, "USB") == 0) {
			first_line(dir, e->d_name, "online", value, sizeof value);
			if (strcmp(value, "1") == 0)
				p.plugged_in = true;
		} else if (strcmp(type, "Battery") == 0) {
			first_line(dir, e->d_name, "scope", value, sizeof value);
			if (strcmp(value, "Device") == 0)
				continue;   /* (a mouse's or a keyboard's, not the computer's) */
			first_line(dir, e->d_name, "capacity", value, sizeof value);
			if (!value[0])
				continue;
			batteries++;
			total += atoi(value);
			first_line(dir, e->d_name, "status", value, sizeof value);
			if (strcmp(value, "Charging") == 0)
				p.charging = true;
			if (strcmp(value, "Full") == 0)
				full++;
		}
	}
	closedir(d);
	if (batteries) {
		p.has_battery = true;
		p.percent = total / batteries;
		p.full = full == batteries || p.percent >= 100;
		if (p.charging)
			p.plugged_in = true;
	}
	return p;
}

/* 0 whether there's a battery, 1 its charge in percent (-1: none), 2
 * whether it's charging, 3 whether the computer's plugged in, 4 whether
 * the battery's full */
int64_t cby_power_read(int64_t what)
{
	Power p = as_mac() ? power_mac() : power_linux();
	switch (what) {
	case 0: return p.has_battery;
	case 1: return p.percent;
	case 2: return p.charging;
	case 3: return p.plugged_in || !p.has_battery;   /* (no battery: it must be) */
	default: return p.full;
	}
}

/* ------------------------------------------------------------ text back to Cabby */

/* Text goes back as dbus.c's does: its length first, then it's copied
 * into a str that long (cby_desktop_take_text). */
static _Thread_local char *text_out;

static void text_ends(void) { free(text_out); text_out = NULL; }

/* t becomes the text to take (t is taken over: freed later) */
static int64_t give_text(char *t)
{
	static _Thread_local bool hooked;
	if (!hooked) {
		hooked = true;
		rt_on_thread_end(text_ends);
	}
	free(text_out);
	text_out = t ? t : strdup("");
	return (int64_t)strlen(text_out);
}

static int64_t give_copy(const char *t) { return give_text(strdup(t ? t : "")); }

void cby_desktop_take_text(char *dst)
{
	if (text_out)
		memcpy(dst, text_out, strlen(text_out));
}

/* ------------------------------------------------------------ running programs */

/* a program by its name: from CABBY_TOOLS when the tests say, else
 * found on the PATH as usual */
static const char *tool(const char *name, char *buf, size_t size)
{
	const char *dir = getenv("CABBY_TOOLS");
	if (!dir || !*dir || strchr(name, '/'))
		return name;
	snprintf(buf, size, "%s/%s", dir, name);
	return buf;
}

/* Runs a program and keeps what it prints (stderr is thrown away), as
 * text without the line ends at the very end: NULL if it couldn't be
 * run or didn't work (an exit status other than 0). Freed by the caller.
 * The lock is let go of meanwhile. */
static char *capture_within(const char *const *argv, const char *input, int limit_ms);
/* (a question asked of the computer: the volume, the brightness, the
 * Wi-Fi, the printers. Answered at once as a rule; one that hangs (a
 * sound server or a print server that's stuck) is stopped after 5
 * seconds, and said on stderr, not holding a program up for good: a bar
 * asking every couple of seconds was frozen by one); and it's not asked
 * again for a minute) */
#define QUICK_MS 2000
#define RESTING_S 60       /* (a program that hung: not asked again for a minute) */
static struct { char name[64]; time_t until; } resting[8];

static int is_resting(const char *name)
{
	time_t now = time(NULL);
	for (int i = 0; i < 8; i++)
		if (resting[i].until > now && strcmp(resting[i].name, name) == 0)
			return 1;
	return 0;
}

static void rest(const char *name)
{
	int k = 0;
	for (int i = 0; i < 8; i++)
		if (resting[i].until < resting[k].until)
			k = i;
	snprintf(resting[k].name, sizeof resting[k].name, "%s", name);
	resting[k].until = time(NULL) + RESTING_S;
}
static char *capture(const char *const *argv) { return capture_within(argv, NULL, QUICK_MS); }
static char *capture_from(const char *const *argv, const char *input) { return capture_within(argv, input, 0); }

/* the same, with a file as what it reads (stdin), if input isn't NULL; a
 * program that hasn't finished in limit_ms (0: no limit) stopped */
static char *capture_within(const char *const *argv, const char *input, int limit_ms)
{
	if (limit_ms > 0 && is_resting(argv[0]))
		return NULL;
	char buf[1024];
	const char *prog = tool(argv[0], buf, sizeof buf);
	int fds[2];
	if (pipe(fds) != 0)
		return NULL;
	posix_spawn_file_actions_t acts;
	posix_spawn_file_actions_init(&acts);
	posix_spawn_file_actions_adddup2(&acts, fds[1], 1);
	if (input)
		posix_spawn_file_actions_addopen(&acts, 0, input, O_RDONLY, 0);
	posix_spawn_file_actions_addopen(&acts, 2, "/dev/null", O_WRONLY, 0);
	posix_spawn_file_actions_addclose(&acts, fds[0]);
	posix_spawn_file_actions_addclose(&acts, fds[1]);
	pid_t pid;
	bool was = rt_gil_drop();
	int got = posix_spawnp(&pid, prog, &acts, NULL, (char *const *)argv, environ);
	posix_spawn_file_actions_destroy(&acts);
	close(fds[1]);
	size_t len = 0, cap = 256;
	char *out = malloc(cap);
	ssize_t n;
	struct timespec began;
	clock_gettime(CLOCK_MONOTONIC, &began);
	int stopped = 0;
	for (;;) {
		if (limit_ms > 0 && got == 0) {
			struct timespec now;
			clock_gettime(CLOCK_MONOTONIC, &now);
			long gone = (long)(now.tv_sec - began.tv_sec) * 1000 + (now.tv_nsec - began.tv_nsec) / 1000000;
			struct pollfd pf = { fds[0], POLLIN, 0 };
			int r = gone >= limit_ms ? 0 : poll(&pf, 1, (int)(limit_ms - gone));
			if (r < 0 && errno == EINTR)
				continue;
			if (r == 0) {
				kill(pid, SIGKILL);
				stopped = 1;
				break;
			}
		}
		n = read(fds[0], out + len, cap - len - 1);
		if (n == 0)
			break;
		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		len += (size_t)n;
		if (cap - len < 64)
			out = realloc(out, cap *= 2);
	}
	close(fds[0]);
	int status = 0;
	if (got == 0)
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
		}
	if (stopped) {
		char said[512];
		int k = snprintf(said, sizeof said, "cabby: '%s", argv[0]);
		for (int i = 1; argv[i] && k < (int)sizeof said - 64; i++)
			k += snprintf(said + k, sizeof said - (size_t)k, " %s", argv[i]);
		fprintf(stderr, "%s' gave no answer in %d s: stopped (and not asked again for a minute)\n", said, limit_ms / 1000);
		rest(argv[0]);
	}
	rt_gil_take(was);
	if (got != 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		free(out);
		return NULL;
	}
	while (len && (out[len - 1] == '\n' || out[len - 1] == '\r'))
		len--;
	out[len] = 0;
	return out;
}

/* runs a program (from CABBY_TOOLS when the tests say), without keeping
 * what it prints: true if it worked */
static bool run_quietly(const char *const *argv)
{
	char *out = capture(argv);
	free(out);
	return out != NULL;
}

/* AppleScript's answer to a script, or NULL */
static char *apple(const char *script)
{
	const char *argv[] = { instead("CABBY_OSASCRIPT", "osascript"), "-e", script, NULL };
	return capture(argv);
}

/* what osascript says to Script ("" when it didn't work): for the
 * media library, and anything else only a Mac's AppleScript can do */
int64_t cby_desktop_apple(const char *script)
{
	return give_text(apple(script));
}

/* ------------------------------------------------------------ the volume */

/* The default speakers' volume (0 to 100) and whether they're muted, by
 * whichever of these the computer has:
 *   wpctl get-volume @DEFAULT_AUDIO_SINK@      "Volume: 0.45 [MUTED]"   (PipeWire)
 *   pactl get-sink-volume @DEFAULT_SINK@       "Volume: front-left: 29491 /  45% / ..."
 *   pactl get-sink-mute @DEFAULT_SINK@         "Mute: yes"              (PulseAudio)
 *   amixer get Master                          "... [45%] [-20.00dB] [off]"   (ALSA)
 * macOS: "output volume of (get volume settings)", and "output muted of". */
typedef struct {
	int level;     /* -1: not known */
	int muted;     /* -1: not known */
} Volume;

static Volume volume_linux(void)
{
	Volume v = { -1, -1 };
	const char *wp[] = { "wpctl", "get-volume", "@DEFAULT_AUDIO_SINK@", NULL };
	char *out = capture(wp);
	if (out) {
		const char *at = strstr(out, "Volume:");
		if (at) {
			v.level = (int)(strtod(at + 7, NULL) * 100 + 0.5);
			v.muted = strstr(out, "[MUTED]") != NULL;
		}
		free(out);
		if (v.level >= 0)
			return v;
	}
	const char *pa[] = { "pactl", "get-sink-volume", "@DEFAULT_SINK@", NULL };
	out = capture(pa);
	if (out) {
		const char *pct = strchr(out, '%');
		if (pct) {
			const char *d = pct;
			while (d > out && d[-1] >= '0' && d[-1] <= '9')
				d--;
			v.level = atoi(d);
		}
		free(out);
		const char *pm[] = { "pactl", "get-sink-mute", "@DEFAULT_SINK@", NULL };
		out = capture(pm);
		if (out) {
			v.muted = strstr(out, "yes") != NULL;
			free(out);
		}
		if (v.level >= 0)
			return v;
	}
	const char *am[] = { "amixer", "get", "Master", NULL };
	out = capture(am);
	if (out) {
		/* the first line with "[NN%]": a channel's */
		const char *pct = strstr(out, "%]");
		if (pct) {
			const char *d = pct;
			while (d > out && d[-1] >= '0' && d[-1] <= '9')
				d--;
			v.level = atoi(d);
			const char *nl = strchr(pct, '\n');
			const char *off = strstr(pct, "[off]");
			v.muted = off && (!nl || off < nl);
		}
		free(out);
	}
	return v;
}

static Volume volume_mac(void)
{
	Volume v = { -1, -1 };
	char *out = apple("output volume of (get volume settings)");
	if (out && out[0] >= '0' && out[0] <= '9')
		v.level = atoi(out);
	free(out);
	out = apple("output muted of (get volume settings)");
	if (out && (strcmp(out, "true") == 0 || strcmp(out, "false") == 0))
		v.muted = strcmp(out, "true") == 0;
	free(out);
	return v;
}

/* what was last read, and when: the level and whether it's muted are
 * asked of one program (wpctl), so asked for one after the other (as a
 * bar does, every few seconds) they're read once, not twice */
static Volume volume_last;
static struct timespec volume_read_at;
static int volume_known;

/* 0 the level (0 to 100; -1: not known), 1 whether it's muted (-1: not
 * known) */
int64_t cby_volume_read(int64_t what)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	double age = (double)(now.tv_sec - volume_read_at.tv_sec) + (double)(now.tv_nsec - volume_read_at.tv_nsec) / 1e9;
	if (!volume_known || age < 0 || age > 0.5) {
		volume_last = as_mac() ? volume_mac() : volume_linux();
		volume_read_at = now;
		volume_known = 1;
	}
	return what == 0 ? volume_last.level : volume_last.muted;
}

/* the level, from 0 to 100: true if it was set */
int cby_volume_set(int64_t level)
{
	volume_known = 0;   /* (read again after: it's changed) */
	if (level < 0)
		level = 0;
	if (level > 100)
		level = 100;
	char n[32];
	if (as_mac()) {
		char script[64];
		snprintf(script, sizeof script, "set volume output volume %d", (int)level);
		char *out = apple(script);
		free(out);
		return out != NULL;
	}
	snprintf(n, sizeof n, "%d.%02d", (int)level / 100, (int)level % 100);
	const char *wp[] = { "wpctl", "set-volume", "@DEFAULT_AUDIO_SINK@", n, NULL };
	if (run_quietly(wp))
		return 1;
	snprintf(n, sizeof n, "%d%%", (int)level);
	const char *pa[] = { "pactl", "set-sink-volume", "@DEFAULT_SINK@", n, NULL };
	if (run_quietly(pa))
		return 1;
	const char *am[] = { "amixer", "-q", "set", "Master", n, NULL };
	return run_quietly(am);
}

/* muted (1) or not (0): true if it was done */
int cby_volume_set_muted(int64_t yes)
{
	volume_known = 0;
	if (as_mac()) {
		char *out = apple(yes ? "set volume output muted true" : "set volume output muted false");
		free(out);
		return out != NULL;
	}
	const char *wp[] = { "wpctl", "set-mute", "@DEFAULT_AUDIO_SINK@", yes ? "1" : "0", NULL };
	if (run_quietly(wp))
		return 1;
	const char *pa[] = { "pactl", "set-sink-mute", "@DEFAULT_SINK@", yes ? "1" : "0", NULL };
	if (run_quietly(pa))
		return 1;
	const char *am[] = { "amixer", "-q", "set", "Master", yes ? "mute" : "unmute", NULL };
	return run_quietly(am);
}

/* ------------------------------------------------------------ the network */

/* the first address of an interface that's up and isn't the computer's
 * own loopback: IPv4 if there is one (Family 4), else IPv6 (6) */
static bool local_address(char *out, size_t size)
{
	out[0] = 0;
	const char *given = getenv("CABBY_LOCAL_ADDRESS");
	if (given) {
		snprintf(out, size, "%s", given);
		return *out != 0;
	}
	struct ifaddrs *all;
	if (getifaddrs(&all) != 0)
		return false;
	char six[INET6_ADDRSTRLEN] = "";
	for (struct ifaddrs *i = all; i; i = i->ifa_next) {
		if (!i->ifa_addr || !(i->ifa_flags & IFF_UP) || (i->ifa_flags & IFF_LOOPBACK))
			continue;
		if (i->ifa_addr->sa_family == AF_INET && !out[0]) {
			inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, out, (socklen_t)size);
		} else if (i->ifa_addr->sa_family == AF_INET6 && !six[0]) {
			struct in6_addr *a = &((struct sockaddr_in6 *)i->ifa_addr)->sin6_addr;
			if (IN6_IS_ADDR_LINKLOCAL(a))
				continue;   /* (fe80::, which every interface has, connected or not) */
			inet_ntop(AF_INET6, a, six, sizeof six);
		}
	}
	freeifaddrs(all);
	if (!out[0])
		snprintf(out, size, "%s", six);
	return out[0] != 0;
}

/* Wi-Fi's network name, or NULL. Linux: iwgetid -r, or nmcli's list of
 * networks ("yes:Home" for the one in use). macOS: networksetup ("Current
 * Wi-Fi Network: Home"), or ipconfig's summary ("  SSID : Home"), on en0
 * (a Mac's Wi-Fi); macOS 14 and later can hide it ("<redacted>") from
 * programs that haven't been allowed Location Services. */
static char *wifi_name(void)
{
	if (as_mac()) {
		const char *ns[] = { "networksetup", "-getairportnetwork", "en0", NULL };
		char *out = capture(ns);
		const char *at = out ? strstr(out, "Network: ") : NULL;
		if (at) {
			char *name = strdup(at + 9);
			free(out);
			return name;
		}
		free(out);
		const char *ip[] = { "ipconfig", "getsummary", "en0", NULL };
		out = capture(ip);
		at = out ? strstr(out, " SSID : ") : NULL;
		char *name = NULL;
		if (at) {
			at += 8;
			size_t n = strcspn(at, "\r\n");
			if (n && strncmp(at, "<redacted>", n) != 0)
				name = strndup(at, n);
		}
		free(out);
		return name;
	}
	const char *iw[] = { "iwgetid", "-r", NULL };
	char *out = capture(iw);
	if (out && *out)
		return out;
	free(out);
	const char *nm[] = { "nmcli", "-t", "-f", "active,ssid", "device", "wifi", "list", "--rescan", "no", NULL };
	out = capture(nm);
	char *name = NULL;
	for (char *line = out; line && *line; ) {
		size_t n = strcspn(line, "\n");
		if (strncmp(line, "yes:", 4) == 0 && n > 4) {
			name = strndup(line + 4, n - 4);
			/* (nmcli's -t writes a ':' in a name as "\:") */
			char *r = name, *w = name;
			for (; *r; r++) {
				if (*r == '\\' && r[1])
					r++;
				*w++ = *r;
			}
			*w = 0;
			break;
		}
		line += n;
		if (*line)
			line++;
	}
	free(out);
	return name;
}

/* 0 the computer's address on the network ("" when it isn't on one), 1
 * Wi-Fi's network name ("": not on Wi-Fi) */
int64_t cby_networks_here(int64_t what)
{
	if (what == 0) {
		char addr[INET6_ADDRSTRLEN];
		local_address(addr, sizeof addr);
		return give_copy(addr);
	}
	return give_text(wifi_name());
}

/* ------------------------------------------------------------ the system */

/* a value from /etc/os-release (NAME="Debian GNU/Linux"), or "" */
static char *os_release(const char *key)
{
	FILE *f = fopen(instead("CABBY_OS_RELEASE", "/etc/os-release"), "r");
	if (!f)
		f = fopen("/usr/lib/os-release", "r");
	if (!f)
		return strdup("");
	char line[512], *found = NULL;
	size_t k = strlen(key);
	while (!found && fgets(line, sizeof line, f)) {
		if (strncmp(line, key, k) != 0 || line[k] != '=')
			continue;
		char *v = line + k + 1;
		v[strcspn(v, "\r\n")] = 0;
		size_t n = strlen(v);
		if (n >= 2 && (v[0] == '"' || v[0] == '\'') && v[n - 1] == v[0]) {
			v[n - 1] = 0;
			v++;
		}
		found = strdup(v);
	}
	fclose(f);
	return found ? found : strdup("");
}

/* macOS's version ("15.1"), from sw_vers */
static char *mac_version(void)
{
	const char *sw[] = { "sw_vers", "-productVersion", NULL };
	char *v = capture(sw);
	return v ? v : strdup("");
}

/* 0 its kind ("linux" or "macos"), 1 its name on the network, 2 the
 * system's name and version ("Debian GNU/Linux 13 (trixie)", "macOS
 * 15.1"), 3 just the version ("13", "15.1"), 4 the kernel's version
 * ("6.12.48-amd64", "24.1.0"), 5 the processor's kind ("x86_64",
 * "arm64") */
int64_t cby_system_text(int64_t what)
{
	struct utsname u;
	if (uname(&u) != 0)
		memset(&u, 0, sizeof u);
	switch (what) {
	case 0: return give_copy(as_mac() ? "macos" : "linux");
	case 1: {
		char host[256] = "";
		gethostname(host, sizeof host - 1);
		host[sizeof host - 1] = 0;
		/* (a Mac's: "mini.local", whichever system's ways are being used) */
		size_t n = strlen(host);
		if (n > 6 && strcmp(host + n - 6, ".local") == 0)
			host[n - 6] = 0;
		return give_copy(host);
	}
	case 2:
		if (as_mac()) {
			char *v = mac_version();
			char *t = malloc(strlen(v) + 8);
			sprintf(t, "macOS %s", v);
			free(v);
			return give_text(t);
		} else {
			char *t = os_release("PRETTY_NAME");
			if (!*t) {
				free(t);
				t = os_release("NAME");
			}
			if (!*t) {
				free(t);
				t = strdup("Linux");
			}
			return give_text(t);
		}
	case 3:
		return give_text(as_mac() ? mac_version() : os_release("VERSION_ID"));
	case 4: return give_copy(u.release);
	default: return give_copy(u.machine);
	}
}

/* 0 how many processors (cores) it has, 1 its memory in bytes, 2 how
 * long it's been on, in seconds */
int64_t cby_system_number(int64_t what)
{
	if (what == 0) {
		long n = sysconf(_SC_NPROCESSORS_ONLN);
		return n > 0 ? n : 1;
	}
#ifdef __APPLE__
	if (what == 1) {
		int64_t mem = 0;
		size_t size = sizeof mem;
		sysctlbyname("hw.memsize", &mem, &size, NULL, 0);
		return mem;
	}
	struct timeval boot;
	size_t size = sizeof boot;
	int mib[2] = { CTL_KERN, KERN_BOOTTIME };
	if (sysctl(mib, 2, &boot, &size, NULL, 0) != 0)
		return 0;
	return (int64_t)time(NULL) - boot.tv_sec;
#else
	if (what == 1)
		return (int64_t)sysconf(_SC_PHYS_PAGES) * sysconf(_SC_PAGESIZE);
	FILE *f = fopen("/proc/uptime", "r");
	double up = 0;
	if (f) {
		if (fscanf(f, "%lf", &up) != 1)
			up = 0;
		fclose(f);
	}
	return (int64_t)up;
#endif
}

/* ------------------------------------------------------------ users */

/* someone by their login name, or (Who "") whoever runs the program */
static struct passwd *user_of(const char *who)
{
	return *who ? getpwnam(who) : getpwuid(getuid());
}

/* the groups someone's in, by name, one per line */
static char *groups_of(struct passwd *pw)
{
	int n = 64;
	for (;;) {
#ifdef __APPLE__
		int *ids = malloc(sizeof *ids * (size_t)n);
		int base = (int)pw->pw_gid;
#else
		gid_t *ids = malloc(sizeof *ids * (size_t)n);
		gid_t base = pw->pw_gid;
#endif
		int got = n;
		if (getgrouplist(pw->pw_name, base, ids, &got) < 0) {
			free(ids);
			n = got > n ? got : n * 2;
			continue;
		}
		size_t len = 0, cap = 256;
		char *out = malloc(cap);
		out[0] = 0;
		for (int i = 0; i < got; i++) {
			bool seen = false;
			for (int j = 0; j < i; j++)
				seen |= ids[j] == ids[i];
			if (seen)
				continue;   /* (a Mac lists the first one twice) */
			struct group *g = getgrgid((gid_t)ids[i]);
			char number[32];
			snprintf(number, sizeof number, "%d", (int)ids[i]);
			const char *name = g ? g->gr_name : number;
			size_t k = strlen(name);
			if (len + k + 2 > cap)
				out = realloc(out, cap = (len + k + 2) * 2);
			if (len)
				out[len++] = '\n';
			memcpy(out + len, name, k + 1);
			len += k;
		}
		free(ids);
		return out;
	}
}

/* about Who (or, "", whoever runs the program): 0 their login name, 1
 * their full name ("" if none was given), 2 their home folder, 3 their
 * shell, 4 their groups, one per line. All "" when there's no Who. */
int64_t cby_users_text(const char *who, int64_t what)
{
	struct passwd *pw = user_of(who);
	if (!pw)
		return give_copy("");
	switch (what) {
	case 0: return give_copy(pw->pw_name);
	case 1: {
		/* the GECOS field: "Ada Lovelace,Room 4,,"; the full name's first */
		const char *g = pw->pw_gecos ? pw->pw_gecos : "";
		return give_text(strndup(g, strcspn(g, ",")));
	}
	case 2: return give_copy(pw->pw_dir);
	case 3: return give_copy(pw->pw_shell);
	default: return give_text(groups_of(pw));
	}
}

/* Who's number (their uid), or -1 when there's no Who */
int64_t cby_users_id(const char *who)
{
	struct passwd *pw = user_of(who);
	return pw ? (int64_t)pw->pw_uid : -1;
}

/* ------------------------------------------------------------ making users
 *
 * Making users and groups, and changing them, needs the administrator
 * (root: `sudo cabby prog.cby`), and each system does it its own way:
 * Linux with useradd, chpasswd, userdel, groupadd, groupdel and gpasswd
 * (the same on Debian and Arch); a Mac with sysadminctl and dseditgroup.
 * What they say when they won't is in the panic.
 *
 * (The tests: CABBY_TEST_USERS=1 lets them go on without root, and
 * CABBY_TOOLS gives stand-ins for the programs, which say what they were
 * asked.) */

/* runs one of them, giving it `input` (or nothing) to read, and keeping
 * what it says (both ways out): true if it worked */
static bool run_admin(const char *const *argv, const char *input, char **said)
{
	char buf[1024];
	const char *prog = tool(argv[0], buf, sizeof buf);
	int out[2], in[2];
	if (pipe(out) != 0)
		return false;
	if (pipe(in) != 0) {
		close(out[0]);
		close(out[1]);
		return false;
	}
	fcntl(out[0], F_SETFD, FD_CLOEXEC);
	fcntl(in[1], F_SETFD, FD_CLOEXEC);
	posix_spawn_file_actions_t acts;
	posix_spawn_file_actions_init(&acts);
	posix_spawn_file_actions_adddup2(&acts, in[0], 0);
	posix_spawn_file_actions_adddup2(&acts, out[1], 1);
	posix_spawn_file_actions_adddup2(&acts, out[1], 2);
	posix_spawn_file_actions_addclose(&acts, in[0]);
	posix_spawn_file_actions_addclose(&acts, out[1]);
	pid_t pid;
	bool was = rt_gil_drop();
	int got = posix_spawnp(&pid, prog, &acts, NULL, (char *const *)argv, environ);
	posix_spawn_file_actions_destroy(&acts);
	close(in[0]);
	close(out[1]);
	if (got == 0 && input) {
		size_t n = strlen(input), done = 0;
		while (done < n) {
			ssize_t w = write(in[1], input + done, n - done);
			if (w <= 0)
				break;
			done += (size_t)w;
		}
	}
	close(in[1]);
	size_t len = 0, cap = 256;
	char *text = malloc(cap);
	ssize_t n;
	while ((n = read(out[0], text + len, cap - len - 1)) != 0) {
		if (n < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		len += (size_t)n;
		if (cap - len < 64)
			text = realloc(text, cap *= 2);
	}
	close(out[0]);
	int status = 0;
	if (got == 0)
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
		}
	rt_gil_take(was);
	while (len && (text[len - 1] == '\n' || text[len - 1] == '\r'))
		len--;
	text[len] = 0;
	if (got != 0) {
		free(text);
		text = strdup("it isn't there to run");
	}
	*said = text;
	return got == 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void need_root(const char *doing)
{
	if (geteuid() != 0 && !getenv("CABBY_TEST_USERS"))
		rt_panic(NULL, 0, 0, "%s needs the administrator: run the program with sudo (sudo cabby prog.cby, or "
				     "sudo ./prog)", doing);
}

/* a name a user or group can have: small letters, digits, _ and -, not
 * starting with a digit or -, at most 32 */
static void check_name(const char *name, const char *what)
{
	size_t n = strlen(name);
	bool ok = n >= 1 && n <= 32 && !(name[0] >= '0' && name[0] <= '9') && name[0] != '-';
	for (size_t i = 0; ok && i < n; i++) {
		char c = name[i];
		ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
	}
	if (!ok)
		rt_panic(NULL, 0, 0, "'%s' can't be a %s's name: small letters, digits, _ and - (not starting with a digit "
				     "or -), 32 at most", name, what);
}

/* the program's own words, after what Cabby says */
static _Noreturn void admin_failed(const char *what, const char *name, char *said)
{
	char words[600];
	snprintf(words, sizeof words, "%s", said && *said ? said : "it didn't say why");
	free(said);
	rt_panic(NULL, 0, 0, "can't %s '%s': %s", what, name, words);
}

static void admin(const char *const *argv, const char *input, const char *what, const char *name)
{
	char *said = NULL;
	if (!run_admin(argv, input, &said))
		admin_failed(what, name, said);
	free(said);
}

/* A Mac's directory service keeps what it knows for a while, so a user
 * just made or removed still looks as they were: its cache is cleared, and
 * Cabby waits (up to ten seconds) until the change shows, so the program's
 * next line sees it. (Linux's files show it at once.) */
static void settle_mac(const char *name, bool is_group, bool should_exist)
{
	if (!as_mac() || getenv("CABBY_TEST_USERS"))
		return;
	const char *flush[] = { "dscacheutil", "-flushcache", NULL };
	run_quietly(flush);
	for (int i = 0; i < 200; i++) {
		bool there = is_group ? getgrnam(name) != NULL : getpwnam(name) != NULL;
		if (there == should_exist)
			return;
		bool was = rt_gil_drop();
		struct timespec pause = { 0, 50000000 };   /* (a twentieth of a second) */
		nanosleep(&pause, NULL);
		rt_gil_take(was);
	}
}

static const char *sudo_group(void)
{
	return getgrnam("sudo") ? "sudo" : "wheel";   /* (Debian's, or Arch's) */
}

/* a user: their login name, full name and password; an administrator (who
 * may use sudo) or not */
void cby_users_make(const char *name, const char *full, const char *password, int is_admin)
{
	need_root("making a user");
	check_name(name, "user");
	if (getpwnam(name))
		rt_panic(NULL, 0, 0, "there's a user called '%s' already", name);
	if (strchr(full, ':') || strchr(full, '\n') || strchr(full, ','))
		rt_panic(NULL, 0, 0, "a full name can't have ':', ',' or a line end in it: '%s'", full);
	if (strchr(password, '\n') || !*password)
		rt_panic(NULL, 0, 0, "a password can't be empty, or have a line end in it%s", "");
	if (as_mac()) {
		const char *argv[] = { "sysadminctl", "-addUser", name, "-fullName", full, "-password", password,
				       is_admin ? "-admin" : NULL, NULL };
		admin(argv, NULL, "make the user", name);
		settle_mac(name, false, true);
		return;
	}
	const char *shell = access("/bin/bash", X_OK) == 0 ? "/bin/bash" : RT_SHELL;
	const char *argv[] = { "useradd", "-m", "-c", full, "-s", shell, is_admin ? "-G" : NULL, is_admin ? sudo_group() : NULL,
			       name, NULL };
	if (!is_admin) {
		argv[6] = name;
		argv[7] = NULL;
	}
	admin(argv, NULL, "make the user", name);
	char *line = malloc(strlen(name) + strlen(password) + 3);
	sprintf(line, "%s:%s\n", name, password);
	const char *pass[] = { "chpasswd", NULL };
	char *said = NULL;
	bool ok = run_admin(pass, line, &said);
	memset(line, 0, strlen(line));
	free(line);
	if (!ok) {
		/* (no user without a password left behind) */
		const char *undo[] = { "userdel", "-r", name, NULL };
		char *ignore = NULL;
		run_admin(undo, NULL, &ignore);
		free(ignore);
		admin_failed("set the password for", name, said);
	}
	free(said);
}

void cby_users_set_password(const char *name, const char *password)
{
	need_root("changing a password");
	if (!getpwnam(name) && !getenv("CABBY_TEST_USERS"))
		rt_panic(NULL, 0, 0, "there's no user called '%s'", name);
	if (strchr(password, '\n') || !*password)
		rt_panic(NULL, 0, 0, "a password can't be empty, or have a line end in it%s", "");
	if (as_mac()) {
		const char *argv[] = { "sysadminctl", "-resetPasswordFor", name, "-newPassword", password, NULL };
		admin(argv, NULL, "set the password for", name);
		return;
	}
	char *line = malloc(strlen(name) + strlen(password) + 3);
	sprintf(line, "%s:%s\n", name, password);
	const char *argv[] = { "chpasswd", NULL };
	char *said = NULL;
	bool ok = run_admin(argv, line, &said);
	memset(line, 0, strlen(line));
	free(line);
	if (!ok)
		admin_failed("set the password for", name, said);
	free(said);
}

/* a user gone, their home folder with them (or kept) */
void cby_users_remove(const char *name, int keep_home)
{
	need_root("removing a user");
	struct passwd *pw = getpwnam(name);
	if (!pw && !getenv("CABBY_TEST_USERS"))
		rt_panic(NULL, 0, 0, "there's no user called '%s'", name);
	if (pw && (pw->pw_uid == 0 || pw->pw_uid == getuid() || (getenv("SUDO_USER") && strcmp(getenv("SUDO_USER"), name) == 0)))
		rt_panic(NULL, 0, 0, "won't remove '%s': %s", name, pw->pw_uid == 0 ? "it's the administrator" : "it's who's running the program");
	if (as_mac()) {
		const char *argv[] = { "sysadminctl", "-deleteUser", name, keep_home ? "-keepHome" : NULL, NULL };
		admin(argv, NULL, "remove the user", name);
		settle_mac(name, false, false);
		return;
	}
	const char *argv[] = { "userdel", keep_home ? name : "-r", keep_home ? NULL : name, NULL };
	admin(argv, NULL, "remove the user", name);
}

/* groups: made, removed, and people put in and taken out */
void cby_users_make_group(const char *group)
{
	need_root("making a group");
	check_name(group, "group");
	if (getgrnam(group))
		rt_panic(NULL, 0, 0, "there's a group called '%s' already", group);
	if (as_mac()) {
		const char *argv[] = { "dseditgroup", "-o", "create", group, NULL };
		admin(argv, NULL, "make the group", group);
		settle_mac(group, true, true);
		return;
	}
	const char *argv[] = { "groupadd", group, NULL };
	admin(argv, NULL, "make the group", group);
}

void cby_users_remove_group(const char *group)
{
	need_root("removing a group");
	if (as_mac()) {
		const char *argv[] = { "dseditgroup", "-o", "delete", group, NULL };
		admin(argv, NULL, "remove the group", group);
		settle_mac(group, true, false);
		return;
	}
	const char *argv[] = { "groupdel", group, NULL };
	admin(argv, NULL, "remove the group", group);
}

void cby_users_join(const char *name, const char *group, int join)
{
	need_root(join ? "putting someone in a group" : "taking someone out of a group");
	if (as_mac()) {
		const char *argv[] = { "dseditgroup", "-o", "edit", join ? "-a" : "-d", name, "-t", "user", group, NULL };
		admin(argv, NULL, join ? "put in the group" : "take out of the group", name);
		if (!getenv("CABBY_TEST_USERS")) {
			const char *flush[] = { "dscacheutil", "-flushcache", NULL };
			run_quietly(flush);   /* (who's in a group: seen at once, the cache cleared) */
		}
		return;
	}
	const char *argv[] = { "gpasswd", join ? "-a" : "-d", name, group, NULL };
	admin(argv, NULL, join ? "put in the group" : "take out of the group", name);
}

/* everyone who logs in (0: people, from the first ordinary user's number:
 * 1000 on Linux, 501 on a Mac), or (1) every group, one name to a line */
int64_t cby_users_all(int64_t what)
{
	size_t len = 0, cap = 256;
	char *out = malloc(cap);
	out[0] = 0;
	unsigned first = as_mac() ? 501 : 1000;
	if (what == 0) {
		setpwent();
		struct passwd *pw;
		while ((pw = getpwent())) {
			if (pw->pw_uid < first || pw->pw_uid >= 60000 || pw->pw_name[0] == '_')
				continue;   /* (the system's own, and nobody) */
			size_t k = strlen(pw->pw_name);
			if (len + k + 2 > cap)
				out = realloc(out, cap = (len + k + 2) * 2);
			if (len)
				out[len++] = '\n';
			memcpy(out + len, pw->pw_name, k + 1);
			len += k;
		}
		endpwent();
	} else {
		setgrent();
		struct group *g;
		while ((g = getgrent())) {
			size_t k = strlen(g->gr_name);
			if (len + k + 2 > cap)
				out = realloc(out, cap = (len + k + 2) * 2);
			if (len)
				out[len++] = '\n';
			memcpy(out + len, g->gr_name, k + 1);
			len += k;
		}
		endgrent();
	}
	return give_text(out);
}

/* ------------------------------------------------------------ kinds of file */

/* What's in a file, by how it starts: the usual "magic numbers". */
typedef struct {
	int at;
	const char *bytes;
	int len;
	const char *kind;
} Magic;

static const Magic magics[] = {
	{ 0, "\x89PNG\r\n\x1a\n", 8, "image/png" },
	{ 0, "\xff\xd8\xff", 3, "image/jpeg" },
	{ 0, "GIF87a", 6, "image/gif" },
	{ 0, "GIF89a", 6, "image/gif" },
	{ 0, "BM", 2, "image/bmp" },
	{ 0, "II*\0", 4, "image/tiff" },
	{ 0, "MM\0*", 4, "image/tiff" },
	{ 0, "\0\0\1\0", 4, "image/vnd.microsoft.icon" },
	{ 0, "%PDF-", 5, "application/pdf" },
	{ 0, "PK\3\4", 4, "application/zip" },
	{ 0, "PK\5\6", 4, "application/zip" },
	{ 0, "\x1f\x8b", 2, "application/gzip" },
	{ 0, "BZh", 3, "application/x-bzip2" },
	{ 0, "\xfd" "7zXZ\0", 6, "application/x-xz" },
	{ 0, "\x28\xb5\x2f\xfd", 4, "application/zstd" },
	{ 0, "7z\xbc\xaf\x27\x1c", 6, "application/x-7z-compressed" },
	{ 257, "ustar", 5, "application/x-tar" },
	{ 0, "SQLite format 3\0", 16, "application/vnd.sqlite3" },
	{ 0, "\x7f" "ELF", 4, "application/x-executable" },
	{ 0, "\xcf\xfa\xed\xfe", 4, "application/x-mach-binary" },
	{ 0, "\xca\xfe\xba\xbe", 4, "application/x-mach-binary" },
	{ 0, "ID3", 3, "audio/mpeg" },
	{ 0, "\xff\xfb", 2, "audio/mpeg" },
	{ 0, "\xff\xf3", 2, "audio/mpeg" },
	{ 0, "fLaC", 4, "audio/flac" },
	{ 0, "OggS", 4, "audio/ogg" },
	{ 0, "MThd", 4, "audio/midi" },
	{ 0, "\x1a\x45\xdf\xa3", 4, "video/webm" },
	{ 0, "wOFF", 4, "font/woff" },
	{ 0, "wOF2", 4, "font/woff2" },
	{ 0, "\0\1\0\0\0", 5, "font/ttf" },
	{ 0, "OTTO", 4, "font/otf" },
	{ 0, "{\\rtf", 5, "application/rtf" },
	{ 0, "#!", 2, "text/x-shellscript" },
};

/* by name: the usual kind for each ending */
static const char *const endings[][2] = {
	{ "txt", "text/plain" }, { "md", "text/markdown" }, { "html", "text/html" }, { "htm", "text/html" },
	{ "css", "text/css" }, { "csv", "text/csv" }, { "tsv", "text/tab-separated-values" },
	{ "xml", "application/xml" }, { "json", "application/json" }, { "js", "text/javascript" },
	{ "mjs", "text/javascript" }, { "cby", "text/x-cabby" }, { "hby", "text/x-cabby" },
	{ "c", "text/x-c" }, { "h", "text/x-c" }, { "py", "text/x-python" }, { "sh", "text/x-shellscript" },
	{ "yaml", "application/yaml" }, { "yml", "application/yaml" }, { "toml", "application/toml" },
	{ "ini", "text/plain" }, { "log", "text/plain" },
	{ "png", "image/png" }, { "jpg", "image/jpeg" }, { "jpeg", "image/jpeg" }, { "gif", "image/gif" },
	{ "bmp", "image/bmp" }, { "webp", "image/webp" }, { "svg", "image/svg+xml" }, { "ico", "image/vnd.microsoft.icon" },
	{ "tif", "image/tiff" }, { "tiff", "image/tiff" }, { "heic", "image/heic" }, { "avif", "image/avif" },
	{ "pdf", "application/pdf" }, { "zip", "application/zip" }, { "gz", "application/gzip" },
	{ "tgz", "application/gzip" }, { "tar", "application/x-tar" }, { "bz2", "application/x-bzip2" },
	{ "xz", "application/x-xz" }, { "zst", "application/zstd" }, { "7z", "application/x-7z-compressed" },
	{ "db", "application/vnd.sqlite3" }, { "sqlite", "application/vnd.sqlite3" },
	{ "mp3", "audio/mpeg" }, { "wav", "audio/wav" }, { "flac", "audio/flac" }, { "ogg", "audio/ogg" },
	{ "opus", "audio/opus" }, { "m4a", "audio/mp4" }, { "aac", "audio/aac" }, { "mid", "audio/midi" },
	{ "midi", "audio/midi" }, { "mp4", "video/mp4" }, { "m4v", "video/mp4" }, { "mov", "video/quicktime" },
	{ "mkv", "video/x-matroska" }, { "webm", "video/webm" }, { "avi", "video/x-msvideo" },
	{ "ttf", "font/ttf" }, { "otf", "font/otf" }, { "woff", "font/woff" }, { "woff2", "font/woff2" },
	{ "rtf", "application/rtf" }, { "epub", "application/epub+zip" },
	{ "docx", "application/vnd.openxmlformats-officedocument.wordprocessingml.document" },
	{ "xlsx", "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet" },
	{ "pptx", "application/vnd.openxmlformats-officedocument.presentationml.presentation" },
	{ "odt", "application/vnd.oasis.opendocument.text" }, { "ods", "application/vnd.oasis.opendocument.spreadsheet" },
	{ "jar", "application/java-archive" }, { "wasm", "application/wasm" },
	{ NULL, NULL },
};

static const char *by_ending(const char *name)
{
	const char *slash = strrchr(name, '/');
	const char *dot = strrchr(slash ? slash + 1 : name, '.');
	if (!dot || dot == (slash ? slash + 1 : name))
		return NULL;   /* (no ending, or a name like ".profile") */
	char low[16];
	size_t n = strlen(dot + 1);
	if (n == 0 || n >= sizeof low)
		return NULL;
	for (size_t i = 0; i <= n; i++)
		low[i] = (char)(dot[1 + i] >= 'A' && dot[1 + i] <= 'Z' ? dot[1 + i] + 32 : dot[1 + i]);
	for (int i = 0; endings[i][0]; i++)
		if (strcmp(endings[i][0], low) == 0)
			return endings[i][1];
	return NULL;
}

/* true if these bytes could be text: UTF-8, with no NULs or other
 * control characters but tabs, line ends and form feeds */
static bool looks_like_text(const unsigned char *b, size_t n, bool cut_short)
{
	for (size_t i = 0; i < n; ) {
		unsigned char c = b[i];
		if (c < 0x80) {
			if (c < 0x20 && c != '\t' && c != '\n' && c != '\r' && c != '\f' && c != 0x1b)
				return false;
			i++;
			continue;
		}
		int more = c >= 0xf0 && c < 0xf5 ? 3 : c >= 0xe0 ? 2 : c >= 0xc2 && c < 0xe0 ? 1 : -1;
		if (more < 0 || c >= 0xf5)
			return false;
		if (i + (size_t)more >= n)
			return cut_short;   /* (a character cut in two at the end of what was read) */
		for (int k = 1; k <= more; k++)
			if ((b[i + k] & 0xc0) != 0x80)
				return false;
		i += (size_t)more + 1;
	}
	return true;
}

/* Name's kind ("image/png"), by its ending alone: "" when it's not one
 * known */
int64_t cby_mime_of_name(const char *name)
{
	const char *k = by_ending(name);
	return give_copy(k ? k : "");
}

/* Path's kind, by what's in it; then, for kinds of text (and zip files,
 * which a .docx or .epub is too), its ending says which. "" when there's
 * no file there; "inode/directory" for a folder. */
int64_t cby_mime_of_file(const char *path)
{
	struct stat st;
	if (stat(path, &st) != 0)
		return give_copy("");
	if (S_ISDIR(st.st_mode))
		return give_copy("inode/directory");
	FILE *f = fopen(path, "rb");
	if (!f)
		return give_copy("");
	unsigned char head[1024];
	size_t n = fread(head, 1, sizeof head, f);
	fclose(f);
	const char *named = by_ending(path);
	if (n == 0)
		return give_copy(named ? named : "text/plain");   /* (empty: what its name says) */
	if (n >= 12 && memcmp(head, "RIFF", 4) == 0) {
		if (memcmp(head + 8, "WAVE", 4) == 0)
			return give_copy("audio/wav");
		if (memcmp(head + 8, "WEBP", 4) == 0)
			return give_copy("image/webp");
		if (memcmp(head + 8, "AVI ", 4) == 0)
			return give_copy("video/x-msvideo");
	}
	if (n >= 12 && memcmp(head + 4, "ftyp", 4) == 0) {
		const unsigned char *brand = head + 8;
		if (memcmp(brand, "heic", 4) == 0 || memcmp(brand, "heix", 4) == 0 || memcmp(brand, "mif1", 4) == 0)
			return give_copy("image/heic");
		if (memcmp(brand, "avif", 4) == 0)
			return give_copy("image/avif");
		if (memcmp(brand, "qt  ", 4) == 0)
			return give_copy("video/quicktime");
		if (memcmp(brand, "M4A ", 4) == 0)
			return give_copy("audio/mp4");
		return give_copy("video/mp4");
	}
	for (size_t i = 0; i < sizeof magics / sizeof magics[0]; i++) {
		const Magic *m = &magics[i];
		if (n >= (size_t)(m->at + m->len) && memcmp(head + m->at, m->bytes, (size_t)m->len) == 0) {
			/* a zip file may be a .docx, .xlsx, .epub, .jar...: its name says */
			if (strcmp(m->kind, "application/zip") == 0 && named)
				return give_copy(named);
			if (strcmp(m->kind, "text/x-shellscript") == 0) {
				/* "#!/usr/bin/env python3": its first line says which */
				char first[128];
				const unsigned char *nl = memchr(head, '\n', n);
				size_t k = nl ? (size_t)(nl - head) : n;
				snprintf(first, sizeof first, "%.*s", (int)(k < 127 ? k : 127), (const char *)head);
				if (strstr(first, "python"))
					return give_copy("text/x-python");
				if (strstr(first, "cabby"))
					return give_copy("text/x-cabby");
			}
			return give_copy(m->kind);
		}
	}
	if (looks_like_text(head, n, n == sizeof head)) {
		/* text: its name says which kind, if it says one that's text */
		if (named && (strncmp(named, "text/", 5) == 0 || strstr(named, "json") || strstr(named, "xml") ||
			      strstr(named, "yaml") || strstr(named, "toml")))
			return give_copy(named);
		size_t s = 0;
		while (s < n && (head[s] == ' ' || head[s] == '\n' || head[s] == '\t' || head[s] == '\r'))
			s++;
		if (n - s >= 5 && (strncasecmp((const char *)head + s, "<!doc", 5) == 0 || strncasecmp((const char *)head + s, "<html", 5) == 0))
			return give_copy("text/html");
		if (n - s >= 5 && strncmp((const char *)head + s, "<?xml", 5) == 0) {
			bool svg = false;
			for (size_t i = s; i + 4 <= n && !svg; i++)
				svg = memcmp(head + i, "<svg", 4) == 0;
			return give_copy(svg ? "image/svg+xml" : "application/xml");
		}
		if (n - s >= 4 && strncmp((const char *)head + s, "<svg", 4) == 0)
			return give_copy("image/svg+xml");
		return give_copy("text/plain");
	}
	return give_copy("application/octet-stream");
}

/* ------------------------------------------------------------ running any program,
 * for the libraries written in Cabby itself (printing, speech) */

/* the program and its arguments, given as one text with \x1f between
 * them; input, if has_input, is given to it (its stdin). What it prints
 * (stdout) is kept, as capture does: its length, or -1 if it couldn't be
 * run or didn't work. */
static int64_t capture_line(const char *line, const char *input, int has_input, int limit_ms);
int64_t cby_desktop_capture(const char *line, const char *input, int has_input) { return capture_line(line, input, has_input, 0); }
/* the same, for a question (lpstat): stopped if it's no answer in 5 s */
int64_t cby_desktop_ask(const char *line) { return capture_line(line, NULL, 0, QUICK_MS); }

static int64_t capture_line(const char *line, const char *input, int has_input, int limit_ms)
{
	if (!has_input)
		input = NULL;
	char *copy = strdup(line);
	const char *argv[64];
	int n = 0;
	for (char *p = copy; n < 63;) {
		argv[n++] = p;
		char *sep = strchr(p, '\x1f');
		if (!sep)
			break;
		*sep = 0;
		p = sep + 1;
	}
	argv[n] = NULL;
	char *out;
	if (!input) {
		out = capture_within(argv, NULL, limit_ms);
	} else {
		/* (the input from a file of its own, as stdin: no pipe to fill and
		 * deadlock on) */
		char tmpl[] = "/tmp/cabby-input-XXXXXX";
		int fd = mkstemp(tmpl);
		out = NULL;
		if (fd >= 0) {
			size_t len = strlen(input), done = 0;
			while (done < len) {
				ssize_t w = write(fd, input + done, len - done);
				if (w <= 0)
					break;
				done += (size_t)w;
			}
			close(fd);
			out = capture_from(argv, tmpl);
			unlink(tmpl);
		}
	}
	free(copy);
	if (!out)
		return -1;
	return give_text(out);
}

/* ------------------------------------------------------------ the screen's brightness
 *
 * Linux, a laptop's screen: /sys/class/backlight/<one>/brightness (and
 * max_brightness), set by writing it where the program may, or else by
 * brightnessctl, or else by logind (which lets the person at the computer
 * set it, without root). A desktop's monitor, which has no backlight
 * there: ddcutil, which speaks to the monitor down its cable (DDC/CI;
 * feature 10 is its brightness). A Mac's own screen: DisplayServices, the
 * private framework the brightness keys use (a Mac mini's monitor isn't
 * the Mac's to set). CABBY_BACKLIGHT names a folder to use instead of
 * /sys/class/backlight (the tests'). */

static bool backlight(char *dir, size_t size)
{
	const char *base = instead("CABBY_BACKLIGHT", "/sys/class/backlight");
	DIR *d = opendir(base);
	if (!d)
		return false;
	struct dirent *e;
	bool found = false;
	while ((e = readdir(d)) && !found)
		if (e->d_name[0] != '.') {
			snprintf(dir, size, "%s/%s", base, e->d_name);
			found = true;
		}
	closedir(d);
	return found;
}

static long read_number(const char *dir, const char *name)
{
	char path[600];
	snprintf(path, sizeof path, "%s/%s", dir, name);
	FILE *f = fopen(path, "r");
	if (!f)
		return -1;
	long v = -1;
	if (fscanf(f, "%ld", &v) != 1)
		v = -1;
	fclose(f);
	return v;
}

#ifdef __APPLE__
#include <ctype.h>
#include <dlfcn.h>
#include <pthread.h>
static int mac_display_brightness(float *get, const float *set)
{
	static void *ds, *cg;
	if (!ds)
		ds = dlopen("/System/Library/PrivateFrameworks/DisplayServices.framework/DisplayServices", RTLD_LAZY);
	if (!cg)
		cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", RTLD_LAZY);
	if (!ds || !cg)
		return 0;
	uint32_t (*main_display)(void);
	int (*get_b)(uint32_t, float *);
	int (*set_b)(uint32_t, float);
	void *p = dlsym(cg, "CGMainDisplayID");
	memcpy(&main_display, &p, sizeof p);
	p = dlsym(ds, "DisplayServicesGetBrightness");
	memcpy(&get_b, &p, sizeof p);
	p = dlsym(ds, "DisplayServicesSetBrightness");
	memcpy(&set_b, &p, sizeof p);
	if (!main_display || !get_b || !set_b)
		return 0;
	uint32_t display = main_display();
	if (set)
		return set_b(display, *set) == 0;
	return get_b(display, get) == 0;
}
#endif

/* ddcutil's "VCP code 0x10 (Brightness): current value = 50, max value = 100" */
static int ddc_brightness(void)
{
	const char *argv[] = { "ddcutil", "--brief", "getvcp", "10", NULL };
	char *out = capture(argv);
	if (!out)
		return -1;
	/* brief: "VCP 10 C 50 100" */
	int level = -1;
	long cur, max;
	const char *c = strstr(out, " C ");
	if (c && sscanf(c + 3, "%ld %ld", &cur, &max) == 2 && max > 0)
		level = (int)((cur * 100 + max / 2) / max);
	free(out);
	return level;
}

/* from 0 to 100; -1 if it can't be found out */
#ifdef __ANDROID__
static char *phone_ask(const char *what, const char *arg);
#endif

int64_t cby_brightness_level(void)
{
#ifdef __ANDROID__
	/* (a phone's: its system setting, CabbyPhone) */
	{
		char *t = phone_ask("brightness", "");
		int64_t r = t && *t ? atoll(t) : -1;
		free(t);
		return r;
	}
#endif
	if (as_mac()) {
#ifdef __APPLE__
		float b;
		if (mac_display_brightness(&b, NULL))
			return (int64_t)(b * 100 + 0.5f);
#endif
		return -1;
	}
	char dir[600];
	if (backlight(dir, sizeof dir)) {
		long cur = read_number(dir, "brightness"), max = read_number(dir, "max_brightness");
		if (cur >= 0 && max > 0)
			return (cur * 100 + max / 2) / max;
	}
	return ddc_brightness();
}

/* to the level, from 0 to 100: true if it was set */
int cby_brightness_set(int64_t level)
{
	if (level < 0)
		level = 0;
	if (level > 100)
		level = 100;
#ifdef __ANDROID__
	/* (a phone's: set where the person's let the app change system
	 * settings; else Android's page for that is shown, and it isn't) */
	{
		char n[24];
		snprintf(n, sizeof n, "%lld", (long long)level);
		char *t = phone_ask("brightness", n);
		int r = t && strcmp(t, "1") == 0;
		free(t);
		return r;
	}
#endif
	if (as_mac()) {
#ifdef __APPLE__
		float b = (float)level / 100;
		return mac_display_brightness(NULL, &b);
#else
		return 0;
#endif
	}
	char dir[600], n[32];
	if (backlight(dir, sizeof dir)) {
		long max = read_number(dir, "max_brightness");
		if (max <= 0)
			return 0;
		long want = (level * max + 50) / 100;
		if (want == 0 && level > 0)
			want = 1;   /* (dim, but never black unless asked) */
		snprintf(n, sizeof n, "%ld", want);
		/* where the program may write it (a udev rule, or root) */
		char path[640];
		snprintf(path, sizeof path, "%s/brightness", dir);
		/* (CABBY_BACKLIGHT_LOCKED: as if it can't be, for the tests, which
		 * run as root) */
		FILE *f = getenv("CABBY_BACKLIGHT_LOCKED") ? NULL : fopen(path, "w");
		if (f) {
			bool ok = fprintf(f, "%s\n", n) > 0;
			ok = fclose(f) == 0 && ok;
			if (ok)
				return 1;
		}
		const char *bc[] = { "brightnessctl", "--quiet", "set", n, NULL };
		if (run_quietly(bc))
			return 1;
		/* logind: the person at the computer may */
		const char *slash = strrchr(dir, '/');
		const char *name = slash ? slash + 1 : dir;
		const char *gd[] = { "busctl", "call", "org.freedesktop.login1", "/org/freedesktop/login1/session/auto",
				     "org.freedesktop.login1.Session", "SetBrightness", "ssu", "backlight", name, n, NULL };
		return run_quietly(gd);
	}
	snprintf(n, sizeof n, "%d", (int)level);
	const char *ddc[] = { "ddcutil", "setvcp", "10", n, NULL };
	return run_quietly(ddc);
}

/* ------------------------------------------------------------ the computer's name */

/* changes it (it needs the administrator): true if it was changed. Linux:
 * hostnamectl (systemd's), else /etc/hostname and sethostname. A Mac:
 * scutil, its three names (HostName, LocalHostName, ComputerName). */
int cby_system_set_hostname(const char *name)
{
	if (as_mac()) {
		const char *names[] = { "HostName", "LocalHostName", "ComputerName" };
		for (int i = 0; i < 3; i++) {
			const char *argv[] = { "scutil", "--set", names[i], name, NULL };
			if (!run_quietly(argv))
				return 0;
		}
		return 1;
	}
	const char *argv[] = { "hostnamectl", "set-hostname", name, NULL };
	if (run_quietly(argv))
		return 1;
	if (getenv("CABBY_TOOLS"))
		return 0;   /* (the tests': no other way) */
	FILE *f = fopen("/etc/hostname", "w");
	if (!f)
		return 0;
	fprintf(f, "%s\n", name);
	if (fclose(f) != 0)
		return 0;
	return sethostname(name, strlen(name)) == 0;
}

/* speech.hear's: why it can't */
void cby_speech_panic(const char *why) { rt_panic(NULL, 0, 0, "%s", why); }

/* ------------------------------------------------------------ which desktop
 *
 * For screens, mouse and keyboard, whose settings each desktop keeps its
 * own way: 1 Sway (its IPC, by swaymsg), 2 GNOME (Mutter over D-Bus, and
 * gsettings), 3 KDE Plasma (kscreen-doctor), 4 another desktop on X11
 * (xrandr, xinput, xset, setxkbmap), 5 macOS, 0 none Cabby knows (another
 * Wayland compositor, or no desktop at all). The tests set SWAYSOCK,
 * XDG_CURRENT_DESKTOP and DISPLAY to be each. */
int64_t cby_desktop_kind(void)
{
	if (as_mac())
		return 5;
	const char *sway = getenv("SWAYSOCK");
	if (sway && *sway)
		return 1;
	const char *d = getenv("XDG_CURRENT_DESKTOP");
	if (d && strstr(d, "GNOME"))
		return 2;
	if (d && (strstr(d, "cabpatch") || strstr(d, "Cabpatch")))
		return 6;   /* (Cabpatch: cabpatch msg mouse; mouse.hby's) */
	if (d && strstr(d, "KDE"))
		return 3;
	const char *x = getenv("DISPLAY"), *w = getenv("WAYLAND_DISPLAY");
	if (x && *x && !(w && *w))
		return 4;
	return 0;
}

/* ------------------------------------------------------------ a Mac's screens
 *
 * CoreGraphics, opened when first wanted (so nothing links it on Linux):
 * the screens in use, each one's mode (its resolution, in pixels and in
 * points, and refresh), where it is and how it's turned, and setting a
 * mode or a place, kept after a restart as System Settings keeps them.
 * Turning one isn't possible from outside Apple's own programs. */

#ifdef __APPLE__
typedef struct { double x, y, w, h; } MacRect;
typedef const void *MacRef;
static void *mac_cg, *mac_cf;

static void *mac_fn(const char *name)
{
	if (!mac_cg)
		mac_cg = dlopen("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", RTLD_LAZY);
	if (!mac_cf)
		mac_cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY);
	void *p = mac_cg ? dlsym(mac_cg, name) : NULL;
	if (!p && mac_cf)
		p = dlsym(mac_cf, name);
	return p;
}

#define MAC_FN(ret, var, args, name) ret (*var) args; { void *p_ = mac_fn(name); memcpy(&var, &p_, sizeof p_); }

static uint32_t mac_displays[16];

static int mac_screens(void)
{
	MAC_FN(int, list, (uint32_t, uint32_t *, uint32_t *), "CGGetActiveDisplayList");
	uint32_t n = 0;
	if (!list || list(16, mac_displays, &n) != 0)
		return 0;
	return (int)n;
}

/* the i-th screen's modes: a CFArray, released by the caller */
static MacRef mac_modes(uint32_t d)
{
	MAC_FN(MacRef, all, (uint32_t, MacRef), "CGDisplayCopyAllDisplayModes");
	return all ? all(d, NULL) : NULL;
}

static void mac_release(MacRef r)
{
	MAC_FN(void, rel, (MacRef), "CFRelease");
	if (r && rel)
		rel(r);
}

/* what = 0 width in pixels, 1 height, 2 refresh (Hz x 1000), 3 width in
 * points (the scale is pixels / points) */
static int64_t mac_mode_number(MacRef m, int what)
{
	MAC_FN(size_t, pw, (MacRef), "CGDisplayModeGetPixelWidth");
	MAC_FN(size_t, ph, (MacRef), "CGDisplayModeGetPixelHeight");
	MAC_FN(size_t, w, (MacRef), "CGDisplayModeGetWidth");
	MAC_FN(double, hz, (MacRef), "CGDisplayModeGetRefreshRate");
	if (!m || !pw || !ph || !w || !hz)
		return -1;
	switch (what) {
	case 0: return (int64_t)pw(m);
	case 1: return (int64_t)ph(m);
	case 2: { double r = hz(m); return (int64_t)((r > 0 ? r : 60.0) * 1000 + 0.5); }
	default: return (int64_t)w(m);
	}
}
#endif

int64_t cby_screens_mac_count(void)
{
#ifdef __APPLE__
	return mac_screens();
#else
	return 0;
#endif
}

/* the i-th screen's: 0 its number, 1 width in pixels, 2 height, 3 refresh
 * (Hz x 1000), 4 x, 5 y (in points), 6 how far it's turned (degrees,
 * clockwise), 7 1 if it's the main one, 8 1 if it's built in, 9 width in
 * points, 10 how many modes it has */
int64_t cby_screens_mac_number(int64_t i, int64_t what)
{
#ifdef __APPLE__
	int n = mac_screens();
	if (i < 0 || i >= n)
		return -1;
	uint32_t d = mac_displays[i];
	if (what == 0)
		return d;
	if ((what >= 1 && what <= 3) || what == 9) {
		MAC_FN(MacRef, cur, (uint32_t), "CGDisplayCopyDisplayMode");
		MacRef m = cur ? cur(d) : NULL;
		int64_t v = mac_mode_number(m, what == 9 ? 3 : (int)what - 1);
		mac_release(m);
		return v;
	}
	if (what == 4 || what == 5) {
		MAC_FN(MacRect, bounds, (uint32_t), "CGDisplayBounds");
		if (!bounds)
			return 0;
		MacRect r = bounds(d);
		return (int64_t)(what == 4 ? r.x : r.y);
	}
	if (what == 6) {
		MAC_FN(double, rot, (uint32_t), "CGDisplayRotation");
		return rot ? (int64_t)rot(d) : 0;
	}
	if (what == 7 || what == 8) {
		MAC_FN(uint32_t, is, (uint32_t), what == 7 ? "CGDisplayIsMain" : "CGDisplayIsBuiltin");
		return is ? is(d) != 0 : 0;
	}
	if (what == 10) {
		MAC_FN(long, count, (MacRef), "CFArrayGetCount");
		MacRef all = mac_modes(d);
		long c = all && count ? count(all) : 0;
		mac_release(all);
		return c;
	}
#else
	(void)i; (void)what;
#endif
	return -1;
}

/* the i-th screen's m-th mode: 0 width in pixels, 1 height, 2 refresh
 * (Hz x 1000), 3 width in points */
int64_t cby_screens_mac_mode(int64_t i, int64_t m, int64_t what)
{
#ifdef __APPLE__
	if (i < 0 || i >= mac_screens())
		return -1;
	MAC_FN(long, count, (MacRef), "CFArrayGetCount");
	MAC_FN(MacRef, at, (MacRef, long), "CFArrayGetValueAtIndex");
	MacRef all = mac_modes(mac_displays[i]);
	int64_t v = -1;
	if (all && count && at && m >= 0 && m < count(all))
		v = mac_mode_number(at(all, (long)m), (int)what);
	mac_release(all);
	return v;
#else
	(void)i; (void)m; (void)what;
	return -1;
#endif
}

/* sets the i-th screen's mode to its m-th (m >= 0), or its place to x, y
 * (m < 0): 1 if it was set */
int cby_screens_mac_set(int64_t i, int64_t m, int64_t x, int64_t y)
{
#ifdef __APPLE__
	if (i < 0 || i >= mac_screens())
		return 0;
	uint32_t d = mac_displays[i];
	MAC_FN(int, begin, (void **), "CGBeginDisplayConfiguration");
	MAC_FN(int, set_mode, (void *, uint32_t, MacRef, MacRef), "CGConfigureDisplayWithDisplayMode");
	MAC_FN(int, set_origin, (void *, uint32_t, int32_t, int32_t), "CGConfigureDisplayOrigin");
	MAC_FN(int, complete, (void *, uint32_t), "CGCompleteDisplayConfiguration");
	MAC_FN(int, cancel, (void *), "CGCancelDisplayConfiguration");
	MAC_FN(long, count, (MacRef), "CFArrayGetCount");
	MAC_FN(MacRef, at, (MacRef, long), "CFArrayGetValueAtIndex");
	void *cfg = NULL;
	if (!begin || !set_mode || !set_origin || !complete || !cancel || !count || !at || begin(&cfg) != 0)
		return 0;
	int bad = 0;
	MacRef all = NULL;
	if (m >= 0) {
		all = mac_modes(d);
		if (!all || m >= count(all))
			bad = 1;
		else
			bad = set_mode(cfg, d, at(all, (long)m), NULL) != 0;
	} else {
		bad = set_origin(cfg, d, (int32_t)x, (int32_t)y) != 0;
	}
	int ok = 0;
	if (bad)
		cancel(cfg);
	else
		ok = complete(cfg, 2) == 0;   /* kCGConfigurePermanently */
	mac_release(all);
	return ok;
#else
	(void)i; (void)m; (void)x; (void)y;
	return 0;
#endif
}

/* ------------------------------------------------------------ the lock keys
 *
 * Whether Caps Lock (which 0) or Num Lock (1) is on, from the keyboards'
 * lights: /sys/class/leds/<keyboard>::capslock/brightness, which anyone
 * may read (CABBY_LEDS names a folder to read instead, the tests'). 1 on
 * (on any keyboard), 0 off, -1 if there's no such light to ask. */
int64_t cby_keyboard_lock(int64_t which)
{
	const char *base = instead("CABBY_LEDS", "/sys/class/leds");
	const char *end = which == 0 ? "::capslock" : "::numlock";
	DIR *d = opendir(base);
	if (!d)
		return -1;
	int64_t found = -1;
	struct dirent *e;
	while ((e = readdir(d))) {
		size_t n = strlen(e->d_name), m = strlen(end);
		if (n <= m || strcmp(e->d_name + n - m, end) != 0)
			continue;
		char dir[600];
		snprintf(dir, sizeof dir, "%s/%s", base, e->d_name);
		long v = read_number(dir, "brightness");
		if (v > 0)
			found = 1;
		else if (v == 0 && found < 0)
			found = 0;
	}
	closedir(d);
	return found;
}

/* ------------------------------------------------------------ on the home screen */

/* A page (anything the program opens, given as its argument) put on the
 * home screen, as its own icon: on Android a shortcut pinned there
 * (Android asks the person); on Linux a .desktop file in the applications
 * folder (~/.local/share/applications), so launchers list it, its icon
 * kept beside it. Running it runs the program with Address. */

#ifdef __ANDROID__
static JNIEnv *android_env(jobject *activity)
{
	void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
	void *(*get_env)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
	void *(*get_activity)(void) = sdl ? (void *(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
	if (!get_env || !get_activity)
		return NULL;
	JNIEnv *env = get_env();
	*activity = env ? get_activity() : NULL;
	return *activity ? env : NULL;
}
#endif

/* a desktop file's word: quoted, its \ " ` $ escaped, and % doubled */
static void desktop_quoted(FILE *f, const char *s)
{
	fputc('"', f);
	for (; *s; s++) {
		if (*s == '"' || *s == '`' || *s == '$' || *s == '\\')
			fputc('\\', f);
		if (*s == '%')
			fputc('%', f);
		if (*s != '\n' && *s != '\r')
			fputc(*s, f);
	}
	fputc('"', f);
}

int cby_desktop_add_to_home(const char *name, const char *address, const char *icon)
{
#ifdef __ANDROID__
	jobject act;
	JNIEnv *env = android_env(&act);
	if (!env)
		return 0;
	jclass cls = (*env)->GetObjectClass(env, act);
	jmethodID m = (*env)->GetMethodID(env, cls, "cabbyAddToHome", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Z");
	int ok = 0;
	if (m) {
		jstring n = (*env)->NewStringUTF(env, name ? name : "");
		jstring a = (*env)->NewStringUTF(env, address ? address : "");
		jstring i = (*env)->NewStringUTF(env, icon ? icon : "");
		ok = (*env)->CallBooleanMethod(env, act, m, n, a, i);
		(*env)->DeleteLocalRef(env, n);
		(*env)->DeleteLocalRef(env, a);
		(*env)->DeleteLocalRef(env, i);
	}
	if ((*env)->ExceptionCheck(env)) {
		(*env)->ExceptionClear(env);
		ok = 0;
	}
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, act);
	return ok;
#else
	if (as_mac() || !name || !*name || !address || !*address)
		return 0;
	char exe[4096];
	ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
	if (n <= 0)
		return 0;
	exe[n] = 0;
	const char *prog = strrchr(exe, '/') ? strrchr(exe, '/') + 1 : exe;
	/* (the interpreter's own: a program it runs has no program of its own to start) */
	if (!strcmp(prog, "cabby"))
		return 0;
	const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
	char data[4096];
	if (xdg && *xdg)
		snprintf(data, sizeof data, "%s", xdg);
	else if (home && *home)
		snprintf(data, sizeof data, "%s/.local/share", home);
	else
		return 0;
	/* its file's name: the program's, then the name's letters ("cabweb-the-guardian") */
	char slug[128];
	size_t k = 0;
	for (const char *c = name; *c && k < sizeof slug - 1; c++) {
		unsigned char ch = (unsigned char)*c;
		if (isalnum(ch))
			slug[k++] = (char)tolower(ch);
		else if (k > 0 && slug[k - 1] != '-')
			slug[k++] = '-';
	}
	while (k > 0 && slug[k - 1] == '-')
		k--;
	slug[k] = 0;
	if (!k)
		snprintf(slug, sizeof slug, "page");
	char dir[4352], path[4608], icon_path[4608];
	snprintf(dir, sizeof dir, "%s/applications", data);
	char made[4352];
	snprintf(made, sizeof made, "%s", data);
	mkdir(made, 0755);
	mkdir(dir, 0755);
	snprintf(path, sizeof path, "%s/%s-%s.desktop", dir, prog, slug);
	/* its icon, copied beside it (the one given may be a passing file) */
	icon_path[0] = 0;
	if (icon && *icon) {
		const char *ext = strrchr(icon, '.');
		snprintf(icon_path, sizeof icon_path, "%s/%s-%s%s", dir, prog, slug, ext && !strchr(ext, '/') ? ext : ".png");
		FILE *in = fopen(icon, "rb");
		FILE *out = in ? fopen(icon_path, "wb") : NULL;
		if (in && out) {
			char buf[8192];
			size_t got;
			while ((got = fread(buf, 1, sizeof buf, in)) > 0)
				fwrite(buf, 1, got, out);
		}
		if (in)
			fclose(in);
		if (out)
			fclose(out);
		else
			icon_path[0] = 0;
	}
	FILE *f = fopen(path, "w");
	if (!f)
		return 0;
	fprintf(f, "[Desktop Entry]\nType=Application\nName=");
	for (const char *c = name; *c; c++)
		if (*c != '\n' && *c != '\r')
			fputc(*c, f);
	fprintf(f, "\nExec=");
	desktop_quoted(f, exe);
	fputc(' ', f);
	desktop_quoted(f, address);
	fprintf(f, "\nIcon=%s\nTerminal=false\nCategories=Network;\nStartupWMClass=%s\n", icon_path[0] ? icon_path : prog, prog);
	int ok = fclose(f) == 0;
	chmod(path, 0755);
	return ok;
#endif
}

/* ---- alarms: rung at a time, with a title, though the program's closed.
 * On a phone, Android's alarm clock (AlarmManager.setAlarmClock: the alarm
 * shown in the status bar, rung over the lock screen) opens the app with
 * it, its alarm tone playing (desktop.alarm_ringing, desktop.stop_alarm).
 * On a computer, a file each in $XDG_DATA_HOME/alarms, rung by whatever
 * rings them there (Cabpatch's cabbar), which keeps its pid in .ringer. */

#ifndef __ANDROID__
static void alarm_folder(char *out, size_t n)
{
	const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
	if (xdg && *xdg)
		snprintf(out, n, "%s/alarms", xdg);
	else
		snprintf(out, n, "%s/.local/share/alarms", home ? home : "/tmp");
}

/* the program's name, as its alarms are kept under (the interpreter's:
 * "cabby") */
static void alarm_program(char *out, size_t n)
{
#if defined(__APPLE__)
	/* (a Mac has no /proc: its own name for the program, the file's) */
	const char *own = getprogname();
	snprintf(out, n, "%s", own && *own ? own : "cabby");
	return;
#endif
	char exe[4096];
	ssize_t got = readlink("/proc/self/exe", exe, sizeof exe - 1);
	if (got <= 0) {
		snprintf(out, n, "cabby");
		return;
	}
	exe[got] = 0;
	const char *prog = strrchr(exe, '/') ? strrchr(exe, '/') + 1 : exe;
	snprintf(out, n, "%s", prog);
}

/* an alarm's file: program-id, the id's letters plain */
static void alarm_file(char *out, size_t n, const char *id)
{
	char dir[4096], prog[256], slug[200];
	alarm_folder(dir, sizeof dir);
	alarm_program(prog, sizeof prog);
	size_t k = 0;
	for (const char *c = id; *c && k < sizeof slug - 1; c++)
		slug[k++] = isalnum((unsigned char)*c) || *c == '-' || *c == '_' || *c == '.' ? *c : '_';
	slug[k] = 0;
	snprintf(out, n, "%s/%s-%s.alarm", dir, prog, slug);
}

static void one_line(FILE *f, const char *s)
{
	for (; s && *s; s++)
		fputc(*s == '\n' || *s == '\r' ? ' ' : *s, f);
}
#endif

#ifdef __ANDROID__
/* a call to the activity: (Ljava/lang/String;JLjava/lang/String;)Z and the like */
static jobject alarm_call(const char *method, const char *sig, int *ok_out, const char *id, int64_t at, const char *title, int kind)
{
	*ok_out = 0;
	jobject act;
	JNIEnv *env = android_env(&act);
	if (!env)
		return NULL;
	jclass cls = (*env)->GetObjectClass(env, act);
	jmethodID m = (*env)->GetMethodID(env, cls, method, sig);
	jobject got = NULL;
	if (m) {
		jstring i = (*env)->NewStringUTF(env, id ? id : "");
		jstring t = (*env)->NewStringUTF(env, title ? title : "");
		if (kind == 0)
			*ok_out = (*env)->CallBooleanMethod(env, act, m, i, (jlong)at, t);
		else if (kind == 1)
			*ok_out = (*env)->CallBooleanMethod(env, act, m, i);
		else
			got = (*env)->CallObjectMethod(env, act, m);
		(*env)->DeleteLocalRef(env, i);
		(*env)->DeleteLocalRef(env, t);
	}
	if ((*env)->ExceptionCheck(env)) {
		(*env)->ExceptionClear(env);
		*ok_out = 0;
		got = NULL;
	}
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, act);
	return got;
}

static char *alarm_text(const char *method)
{
	int ok;
	jobject act;
	JNIEnv *env = android_env(&act);
	if (!env)
		return NULL;
	(*env)->DeleteLocalRef(env, act);
	jstring s = (jstring)alarm_call(method, "()Ljava/lang/String;", &ok, NULL, 0, NULL, 2);
	if (!s)
		return NULL;
	const char *c = (*env)->GetStringUTFChars(env, s, NULL);
	char *out = strdup(c ? c : "");
	if (c)
		(*env)->ReleaseStringUTFChars(env, s, c);
	(*env)->DeleteLocalRef(env, s);
	return out;
}
#endif

int cby_desktop_set_alarm(const char *id, int64_t at, const char *title)
{
	if (!id || !*id)
		return 0;
#ifdef __ANDROID__
	int ok;
	alarm_call("cabbySetAlarm", "(Ljava/lang/String;JLjava/lang/String;)Z", &ok, id, at * 1000, title, 0);
	return ok;
#else
	char dir[4096], path[4400];
	alarm_folder(dir, sizeof dir);
	char parent[4096];
	snprintf(parent, sizeof parent, "%s", dir);
	char *slash = strrchr(parent, '/');
	if (slash) {
		*slash = 0;
		mkdir(parent, 0755);
	}
	mkdir(dir, 0700);
	alarm_file(path, sizeof path, id);
	char tmp[4500];
	snprintf(tmp, sizeof tmp, "%s.new", path);
	FILE *f = fopen(tmp, "w");
	if (!f)
		return 0;
	char prog[256];
	alarm_program(prog, sizeof prog);
	fprintf(f, "id ");
	one_line(f, id);
	fprintf(f, "\nat %lld\ntitle ", (long long)at);
	one_line(f, title);
	fprintf(f, "\nprogram %s\n", prog);
	if (fclose(f) != 0)
		return 0;
	return rename(tmp, path) == 0;
#endif
}

int cby_desktop_cancel_alarm(const char *id)
{
	if (!id || !*id)
		return 0;
#ifdef __ANDROID__
	int ok;
	alarm_call("cabbyCancelAlarm", "(Ljava/lang/String;)Z", &ok, id, 0, NULL, 1);
	return ok;
#else
	char path[4400];
	alarm_file(path, sizeof path, id);
	return unlink(path) == 0;
#endif
}

/* this program's alarms: "id<TAB>at" a line each */
int64_t cby_desktop_alarms(void)
{
#ifdef __ANDROID__
	return give_text(alarm_text("cabbyAlarms"));
#else
	char dir[4096], prog[256];
	alarm_folder(dir, sizeof dir);
	alarm_program(prog, sizeof prog);
	DIR *d = opendir(dir);
	size_t cap = 256, len = 0;
	char *out = malloc(cap);
	out[0] = 0;
	if (d) {
		struct dirent *e;
		size_t pl = strlen(prog);
		while ((e = readdir(d))) {
			size_t nl = strlen(e->d_name);
			if (strncmp(e->d_name, prog, pl) != 0 || e->d_name[pl] != '-' || nl < 6 || strcmp(e->d_name + nl - 6, ".alarm") != 0)
				continue;
			char path[8300];
			snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
			FILE *f = fopen(path, "r");
			if (!f)
				continue;
			char line[2048], id[1024] = "";
			long long at = 0;
			while (fgets(line, sizeof line, f)) {
				line[strcspn(line, "\n")] = 0;
				if (!strncmp(line, "id ", 3))
					snprintf(id, sizeof id, "%s", line + 3);
				else if (!strncmp(line, "at ", 3))
					at = atoll(line + 3);
			}
			fclose(f);
			if (!*id)
				continue;
			char row[1100];
			for (char *c = id; *c; c++)
				if (*c == '\t')
					*c = ' ';
			int k = snprintf(row, sizeof row, "%s\t%lld\n", id, at);
			while (len + (size_t)k + 1 > cap)
				out = realloc(out, cap *= 2);
			memcpy(out + len, row, (size_t)k + 1);
			len += (size_t)k;
		}
		closedir(d);
	}
	return give_text(out);
#endif
}

/* the alarm ringing for the program ("" for none): on a phone, the app
 * opened by one (taken: asked once); on a computer, the ringer rings them */
int64_t cby_desktop_alarm_ringing(void)
{
#ifdef __ANDROID__
	return give_text(alarm_text("cabbyAlarmRinging"));
#else
	return give_text(NULL);
#endif
}

void cby_desktop_stop_alarm(void)
{
#ifdef __ANDROID__
	char *t = alarm_text("cabbyStopAlarm");
	free(t);
#endif
}

/* whether alarms ring here: on a phone, always; on a computer, while a
 * ringer runs (its pid in the folder's .ringer) */
int cby_desktop_alarms_ring(void)
{
#ifdef __ANDROID__
	return 1;
#else
	char dir[4096], path[4200];
	alarm_folder(dir, sizeof dir);
	snprintf(path, sizeof path, "%s/.ringer", dir);
	FILE *f = fopen(path, "r");
	if (!f)
		return 0;
	long pid = 0;
	if (fscanf(f, "%ld", &pid) != 1)
		pid = 0;
	fclose(f);
	return pid > 0 && kill((pid_t)pid, 0) == 0;
#endif
}

#ifndef __ANDROID__
/* ---- the ringer's side (Cabpatch's cabbar): every program's alarms, and
 * itself said to be the ringer */

/* every alarm: "file<TAB>at<TAB>program<TAB>title" a line each */
int64_t cby_desktop_every_alarm(void)
{
	char dir[4096];
	alarm_folder(dir, sizeof dir);
	DIR *d = opendir(dir);
	size_t cap = 256, len = 0;
	char *out = malloc(cap);
	out[0] = 0;
	if (d) {
		struct dirent *e;
		while ((e = readdir(d))) {
			size_t nl = strlen(e->d_name);
			if (nl < 7 || strcmp(e->d_name + nl - 6, ".alarm") != 0)
				continue;
			char path[8300];
			snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
			FILE *f = fopen(path, "r");
			if (!f)
				continue;
			char line[2048], title[1024] = "", prog[256] = "";
			long long at = 0;
			while (fgets(line, sizeof line, f)) {
				line[strcspn(line, "\n")] = 0;
				for (char *c = line; *c; c++)
					if (*c == '\t')
						*c = ' ';
				if (!strncmp(line, "at ", 3))
					at = atoll(line + 3);
				else if (!strncmp(line, "title ", 6))
					snprintf(title, sizeof title, "%s", line + 6);
				else if (!strncmp(line, "program ", 8))
					snprintf(prog, sizeof prog, "%s", line + 8);
			}
			fclose(f);
			size_t need = strlen(path) + strlen(title) + strlen(prog) + 40;
			while (len + need + 1 > cap)
				out = realloc(out, cap *= 2);
			len += (size_t)snprintf(out + len, cap - len, "%s\t%lld\t%s\t%s\n", path, at, prog, title);
		}
		closedir(d);
	}
	return give_text(out);
}

/* an alarm's file, its time moved (snoozed) */
int cby_desktop_move_alarm(const char *path, int64_t at)
{
	FILE *f = fopen(path, "r");
	if (!f)
		return 0;
	char *text = NULL;
	size_t cap = 0, len = 0;
	char line[2048];
	while (fgets(line, sizeof line, f)) {
		char row[2100];
		if (!strncmp(line, "at ", 3))
			snprintf(row, sizeof row, "at %lld\n", (long long)at);
		else
			snprintf(row, sizeof row, "%s", line);
		size_t k = strlen(row);
		if (len + k + 1 > cap)
			text = realloc(text, cap = (len + k + 1) * 2);
		memcpy(text + len, row, k + 1);
		len += k;
	}
	fclose(f);
	if (!text)
		return 0;
	f = fopen(path, "w");
	int ok = f && fputs(text, f) >= 0;
	if (f)
		ok = fclose(f) == 0 && ok;
	free(text);
	return ok;
}

/* an alarm's file taken away (only an alarm's) */
int cby_desktop_forget_alarm_file(const char *path)
{
	size_t n = path ? strlen(path) : 0;
	if (n < 7 || strcmp(path + n - 6, ".alarm") != 0)
		return 0;
	return unlink(path) == 0;
}

/* this program rings them: its pid kept where programs look */
int cby_desktop_ring_alarms(void)
{
	char dir[4096], path[4200];
	alarm_folder(dir, sizeof dir);
	char parent[4096];
	snprintf(parent, sizeof parent, "%s", dir);
	char *slash = strrchr(parent, '/');
	if (slash) {
		*slash = 0;
		mkdir(parent, 0755);
	}
	mkdir(dir, 0700);
	snprintf(path, sizeof path, "%s/.ringer", dir);
	FILE *f = fopen(path, "w");
	if (!f)
		return 0;
	fprintf(f, "%ld\n", (long)getpid());
	return fclose(f) == 0;
}
#else
int64_t cby_desktop_every_alarm(void) { return give_text(NULL); }
int cby_desktop_move_alarm(const char *path, int64_t at) { (void)path, (void)at; return 0; }
int cby_desktop_ring_alarms(void) { return 0; }
int cby_desktop_forget_alarm_file(const char *path) { (void)path; return 0; }
#endif

/* ---- what's opened with the running program: an address (a page pinned
 * to a phone's home screen, tapped while it's open), one at a time. Asked
 * for, it's listened for from then on: before, a phone's app starts again
 * with it. On a computer, nothing comes: each is a program of its own. */

static pthread_mutex_t opened_lock = PTHREAD_MUTEX_INITIALIZER;
static char **opened_queue;
static int nopened;

#ifdef __ANDROID__
static void JNICALL opened_native(JNIEnv *env, jclass cls, jstring what)
{
	(void)cls;
	const char *c = what ? (*env)->GetStringUTFChars(env, what, NULL) : NULL;
	pthread_mutex_lock(&opened_lock);
	opened_queue = realloc(opened_queue, sizeof *opened_queue * (size_t)(nopened + 1));
	opened_queue[nopened++] = strdup(c ? c : "");
	pthread_mutex_unlock(&opened_lock);
	if (c)
		(*env)->ReleaseStringUTFChars(env, what, c);
}

static void listen_opened(void)
{
	static int done;
	if (done)
		return;
	done = 1;
	jobject act;
	JNIEnv *env = android_env(&act);
	if (!env)
		return;
	jclass cls = (*env)->GetObjectClass(env, act);
	JNINativeMethod nm = { "cabbyOpened", "(Ljava/lang/String;)V", (void *)opened_native };
	if ((*env)->RegisterNatives(env, cls, &nm, 1) == 0) {
		jmethodID m = (*env)->GetStaticMethodID(env, cls, "cabbyListenOpened", "()V");
		if (m)
			(*env)->CallStaticVoidMethod(env, cls, m);
	}
	if ((*env)->ExceptionCheck(env))
		(*env)->ExceptionClear(env);
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, act);
}
#endif

int64_t cby_desktop_next_opened(void)
{
#ifdef __ANDROID__
	listen_opened();
#endif
	char *got = NULL;
	pthread_mutex_lock(&opened_lock);
	if (nopened > 0) {
		got = opened_queue[0];
		for (int i = 1; i < nopened; i++)
			opened_queue[i - 1] = opened_queue[i];
		nopened--;
	}
	pthread_mutex_unlock(&opened_lock);
	return give_text(got);
}

/* ------------------------------------------------------------ a home screen
 *
 * What a home screen asks (desktop.apps, desktop.launch and the rest), by
 * a word, answered in words. On a phone, CabbyActivity.cabbyPhone (its
 * apps and their icons, Android's panels, the torch, the volume). On a
 * computer, the apps are the desktop's own (its .desktop files, as a
 * launcher finds them), opened by their Exec line; the rest aren't. */

#ifndef __ANDROID__
/* an icon's file: its own path, or found in hicolor's or pixmaps' (PNG
 * first, then SVG) under each of the data folders */
static void app_icon(const char *name, const char *dirs, char *out, size_t size)
{
	out[0] = 0;
	if (!name || !*name)
		return;
	if (name[0] == '/') {
		if (access(name, R_OK) == 0)
			snprintf(out, size, "%s", name);
		return;
	}
	static const char *sizes[] = { "128x128", "96x96", "64x64", "256x256", "48x48", "scalable" };
	for (const char *p = dirs; *p;) {
		size_t n = strcspn(p, ":");
		for (size_t s = 0; s < sizeof sizes / sizeof *sizes; s++) {
			snprintf(out, size, "%.*s/icons/hicolor/%s/apps/%s.%s", (int)n, p, sizes[s], name,
				strcmp(sizes[s], "scalable") == 0 ? "svg" : "png");
			if (access(out, R_OK) == 0)
				return;
		}
		snprintf(out, size, "%.*s/pixmaps/%s.png", (int)n, p, name);
		if (access(out, R_OK) == 0)
			return;
		snprintf(out, size, "%.*s/pixmaps/%s.svg", (int)n, p, name);
		if (access(out, R_OK) == 0)
			return;
		p += n;
		if (*p == ':')
			p++;
	}
	out[0] = 0;
}

/* the data folders: $XDG_DATA_HOME's first, then $XDG_DATA_DIRS' */
static void data_dirs(char *out, size_t size)
{
	const char *home = getenv("XDG_DATA_HOME");
	const char *me = getenv("HOME");
	const char *dirs = getenv("XDG_DATA_DIRS");
	char own[2048];
	if (home && *home)
		snprintf(own, sizeof own, "%s", home);
	else
		snprintf(own, sizeof own, "%s/.local/share", me ? me : "");
	snprintf(out, size, "%s:%s", own, dirs && *dirs ? dirs : "/usr/local/share:/usr/share");
}

/* a .desktop file's word for a key, in [Desktop Entry] (not a locale's) */
static int desktop_entry(const char *path, char *name, char *exec, char *icon, size_t size)
{
	FILE *f = fopen(path, "r");
	if (!f)
		return 0;
	char line[4096];
	int in = 0, app = 0, hidden = 0;
	name[0] = exec[0] = icon[0] = 0;
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (line[0] == '[') {
			in = strcmp(line, "[Desktop Entry]") == 0;
			continue;
		}
		if (!in)
			continue;
		if (strncmp(line, "Name=", 5) == 0)
			snprintf(name, size, "%s", line + 5);
		else if (strncmp(line, "Exec=", 5) == 0)
			snprintf(exec, size, "%s", line + 5);
		else if (strncmp(line, "Icon=", 5) == 0)
			snprintf(icon, size, "%s", line + 5);
		else if (strcmp(line, "Type=Application") == 0)
			app = 1;
		else if (strcmp(line, "NoDisplay=true") == 0 || strcmp(line, "Hidden=true") == 0 || strcmp(line, "Terminal=true") == 0)
			hidden = 1;
	}
	fclose(f);
	return app && !hidden && name[0] && exec[0];
}

static char *computer_apps(void)
{
	char dirs[8192];
	data_dirs(dirs, sizeof dirs);
	size_t cap = 4096, len = 0;
	char *out = malloc(cap);
	out[0] = 0;
	/* (each id once: the first folder's, as the desktop takes it) */
	char seen[65536] = "\n";
	for (const char *p = dirs; *p;) {
		size_t n = strcspn(p, ":");
		char folder[4096];
		snprintf(folder, sizeof folder, "%.*s/applications", (int)n, p);
		DIR *d = opendir(folder);
		struct dirent *e;
		while (d && (e = readdir(d))) {
			size_t nl = strlen(e->d_name);
			if (nl < 9 || strcmp(e->d_name + nl - 8, ".desktop") != 0)
				continue;
			char key[600];
			snprintf(key, sizeof key, "\n%s\n", e->d_name);
			if (strstr(seen, key))
				continue;
			if (strlen(seen) + nl + 2 < sizeof seen) {
				strcat(seen, e->d_name);
				strcat(seen, "\n");
			}
			char path[8192], name[1024], exec[2048], icon[1024], icon_path[4096];
			snprintf(path, sizeof path, "%s/%s", folder, e->d_name);
			if (!desktop_entry(path, name, exec, icon, sizeof name))
				continue;
			app_icon(icon, dirs, icon_path, sizeof icon_path);
			size_t want = strlen(name) + strlen(e->d_name) + strlen(icon_path) + 4;
			if (len + want + 1 > cap) {
				cap = (len + want + 1) * 2;
				out = realloc(out, cap);
			}
			len += (size_t)snprintf(out + len, cap - len, "%s\t%s\t%s\n", name, e->d_name, icon_path);
		}
		if (d)
			closedir(d);
		p += n;
		if (*p == ':')
			p++;
	}
	return out;
}

/* a few words shared between the Cabby apps (desktop.publish): on a
 * computer, files in ~/.local/share/cabby/shared/APP/NAME. publishing:
 * "APP<TAB>NAME<TAB>text" ("" text: gone); else "APP<TAB>NAME", read */
static char *computer_shared(int publishing, const char *arg)
{
	char app[256], name[256];
	const char *t1 = strchr(arg, '\t');
	if (!t1)
		return strdup("");
	snprintf(app, sizeof app, "%.*s", (int)(t1 - arg), arg);
	const char *t2 = strchr(t1 + 1, '\t');
	snprintf(name, sizeof name, "%.*s", (int)(t2 ? t2 - t1 - 1 : (long)strlen(t1 + 1)), t1 + 1);
	/* (an app's id, org.cabby.cablife: its last part) */
	const char *dot = strrchr(app, '.');
	if (dot)
		memmove(app, dot + 1, strlen(dot + 1) + 1);
	if (!app[0] || !name[0] || strchr(app, '/') || strchr(name, '/') || app[0] == '.' || name[0] == '.')
		return strdup("");
	char dirs[8192];
	data_dirs(dirs, sizeof dirs);
	char path[8192];
	snprintf(path, sizeof path, "%.*s/cabby/shared/%s", (int)strcspn(dirs, ":"), dirs, app);
	if (publishing) {
		const char *text = t2 ? t2 + 1 : "";
		char file[8400];
		snprintf(file, sizeof file, "%s/%s", path, name);
		if (!*text)
			return strdup(unlink(file) == 0 || errno == ENOENT ? "1" : "");
		for (char *c = path + 1; *c; c++)
			if (*c == '/') {
				*c = 0;
				mkdir(path, 0700);
				*c = '/';
			}
		mkdir(path, 0700);
		char tmp[8500];
		snprintf(tmp, sizeof tmp, "%s/.%s.new", path, name);
		FILE *f = fopen(tmp, "w");
		if (!f)
			return strdup("");
		fputs(text, f);
		fclose(f);
		return strdup(rename(tmp, file) == 0 ? "1" : "");
	}
	char file[8400];
	snprintf(file, sizeof file, "%s/%s", path, name);
	FILE *f = fopen(file, "r");
	if (!f)
		return strdup("");
	char *out = malloc(65537);
	size_t n = fread(out, 1, 65536, f);
	out[n] = 0;
	fclose(f);
	return out;
}

/* an app opened by its .desktop file's Exec (its %f, %u and the rest left
 * out), on its own, not waited for */
static int computer_launch_with(const char *id, const char *with);

static int computer_launch(const char *id)
{
	return computer_launch_with(id, NULL);
}

/* with: what it's given (a web address, a file), in place of the Exec
 * line's %u, %U, %f or %F (or after it, if it has none); NULL: nothing */
static int computer_launch_with(const char *id, const char *with)
{
	char dirs[8192];
	data_dirs(dirs, sizeof dirs);
	for (const char *p = dirs; *p;) {
		size_t n = strcspn(p, ":");
		char path[8192], name[1024], exec[2048], icon[1024];
		snprintf(path, sizeof path, "%.*s/applications/%s", (int)n, p, id);
		if (!strchr(id, '/') && desktop_entry(path, name, exec, icon, sizeof name)) {
			char cmd[4096];
			size_t k = 0;
			bool given = false;
			for (const char *c = exec; *c && k + 1 < sizeof cmd; c++) {
				if (*c == '%' && c[1]) {
					c++;
					if (*c == '%')
						cmd[k++] = '%';
					else if (with && !given && strchr("uUfF", *c)) {
						/* (quoted for the shell: '...', a ' in it '\'') */
						given = true;
						cmd[k++] = '\'';
						for (const char *w = with; *w && k + 5 < sizeof cmd; w++) {
							if (*w == '\'') {
								memcpy(cmd + k, "'\\''", 4);
								k += 4;
							} else {
								cmd[k++] = *w;
							}
						}
						cmd[k++] = '\'';
					}
					continue;
				}
				cmd[k++] = *c;
			}
			if (with && !given && k + 4 < sizeof cmd) {
				cmd[k++] = ' ';
				cmd[k++] = '\'';
				for (const char *w = with; *w && k + 5 < sizeof cmd; w++) {
					if (*w == '\'') {
						memcpy(cmd + k, "'\\''", 4);
						k += 4;
					} else {
						cmd[k++] = *w;
					}
				}
				cmd[k++] = '\'';
			}
			cmd[k] = 0;
			pid_t pid = fork();
			if (pid == 0) {
				setsid();
				if (fork() == 0) {
					execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
					_exit(127);
				}
				_exit(0);
			}
			if (pid > 0)
				waitpid(pid, NULL, 0);
			return pid > 0;
		}
		p += n;
		if (*p == ':')
			p++;
	}
	return 0;
}
#endif

#ifdef __ANDROID__
/* the phone asked (CabbyActivity.cabbyPhone): its answer, or NULL */
static char *phone_ask(const char *what, const char *arg)
{
	jobject act;
	JNIEnv *env = android_env(&act);
	if (!env)
		return NULL;
	jclass cls = (*env)->GetObjectClass(env, act);
	jmethodID m = (*env)->GetStaticMethodID(env, cls, "cabbyPhone", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
	char *out = NULL;
	if (m) {
		jstring w = (*env)->NewStringUTF(env, what);
		jstring a = (*env)->NewStringUTF(env, arg ? arg : "");
		jstring s = (jstring)(*env)->CallStaticObjectMethod(env, cls, m, w, a);
		if (!(*env)->ExceptionCheck(env) && s) {
			const char *c = (*env)->GetStringUTFChars(env, s, NULL);
			out = strdup(c ? c : "");
			if (c)
				(*env)->ReleaseStringUTFChars(env, s, c);
			(*env)->DeleteLocalRef(env, s);
		}
		(*env)->DeleteLocalRef(env, w);
		(*env)->DeleteLocalRef(env, a);
	}
	if ((*env)->ExceptionCheck(env))
		(*env)->ExceptionClear(env);
	(*env)->DeleteLocalRef(env, cls);
	(*env)->DeleteLocalRef(env, act);
	return out;
}
#endif

int64_t cby_desktop_phone(const char *what, const char *arg)
{
	if (!what)
		return give_copy("");
#ifdef __ANDROID__
	return give_text(phone_ask(what, arg));
#else
	if (strcmp(what, "apps") == 0)
		return give_text(computer_apps());
	if (strcmp(what, "launch") == 0)
		return give_copy(arg && computer_launch(arg) ? "1" : "");
	if (strcmp(what, "launch with") == 0 && arg) {
		/* "ID<tab>WHAT" */
		const char *tab = strchr(arg, '\t');
		if (!tab)
			return give_copy("");
		char id[1024];
		snprintf(id, sizeof id, "%.*s", (int)(tab - arg), arg);
		return give_copy(computer_launch_with(id, tab + 1) ? "1" : "");
	}
	if (strcmp(what, "publish") == 0 || strcmp(what, "published") == 0)
		return give_text(computer_shared(what[7] == 0, arg ? arg : ""));
	/* (notices: a computer has none, but a test's pretend ones, from
	 * $CABBY_NOTICES, a file of them as a phone gives them; what's done
	 * with one, added to $CABBY_NOTICES.done) */
	const char *pretend = getenv("CABBY_NOTICES");
	if (pretend && *pretend) {
		if (strcmp(what, "notices") == 0) {
			FILE *f = fopen(pretend, "r");
			if (!f)
				return give_copy("");
			char *all = NULL;
			size_t cap = 0, len = 0;
			char buf[4096];
			size_t n;
			while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
				all = realloc(all, cap = len + n + 1);
				memcpy(all + len, buf, n);
				len += n;
			}
			fclose(f);
			if (!all)
				return give_copy("");
			all[len] = 0;
			(void)cap;
			return give_text(all);
		}
		if (strcmp(what, "notices allowed") == 0)
			return give_copy("1");
		if (strcmp(what, "open notice") == 0 || strcmp(what, "dismiss notice") == 0) {
			char done[4096];
			snprintf(done, sizeof done, "%s.done", pretend);
			FILE *f = fopen(done, "a");
			if (f) {
				fprintf(f, "%s %s\n", what[0] == 'o' ? "opened" : "dismissed", arg && *arg ? arg : "all");
				fclose(f);
			}
			return give_copy("1");
		}
	}
	return give_copy("");
#endif
}
