/* path_data.h -- SVG path data ("M4 9h4l5-4v14l-5-4H4z") as lines: each
 * part of the path a list of points, curves and arcs cut into short
 * straight pieces. A canvas's path and fill_path draw them (gui.c with
 * SDL, gtk.c with cairo), so a program can draw the icons a designer
 * drew, from the same data.
 *
 * Every command is read, as SVG has them: M L H V C S Q T A Z, and their
 * small (relative) forms. Numbers may run together as SVG allows
 * ("1.5.5" is 1.5 and .5; "2-1" is 2 and -1). The points come out at
 * X + x * Scale, Y + y * Scale. */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef struct {
	double *xy;   /* x, y, x, y ... */
	int n, cap;   /* points */
	int closed;
} PathPart;

typedef struct {
	PathPart *parts;
	int n, cap;
	const char *error;   /* (NULL: read whole) */
} PathData;

static void path_point(PathData *p, double x, double y)
{
	PathPart *part = &p->parts[p->n - 1];
	if (part->n == part->cap) {
		part->cap = part->cap ? part->cap * 2 : 16;
		part->xy = realloc(part->xy, sizeof *part->xy * 2 * (size_t)part->cap);
	}
	part->xy[2 * part->n] = x;
	part->xy[2 * part->n + 1] = y;
	part->n++;
}

static void path_new_part(PathData *p)
{
	if (p->n && p->parts[p->n - 1].n <= 1) {   /* (a lone move: reused) */
		p->parts[p->n - 1].n = 0;
		p->parts[p->n - 1].closed = 0;
		return;
	}
	if (p->n == p->cap) {
		p->cap = p->cap ? p->cap * 2 : 4;
		p->parts = realloc(p->parts, sizeof *p->parts * (size_t)p->cap);
	}
	memset(&p->parts[p->n++], 0, sizeof(PathPart));
}

static void path_free(PathData *p)
{
	for (int i = 0; i < p->n; i++)
		free(p->parts[i].xy);
	free(p->parts);
	memset(p, 0, sizeof *p);
}

/* the next number (false: there isn't one) */
static int path_number(const char **s, double *v)
{
	const char *p = *s;
	while (*p == ' ' || *p == ',' || *p == '\t' || *p == '\n' || *p == '\r')
		p++;
	const char *start = p;
	if (*p == '+' || *p == '-')
		p++;
	int digits = 0, point = 0;
	while (isdigit((unsigned char)*p) || (*p == '.' && !point)) {
		if (*p == '.')
			point = 1;
		else
			digits = 1;
		p++;
	}
	if (!digits)
		return 0;
	if (*p == 'e' || *p == 'E') {
		const char *e = p + 1;
		if (*e == '+' || *e == '-')
			e++;
		if (isdigit((unsigned char)*e)) {
			p = e;
			while (isdigit((unsigned char)*p))
				p++;
		}
	}
	char buf[64];
	size_t n = (size_t)(p - start);
	if (n >= sizeof buf)
		return 0;
	memcpy(buf, start, n);
	buf[n] = 0;
	*v = strtod(buf, NULL);
	*s = p;
	return 1;
}

/* an arc's flag: a lone 0 or 1, which SVG lets run into what follows */
static int path_flag(const char **s, double *v)
{
	const char *p = *s;
	while (*p == ' ' || *p == ',' || *p == '\t' || *p == '\n' || *p == '\r')
		p++;
	if (*p != '0' && *p != '1')
		return 0;
	*v = *p - '0';
	*s = p + 1;
	return 1;
}

/* pieces for a curve this long, at this scale: smooth, but not more than needed */
static int path_steps(double length, double scale)
{
	int n = (int)(length * scale / 3) + 4;
	return n > 64 ? 64 : n;
}

static void path_cubic(PathData *p, double x0, double y0, double x1, double y1, double x2, double y2, double x3,
		       double y3, double ox, double oy, double k)
{
	double len = hypot(x1 - x0, y1 - y0) + hypot(x2 - x1, y2 - y1) + hypot(x3 - x2, y3 - y2);
	int n = path_steps(len, k);
	for (int i = 1; i <= n; i++) {
		double t = (double)i / n, u = 1 - t;
		double x = u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3;
		double y = u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3;
		path_point(p, ox + x * k, oy + y * k);
	}
}

/* SVG's arc (from its end points to its center, as the SVG standard's
 * appendix F.6.5 does it), as points */
static void path_arc(PathData *p, double x1, double y1, double rx, double ry, double angle, int large, int sweep,
		     double x2, double y2, double ox, double oy, double k)
{
	if (rx == 0 || ry == 0 || (x1 == x2 && y1 == y2)) {
		path_point(p, ox + x2 * k, oy + y2 * k);
		return;
	}
	rx = fabs(rx);
	ry = fabs(ry);
	double phi = angle * M_PI / 180, c = cos(phi), s = sin(phi);
	double dx = (x1 - x2) / 2, dy = (y1 - y2) / 2;
	double x1p = c * dx + s * dy, y1p = -s * dx + c * dy;
	double lambda = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
	if (lambda > 1) {   /* (too small to reach: as big as it must be) */
		rx *= sqrt(lambda);
		ry *= sqrt(lambda);
	}
	double num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
	double den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
	double f = den > 0 && num > 0 ? sqrt(num / den) : 0;
	if (large == sweep)
		f = -f;
	double cxp = f * rx * y1p / ry, cyp = -f * ry * x1p / rx;
	double cx = c * cxp - s * cyp + (x1 + x2) / 2, cy = s * cxp + c * cyp + (y1 + y2) / 2;
	double a1 = atan2((y1p - cyp) / ry, (x1p - cxp) / rx);
	double a2 = atan2((-y1p - cyp) / ry, (-x1p - cxp) / rx);
	double da = a2 - a1;
	if (sweep && da < 0)
		da += 2 * M_PI;
	else if (!sweep && da > 0)
		da -= 2 * M_PI;
	int n = path_steps(fabs(da) * fmax(rx, ry), k);
	for (int i = 1; i <= n; i++) {
		double a = a1 + da * i / n;
		double x = cx + rx * cos(a) * c - ry * sin(a) * s;
		double y = cy + rx * cos(a) * s + ry * sin(a) * c;
		path_point(p, ox + x * k, oy + y * k);
	}
}

/* d read into out; out->error says what went wrong, if anything did */
static void path_read(const char *d, double ox, double oy, double k, PathData *out)
{
	memset(out, 0, sizeof *out);
	double x = 0, y = 0, sx = 0, sy = 0;   /* where the pen is; where its part started */
	double cx = 0, cy = 0;                 /* the last control point (for S and T) */
	char cmd = 0, last = 0;
	const char *s = d;
	for (;;) {
		while (*s == ' ' || *s == ',' || *s == '\t' || *s == '\n' || *s == '\r')
			s++;
		if (!*s)
			break;
		if (isalpha((unsigned char)*s)) {
			cmd = *s++;
			if (!strchr("MmLlHhVvCcSsQqTtAaZz", cmd)) {
				out->error = "a command path data doesn't have (it has M L H V C S Q T A Z)";
				return;
			}
		} else if (!cmd) {
			out->error = "path data starts with a command: M";
			return;
		}
		int rel = islower((unsigned char)cmd);
		char up = (char)toupper((unsigned char)cmd);
		double a[7];
		int need = up == 'M' || up == 'L' || up == 'T' ? 2 : up == 'H' || up == 'V' ? 1 : up == 'C' ? 6 :
			   up == 'S' || up == 'Q' ? 4 : up == 'A' ? 7 : 0;
		for (int i = 0; i < need; i++) {
			int ok = up == 'A' && (i == 3 || i == 4) ? path_flag(&s, &a[i]) : path_number(&s, &a[i]);
			if (!ok) {
				out->error = "a number is missing in the path data";
				return;
			}
		}
		if (!out->n && up != 'M') {
			out->error = "path data starts with a command: M";
			return;
		}
		double bx = rel ? x : 0, by = rel ? y : 0;   /* (what relative numbers are from) */
		switch (up) {
		case 'M':
			x = bx + a[0];
			y = by + a[1];
			sx = x;
			sy = y;
			path_new_part(out);
			path_point(out, ox + x * k, oy + y * k);
			cmd = rel ? 'l' : 'L';   /* (more numbers after a move are lines) */
			break;
		case 'L':
			x = bx + a[0];
			y = by + a[1];
			path_point(out, ox + x * k, oy + y * k);
			break;
		case 'H':
			x = bx + a[0];
			path_point(out, ox + x * k, oy + y * k);
			break;
		case 'V':
			y = by + a[0];
			path_point(out, ox + x * k, oy + y * k);
			break;
		case 'C':
			path_cubic(out, x, y, bx + a[0], by + a[1], bx + a[2], by + a[3], bx + a[4], by + a[5], ox, oy, k);
			cx = bx + a[2];
			cy = by + a[3];
			x = bx + a[4];
			y = by + a[5];
			break;
		case 'S': {
			double c1x = x, c1y = y;
			if (last == 'C' || last == 'S') {
				c1x = 2 * x - cx;
				c1y = 2 * y - cy;
			}
			path_cubic(out, x, y, c1x, c1y, bx + a[0], by + a[1], bx + a[2], by + a[3], ox, oy, k);
			cx = bx + a[0];
			cy = by + a[1];
			x = bx + a[2];
			y = by + a[3];
			break;
		}
		case 'Q':
		case 'T': {
			double qx, qy, ex, ey;
			if (up == 'Q') {
				qx = bx + a[0];
				qy = by + a[1];
				ex = bx + a[2];
				ey = by + a[3];
			} else {
				qx = last == 'Q' || last == 'T' ? 2 * x - cx : x;
				qy = last == 'Q' || last == 'T' ? 2 * y - cy : y;
				ex = bx + a[0];
				ey = by + a[1];
			}
			/* (a quadratic curve as the cubic it is) */
			path_cubic(out, x, y, x + 2.0 / 3 * (qx - x), y + 2.0 / 3 * (qy - y), ex + 2.0 / 3 * (qx - ex),
				   ey + 2.0 / 3 * (qy - ey), ex, ey, ox, oy, k);
			cx = qx;
			cy = qy;
			x = ex;
			y = ey;
			break;
		}
		case 'A': {
			double ex = bx + a[5], ey = by + a[6];
			path_arc(out, x, y, a[0], a[1], a[2], (int)a[3], (int)a[4], ex, ey, ox, oy, k);
			x = ex;
			y = ey;
			break;
		}
		case 'Z':
			out->parts[out->n - 1].closed = 1;
			x = sx;
			y = sy;
			/* (what follows a close starts from where its part began) */
			path_new_part(out);
			path_point(out, ox + x * k, oy + y * k);
			break;
		}
		last = up;
	}
	if (out->n && out->parts[out->n - 1].n <= 1)
		out->n--, free(out->parts[out->n].xy);
}
