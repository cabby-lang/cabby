/* gui_print.h -- printing a file, asked over the window that asks (as the
 * file dialog is): ask_print. The printers (CUPS's, as lpstat says them),
 * the default one first chosen; how many copies; all the pages or some;
 * on both sides; in black and white; sideways. Print sends it to lp, and
 * the program's told the job's name ("Office-12"); Cancel, or Escape,
 * nothing. With no printer there, it says so, and Print does nothing.
 * Included by gui.c, after gui_files.h, whose drawing it shares.
 *
 * The keys: Up and Down, the printer; + and -, copies; Enter, print;
 * Escape, cancel; typing, the pages (as "1-3, 7"), which chooses Some. */

enum { D_PRINT = 12 };

static struct {
	int64_t win;
	Handler h;
	char path[4096];
	char title[256];
	char printers[24][128];
	int nprinters;
	int picked;
	int copies;
	int some;              /* some pages, not all */
	char pages[128];
	int two_sided, gray, landscape;
	char said[256];
	int text_was_on;
} pr;

/* what a program prints, its lines into out (NULL: it couldn't be run) */
static int print_run(const char *cmd, char *out, size_t room)
{
	FILE *p = popen(cmd, "r");
	if (!p)
		return 0;
	size_t n = fread(out, 1, room - 1, p);
	out[n] = '\0';
	return pclose(p) == 0;
}

/* the printers (lpstat -e), the default one (lpstat -d) first picked */
static void print_find_printers(void)
{
	pr.nprinters = 0;
	pr.picked = 0;
	char said[8192];
	if (print_run("lpstat -e 2>/dev/null", said, sizeof said)) {
		for (char *line = strtok(said, "\n"); line && pr.nprinters < 24; line = strtok(NULL, "\n"))
			if (*line)
				snprintf(pr.printers[pr.nprinters++], sizeof pr.printers[0], "%s", line);
	}
	char def[512];
	if (print_run("lpstat -d 2>/dev/null", def, sizeof def)) {
		/* "system default destination: Office" */
		char *colon = strrchr(def, ':');
		if (colon) {
			char *name = colon + 1;
			while (*name == ' ')
				name++;
			name[strcspn(name, "\n")] = '\0';
			for (int i = 0; i < pr.nprinters; i++)
				if (strcmp(pr.printers[i], name) == 0)
					pr.picked = i;
		}
	}
}

static void print_open(int64_t win, const char *path, Handler h)
{
	Item *w = item(win, K_WINDOW);
	memset(&pr, 0, sizeof pr);
	pr.win = win;
	pr.h = h;
	pr.copies = 1;
	snprintf(pr.path, sizeof pr.path, "%s", path ? path : "");
	const char *slash = strrchr(pr.path, '/');
	/* (a long name cut short: the title's only shown) */
	snprintf(pr.title, sizeof pr.title, "%.*s", (int)sizeof pr.title - 1, slash ? slash + 1 : pr.path);
	print_find_printers();
	if (pr.nprinters == 0)
		snprintf(pr.said, sizeof pr.said, "There's no printer here (CUPS has none)");
	w->dialog = D_PRINT;
	w->dirty = 1;
	pr.text_was_on = w->sw && SDL_TextInputActive(w->sw);
	if (w->sw && !pr.text_was_on)
		SDL_StartTextInput(w->sw);
}

static void print_close(void)
{
	if (!pr.win || !window_alive(pr.win))
		return;
	Item *w = &items[pr.win - 1];
	w->dialog = 0;
	w->dirty = 1;
	if (w->sw && !pr.text_was_on && !w->texted.fn)
		SDL_StopTextInput(w->sw);
	pr.win = 0;
}

/* a word for the shell, in single quotes */
static void print_quoted(char *out, size_t room, const char *word)
{
	size_t n = 0;
	if (n + 1 < room)
		out[n++] = '\'';
	for (const char *c = word; *c && n + 5 < room; c++) {
		if (*c == '\'') {
			memcpy(out + n, "'\\''", 4);
			n += 4;
		} else
			out[n++] = *c;
	}
	if (n + 1 < room)
		out[n++] = '\'';
	out[n] = '\0';
}

/* only digits, commas, dashes and spaces: a page range CUPS takes */
static int print_pages_ok(const char *p)
{
	int digits = 0;
	for (; *p; p++) {
		if (*p >= '0' && *p <= '9')
			digits = 1;
		else if (*p != ',' && *p != '-' && *p != ' ')
			return 0;
	}
	return digits;
}

/* Print: lp, the job's name told the program */
static void print_go(void)
{
	if (pr.nprinters == 0)
		return;
	if (pr.some && !print_pages_ok(pr.pages)) {
		snprintf(pr.said, sizeof pr.said, "Which pages? As 1-3, 7");
		return;
	}
	char cmd[8192], q[4400], dest[300], title[600];
	print_quoted(dest, sizeof dest, pr.printers[pr.picked]);
	print_quoted(q, sizeof q, pr.path);
	print_quoted(title, sizeof title, pr.title);
	int n = snprintf(cmd, sizeof cmd, "lp -d %s -n %d -t %s", dest, pr.copies, title);
	if (pr.two_sided)
		n += snprintf(cmd + n, sizeof cmd - (size_t)n, " -o sides=%s", pr.landscape ? "two-sided-short-edge" : "two-sided-long-edge");
	if (pr.some) {
		char pages[200];
		print_quoted(pages, sizeof pages, pr.pages);
		n += snprintf(cmd + n, sizeof cmd - (size_t)n, " -o page-ranges=%s", pages);
	}
	if (pr.landscape)
		n += snprintf(cmd + n, sizeof cmd - (size_t)n, " -o landscape");
	if (pr.gray)
		n += snprintf(cmd + n, sizeof cmd - (size_t)n, " -o print-color-mode=monochrome");
	snprintf(cmd + n, sizeof cmd - (size_t)n, " -- %s 2>&1", q);
	char said[1024];
	int ok = print_run(cmd, said, sizeof said);
	/* "request id is Office-12 (1 file(s))" */
	char job[200] = "";
	const char *at = strstr(said, "request id is ");
	if (ok && at) {
		snprintf(job, sizeof job, "%s", at + 14);
		job[strcspn(job, " \n")] = '\0';
	}
	if (!ok || !job[0]) {
		said[strcspn(said, "\n")] = '\0';
		snprintf(pr.said, sizeof pr.said, "It didn't print: %.200s", said[0] ? said : "lp said nothing");
		return;
	}
	int64_t win = pr.win;
	Handler h = pr.h;
	print_close();
	set_chosen(win, job);
	call(h, win);
}

/* ---- where things are */

typedef struct {
	double x, y, w, h;
	double list_x, list_y, list_w, row_h;
	double opt_x, opt_w;
	double ok_x, cancel_x, btn_y, btn_w;
} PrintLayout;

static PrintLayout print_layout(int64_t win)
{
	PrintLayout l;
	int ww, wh;
	SDL_GetWindowSize(items[win - 1].sw, &ww, &wh);
	l.w = ww - 24 < 640 ? ww - 24 : 640;
	l.h = wh - 24 < 430 ? wh - 24 : 430;
	l.x = (ww - l.w) / 2;
	l.y = (wh - l.h) / 2;
	l.row_h = 30;
	l.list_x = l.x + 14;
	l.list_y = l.y + 52 + 26;
	l.list_w = l.w * 0.45 - 14;
	l.opt_x = l.list_x + l.list_w + 24;
	l.opt_w = l.x + l.w - 18 - l.opt_x;
	l.btn_w = 100;
	l.btn_y = l.y + l.h - 60 + (60 - FIELD_H) / 2;
	l.ok_x = l.x + l.w - 14 - l.btn_w;
	l.cancel_x = l.ok_x - 8 - l.btn_w;
	return l;
}

/* the options' rows: their tops */
static double print_row_y(PrintLayout *l, int row) { return l->list_y + row * 46.0; }

/* a switch, as the gui's own are drawn: on, lit */
static void print_switch(double x, double y, int on)
{
	fill_round(x, y, 36, 20, 10, on ? C_ACCENT : C_TRACK);
	fill_round(x + (on ? 18 : 2), y + 2, 16, 16, 8, on ? C_ON_ACCENT : C_TEXT);
}

static void print_draw(int64_t win)
{
	Item *wi = &items[win - 1];
	int ww, wh;
	SDL_GetWindowSize(wi->sw, &ww, &wh);
	fill_rect(0, 0, ww, wh, (SDL_FColor){ 0, 0, 0, dark ? 0.45f : 0.30f });
	PrintLayout l = print_layout(win);
	double cr = look_value("card_radius")->number;
	SDL_FColor card = look_fcolor("card"), field = look_fcolor("field"), sub = look_fcolor("subtext");
	if (cr > 0)
		fill_round(l.x - 2, l.y + 2, l.w + 4, l.h + 4, cr + 2, C_SHADOW);
	boxed(l.x, l.y, l.w, l.h, cr, C_BORDER, card, 1);
	/* the top: Print, and what */
	draw_text(uifont(), UI_SIZE + 2, l.x + 18, l.y + (52 - lh()) / 2, "Print", C_TEXT);
	double fx = l.x + 18 + text_width(uifont(), UI_SIZE + 2, "Print") + 16;
	draw_text(uifont(), UI_SIZE, fx, l.y + (52 - lh()) / 2, pr.title, sub);
	fill_rect(l.x + 1, l.y + 51, l.w - 2, 1, C_BORDER);
	/* the printers */
	draw_text(uifont(), UI_SIZE - 1, l.list_x + 4, l.list_y - 22, "Printer", sub);
	for (int i = 0; i < pr.nprinters; i++) {
		double ry = l.list_y + i * l.row_h;
		if (ry + l.row_h > l.btn_y - 10)
			break;
		int on = i == pr.picked;
		if (on)
			fill_round(l.list_x, ry, l.list_w, l.row_h - 2, look_radius, C_ACCENT);
		/* (a printer, drawn small) */
		SDL_FColor ink = on ? C_ON_ACCENT : C_TEXT;
		outline(l.list_x + 10, ry + 11, 16, 8, 1.5, on ? C_ON_ACCENT : sub, 1.3);
		fill_rect(l.list_x + 13, ry + 7, 10, 4, on ? C_ON_ACCENT : sub);
		/* (CUPS's names have _ for spaces) */
		char shown[128];
		snprintf(shown, sizeof shown, "%s", pr.printers[i]);
		for (char *c = shown; *c; c++)
			if (*c == '_')
				*c = ' ';
		draw_text(uifont(), UI_SIZE, l.list_x + 36, ry + (l.row_h - 2 - lh()) / 2, shown, ink);
	}
	/* the options: copies, pages, both sides, black and white, sideways */
	const char *names[] = { "Copies", "Pages", "Both sides", "Black and white", "Sideways" };
	for (int row = 0; row < 5; row++) {
		double ry = print_row_y(&l, row);
		draw_text(uifont(), UI_SIZE, l.opt_x, ry + (32 - lh()) / 2, names[row], C_TEXT);
		double right = l.opt_x + l.opt_w;
		if (row == 0) {
			char n[16];
			snprintf(n, sizeof n, "%d", pr.copies);
			boxed(right - 108, ry, 108, 32, look_radius, C_BORDER, field, 1);
			draw_text(uifont(), UI_SIZE + 2, right - 108 + 10, ry + (32 - lh()) / 2, "−", C_TEXT);
			draw_text(uifont(), UI_SIZE, right - 54 - tw(n) / 2, ry + (32 - lh()) / 2, n, C_TEXT);
			draw_text(uifont(), UI_SIZE + 2, right - 22, ry + (32 - lh()) / 2, "+", C_TEXT);
		} else if (row == 1) {
			/* All, or Some: what's typed */
			double sw = 130;
			boxed(right - sw, ry, sw, 32, look_radius, pr.some ? C_ACCENT : C_BORDER, field, 1);
			draw_text(uifont(), UI_SIZE, right - sw + 10, ry + (32 - lh()) / 2, pr.pages[0] ? pr.pages : "1-3, 7",
				  pr.pages[0] ? C_TEXT : sub);
			double ax = right - sw - 8 - 52;
			boxed(ax, ry, 52, 32, look_radius, pr.some ? C_BORDER : C_ACCENT, pr.some ? C_BUTTON : C_ACCENT, 1);
			draw_text(uifont(), UI_SIZE, ax + (52 - tw("All")) / 2, ry + (32 - lh()) / 2, "All", pr.some ? C_TEXT : C_ON_ACCENT);
		} else {
			int on = row == 2 ? pr.two_sided : row == 3 ? pr.gray : pr.landscape;
			print_switch(right - 36, ry + 6, on);
		}
	}
	/* the foot: what's said, the buttons */
	fill_rect(l.x + 1, l.y + l.h - 60, l.w - 2, 1, C_BORDER);
	if (pr.said[0])
		draw_text(uifont(), UI_SIZE - 1, l.x + 18, l.btn_y + (FIELD_H - lh()) / 2, pr.said, look_fcolor("danger"));
	boxed(l.cancel_x, l.btn_y, l.btn_w, FIELD_H, look_radius, C_BORDER, C_BUTTON, 1);
	draw_text(uifont(), UI_SIZE, l.cancel_x + (l.btn_w - tw("Cancel")) / 2, l.btn_y + (FIELD_H - lh()) / 2, "Cancel", C_TEXT);
	int can = pr.nprinters > 0;
	boxed(l.ok_x, l.btn_y, l.btn_w, FIELD_H, look_radius, can ? C_ACCENT : C_BORDER, can ? C_ACCENT : C_BUTTON, 1);
	draw_text(uifont(), UI_SIZE, l.ok_x + (l.btn_w - tw("Print")) / 2, l.btn_y + (FIELD_H - lh()) / 2, "Print",
		  can ? C_ON_ACCENT : sub);
}

/* ---- what's done in it */

static void print_copies(int step)
{
	pr.copies += step;
	if (pr.copies < 1)
		pr.copies = 1;
	if (pr.copies > 99)
		pr.copies = 99;
}

static void print_click(int64_t win, double mx, double my)
{
	PrintLayout l = print_layout(win);
	if (my >= l.btn_y && my < l.btn_y + FIELD_H) {
		if (mx >= l.cancel_x && mx < l.cancel_x + l.btn_w) {
			print_close();
			return;
		}
		if (mx >= l.ok_x && mx < l.ok_x + l.btn_w) {
			print_go();
			return;
		}
	}
	if (mx >= l.list_x && mx < l.list_x + l.list_w && my >= l.list_y) {
		int i = (int)((my - l.list_y) / l.row_h);
		if (i >= 0 && i < pr.nprinters)
			pr.picked = i;
		return;
	}
	double right = l.opt_x + l.opt_w;
	for (int row = 0; row < 5; row++) {
		double ry = print_row_y(&l, row);
		if (my < ry || my >= ry + 32)
			continue;
		if (row == 0) {
			if (mx >= right - 108 && mx < right - 70)
				print_copies(-1);
			else if (mx >= right - 38 && mx < right)
				print_copies(1);
		} else if (row == 1) {
			if (mx >= right - 130 && mx < right)
				pr.some = 1;
			else if (mx >= right - 190 && mx < right - 138)
				pr.some = 0;
		} else if (mx >= right - 60 && mx < right) {
			int *on = row == 2 ? &pr.two_sided : row == 3 ? &pr.gray : &pr.landscape;
			*on = !*on;
		}
		pr.said[0] = pr.nprinters ? '\0' : pr.said[0];
	}
}

static void print_key(int64_t win, SDL_Keycode k, SDL_Keymod mods)
{
	if (k == SDLK_ESCAPE) {
		print_close();
	} else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
		print_go();
	} else if (k == SDLK_DOWN && pr.picked < pr.nprinters - 1) {
		pr.picked++;
	} else if (k == SDLK_UP && pr.picked > 0) {
		pr.picked--;
	} else if (k == SDLK_BACKSPACE) {
		size_t n = strlen(pr.pages);
		if (n > 0)
			pr.pages[n - 1] = '\0';
		if (!pr.pages[0])
			pr.some = 0;
	}
}

static void print_text(const char *text)
{
	if (strcmp(text, "+") == 0 && !pr.some) {
		print_copies(1);
		return;
	}
	if (strcmp(text, "-") == 0 && !pr.some) {
		print_copies(-1);
		return;
	}
	/* (pages: digits, and what's between them) */
	for (const char *c = text; *c; c++)
		if ((*c >= '0' && *c <= '9') || *c == ',' || *c == '-' || *c == ' ') {
			size_t n = strlen(pr.pages);
			if (n + 1 < sizeof pr.pages) {
				pr.pages[n] = *c;
				pr.pages[n + 1] = '\0';
				pr.some = 1;
			}
		}
}

void cby_gui_ask_print(int64_t win, const char *path, void *obj, void *fn)
{
	Handler h = { obj, fn };
	print_open(win, path, h);
}
