/* gui_files.h -- choosing a file, drawn over the window that asks (as its
 * questions are): ask_open_file and ask_save_file, on Linux. A program
 * that asks has it at once, in the look of everything else (the desktop's,
 * gui_look.h), with no program of the desktop's started to ask for it (the
 * portal's, which on a slow computer took seconds). On a Mac it's the
 * Mac's own; CABBY_FILE_DIALOG=portal asks the desktop's portal instead.
 * Included by gui.c, after gui_look.h.
 *
 * It's laid out as CabRider is: places down the left (home, its folders,
 * drives plugged in and on the network, the whole computer), the folder's files beside them, folders
 * first, and along the foot what's chosen (a name to type, to save) and
 * the buttons. The keys: Up and Down, Enter (into a folder; a file,
 * chosen), Backspace (up a folder, when nothing's typed), typing (opening:
 * the files whose names have it; saving: the name), "/" or "~" first, a
 * path; Ctrl+H, hidden files; Escape, nothing chosen. */

#include <dirent.h>
#include <time.h>

enum { D_FILES = 11 };

typedef struct {
	char *name;
	int dir;
	long long size;
	time_t when;
} FileRow;

static struct {
	int64_t win;          /* the window it's over (0: none) */
	int saving;
	Handler h;
	char folder[4096];
	FileRow *rows;        /* the folder's, all */
	int nrows;
	int *shown;           /* those shown (what's typed in them), by index */
	int nshown;
	int picked;           /* among those shown (-1: none) */
	int top;              /* the first shown, scrolled */
	char typed[512];      /* opening: what's looked for; saving: the name */
	int hidden;           /* hidden files shown */
	int sure;             /* saving over a file: asked once, Enter again's yes */
	char places[24][1024];
	char place_names[24][96];
	int place_drive[24];  /* (a drive's, plugged in or on the network: drawn as one) */
	int nplaces;
	char said[256];       /* a word at the foot: "Can't open that folder" */
	int text_was_on;
	int at;               /* saving: where in the name what's typed goes, in bytes (-1: its end) */
	int anchor;           /* saving: the other end of what's chosen in the name (-1, or at: nothing) */
	double scroll;        /* saving: how far the name's moved left, so the caret shows in a long one */
	int name_drag;        /* saving: the mouse choosing in the name, its button held */
} fs;

/* (saving) where what's typed goes: a place in the name */
static size_t files_at(void)
{
	size_t n = strlen(fs.typed);
	return fs.at < 0 || (size_t)fs.at > n ? n : (size_t)fs.at;
}

/* (saving) how much of the name comes before its extension: "untitled" of
 * "untitled.txt"; all of one with none, or a hidden one's (".bashrc") */
static size_t files_stem(const char *name)
{
	const char *dot = strrchr(name, '.');
	return dot && dot > name ? (size_t)(dot - name) : strlen(name);
}

/* (saving) what's chosen in the name, a to b: whether there's any */
static int files_sel(size_t *a, size_t *b)
{
	size_t at = files_at(), n = strlen(fs.typed);
	size_t an = fs.anchor < 0 || (size_t)fs.anchor > n ? at : (size_t)fs.anchor;
	*a = at < an ? at : an;
	*b = at < an ? an : at;
	return *a < *b;
}

/* (saving) a name given: its caret at the end, or all before its
 * extension chosen (as it's suggested: typing takes its place) */
static void files_name_set(const char *name, int choose_stem)
{
	snprintf(fs.typed, sizeof fs.typed, "%s", name);
	fs.at = choose_stem ? (int)files_stem(fs.typed) : (int)strlen(fs.typed);
	fs.anchor = choose_stem && fs.at > 0 ? 0 : -1;
}

/* (saving) what's chosen taken out of the name */
static void files_cut_sel(void)
{
	size_t a, b;
	if (files_sel(&a, &b))
		memmove(fs.typed + a, fs.typed + b, strlen(fs.typed + b) + 1);
	if (fs.anchor >= 0 || a < b)
		fs.at = (int)a;
	fs.anchor = -1;
}

/* (saving) text put in the name at the caret, in place of what's chosen */
static void files_name_insert(const char *text)
{
	files_cut_sel();
	size_t at = files_at(), n = strlen(fs.typed), add = strlen(text);
	if (n + add >= sizeof fs.typed)
		return;
	memmove(fs.typed + at + add, fs.typed + at, n - at + 1);
	memcpy(fs.typed + at, text, add);
	fs.at = (int)(at + add);
}

/* (saving) the place in the name a letter before or after at */
static size_t files_step(size_t at, int forward)
{
	size_t n = strlen(fs.typed);
	if (forward) {
		if (at < n)
			at++;
		while (at < n && ((unsigned char)fs.typed[at] & 0xC0) == 0x80)
			at++;
	} else {
		if (at > 0)
			at--;
		while (at > 0 && ((unsigned char)fs.typed[at] & 0xC0) == 0x80)
			at--;
	}
	return at;
}

static char last_folder[4096];   /* (where the last one was: the next starts there) */

static int files_by_name(const void *a, const void *b)
{
	const FileRow *x = a, *y = b;
	if (x->dir != y->dir)
		return y->dir - x->dir;
	return strcasecmp(x->name, y->name);
}

static void files_free_rows(void)
{
	for (int i = 0; i < fs.nrows; i++)
		free(fs.rows[i].name);
	free(fs.rows);
	free(fs.shown);
	fs.rows = NULL;
	fs.shown = NULL;
	fs.nrows = fs.nshown = 0;
}

/* a name has what's typed, any case */
static int files_has(const char *name, const char *want)
{
	if (!*want)
		return 1;
	size_t n = strlen(want);
	for (const char *p = name; *p; p++)
		if (strncasecmp(p, want, n) == 0)
			return 1;
	return 0;
}

/* those shown again: what's typed looked for (opening), hidden ones or not */
static void files_filter(void)
{
	fs.nshown = 0;
	int looking = !fs.saving && fs.typed[0] && fs.typed[0] != '/' && fs.typed[0] != '~';
	for (int i = 0; i < fs.nrows; i++) {
		if (!fs.hidden && fs.rows[i].name[0] == '.')
			continue;
		if (looking && !files_has(fs.rows[i].name, fs.typed))
			continue;
		fs.shown[fs.nshown++] = i;
	}
	if (fs.picked >= fs.nshown)
		fs.picked = fs.nshown - 1;
	if (looking && fs.nshown > 0 && fs.picked < 0)
		fs.picked = 0;
	if (fs.top > fs.picked && fs.picked >= 0)
		fs.top = fs.picked;
	if (fs.top >= fs.nshown)
		fs.top = fs.nshown > 0 ? fs.nshown - 1 : 0;
}

/* a folder read: false if it can't be */
static int files_read(const char *folder)
{
	DIR *d = opendir(folder);
	if (!d) {
		snprintf(fs.said, sizeof fs.said, "Can't open %s", folder);
		return 0;
	}
	files_free_rows();
	snprintf(fs.folder, sizeof fs.folder, "%s", folder);
	size_t n = strlen(fs.folder);
	if (n > 1 && fs.folder[n - 1] == '/')
		fs.folder[n - 1] = '\0';
	int room = 64;
	fs.rows = malloc(sizeof *fs.rows * (size_t)room);
	struct dirent *e;
	while ((e = readdir(d))) {
		if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
			continue;
		if (fs.nrows == room) {
			room *= 2;
			fs.rows = realloc(fs.rows, sizeof *fs.rows * (size_t)room);
		}
		char path[8192];
		snprintf(path, sizeof path, "%s/%s", strcmp(fs.folder, "/") == 0 ? "" : fs.folder, e->d_name);
		struct stat st;
		FileRow *r = &fs.rows[fs.nrows++];
		r->name = strdup(e->d_name);
		r->dir = stat(path, &st) == 0 && S_ISDIR(st.st_mode);
		r->size = r->dir ? 0 : (long long)st.st_size;
		r->when = st.st_mtime;
	}
	closedir(d);
	qsort(fs.rows, (size_t)fs.nrows, sizeof *fs.rows, files_by_name);
	fs.shown = malloc(sizeof *fs.shown * (size_t)(fs.nrows + 1));
	fs.picked = -1;
	fs.top = 0;
	fs.sure = 0;
	fs.said[0] = '\0';
	if (!fs.saving)
		fs.typed[0] = '\0';
	files_filter();
	snprintf(last_folder, sizeof last_folder, "%s", fs.folder);
	return 1;
}

static void files_add_place(const char *name, const char *path)
{
	struct stat st;
	if (fs.nplaces >= 24 || stat(path, &st) != 0 || !S_ISDIR(st.st_mode))
		return;
	for (int i = 0; i < fs.nplaces; i++)
		if (strcmp(fs.places[i], path) == 0)
			return;
	snprintf(fs.place_names[fs.nplaces], sizeof fs.place_names[0], "%s", name);
	snprintf(fs.places[fs.nplaces], sizeof fs.places[0], "%s", path);
	fs.place_drive[fs.nplaces] = 0;
	fs.nplaces++;
}

/* (a network file system's type: NFS, SMB, SSHFS, WebDAV, rclone...) */
static int files_network_type(const char *t)
{
	const char *net[] = { "nfs", "nfs4", "cifs", "smb3", "smbfs", "fuse.sshfs", "sshfs", "davfs", "fuse.rclone", "9p", "afs", "ceph", "glusterfs" };
	for (size_t i = 0; i < sizeof net / sizeof *net; i++)
		if (strcmp(t, net[i]) == 0)
			return 1;
	return 0;
}

/* (/proc/mounts' spaces and the like, written \040: as they are) */
static void files_unescape(char *s)
{
	char *o = s;
	for (char *c = s; *c; c++) {
		if (c[0] == '\\' && c[1] >= '0' && c[1] <= '7' && c[2] >= '0' && c[2] <= '7' && c[3] >= '0' && c[3] <= '7') {
			*o++ = (char)((c[1] - '0') * 64 + (c[2] - '0') * 8 + (c[3] - '0'));
			c += 3;
		} else
			*o++ = *c;
	}
	*o = 0;
}

/* where a share's from: "nas" for //nas/Shared, nas:/export, me@nas:/home */
static void files_host_of(const char *source, char *out, size_t size)
{
	const char *s = source;
	if (s[0] == '/' && s[1] == '/')
		s += 2;
	const char *at = strchr(s, '@');
	if (at && (!strchr(s, '/') || at < strchr(s, '/')))
		s = at + 1;
	size_t n = strcspn(s, "/:");
	snprintf(out, size, "%.*s", (int)n, s);
}

/* the network drives mounted now, as CabRider shows them ("Shared on nas"):
 * the system's (fstab's, mounted), and those the desktop's connected to
 * (GVFS's, in $XDG_RUNTIME_DIR/gvfs: CabRider's own), each that can be
 * opened */
static void files_network_places(void)
{
	FILE *m = fopen("/proc/mounts", "r");
	char line[4096];
	while (m && fgets(line, sizeof line, m)) {
		char src[1024], dir[1024], type[64];
		if (sscanf(line, "%1023s %1023s %63s", src, dir, type) != 3 || !files_network_type(type))
			continue;
		files_unescape(src);
		files_unescape(dir);
		if (access(dir, R_OK | X_OK) != 0)
			continue;
		const char *base = strrchr(dir, '/');
		base = base && base[1] ? base + 1 : dir;
		char host[256], name[96];
		files_host_of(src, host, sizeof host);
		if (host[0])
			snprintf(name, sizeof name, "%.40s on %.40s", base, host);
		else
			snprintf(name, sizeof name, "%.90s", base);
		int was = fs.nplaces;
		files_add_place(name, dir);
		if (fs.nplaces > was)
			fs.place_drive[was] = 1;
	}
	if (m)
		fclose(m);
	const char *run = getenv("XDG_RUNTIME_DIR");
	char gvfs[1024];
	snprintf(gvfs, sizeof gvfs, "%s/gvfs", run && *run ? run : "/nonexistent");
	DIR *d = opendir(gvfs);
	struct dirent *e;
	while (d && (e = readdir(d))) {
		if (e->d_name[0] == '.')
			continue;
		/* (smb-share:server=nas,share=pool: "pool on nas"; sftp:host=box,user=me: "box") */
		char server[128] = "", share[128] = "", name[96];
		const char *v;
		if ((v = strstr(e->d_name, "server=")) || (v = strstr(e->d_name, "host=")))
			snprintf(server, sizeof server, "%.*s", (int)strcspn(strchr(v, '=') + 1, ","), strchr(v, '=') + 1);
		if ((v = strstr(e->d_name, "share=")))
			snprintf(share, sizeof share, "%.*s", (int)strcspn(v + 6, ","), v + 6);
		if (share[0] && server[0])
			snprintf(name, sizeof name, "%.40s on %.40s", share, server);
		else
			snprintf(name, sizeof name, "%.90s", server[0] ? server : e->d_name);
		char path[1400];
		snprintf(path, sizeof path, "%.1000s/%.255s", gvfs, e->d_name);
		int was = fs.nplaces;
		files_add_place(name, path);
		if (fs.nplaces > was)
			fs.place_drive[was] = 1;
	}
	if (d)
		closedir(d);
}

/* home, its usual folders, the drives plugged in, the network drives
 * connected to, the whole computer */
static void files_find_places(void)
{
	fs.nplaces = 0;
	const char *home = getenv("HOME");
	char p[1024];
	if (home && *home) {
		files_add_place("Home", home);
		const char *usual[] = { "Desktop", "Documents", "Downloads", "Music", "Pictures", "Videos" };
		for (int i = 0; i < 6; i++) {
			snprintf(p, sizeof p, "%s/%s", home, usual[i]);
			files_add_place(usual[i], p);
		}
	}
	const char *user = getenv("USER");
	const char *media[] = { "/run/media", "/media" };
	for (int m = 0; m < 2 && user && *user; m++) {
		snprintf(p, sizeof p, "%s/%s", media[m], user);
		DIR *d = opendir(p);
		if (!d)
			continue;
		struct dirent *e;
		while ((e = readdir(d)))
			if (e->d_name[0] != '.') {
				char drive[1024];
				snprintf(drive, sizeof drive, "%.700s/%.255s", p, e->d_name);
				int was = fs.nplaces;
				files_add_place(e->d_name, drive);
				if (fs.nplaces > was)
					fs.place_drive[was] = 1;
			}
		closedir(d);
	}
	files_network_places();
	files_add_place("Computer", "/");
}

static void files_open(int64_t win, int saving, const char *suggested, Handler h)
{
	Item *w = item(win, K_WINDOW);
	memset(&fs.typed, 0, sizeof fs.typed);
	fs.win = win;
	fs.saving = saving;
	fs.h = h;
	fs.hidden = 0;
	files_find_places();
	const char *home = getenv("HOME");
	char start[4096];
	snprintf(start, sizeof start, "%s", last_folder[0] ? last_folder : home && *home ? home : "/");
	if (saving && suggested && *suggested) {
		/* (a path suggested: its folder, and its name) */
		const char *slash = strrchr(suggested, '/');
		if (slash && suggested[0] == '/') {
			snprintf(start, sizeof start, "%.*s", (int)(slash - suggested > 0 ? slash - suggested : 1), suggested);
			snprintf(fs.typed, sizeof fs.typed, "%s", slash + 1);
		} else {
			snprintf(fs.typed, sizeof fs.typed, "%s", suggested);
		}
		char was[512];
		snprintf(was, sizeof was, "%s", fs.typed);
		files_name_set(was, 1);
	} else {
		fs.at = -1;
		fs.anchor = -1;
	}
	fs.scroll = 0;
	fs.name_drag = 0;
	if (!files_read(start) && !files_read(home && *home ? home : "/"))
		files_read("/");
	w->dialog = D_FILES;
	w->dirty = 1;
	fs.text_was_on = w->sw && SDL_TextInputActive(w->sw);
	if (w->sw && !fs.text_was_on)
		SDL_StartTextInput(w->sw);
}

static void files_close(void)
{
	if (!fs.win || !window_alive(fs.win))
		return;
	Item *w = &items[fs.win - 1];
	w->dialog = 0;
	w->dirty = 1;
	if (w->sw && !fs.text_was_on && !w->texted.fn)
		SDL_StopTextInput(w->sw);
	files_free_rows();
	fs.win = 0;
}

/* Path chosen: the program told */
static void files_choose(const char *path)
{
	int64_t win = fs.win;
	Handler h = fs.h;
	files_close();
	set_chosen(win, path);
	call(h, win);
}

static void files_path_of(int shown, char *out, size_t n)
{
	snprintf(out, n, "%s/%s", strcmp(fs.folder, "/") == 0 ? "" : fs.folder, fs.rows[fs.shown[shown]].name);
}

static void files_up(void)
{
	char up[4096];
	snprintf(up, sizeof up, "%s", fs.folder);
	char *slash = strrchr(up, '/');
	if (!slash)
		return;
	char was[512];
	snprintf(was, sizeof was, "%s", slash + 1);
	if (slash == up)
		slash[1] = '\0';
	else
		*slash = '\0';
	if (strcmp(up, fs.folder) != 0 && files_read(up)) {
		/* (the folder come out of, picked) */
		for (int i = 0; i < fs.nshown; i++)
			if (strcmp(fs.rows[fs.shown[i]].name, was) == 0)
				fs.picked = i;
	}
}

/* "~/notes", "/etc": a path typed, from home if it starts with ~ */
static void files_typed_path(char *out, size_t n)
{
	const char *home = getenv("HOME");
	if (fs.typed[0] == '~')
		snprintf(out, n, "%.3000s%.511s", home ? home : "", fs.typed + 1);
	else if (fs.typed[0] == '/')
		snprintf(out, n, "%s", fs.typed);
	else
		snprintf(out, n, "%s/%s", strcmp(fs.folder, "/") == 0 ? "" : fs.folder, fs.typed);
}

/* Enter, or the Open (Save) button */
static void files_go(void)
{
	char path[8192];
	struct stat st;
	if (fs.typed[0] == '/' || fs.typed[0] == '~' || (fs.saving && fs.typed[0])) {
		files_typed_path(path, sizeof path);
		if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
			if (files_read(path) && fs.saving)
				fs.typed[0] = '\0';
			return;
		}
		if (!fs.saving && stat(path, &st) != 0) {
			snprintf(fs.said, sizeof fs.said, "There's nothing at %.200s", path);
			return;
		}
		if (fs.saving && stat(path, &st) == 0 && !fs.sure) {
			fs.sure = 1;
			snprintf(fs.said, sizeof fs.said, "%s is there already: Save again to put this in its place", fs.typed);
			return;
		}
		files_choose(path);
		return;
	}
	if (fs.picked < 0 || fs.picked >= fs.nshown)
		return;
	files_path_of(fs.picked, path, sizeof path);
	if (fs.rows[fs.shown[fs.picked]].dir) {
		files_read(path);
		return;
	}
	if (!fs.saving)
		files_choose(path);
}

/* ---- where things are */

typedef struct {
	double x, y, w, h;           /* the sheet */
	double side_w, top_h, foot_h, row_h;
	double list_x, list_y, list_w, list_h;
	double ok_x, cancel_x, btn_y, btn_w;
} FilesLayout;

static FilesLayout files_layout(int64_t win)
{
	FilesLayout l;
	int ww, wh;
	SDL_GetWindowSize(items[win - 1].sw, &ww, &wh);
	double most_w = 920, most_h = 620;
	l.w = ww - 24 < most_w ? ww - 24 : most_w;
	l.h = wh - 24 < most_h ? wh - 24 : most_h;
	if (l.w < 200)
		l.w = ww;
	if (l.h < 200)
		l.h = wh;
	l.x = (ww - l.w) / 2;
	l.y = (wh - l.h) / 2;
	l.side_w = l.w < 560 ? 0 : 180;
	l.top_h = 52;
	l.foot_h = 60;
	l.row_h = 30;
	l.list_x = l.x + l.side_w;
	l.list_y = l.y + l.top_h;
	l.list_w = l.w - l.side_w;
	l.list_h = l.h - l.top_h - l.foot_h;
	l.btn_w = 100;
	l.btn_y = l.y + l.h - l.foot_h + (l.foot_h - FIELD_H) / 2;
	l.ok_x = l.x + l.w - 14 - l.btn_w;
	l.cancel_x = l.ok_x - 8 - l.btn_w;
	return l;
}

/* (saving) the name's box along the foot: its left and its width */
static void files_name_box(FilesLayout *l, double *ex, double *ew)
{
	*ex = l->x + 18 + tw("Name") + 12;
	*ew = l->cancel_x - 16 - *ex;
	if (fs.said[0])
		*ew = *ew / 2;
}

/* (saving) the place in the name nearest x, in the window */
static size_t files_name_hit(FilesLayout *l, double x)
{
	double ex, ew;
	files_name_box(l, &ex, &ew);
	double want = x - (ex + 10 - fs.scroll), best_d = 1e9;
	size_t n = strlen(fs.typed), best = 0;
	char before[512];
	for (size_t i = 0;; i = files_step(i, 1)) {
		if (i == 0 || i == n || ((unsigned char)fs.typed[i] & 0xC0) != 0x80) {
			snprintf(before, sizeof before, "%.*s", (int)i, fs.typed);
			double d = fabs(tw(before) - want);
			if (d < best_d) {
				best_d = d;
				best = i;
			}
		}
		if (i >= n)
			break;
	}
	return best;
}

static int files_rows_fit(FilesLayout *l) { int n = (int)((l->list_h - 8) / l->row_h); return n < 1 ? 1 : n; }

static void files_keep_in_view(FilesLayout *l)
{
	int fit = files_rows_fit(l);
	if (fs.picked >= 0 && fs.picked < fs.top)
		fs.top = fs.picked;
	if (fs.picked >= fs.top + fit)
		fs.top = fs.picked - fit + 1;
	if (fs.top < 0)
		fs.top = 0;
}

/* a folder, or a file, drawn small */
static void files_icon(double x, double y, int dir, SDL_FColor ink)
{
	if (dir) {
		fill_round(x, y + 1, 8, 4, 1.5, ink);
		fill_round(x, y + 3, 16, 11, 2, ink);
	} else {
		SDL_FColor c = ink;
		outline(x + 2, y, 12, 15, 2, c, 1.5);
		fill_rect(x + 5, y + 5, 6, 1.2, c);
		fill_rect(x + 5, y + 8, 6, 1.2, c);
	}
}

/* a drive: a box, its light */
static void files_drive_icon(double x, double y, SDL_FColor ink)
{
	outline(x, y + 3, 16, 10, 2.5, ink, 1.5);
	fill_rect(x + 3, y + 7, 7, 1.5, ink);
	fill_round(x + 11.5, y + 6.5, 2.5, 2.5, 1.25, ink);
}

static void files_size_text(long long n, char *out, size_t room)
{
	if (n < 1000)
		snprintf(out, room, "%lld bytes", n);
	else if (n < 1000000)
		snprintf(out, room, "%.0f kB", n / 1000.0);
	else if (n < 1000000000)
		snprintf(out, room, "%.1f MB", n / 1000000.0);
	else
		snprintf(out, room, "%.1f GB", n / 1000000000.0);
}

static void files_draw(int64_t win)
{
	Item *wi = &items[win - 1];
	int ww, wh;
	SDL_GetWindowSize(wi->sw, &ww, &wh);
	fill_rect(0, 0, ww, wh, (SDL_FColor){ 0, 0, 0, dark ? 0.45f : 0.30f });
	FilesLayout l = files_layout(win);
	files_keep_in_view(&l);
	double cr = look_value("card_radius")->number;
	SDL_FColor card = look_fcolor("card"), field = look_fcolor("field"), sub = look_fcolor("subtext");
	if (cr > 0)
		fill_round(l.x - 2, l.y + 2, l.w + 4, l.h + 4, cr + 2, C_SHADOW);
	boxed(l.x, l.y, l.w, l.h, cr, C_BORDER, card, 1);
	/* the top: what it's for, the folder, what's typed */
	const char *what = fs.saving ? "Save as" : "Open";
	draw_text(uifont(), UI_SIZE + 2, l.x + 18, l.y + (l.top_h - lh()) / 2, what, C_TEXT);
	double fx = l.x + 18 + text_width(uifont(), UI_SIZE + 2, what) + 16;
	double find_w = fs.saving ? 0 : (l.w < 560 ? 150 : 230);
	double path_w = l.x + l.w - 14 - find_w - 10 - fx;
	/* (the folder, the end of it if it's long) */
	const char *shown_path = fs.folder;
	while (strlen(shown_path) > 1 && tw(shown_path) > path_w) {
		const char *next = strchr(shown_path + 1, '/');
		if (!next)
			break;
		shown_path = next;
	}
	draw_text(uifont(), UI_SIZE, fx, l.y + (l.top_h - lh()) / 2, shown_path, sub);
	if (!fs.saving) {
		double sx = l.x + l.w - 14 - find_w, sy = l.y + (l.top_h - FIELD_H) / 2;
		boxed(sx, sy, find_w, FIELD_H, look_radius, fs.typed[0] ? C_ACCENT : C_BORDER, field, 1);
		draw_text(uifont(), UI_SIZE, sx + 10, sy + (FIELD_H - lh()) / 2, fs.typed[0] ? fs.typed : "Type to find",
			  fs.typed[0] ? C_TEXT : sub);
	}
	fill_rect(l.x + 1, l.y + l.top_h - 1, l.w - 2, 1, C_BORDER);
	/* the places */
	if (l.side_w > 0) {
		fill_rect(l.x + l.side_w - 1, l.list_y, 1, l.list_h, C_BORDER);
		for (int i = 0; i < fs.nplaces; i++) {
			double py = l.list_y + 8 + i * 32;
			if (py + 32 > l.list_y + l.list_h)
				break;
			int here = strcmp(fs.places[i], fs.folder) == 0;
			if (here)
				fill_round(l.x + 8, py, l.side_w - 16, 30, look_radius, C_BUTTON);
			if (fs.place_drive[i])
				files_drive_icon(l.x + 18, py + 7, here ? C_ACCENT : sub);
			else
				files_icon(l.x + 18, py + 7, 1, here ? C_ACCENT : sub);
			/* (a long name cut to fit, with "…") */
			char name[100];
			snprintf(name, sizeof name, "%s", fs.place_names[i]);
			double room = l.side_w - 44 - 12;
			size_t n = strlen(name);
			while (n > 1 && text_width(uifont(), UI_SIZE, name) > room) {
				do
					n--;
				while (n > 0 && ((unsigned char)name[n] & 0xC0) == 0x80);
				snprintf(name + n, sizeof name - n, "…");
			}
			draw_text(uifont(), UI_SIZE, l.x + 44, py + (30 - lh()) / 2, name, C_TEXT);
		}
	}
	/* the folder's files */
	int fit = files_rows_fit(&l);
	if (fs.nshown == 0)
		draw_text(uifont(), UI_SIZE, l.list_x + 20, l.list_y + 16, fs.typed[0] && !fs.saving ? "Nothing has that in its name" : "Nothing here", sub);
	for (int i = fs.top; i < fs.nshown && i < fs.top + fit; i++) {
		FileRow *r = &fs.rows[fs.shown[i]];
		double ry = l.list_y + 4 + (i - fs.top) * l.row_h;
		int on = i == fs.picked;
		if (on)
			fill_round(l.list_x + 8, ry, l.list_w - 16, l.row_h - 2, look_radius, C_ACCENT);
		SDL_FColor ink = on ? C_ON_ACCENT : C_TEXT;
		files_icon(l.list_x + 18, ry + 7, r->dir, on ? C_ON_ACCENT : r->dir ? C_ACCENT : sub);
		draw_text(uifont(), UI_SIZE, l.list_x + 44, ry + (l.row_h - 2 - lh()) / 2, r->name, ink);
		if (!r->dir && l.list_w > 420) {
			char size[32];
			files_size_text(r->size, size, sizeof size);
			draw_text(uifont(), UI_SIZE - 1, l.list_x + l.list_w - 24 - text_width(uifont(), UI_SIZE - 1, size),
				  ry + (l.row_h - 2 - lh()) / 2, size, on ? C_ON_ACCENT : sub);
		}
	}
	if (fs.nshown > fit) {
		/* (where in the folder it is) */
		double track = l.list_h - 16, bar = track * fit / fs.nshown;
		double by = l.list_y + 8 + (track - bar) * fs.top / (fs.nshown - fit);
		fill_round(l.list_x + l.list_w - 8, by, 4, bar, 2, C_TRACK);
	}
	/* the foot: the name (saving), what's said, the buttons */
	double foot_y = l.y + l.h - l.foot_h;
	fill_rect(l.x + 1, foot_y, l.w - 2, 1, C_BORDER);
	double nx = l.x + 18;
	if (fs.saving) {
		draw_text(uifont(), UI_SIZE, nx, l.btn_y + (FIELD_H - lh()) / 2, "Name", sub);
		double ex, ew;
		files_name_box(&l, &ex, &ew);
		boxed(ex, l.btn_y, ew, FIELD_H, look_radius, C_ACCENT, field, 2);
		/* (moved left, so the caret shows in a long name; back once it fits) */
		char before[512];
		snprintf(before, sizeof before, "%.*s", (int)files_at(), fs.typed);
		double cx = tw(before), whole = tw(fs.typed), inner = ew - 22;
		if (cx - fs.scroll > inner)
			fs.scroll = cx - inner;
		if (cx < fs.scroll)
			fs.scroll = cx;
		if (whole - fs.scroll < inner)
			fs.scroll = whole - inner;
		if (fs.scroll < 0)
			fs.scroll = 0;
		double tx = ex + 10 - fs.scroll, ty = l.btn_y + (FIELD_H - lh()) / 2;
		clip((int)ex + 3, (int)l.btn_y + 2, (int)ew - 6, FIELD_H - 4);
		draw_text(uifont(), UI_SIZE, tx, ty, fs.typed, C_TEXT);
		size_t a, b;
		if (files_sel(&a, &b)) {
			/* (what's chosen: typing takes its place) */
			char pre[512], mid[512];
			snprintf(pre, sizeof pre, "%.*s", (int)a, fs.typed);
			snprintf(mid, sizeof mid, "%.*s", (int)(b - a), fs.typed + a);
			double sx = tx + tw(pre), sw = tw(mid);
			fill_round(sx - 1, l.btn_y + 6, sw + 2, FIELD_H - 12, 3, C_ACCENT);
			draw_text(uifont(), UI_SIZE, sx, ty, mid, C_ON_ACCENT);
		} else {
			fill_rect(tx + cx, l.btn_y + 8, 1.5, FIELD_H - 16, C_TEXT);
		}
		unclip();
		nx = ex + ew + 12;
	}
	if (fs.said[0])
		draw_text(uifont(), UI_SIZE - 1, nx, l.btn_y + (FIELD_H - lh()) / 2, fs.said, look_fcolor(fs.sure ? "needs_you" : "danger"));
	else if (!fs.saving && fs.picked >= 0 && fs.picked < fs.nshown)
		draw_text(uifont(), UI_SIZE - 1, nx, l.btn_y + (FIELD_H - lh()) / 2, fs.rows[fs.shown[fs.picked]].name, sub);
	boxed(l.cancel_x, l.btn_y, l.btn_w, FIELD_H, look_radius, C_BORDER, C_BUTTON, 1);
	draw_text(uifont(), UI_SIZE, l.cancel_x + (l.btn_w - tw("Cancel")) / 2, l.btn_y + (FIELD_H - lh()) / 2, "Cancel", C_TEXT);
	const char *ok = fs.saving ? "Save" : "Open";
	boxed(l.ok_x, l.btn_y, l.btn_w, FIELD_H, look_radius, C_ACCENT, C_ACCENT, 1);
	draw_text(uifont(), UI_SIZE, l.ok_x + (l.btn_w - tw(ok)) / 2, l.btn_y + (FIELD_H - lh()) / 2, ok, C_ON_ACCENT);
}

/* ---- what's done in it */

static void files_click(int64_t win, double mx, double my, int clicks_now)
{
	FilesLayout l = files_layout(win);
	if (fs.saving && my >= l.btn_y && my < l.btn_y + FIELD_H) {
		double ex, ew;
		files_name_box(&l, &ex, &ew);
		if (mx >= ex && mx < ex + ew) {
			/* (the caret where it's clicked; Shift: what's chosen to there; a
			 * double click: all before the extension, a triple: all of it) */
			size_t at = files_name_hit(&l, mx);
			if (clicks_now >= 3) {
				fs.anchor = 0;
				fs.at = (int)strlen(fs.typed);
			} else if (clicks_now == 2) {
				fs.anchor = 0;
				fs.at = (int)files_stem(fs.typed);
			} else {
				if (!(SDL_GetModState() & SDL_KMOD_SHIFT))
					fs.anchor = (int)at;
				else if (fs.anchor < 0)
					fs.anchor = (int)files_at();
				fs.at = (int)at;
				fs.name_drag = 1;
			}
			return;
		}
	}
	if (my >= l.btn_y && my < l.btn_y + FIELD_H) {
		if (mx >= l.cancel_x && mx < l.cancel_x + l.btn_w) {
			files_close();
			return;
		}
		if (mx >= l.ok_x && mx < l.ok_x + l.btn_w) {
			files_go();
			return;
		}
	}
	if (l.side_w > 0 && mx >= l.x && mx < l.x + l.side_w && my >= l.list_y && my < l.list_y + l.list_h) {
		int i = (int)((my - l.list_y - 8) / 32);
		if (i >= 0 && i < fs.nplaces)
			files_read(fs.places[i]);
		return;
	}
	if (mx >= l.list_x && mx < l.list_x + l.list_w && my >= l.list_y && my < l.list_y + l.list_h) {
		int i = fs.top + (int)((my - l.list_y - 4) / l.row_h);
		if (i < 0 || i >= fs.nshown)
			return;
		fs.picked = i;
		fs.sure = 0;
		fs.said[0] = '\0';
		FileRow *r = &fs.rows[fs.shown[i]];
		if (fs.saving && !r->dir)
			files_name_set(r->name, 0);
		if (clicks_now >= 2) {
			char path[8192];
			files_path_of(i, path, sizeof path);
			if (r->dir)
				files_read(path);
			else if (fs.saving)
				files_go();
			else
				files_choose(path);
		}
	}
}

/* the mouse moved, its button held: choosing in the name */
static void files_drag(int64_t win, double mx)
{
	if (!fs.saving || !fs.name_drag)
		return;
	FilesLayout l = files_layout(win);
	fs.at = (int)files_name_hit(&l, mx);
}

static void files_wheel(double dy)
{
	fs.top -= (int)(dy * 3);
	if (fs.top > fs.nshown - 1)
		fs.top = fs.nshown - 1;
	if (fs.top < 0)
		fs.top = 0;
}

static void files_key(int64_t win, SDL_Keycode k, SDL_Keymod mods)
{
	FilesLayout l = files_layout(win);
	int fit = files_rows_fit(&l);
	if (k == SDLK_ESCAPE) {
		if (!fs.saving && fs.typed[0]) {
			fs.typed[0] = '\0';
			files_filter();
		} else {
			files_close();
		}
	} else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
		files_go();
	} else if (fs.saving && (k == SDLK_HOME || k == SDLK_END || k == SDLK_LEFT || k == SDLK_RIGHT) &&
		   !(mods & SDL_KMOD_ALT)) {
		/* (the caret in the name; Shift: choosing as it goes) */
		size_t at = files_at(), a, b;
		int had = files_sel(&a, &b);
		if (mods & SDL_KMOD_SHIFT) {
			if (fs.anchor < 0)
				fs.anchor = (int)at;
		} else {
			fs.anchor = -1;
		}
		if (k == SDLK_HOME)
			at = 0;
		else if (k == SDLK_END)
			at = strlen(fs.typed);
		else if (had && !(mods & SDL_KMOD_SHIFT))
			at = k == SDLK_LEFT ? a : b;
		else
			at = files_step(at, k == SDLK_RIGHT);
		fs.at = (int)at;
	} else if (fs.saving && (mods & SDL_KMOD_CTRL) && k == SDLK_A) {
		fs.anchor = 0;
		fs.at = (int)strlen(fs.typed);
	} else if (fs.saving && (mods & SDL_KMOD_CTRL) && (k == SDLK_C || k == SDLK_X)) {
		size_t a, b;
		if (files_sel(&a, &b)) {
			char mid[512];
			snprintf(mid, sizeof mid, "%.*s", (int)(b - a), fs.typed + a);
			SDL_SetClipboardText(mid);
			if (k == SDLK_X) {
				files_cut_sel();
				fs.sure = 0;
				fs.said[0] = '\0';
			}
		}
	} else if (fs.saving && (mods & SDL_KMOD_CTRL) && k == SDLK_V) {
		char *t = SDL_HasClipboardText() ? SDL_GetClipboardText() : NULL;
		if (t) {
			/* (one line of it: a name has no line ends) */
			char *e = strpbrk(t, "\r\n");
			if (e)
				*e = '\0';
			files_name_insert(t);
			SDL_free(t);
			fs.sure = 0;
			fs.said[0] = '\0';
		}
	} else if (fs.saving && k == SDLK_DELETE) {
		size_t a, b;
		if (!files_sel(&a, &b)) {
			fs.anchor = (int)files_step(files_at(), 1);
		}
		files_cut_sel();
		fs.sure = 0;
		fs.said[0] = '\0';
	} else if (k == SDLK_DOWN || k == SDLK_UP || k == SDLK_PAGEDOWN || k == SDLK_PAGEUP || k == SDLK_HOME ||
		   k == SDLK_END) {
		int step = k == SDLK_DOWN ? 1 : k == SDLK_UP ? -1 : k == SDLK_PAGEDOWN ? fit : k == SDLK_PAGEUP ? -fit : 0;
		fs.picked = k == SDLK_HOME ? 0 : k == SDLK_END ? fs.nshown - 1 : fs.picked + step;
		if (fs.picked < 0)
			fs.picked = 0;
		if (fs.picked >= fs.nshown)
			fs.picked = fs.nshown - 1;
		if (fs.saving && fs.picked >= 0 && !fs.rows[fs.shown[fs.picked]].dir) {
			files_name_set(fs.rows[fs.shown[fs.picked]].name, 0);
		}
		fs.sure = 0;
	} else if (k == SDLK_BACKSPACE && fs.saving && fs.typed[0]) {
		/* (what's chosen, or the letter before the caret) */
		size_t a, b;
		if (!files_sel(&a, &b))
			fs.anchor = (int)files_step(files_at(), 0);
		files_cut_sel();
		fs.sure = 0;
		fs.said[0] = '\0';
	} else if (k == SDLK_BACKSPACE) {
		size_t n = strlen(fs.typed);
		if (n == 0) {
			files_up();
		} else {
			/* (a whole letter, of however many bytes) */
			while (n > 0 && ((unsigned char)fs.typed[n - 1] & 0xC0) == 0x80)
				n--;
			fs.typed[n > 0 ? n - 1 : 0] = '\0';
			fs.sure = 0;
			fs.said[0] = '\0';
			files_filter();
		}
	} else if (k == SDLK_LEFT && (mods & SDL_KMOD_ALT)) {
		files_up();
	} else if (k == SDLK_H && (mods & SDL_KMOD_CTRL)) {
		fs.hidden = !fs.hidden;
		files_filter();
	}
}

static void files_text(const char *text)
{
	if (fs.saving) {
		/* (at the caret, in place of what's chosen) */
		files_name_insert(text);
		fs.sure = 0;
		fs.said[0] = '\0';
		files_filter();
		return;
	}
	size_t n = strlen(fs.typed);
	snprintf(fs.typed + n, sizeof fs.typed - n, "%s", text);
	fs.sure = 0;
	fs.said[0] = '\0';
	files_filter();
}
