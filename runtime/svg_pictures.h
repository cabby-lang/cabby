/* svg_pictures.h -- SVG pictures (an icon theme's, as Papirus draws its
 * icons), made into pixels with nanosvg: for the libraries that read
 * pictures (images, and the window libraries, through sdl_common.h).
 *
 * Each library keeps its own copy, as with stb_image: its functions are
 * given names of their own, from SVG_OWNER (gui, images...), which the one
 * including this defines first, so two libraries in one program don't
 * clash. */

#ifndef SVG_OWNER
#error "define SVG_OWNER (the library's name) before svg_pictures.h"
#endif
#define SVG_JOIN2(a, b) a##_##b
#define SVG_JOIN(a, b) SVG_JOIN2(a, b)
#define nsvgParseFromFile SVG_JOIN(nsvgParseFromFile, SVG_OWNER)
#define nsvgParse SVG_JOIN(nsvgParse, SVG_OWNER)
#define nsvgDuplicatePath SVG_JOIN(nsvgDuplicatePath, SVG_OWNER)
#define nsvgDelete SVG_JOIN(nsvgDelete, SVG_OWNER)
#define nsvgCreateRasterizer SVG_JOIN(nsvgCreateRasterizer, SVG_OWNER)
#define nsvgRasterize SVG_JOIN(nsvgRasterize, SVG_OWNER)
#define nsvgDeleteRasterizer SVG_JOIN(nsvgDeleteRasterizer, SVG_OWNER)
#define nsvg__parseXML SVG_JOIN(nsvg__parseXML, SVG_OWNER)
#define nsvg__colors SVG_JOIN(nsvg__colors, SVG_OWNER)

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <stdlib.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wunknown-warning-option"
#endif
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wtype-limits"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#pragma GCC diagnostic ignored "-Wfloat-conversion"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#endif
#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include "third_party/nanosvg.h"
#include "third_party/nanosvgrast.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

/* whether a file is an SVG: by its name (.svg), or by how it begins (an
 * XML declaration, or <svg) */
static int svg_file(const char *path)
{
	size_t n = strlen(path);
	if (n >= 4 && strcasecmp(path + n - 4, ".svg") == 0)
		return 1;
	FILE *f = fopen(path, "rb");
	if (!f)
		return 0;
	char head[256];
	size_t got = fread(head, 1, sizeof head - 1, f);
	fclose(f);
	head[got] = 0;
	const char *s = head;
	if ((unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF)
		s += 3;   /* (a UTF-8 mark) */
	while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
		s++;
	return strncmp(s, "<?xml", 5) == 0 || strncmp(s, "<svg", 4) == 0 || (strncmp(s, "<!--", 4) == 0 && strstr(s, "<svg"));
}

/* An SVG's pixels (RGBA, not premultiplied; free them), drawn as big as
 * fits in Want_w by Want_h keeping its shape, or (0, 0) at the size it
 * says it is. NULL if it can't be read. */
static unsigned char *svg_pixels(const char *path, int want_w, int want_h, int *w, int *h)
{
	if (!svg_file(path))
		return NULL;
	NSVGimage *svg = nsvgParseFromFile(path, "px", 96.0f);
	if (!svg)
		return NULL;
	float sw = svg->width, sh = svg->height;
	if (sw <= 0 || sh <= 0) {
		nsvgDelete(svg);
		return NULL;
	}
	float scale = 1;
	if (want_w > 0 && want_h > 0)
		scale = fminf((float)want_w / sw, (float)want_h / sh);
	int pw = (int)lroundf(sw * scale), ph = (int)lroundf(sh * scale);
	if (pw < 1)
		pw = 1;
	if (ph < 1)
		ph = 1;
	if (pw > 16384 || ph > 16384) {
		nsvgDelete(svg);
		return NULL;
	}
	unsigned char *px = calloc((size_t)pw * (size_t)ph, 4);
	NSVGrasterizer *r = px ? nsvgCreateRasterizer() : NULL;
	if (r)
		nsvgRasterize(r, svg, 0, 0, scale, px, pw, ph, pw * 4);
	else {
		free(px);
		px = NULL;
	}
	if (r)
		nsvgDeleteRasterizer(r);
	nsvgDelete(svg);
	*w = pw;
	*h = ph;
	return px;
}
