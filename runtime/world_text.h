/* world_text.h — writing over the world (included by world.c): a score, a
 * message, what's being aimed at; and panels, plain boxes behind them (a
 * toolbar, a button, a hint). Each stays where it was put, in the window's
 * pixels from its top left corner, until it's changed or removed; they're
 * drawn in the order they were added, so what's added later is in front.
 * They're drawn into a picture of their own (the overlay), made again only
 * when one changes, then laid over each frame: by Cabby's drawing, or as a
 * texture by OpenGL. Fonts as gui's are (sdl_common.h); with none on the
 * computer, or under a script, Cabby's own 8 by 16 one. */

/* (a bytes value's bytes: the runtime's, bytes.c) */
const uint8_t *rt_bytes_data(int64_t h, int64_t *len);

typedef struct Text {
	int world, alive, visible;
	char *text;
	double x, y, size;
	Color color;
	int panel;              /* a panel: a box w by h, its corners rounded */
	double w, h, round;
	unsigned char *pix;     /* a picture: its pixels (RGBA), pw by ph, drawn w by h */
	int pw, ph;
} Text;

static Text *texts;
static int ntexts;

static int overlay_dirty = 1;
static unsigned char *overlay;   /* RGBA, ow by oh, not premultiplied */
static int ow, oh, overlay_any;

static Text *text_item(int64_t id)
{
	if (id < 1 || id > ntexts)
		fail("%s", "this text hasn't been added to a world yet");
	return &texts[id - 1];
}

int64_t cby_world_text_new(int64_t id, const char *s, double x, double y)
{
	(void)world(id);
	texts = realloc(texts, sizeof *texts * (size_t)(ntexts + 1));
	texts[ntexts] = (Text){ (int)id, 1, 1, strdup(s), x, y, 20, color("white"), 0, 0, 0, 0, NULL, 0, 0 };
	overlay_dirty = 1;
	return ++ntexts;
}

/* a panel: a box W by H, its top left corner at X, Y */
int64_t cby_world_panel_new(int64_t id, double x, double y, double w, double h, const char *c)
{
	int64_t t = cby_world_text_new(id, "", x, y);
	Text *p = &texts[t - 1];
	p->panel = 1;
	p->w = w < 0 ? 0 : w;
	p->h = h < 0 ? 0 : h;
	p->color = color(c);
	return t;
}

/* a picture, its pixels (RGBA) taken over, pw by ph, drawn w by h (0 for
 * either: as many pixels as it has) */
static int64_t picture_new(int64_t id, unsigned char *rgba, int pw, int ph, double x, double y, double w, double h)
{
	int64_t t = cby_world_text_new(id, "", x, y);
	Text *p = &texts[t - 1];
	p->pix = rgba;
	p->pw = pw;
	p->ph = ph;
	p->w = w > 0 ? w : pw;
	p->h = h > 0 ? h : ph;
	return t;
}

/* a picture from a file (PNG, JPEG, BMP, GIF) */
int64_t cby_world_picture_new(int64_t id, const char *path, double x, double y, double w, double h)
{
	int pw, ph, n;
	unsigned char *rgba = stbi_load(path, &pw, &ph, &n, 4);
	if (!rgba)
		fail("can't show the picture '%s': it isn't there, or isn't a picture (PNG, JPEG, BMP or GIF)", path);
	return picture_new(id, rgba, pw, ph, x, y, w, h);
}

/* a picture from its file's bytes, held in the program (a bytes value) */
int64_t cby_world_picture_from(int64_t id, int64_t data, double x, double y, double w, double h)
{
	int64_t len;
	const uint8_t *d = rt_bytes_data(data, &len);
	int pw, ph, n;
	unsigned char *rgba = len > 0 ? stbi_load_from_memory(d, (int)len, &pw, &ph, &n, 4) : NULL;
	if (!rgba)
		fail("%s", "can't show the picture: its bytes aren't a picture (PNG, JPEG, BMP or GIF)");
	return picture_new(id, rgba, pw, ph, x, y, w, h);
}

void cby_world_panel_set_size(int64_t id, double w, double h)
{
	Text *p = text_item(id);
	w = w < 0 ? 0 : w;
	h = h < 0 ? 0 : h;
	if (p->w == w && p->h == h)
		return;
	p->w = w;
	p->h = h;
	overlay_dirty = 1;
}

void cby_world_panel_set_round(int64_t id, double r)
{
	text_item(id)->round = r < 0 ? 0 : r;
	overlay_dirty = 1;
}

void cby_world_text_set(int64_t id, const char *s)
{
	Text *t = text_item(id);
	if (strcmp(t->text, s) == 0)
		return;
	free(t->text);
	t->text = strdup(s);
	overlay_dirty = 1;
}

int64_t cby_world_text_length(int64_t id) { return hand(text_item(id)->text); }

void cby_world_text_move_to(int64_t id, double x, double y)
{
	Text *t = text_item(id);
	if (t->x == x && t->y == y)
		return;   /* (the same: not drawn again) */
	t->x = x, t->y = y;
	overlay_dirty = 1;
}

void cby_world_text_set_color(int64_t id, const char *c)
{
	Text *t = text_item(id);
	Color now = color(c);
	if (memcmp(&now, &t->color, sizeof now) == 0)
		return;
	t->color = now;
	overlay_dirty = 1;
}

void cby_world_text_set_size(int64_t id, double size)
{
	if (size <= 0)
		fail("%s", "a text's size is its height in pixels: more than 0");
	text_item(id)->size = size;
	overlay_dirty = 1;
}

void cby_world_text_set_visible(int64_t id, int on)
{
	Text *t = text_item(id);
	if (t->visible == (on != 0))
		return;
	t->visible = on != 0;
	overlay_dirty = 1;
}

void cby_world_text_remove(int64_t id)
{
	Text *t = text_item(id);
	t->alive = 0;
	free(t->pix);
	t->pix = NULL;
	overlay_dirty = 1;
}

/* how wide a text is, and how high, in the window's pixels: its widest
 * line, and its lines, as overlay_text draws them */
static void text_measure(const Text *t, double *width, double *height)
{
	int font = font_for("Sans", 1, 0);
	Font *f = &fonts[font];
	const unsigned char *p = (const unsigned char *)t->text;
	double line = 0, widest = 0;
	int lines = 1;
	if (!f->data || scripted()) {
		int scale = (int)(t->size / 16 + 0.5);
		if (scale < 1)
			scale = 1;
		while (*p) {
			uint32_t code = next_char(&p);
			if (code == '\n') {
				lines++;
				line = 0;
				continue;
			}
			line += 8 * scale;
			if (line > widest)
				widest = line;
		}
		*width = widest;
		*height = 16 * scale + (lines - 1) * 20 * scale;
		return;
	}
	float scale = stbtt_ScaleForPixelHeight(&f->info, (float)t->size);
	int ascent, descent, gap;
	stbtt_GetFontVMetrics(&f->info, &ascent, &descent, &gap);
	uint32_t prev = 0;
	while (*p) {
		uint32_t code = next_char(&p);
		if (code == '\n') {
			lines++;
			line = 0;
			prev = 0;
			continue;
		}
		if (prev)
			line += stbtt_GetCodepointKernAdvance(&f->info, (int)prev, (int)code) * scale;
		int adv, lsb;
		stbtt_GetCodepointHMetrics(&f->info, (int)code, &adv, &lsb);
		line += adv * scale;
		if (line > widest)
			widest = line;
		prev = code;
	}
	*width = widest;
	*height = (ascent - descent) * scale + (lines - 1) * t->size * 1.25;
}

double cby_world_text_width(int64_t id)
{
	double w, h;
	text_measure(text_item(id), &w, &h);
	return w;
}

double cby_world_text_height(int64_t id)
{
	double w, h;
	text_measure(text_item(id), &w, &h);
	return h;
}

/* a glyph's coverage laid onto the overlay, in the text's color */
static void overlay_put(int x, int y, unsigned cover, Color c)
{
	if (x < 0 || y < 0 || x >= ow || y >= oh || !cover)
		return;
	unsigned char *o = overlay + ((size_t)y * ow + x) * 4;
	float a = cover / 255.0f * c.a, was = o[3] / 255.0f;
	float out = a + was * (1 - a);
	if (out <= 0)
		return;
	float rgb[3] = { c.r, c.g, c.b };
	for (int k = 0; k < 3; k++) {
		float v = (rgb[k] * a + o[k] / 255.0f * was * (1 - a)) / out;
		o[k] = (unsigned char)(v * 255 + 0.5f);
	}
	o[3] = (unsigned char)(out * 255 + 0.5f);
	overlay_any = 1;
}

/* one text, at the overlay's scale (its pixels for each of the window's);
 * a newline starts the next line, a quarter of its size below this one's
 * bottom, at the text's left again */
static void overlay_text(const Text *t, float k)
{
	int font = font_for("Sans", 1, 0);
	Font *f = &fonts[font];
	float px = (float)(t->size * k);
	float left = (float)(t->x * k), pen = left, top = (float)(t->y * k);
	const unsigned char *p = (const unsigned char *)t->text;
	if (!f->data || scripted()) {
		/* Cabby's own: 8 by 16, made bigger in whole pixels (and always,
		 * under a script, so text is drawn the same on every computer, as
		 * the rest of the world is: tests look at its pixels) */
		int scale = (int)(px / 16 + 0.5f);
		if (scale < 1)
			scale = 1;
		while (*p) {
			uint32_t code = next_char(&p);
			if (code == '\n') {
				pen = left;
				top += 20 * scale;
				continue;
			}
			if (code >= 32 && code < 127)
				for (int r = 0; r < 16; r++)
					for (int b = 0; b < 8; b++)
						if (game_font[code - 32][r] & (0x80 >> b))
							for (int dy = 0; dy < scale; dy++)
								for (int dx = 0; dx < scale; dx++)
									overlay_put((int)pen + b * scale + dx, (int)top + r * scale + dy, 255, t->color);
			pen += 8 * scale;
		}
		return;
	}
	float scale = stbtt_ScaleForPixelHeight(&f->info, px);
	int ascent, descent, gap;
	stbtt_GetFontVMetrics(&f->info, &ascent, &descent, &gap);
	float base = top + ascent * scale;
	uint32_t prev = 0;
	while (*p) {
		uint32_t code = next_char(&p);
		if (code == '\n') {
			pen = left;
			base += px * 1.25f;
			prev = 0;
			continue;
		}
		if (prev)
			pen += stbtt_GetCodepointKernAdvance(&f->info, (int)prev, (int)code) * scale;
		int adv, lsb, w, h, xo, yo;
		stbtt_GetCodepointHMetrics(&f->info, (int)code, &adv, &lsb);
		unsigned char *bits = stbtt_GetCodepointBitmap(&f->info, scale, scale, (int)code, &w, &h, &xo, &yo);
		if (bits) {
			for (int r = 0; r < h; r++)
				for (int c = 0; c < w; c++)
					overlay_put((int)(pen + 0.5f) + xo + c, (int)(base + 0.5f) + yo + r, bits[r * w + c], t->color);
			stbtt_FreeBitmap(bits, NULL);
		}
		pen += adv * scale;
		prev = code;
	}
}

/* a panel, at the overlay's scale: each pixel as much covered as it's
 * inside the box (its rounded corners smooth at the edge) */
static void overlay_panel(const Text *t, float k)
{
	double x0 = t->x * k, y0 = t->y * k, x1 = (t->x + t->w) * k, y1 = (t->y + t->h) * k;
	double r = t->round * k;
	if (r * 2 > x1 - x0)
		r = (x1 - x0) / 2;
	if (r * 2 > y1 - y0)
		r = (y1 - y0) / 2;
	int ya = (int)floor(y0), yb = (int)ceil(y1), xa = (int)floor(x0), xb = (int)ceil(x1);
	for (int y = ya; y < yb; y++)
		for (int x = xa; x < xb; x++) {
			double cx = x + 0.5, cy = y + 0.5;
			/* how much of the pixel is in, across and down (its edges) */
			double ax = fmin(cx + 0.5, x1) - fmax(cx - 0.5, x0);
			double ay = fmin(cy + 0.5, y1) - fmax(cy - 0.5, y0);
			if (ax <= 0 || ay <= 0)
				continue;
			double cover = fmin(ax, 1) * fmin(ay, 1);
			if (r > 0) {
				/* in a corner: how far inside its circle */
				double qx = cx < x0 + r ? x0 + r : cx > x1 - r ? x1 - r : cx;
				double qy = cy < y0 + r ? y0 + r : cy > y1 - r ? y1 - r : cy;
				if (qx != cx && qy != cy) {
					double d = r - sqrt((cx - qx) * (cx - qx) + (cy - qy) * (cy - qy)) + 0.5;
					if (d <= 0)
						continue;
					if (d < cover)
						cover = d;
				}
			}
			overlay_put(x, y, (unsigned)(cover * 255 + 0.5), t->color);
		}
}

/* a picture, at the overlay's scale: each pixel the average of the
 * picture's under it (4 by 4 samples, between its pixels), so a big
 * picture drawn small stays smooth; tinted by its color */
static void overlay_picture(const Text *t, float k)
{
	double x0 = t->x * k, y0 = t->y * k, dw = t->w * k, dh = t->h * k;
	if (dw <= 0 || dh <= 0)
		return;
	int xa = (int)floor(x0), xb = (int)ceil(x0 + dw), ya = (int)floor(y0), yb = (int)ceil(y0 + dh);
	for (int y = ya; y < yb; y++)
		for (int x = xa; x < xb; x++) {
			double sum[4] = { 0, 0, 0, 0 };
			int count = 0;
			for (int sy = 0; sy < 4; sy++)
				for (int sx = 0; sx < 4; sx++) {
					double u = (x + (sx + 0.5) / 4 - x0) / dw, v = (y + (sy + 0.5) / 4 - y0) / dh;
					count++;
					if (u < 0 || v < 0 || u >= 1 || v >= 1)
						continue;
					/* (between its four nearest pixels) */
					double fx = u * t->pw - 0.5, fy = v * t->ph - 0.5;
					int ix = (int)floor(fx), iy = (int)floor(fy);
					double ax = fx - ix, ay = fy - iy;
					for (int c = 0; c < 4; c++) {
						int px = ix + (c & 1), py = iy + (c >> 1);
						px = px < 0 ? 0 : px >= t->pw ? t->pw - 1 : px;
						py = py < 0 ? 0 : py >= t->ph ? t->ph - 1 : py;
						double wgt = ((c & 1) ? ax : 1 - ax) * ((c >> 1) ? ay : 1 - ay);
						const unsigned char *q = t->pix + ((size_t)py * t->pw + px) * 4;
						double a = q[3] / 255.0 * wgt;
						sum[0] += q[0] / 255.0 * a;
						sum[1] += q[1] / 255.0 * a;
						sum[2] += q[2] / 255.0 * a;
						sum[3] += a;
					}
				}
			if (sum[3] <= 0)
				continue;
			Color c = { (float)(sum[0] / sum[3]) * t->color.r, (float)(sum[1] / sum[3]) * t->color.g,
				    (float)(sum[2] / sum[3]) * t->color.b, t->color.a };
			overlay_put(x, y, (unsigned)(sum[3] / count * 255 + 0.5), c);
		}
}

/* the overlay for this world, w by h pixels, the window's points times k;
 * 1 if it changed */
static int overlay_ready(int64_t id, int w, int h, float k)
{
	if (!overlay_dirty && w == ow && h == oh && overlay)
		return 0;
	if (w != ow || h != oh || !overlay) {
		free(overlay);
		overlay = malloc((size_t)w * h * 4);
		ow = w;
		oh = h;
	}
	memset(overlay, 0, (size_t)w * h * 4);
	overlay_any = 0;
	for (int i = 0; i < ntexts; i++)
		if (texts[i].world == id && texts[i].alive && texts[i].visible) {
			if (texts[i].pix)
				overlay_picture(&texts[i], k);
			else if (texts[i].panel)
				overlay_panel(&texts[i], k);
			else if (texts[i].text[0])
				overlay_text(&texts[i], k);
		}
	overlay_dirty = 0;
	return 1;
}

/* laid over a frame Cabby drew */
static void overlay_onto(Frame *f)
{
	if (!overlay_any || f->w != ow || f->h != oh)
		return;
	for (size_t i = 0; i < (size_t)ow * oh; i++) {
		unsigned a = overlay[i * 4 + 3];
		if (!a)
			continue;
		unsigned char *d = f->rgba + i * 4;
		for (int k = 0; k < 3; k++)
			d[k] = (unsigned char)((overlay[i * 4 + k] * a + d[k] * (255 - a) + 127) / 255);
	}
}
