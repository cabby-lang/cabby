/* world_tumble.h: shapes that tumble (part of world.c, included after
 * world_exact.h)
 *
 * A shape that tumbles falls as the rest do, and turns as well: a crate
 * pushed off a ledge tips over the edge, lands on a corner and rolls onto
 * a face; a ball rolls, spinning. It's a rigid body: a box (the box round
 * its shape, as made) or a ball, with a mass, a velocity and a spin. Each
 * frame, in two steps, it's pulled down, meets what it touches at points
 * (its corners in what's solid, and what's solid's corners in it), and is
 * pushed apart from it there, ten times over (each push changing how it
 * moves and spins, as Erin Catto's Box2D does); and slowed there by its
 * friction. Something that doesn't move holds; another that tumbles is
 * pushed back as much, by their masses. What falls but doesn't tumble (a
 * hero) meets it as it does a shape that doesn't move, solid where its
 * triangles are, and pushes it as it goes. */

typedef struct Rigid {
	uint32_t gen;         /* the shape it's for (its slot's use) */
	int made;
	double q[4];          /* how it's turned: w, x, y, z */
	D3 spin;              /* radians a second, round each way (the world's) */
	D3 half;              /* its box's half-sizes, its own way */
	D3 off;               /* its box's middle, from its place, its own way */
	double yaw, pitch, roll;   /* the angles written to the shape last (changed: it was turned by hand) */
	int quiet;            /* frames it's hardly moved, touching (asleep after a while) */
} Rigid;

static Rigid *rigids;
static int cap_rigids;

/* a shape's mass, in kilograms: its own, or its size times its density */
static double shape_mass(const Shape *s)
{
	if (s->mass > 0)
		return s->mass;
	double k = s->scale;
	double v;
	if (s->model >= 0) {
		V3 lo = models[s->model].lo, hi = models[s->model].hi;
		v = (hi.x - lo.x) * (hi.y - lo.y) * (hi.z - lo.z) * k * k * k;
	} else if (s->mesh == MESH_BALL) {
		double r = s->w / 2 * k;
		v = 4.0 / 3.0 * M_PI * r * r * r;
	} else {
		v = s->w * k * (s->mesh == MESH_PLANE ? 0.01 : s->h * k) * s->d * k;
	}
	if (v < 1e-9)
		v = 1e-9;
	return v * s->density;
}

/* quaternions: q = a then b (b's turn, then a's) */
static void q_mul(const double *a, const double *b, double *o)
{
	double w = a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3];
	double x = a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2];
	double y = a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1];
	double z = a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0];
	o[0] = w, o[1] = x, o[2] = y, o[3] = z;
}

static void q_matrix(const double *q, double R[3][3])
{
	double w = q[0], x = q[1], y = q[2], z = q[3];
	R[0][0] = 1 - 2 * (y * y + z * z), R[0][1] = 2 * (x * y - z * w), R[0][2] = 2 * (x * z + y * w);
	R[1][0] = 2 * (x * y + z * w), R[1][1] = 1 - 2 * (x * x + z * z), R[1][2] = 2 * (y * z - x * w);
	R[2][0] = 2 * (x * z - y * w), R[2][1] = 2 * (y * z + x * w), R[2][2] = 1 - 2 * (x * x + y * y);
}

/* a shape's angles (round y, then x, then z) as a quaternion */
static void q_of_angles(double yaw, double pitch, double roll, double *q)
{
	double y[4] = { cos(yaw * M_PI / 360), 0, sin(yaw * M_PI / 360), 0 };
	double x[4] = { cos(pitch * M_PI / 360), sin(pitch * M_PI / 360), 0, 0 };
	double z[4] = { cos(roll * M_PI / 360), 0, 0, sin(roll * M_PI / 360) };
	double yx[4];
	q_mul(y, x, yx);
	q_mul(yx, z, q);
}

/* and back */
static void angles_of_q(const double *q, double *yaw, double *pitch, double *roll)
{
	double R[3][3];
	q_matrix(q, R);
	double sp = -R[1][2];
	sp = sp > 1 ? 1 : sp < -1 ? -1 : sp;
	*pitch = asin(sp) * 180 / M_PI;
	if (fabs(sp) < 0.999999) {
		*yaw = atan2(R[0][2], R[2][2]) * 180 / M_PI;
		*roll = atan2(R[1][0], R[1][1]) * 180 / M_PI;
	} else {
		/* (straight up or down: the roll counted in the yaw) */
		*yaw = atan2(-R[2][0], R[0][0]) * 180 / M_PI;
		*roll = 0;
	}
}

static D3 m3_apply(double R[3][3], D3 v)
{
	return (D3){ R[0][0] * v.x + R[0][1] * v.y + R[0][2] * v.z, R[1][0] * v.x + R[1][1] * v.y + R[1][2] * v.z,
		     R[2][0] * v.x + R[2][1] * v.y + R[2][2] * v.z };
}

static D3 m3_back(double R[3][3], D3 v)   /* (the transpose: the world's way to its own) */
{
	return (D3){ R[0][0] * v.x + R[1][0] * v.y + R[2][0] * v.z, R[0][1] * v.x + R[1][1] * v.y + R[2][1] * v.z,
		     R[0][2] * v.x + R[1][2] * v.y + R[2][2] * v.z };
}

/* a tumbling shape's rigid body, kept from frame to frame */
static Rigid *rigid_of(const Shape *s)
{
	int slot = (int)(s - shapes);
	if (nshapes > cap_rigids) {
		int was = cap_rigids;
		cap_rigids = nshapes * 2;
		rigids = realloc(rigids, sizeof *rigids * (size_t)cap_rigids);
		memset(rigids + was, 0, sizeof *rigids * (size_t)(cap_rigids - was));
	}
	Rigid *r = &rigids[slot];
	if (!r->made || r->gen != s->gen) {
		memset(r, 0, sizeof *r);
		r->made = 1;
		r->gen = s->gen;
		r->yaw = 1e9;   /* (its angles read below) */
	}
	if (r->yaw != s->yaw || r->pitch != s->pitch || r->roll != s->roll) {
		/* (turned by hand, or new: its angles, as a quaternion) */
		q_of_angles(s->yaw, s->pitch, s->roll, r->q);
		r->yaw = s->yaw, r->pitch = s->pitch, r->roll = s->roll;
		r->quiet = 0;
	}
	/* its box, its own way: the box round its shape, as made */
	double k = s->scale;
	V3 lo, hi;
	double sx = k, sy = k, sz = k;
	if (s->model >= 0) {
		lo = models[s->model].lo, hi = models[s->model].hi;
	} else {
		const Mesh *me = s->own ? s->own : &meshes[s->mesh];
		lo = me->lo, hi = me->hi;
		if (!s->own)
			sx = s->w * k, sy = (s->mesh == MESH_PLANE ? 0.01 : s->h) * k, sz = s->d * k;
	}
	r->half = (D3){ (hi.x - lo.x) / 2 * sx, (hi.y - lo.y) / 2 * sy, (hi.z - lo.z) / 2 * sz };
	r->off = (D3){ (hi.x + lo.x) / 2 * sx, (hi.y + lo.y) / 2 * sy, (hi.z + lo.z) / 2 * sz };
	if (r->half.x < 0.005)
		r->half.x = 0.005;
	if (r->half.y < 0.005)
		r->half.y = 0.005;
	if (r->half.z < 0.005)
		r->half.z = 0.005;
	return r;
}

/* ---- a frame's bodies and contacts */

typedef struct TBody {
	int slot;             /* the shape's */
	Rigid *r;
	int ball;
	int cyl;              /* a cylinder: round, its axis its own y (it rolls) */
	double radius;
	D3 x, v;              /* its middle (its box's), its velocity */
	double R[3][3];
	double inv_mass;
	D3 inv_inertia;       /* (its own way) */
	double friction, bounce;
	int touching;
	double iw[3][3];      /* (its inverse inertia, the world's way, as it's turned now) */
	int iw_ok;
	int on;               /* (what it stands on: a slot and 1; -1, nothing) */
} TBody;

typedef struct TContact {
	int a, b;             /* the bodies (b: -1, something that doesn't move; o_slot it) */
	int o_slot;
	D3 p, n;              /* where, and the way that pushes a out (from b) */
	double depth;
	double jn;            /* (pushed so far: along n, and across) */
	D3 jt;
	double target;        /* (the speed apart it bounces to) */
} TContact;

static TBody *tb;
static int ntb, cap_tb;
static D3 *tb_lo, *tb_hi;    /* (each body's box, this step) */
static int *tb_order;        /* (the bodies, left to right) */
static int *stills, cap_stills;   /* (what doesn't move, that they might meet) */
static int cap_tb_box;

static int by_left(const void *x, const void *y)
{
	double a = tb_lo[*(const int *)x].x, b = tb_lo[*(const int *)y].x;
	return a < b ? -1 : a > b;
}
static TContact *tc;
static int ntc, cap_tc;

static void add_contact(int a, int b, int o_slot, D3 p, D3 n, double depth)
{
	if (ntc == cap_tc)
		tc = realloc(tc, sizeof *tc * (size_t)(cap_tc = cap_tc * 2 + 64));
	tc[ntc++] = (TContact){ a, b, o_slot, p, n, depth, 0, { 0, 0, 0 }, 0 };
}

/* (its inverse inertia, the world's way, worked out once as it's turned:
 * R, its own inverse inertia, R turned back) */
static void body_iw(TBody *b)
{
	double (*R)[3] = b->R;
	double d[3] = { b->inv_inertia.x, b->inv_inertia.y, b->inv_inertia.z };
	for (int r = 0; r < 3; r++)
		for (int c = 0; c < 3; c++)
			b->iw[r][c] = R[r][0] * d[0] * R[c][0] + R[r][1] * d[1] * R[c][1] + R[r][2] * d[2] * R[c][2];
	b->iw_ok = 1;
}

/* the inverse inertia, the world's way, times v */
static D3 inv_inertia_times(const TBody *b, D3 v)
{
	if (b->iw_ok)
		return m3_apply((double (*)[3])b->iw, v);
	double R[3][3];
	memcpy(R, b->R, sizeof R);
	D3 l = m3_back(R, v);
	l = (D3){ l.x * b->inv_inertia.x, l.y * b->inv_inertia.y, l.z * b->inv_inertia.z };
	return m3_apply(R, l);
}

/* a body's 8 corners, in the world (a little in, k 0.98: a box on another
 * the same size meets it, its corners not on the other's edges) */
static void corners_at(const TBody *b, D3 *c, double k)
{
	double R[3][3];
	memcpy(R, b->R, sizeof R);
	D3 h = d3_scale(b->r->half, k);
	for (int i = 0; i < 8; i++) {
		D3 l = { i & 1 ? h.x : -h.x, i & 2 ? h.y : -h.y, i & 4 ? h.z : -h.z };
		c[i] = d3_add(b->x, m3_apply(R, l));
	}
}

/* a point inside a body's box: how far, and the way out (nearest face) */
static int inside_box(const TBody *b, D3 p, D3 *out, double *depth)
{
	double R[3][3];
	memcpy(R, b->R, sizeof R);
	D3 l = m3_back(R, d3_sub(p, b->x)), h = b->r->half;
	double dx = h.x - fabs(l.x), dy = h.y - fabs(l.y), dz = h.z - fabs(l.z);
	if (dx <= 0 || dy <= 0 || dz <= 0)
		return 0;
	D3 way;
	if (dx <= dy && dx <= dz)
		way = (D3){ l.x >= 0 ? 1 : -1, 0, 0 }, *depth = dx;
	else if (dy <= dz)
		way = (D3){ 0, l.y >= 0 ? 1 : -1, 0 }, *depth = dy;
	else
		way = (D3){ 0, 0, l.z >= 0 ? 1 : -1 }, *depth = dz;
	*out = m3_apply(R, way);
	return 1;
}

static void corners_of(const TBody *b, D3 *c);

/* ---- cylinders: points round their two rims (what meets the ground,
 * a wall, another shape), and a point inside one */

#define RIM 24

static int cyl_points(const TBody *b, D3 *p)
{
	double R[3][3];
	memcpy(R, b->R, sizeof R);
	double r = b->r->half.x, h = b->r->half.y;
	int n = 0;
	for (int e = -1; e <= 1; e += 2)
		for (int k = 0; k < RIM; k++) {
			double a = 2 * M_PI * k / RIM;
			p[n++] = d3_add(b->x, m3_apply(R, (D3){ r * cos(a), e * h, r * sin(a) }));
		}
	return n;
}

static int inside_cyl(const TBody *b, D3 p, D3 *out, double *depth)
{
	double R[3][3];
	memcpy(R, b->R, sizeof R);
	D3 l = m3_back(R, d3_sub(p, b->x));
	double r = b->r->half.x, h = b->r->half.y;
	double d = sqrt(l.x * l.x + l.z * l.z);
	double dr = r - d, dh = h - fabs(l.y);
	if (dr <= 0 || dh <= 0)
		return 0;
	if (dr < dh && d > 1e-9)
		*out = m3_apply(R, (D3){ l.x / d, 0, l.z / d }), *depth = dr;
	else
		*out = m3_apply(R, (D3){ 0, l.y >= 0 ? 1 : -1, 0 }), *depth = dh;
	return 1;
}

/* a body's points (a box's corners, a cylinder's rims), and a point in it */
static int body_points(const TBody *b, D3 *p)
{
	if (b->cyl)
		return cyl_points(b, p);
	corners_of(b, p);
	return 8;
}

static int inside_body(const TBody *b, D3 p, D3 *out, double *depth)
{
	return b->cyl ? inside_cyl(b, p, out, depth) : inside_box(b, p, out, depth);
}

/* the nearest point of a cylinder to p */
static D3 nearest_in_cyl(const TBody *b, D3 p)
{
	double R[3][3];
	memcpy(R, b->R, sizeof R);
	D3 l = m3_back(R, d3_sub(p, b->x));
	double r = b->r->half.x, h = b->r->half.y;
	double d = sqrt(l.x * l.x + l.z * l.z);
	if (d > r)
		l.x *= r / d, l.z *= r / d;
	l.y = fmax(-h, fmin(h, l.y));
	return d3_add(b->x, m3_apply(R, l));
}

/* the nearest point of a body's box to p */
static D3 nearest_in_cyl(const TBody *b, D3 p);

static D3 nearest_in_box(const TBody *b, D3 p)
{
	if (b->cyl)
		return nearest_in_cyl(b, p);
	double R[3][3];
	memcpy(R, b->R, sizeof R);
	D3 l = m3_back(R, d3_sub(p, b->x)), h = b->r->half;
	l = (D3){ fmax(-h.x, fmin(l.x, h.x)), fmax(-h.y, fmin(l.y, h.y)), fmax(-h.z, fmin(l.z, h.z)) };
	return d3_add(b->x, m3_apply(R, l));
}

static void corners_of(const TBody *b, D3 *c) { corners_at(b, c, 1); }

/* ---- two boxes, each turned its own way (a box that doesn't move,
 * lined up with the world, is one too): the way they're least far into
 * each other (separating axes: the 3 ways each faces, and the 9 across
 * them), then each one's corners in the other, as deep along it */

typedef struct OBox {
	D3 x;                 /* its middle */
	D3 ax[3];             /* the ways it faces */
	D3 h;                 /* half its size each way */
} OBox;

static OBox obox_of(const TBody *b)
{
	OBox o;
	o.x = b->x;
	for (int k = 0; k < 3; k++)
		o.ax[k] = (D3){ b->R[0][k], b->R[1][k], b->R[2][k] };
	o.h = b->r->half;
	return o;
}

static double obox_reach(const OBox *o, D3 n)
{
	return o->h.x * fabs(d3_dot(o->ax[0], n)) + o->h.y * fabs(d3_dot(o->ax[1], n)) + o->h.z * fabs(d3_dot(o->ax[2], n));
}

static void obox_corners(const OBox *o, D3 *c)
{
	for (int i = 0; i < 8; i++)
		c[i] = d3_add(o->x, d3_add(d3_scale(o->ax[0], i & 1 ? o->h.x : -o->h.x),
					   d3_add(d3_scale(o->ax[1], i & 2 ? o->h.y : -o->h.y), d3_scale(o->ax[2], i & 4 ? o->h.z : -o->h.z))));
}

static int obox_holds(const OBox *o, D3 p, double margin)
{
	D3 d = d3_sub(p, o->x);
	return fabs(d3_dot(d, o->ax[0])) <= o->h.x + margin && fabs(d3_dot(d, o->ax[1])) <= o->h.y + margin &&
	       fabs(d3_dot(d, o->ax[2])) <= o->h.z + margin;
}

/* the way that pushes a out of b, and how far: 0 if they don't meet */
static int obox_sat(const OBox *a, const OBox *b, D3 *n, double *depth)
{
	D3 t = d3_sub(a->x, b->x);
	double best = 1e300;
	D3 way = { 0, 1, 0 };
	for (int k = 0; k < 15; k++) {
		D3 L = k < 3 ? a->ax[k] : k < 6 ? b->ax[k - 3] : d3_cross(a->ax[(k - 6) / 3], b->ax[(k - 6) % 3]);
		double len = d3_len(L);
		if (len < 1e-6)
			continue;
		L = d3_scale(L, 1 / len);
		double over = obox_reach(a, L) + obox_reach(b, L) - fabs(d3_dot(t, L));
		if (over <= 0)
			return 0;
		if (k >= 6)
			over = over * 1.05 + 0.001;   /* (a face's way, rather, when nearly the same: steadier) */
		if (over < best) {
			best = over;
			way = d3_dot(t, L) >= 0 ? L : d3_scale(L, -1);
		}
	}
	*n = way;
	*depth = best;
	return 1;
}

/* a (body ia) and b (body ib, or -1 and slot j: still) met: contacts at
 * the corners of each in the other */
static void obox_contacts(int ia, int ib, int j, const OBox *a, const OBox *b)
{
	D3 n;
	double depth;
	if (!obox_sat(a, b, &n, &depth))
		return;
	double top_b = d3_dot(n, b->x) + obox_reach(b, n), bottom_a = d3_dot(n, a->x) - obox_reach(a, n);
	D3 c[8];
	obox_corners(a, c);
	for (int k = 0; k < 8; k++) {
		double d = top_b - d3_dot(n, c[k]);
		if (d > 0 && d <= depth + 0.05 && obox_holds(b, c[k], 0.02))
			add_contact(ia, ib, j, c[k], n, d);
	}
	obox_corners(b, c);
	for (int k = 0; k < 8; k++) {
		double d = d3_dot(n, c[k]) - bottom_a;
		if (d > 0 && d <= depth + 0.05 && obox_holds(a, c[k], 0.02))
			add_contact(ia, ib, j, c[k], n, d);
	}
}

/* body i met with something solid that doesn't move (slot j) */
static void contacts_still(int i, int j)
{
	TBody *a = &tb[i];
	Shape *o = &shapes[j];
	D3 c[2 * RIM];
	int nc = 0;
	if (!a->ball)
		nc = body_points(a, c);
	if (is_exact(o)) {
		Exact *e = exact_of(o);
		if (!e)
			return;
		if (a->ball) {
			Body bb = { 1, a->x, a->radius, d3_sub(a->x, (D3){ a->radius, a->radius, a->radius }),
				    d3_add(a->x, (D3){ a->radius, a->radius, a->radius }) };
			int nf = exact_near(e, bb.lo, bb.hi);
			for (int f = 0; f < nf; f++) {
				D3 n;
				double in = ball_into_tri(&bb, &e->tri[near_found[f]], &n);
				if (in > 0)
					add_contact(i, -1, j, d3_sub(a->x, d3_scale(n, a->radius)), n, in);
			}
			return;
		}
		for (int k = 0; k < nc; k++) {
			D3 m = { 0.25, 0.25, 0.25 };
			int nf = exact_near(e, d3_sub(c[k], m), d3_add(c[k], m));
			double best = 1e300;   /* (the face it's least far behind: the way out of a thin wedge is its top, not its bottom) */
			D3 bn = { 0, 1, 0 };
			for (int f = 0; f < nf; f++) {
				const Tri *t = &e->tri[near_found[f]];
				double s = d3_dot(t->n, d3_sub(c[k], t->a));
				if (s >= 0 || s < -0.1)
					continue;   /* (in front, or further behind than a step goes: another face's) */
				/* (in front of the triangle's face, inside its edges) */
				D3 q = d3_sub(c[k], d3_scale(t->n, s));
				D3 near = nearest_on_tri(q, t);
				if (d3_len(d3_sub(near, q)) > 1e-6)
					continue;
				if (-s < best)
					best = -s, bn = t->n;
			}
			/* (inside it: out along that face, that face's the first met; one
			 * met first is another's, and it's outside, as a point under
			 * a ramp's thin end is) */
			if (best < 1e300) {
				D3 dummy;
				if (ray_exact(o, c[k], bn, best + 0.01, &dummy) >= best - 1e-6)
					add_contact(i, -1, j, c[k], bn, best);
			}
		}
		/* (and the triangles' corners in it: a crate on a rock's point) */
		D3 lo = a->x, hi = a->x;
		for (int k = 0; k < nc; k++)
			lo = d3_lo(lo, c[k]), hi = d3_hi(hi, c[k]);
		int nf = exact_near(e, lo, hi);
		for (int f = 0; f < nf && f < 64; f++) {
			const Tri *t = &e->tri[near_found[f]];
			D3 pts[3] = { t->a, t->b, t->c };
			for (int v = 0; v < 3; v++) {
				D3 out;
				double in;
				if (inside_body(a, pts[v], &out, &in) && in < 0.25)
					add_contact(i, -1, j, pts[v], d3_scale(out, -1), in);
			}
		}
		return;
	}
	Body ob = still[j];
	int plane = o->model < 0 && o->mesh == MESH_PLANE;
	int nparts = solid_parts(o);
	for (int pk = 0; pk < (nparts ? nparts : 1); pk++) {
		Body b = ob;
		if (nparts) {
			V3 lo, hi;
			part_box(o, pk, &lo, &hi);
			b.ball = 0;
			b.lo = (D3){ lo.x, lo.y, lo.z }, b.hi = (D3){ hi.x, hi.y, hi.z };
		}
		if (a->ball) {
			Body ab = { 1, a->x, a->radius, d3_sub(a->x, (D3){ a->radius, a->radius, a->radius }),
				    d3_add(a->x, (D3){ a->radius, a->radius, a->radius }) };
			D3 n;
			double depth;
			if (contact(&ab, &b, plane, &n, &depth) && depth > 0)
				add_contact(i, -1, j, d3_sub(a->x, d3_scale(n, a->radius)), n, depth);
			continue;
		}
		if (b.ball) {
			/* (a ball that doesn't move: the box's nearest point to its middle) */
			D3 q = nearest_in_box(a, b.c);
			D3 d = d3_sub(q, b.c);
			double len = d3_len(d);
			if (len < b.r && len > 1e-9)
				add_contact(i, -1, j, q, d3_scale(d, 1 / len), b.r - len);
			continue;
		}
		if (plane) {
			double y = (b.lo.y + b.hi.y) / 2;
			for (int k = 0; k < nc; k++)
				if (c[k].y < y && c[k].y > y - 0.5 && c[k].x >= b.lo.x && c[k].x <= b.hi.x && c[k].z >= b.lo.z &&
				    c[k].z <= b.hi.z)
					add_contact(i, -1, j, c[k], (D3){ 0, 1, 0 }, y - c[k].y);
			continue;
		}
		if (a->cyl) {
			/* a cylinder: its rims' points in the box, the box's corners in it */
			for (int k = 0; k < nc; k++) {
				D3 p = c[k];
				double dx0 = p.x - b.lo.x, dx1 = b.hi.x - p.x, dy0 = p.y - b.lo.y, dy1 = b.hi.y - p.y,
				       dz0 = p.z - b.lo.z, dz1 = b.hi.z - p.z;
				if (dx0 <= 0 || dx1 <= 0 || dy0 <= 0 || dy1 <= 0 || dz0 <= 0 || dz1 <= 0)
					continue;
				double m = fmin(fmin(fmin(dx0, dx1), fmin(dy0, dy1)), fmin(dz0, dz1));
				D3 n = m == dy1 ? (D3){ 0, 1, 0 } : m == dy0 ? (D3){ 0, -1, 0 } : m == dx0 ? (D3){ -1, 0, 0 }
				       : m == dx1 ? (D3){ 1, 0, 0 } : m == dz0 ? (D3){ 0, 0, -1 } : (D3){ 0, 0, 1 };
				add_contact(i, -1, j, p, n, m);
			}
			for (int k = 0; k < 8; k++) {
				D3 p = { k & 1 ? b.hi.x : b.lo.x, k & 2 ? b.hi.y : b.lo.y, k & 4 ? b.hi.z : b.lo.z }, out;
				double in;
				if (inside_cyl(a, p, &out, &in))
					add_contact(i, -1, j, p, d3_scale(out, -1), in);
			}
			continue;
		}
		/* a box lined up with the world */
		OBox oa = obox_of(a), obb = { d3_scale(d3_add(b.lo, b.hi), 0.5), { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } },
					     d3_scale(d3_sub(b.hi, b.lo), 0.5) };
		obox_contacts(i, -1, j, &oa, &obb);
	}
}

/* two bodies that tumble, met */
static void contacts_between(int i, int k)
{
	TBody *a = &tb[i], *b = &tb[k];
	if (a->ball && b->ball) {
		D3 d = d3_sub(a->x, b->x);
		double len = d3_len(d), r = a->radius + b->radius;
		if (len < r && len > 1e-9) {
			D3 n = d3_scale(d, 1 / len);
			add_contact(i, k, -1, d3_add(b->x, d3_scale(n, b->radius)), n, r - len);
		}
		return;
	}
	if (a->ball || b->ball) {
		TBody *ball = a->ball ? a : b, *box = a->ball ? b : a;
		D3 q = nearest_in_box(box, ball->x);
		D3 d = d3_sub(ball->x, q);
		double len = d3_len(d);
		if (len >= ball->radius || len < 1e-9)
			return;
		D3 n = d3_scale(d, 1 / len);   /* (from the box to the ball) */
		if (ball == a)
			add_contact(i, k, -1, q, n, ball->radius - len);
		else
			add_contact(i, k, -1, q, d3_scale(n, -1), ball->radius - len);
		return;
	}
	if (a->cyl || b->cyl) {
		/* (a cylinder: each one's points in the other) */
		D3 p[2 * RIM], out;
		double in;
		int np = body_points(a, p);
		for (int m = 0; m < np; m++)
			if (inside_body(b, p[m], &out, &in))
				add_contact(i, k, -1, p[m], out, in);
		np = body_points(b, p);
		for (int m = 0; m < np; m++)
			if (inside_body(a, p[m], &out, &in))
				add_contact(i, k, -1, p[m], d3_scale(out, -1), in);
		return;
	}
	OBox oa = obox_of(a), ob = obox_of(b);
	obox_contacts(i, k, -1, &oa, &ob);
}

/* the velocity of a body at a point (or of what doesn't move: its own) */
static D3 point_velocity(int b, int o_slot, D3 p)
{
	if (b < 0) {
		Shape *o = &shapes[o_slot];
		return o->falls ? (D3){ 0, 0, 0 } : (D3){ o->vx, o->vy, o->vz };
	}
	return d3_add(tb[b].v, d3_cross(tb[b].r->spin, d3_sub(p, tb[b].x)));
}

static void push_body(int b, D3 p, D3 j)
{
	if (b < 0)
		return;
	TBody *t = &tb[b];
	t->v = d3_add(t->v, d3_scale(j, t->inv_mass));
	t->r->spin = d3_add(t->r->spin, inv_inertia_times(t, d3_cross(d3_sub(p, t->x), j)));
}

/* how much a push along n at p changes the speed apart there (its inverse) */
static double push_mass(const TContact *c, D3 n)
{
	double k = 0;
	for (int s = 0; s < 2; s++) {
		int b = s ? c->b : c->a;
		if (b < 0)
			continue;
		TBody *t = &tb[b];
		D3 r = d3_sub(c->p, t->x);
		D3 rn = d3_cross(r, n);
		k += t->inv_mass + d3_dot(rn, inv_inertia_times(t, rn));
	}
	return k > 1e-12 ? 1 / k : 0;
}

static void solve_contact(TContact *c, double dt)
{
	TBody *a = &tb[c->a];
	D3 vrel = d3_sub(point_velocity(c->a, -1, c->p), point_velocity(c->b, c->o_slot, c->p));
	double vn = d3_dot(vrel, c->n);
	/* (pushed apart: to stop going in, and bounce; how far in it is, put
	 * right after, by moving it, so it doesn't gain speed from that) */
	double want = c->target;
	double mn = push_mass(c, c->n);
	double dj = (want - vn) * mn;
	double was = c->jn;
	c->jn = fmax(was + dj, 0);
	dj = c->jn - was;
	push_body(c->a, c->p, d3_scale(c->n, dj));
	push_body(c->b, c->p, d3_scale(c->n, -dj));
	/* friction: across, no more than the friction times how hard it's pushed */
	vrel = d3_sub(point_velocity(c->a, -1, c->p), point_velocity(c->b, c->o_slot, c->p));
	D3 vt = d3_sub(vrel, d3_scale(c->n, d3_dot(vrel, c->n)));
	double vtl = d3_len(vt);
	if (vtl < 1e-9)
		return;
	D3 t = d3_scale(vt, 1 / vtl);
	double mt = push_mass(c, t);
	double mu = a->friction;
	if (c->b >= 0)
		mu = sqrt(mu * tb[c->b].friction);
	else
		mu = sqrt(mu * fmax(shapes[c->o_slot].friction, 0.0));
	D3 jt_was = c->jt;
	D3 jt = d3_sub(jt_was, d3_scale(t, vtl * mt));
	double most = mu * c->jn, len = d3_len(jt);
	if (len > most)
		jt = d3_scale(jt, most / len);
	D3 djt = d3_sub(jt, jt_was);
	c->jt = jt;
	push_body(c->a, c->p, djt);
	push_body(c->b, c->p, d3_scale(djt, -1));
}

/* ---- joints: a shape that tumbles held to another (or to the world) at
 * a point (a pin), on a line it turns round (a hinge: a door, a wheel),
 * or no further than a rope's length from it. Each is pushed, as its
 * contacts are, ten times a step, until the two points are one (or the
 * rope's no longer than it is) and the two axes are one; a hinge's motor
 * turns it at a speed, no harder than its strength; its limits stop it
 * turning past them. */

enum { JOINT_PIN, JOINT_HINGE, JOINT_ROPE };

typedef struct Joint {
	int world, alive;
	int kind;
	int a, b;             /* the shapes' slots (b: -1, the world) */
	uint32_t a_gen, b_gen;
	D3 la, lb;            /* where it's held: in a's own frame (from its middle), in b's (from its place, or middle) */
	D3 axa, axb;          /* a hinge's line, each's own way */
	D3 refa, refb;        /* (a line across it, each's own way: how far it's turned) */
	double length;        /* a rope's */
	int motor;
	double speed, strength;   /* radians a second; newton metres */
	int limited;
	double low, high;     /* radians */
	/* (this step: where, the ways, and how hard it's been pushed) */
	D3 pa, pb, ra, rb, A, B;
	double motor_push, limit_push, rope_push;
	int ia, ib;           /* the bodies (ib -1: held still) */
} Joint;

static Joint *joints;
static int njoints;

static int *tb_of;        /* (a slot's body this frame: -1 none) */
static int cap_tb_of;

/* a shape that doesn't tumble: its place and turn (it holds its end) */
static void still_frame(const Shape *s, D3 *x, double R[3][3])
{
	double q[4];
	q_of_angles(s->yaw, s->pitch, s->roll, q);
	q_matrix(q, R);
	*x = (D3){ s->x, s->y, s->z };
}

/* where each end of a joint is, and its ways, now */
static int joint_frame(Joint *j)
{
	if (j->a < 0 || j->a >= nshapes || shapes[j->a].gen != j->a_gen || !shapes[j->a].alive || !shapes[j->a].tumbles)
		return 0;
	if (j->b >= 0 && (j->b >= nshapes || shapes[j->b].gen != j->b_gen || !shapes[j->b].alive))
		return 0;
	j->ia = tb_of[j->a];
	j->ib = j->b >= 0 ? tb_of[j->b] : -1;
	if (j->ia < 0)
		return 0;
	TBody *a = &tb[j->ia];
	double Ra[3][3], Rb[3][3];
	memcpy(Ra, a->R, sizeof Ra);
	D3 xb = { 0, 0, 0 };
	if (j->ib >= 0) {
		memcpy(Rb, tb[j->ib].R, sizeof Rb);
		xb = tb[j->ib].x;
	} else if (j->b >= 0) {
		still_frame(&shapes[j->b], &xb, Rb);
	} else {
		memset(Rb, 0, sizeof Rb);
		Rb[0][0] = Rb[1][1] = Rb[2][2] = 1;
	}
	j->ra = m3_apply(Ra, j->la);
	j->pa = d3_add(a->x, j->ra);
	j->pb = d3_add(xb, m3_apply(Rb, j->lb));
	j->rb = d3_sub(j->pb, xb);
	j->A = m3_apply(Ra, j->axa);
	j->B = m3_apply(Rb, j->axb);
	a->r->quiet = 0;   /* (held: never asleep) */
	if (j->ib >= 0)
		tb[j->ib].r->quiet = 0;
	return 1;
}

static D3 body_spin(int b) { return b >= 0 ? tb[b].r->spin : (D3){ 0, 0, 0 }; }
static D3 body_vel(int b) { return b >= 0 ? tb[b].v : (D3){ 0, 0, 0 }; }

static D3 spin_push(int b, D3 v)   /* (the inverse inertia times v; 0 for what's held still) */
{
	return b >= 0 ? inv_inertia_times(&tb[b], v) : (D3){ 0, 0, 0 };
}

static void push_at(int b, D3 r, D3 p)
{
	if (b < 0)
		return;
	tb[b].v = d3_add(tb[b].v, d3_scale(p, tb[b].inv_mass));
	tb[b].r->spin = d3_add(tb[b].r->spin, inv_inertia_times(&tb[b], d3_cross(r, p)));
}

static void turn_push(int b, D3 t)   /* (a push that only turns) */
{
	if (b < 0)
		return;
	tb[b].r->spin = d3_add(tb[b].r->spin, inv_inertia_times(&tb[b], t));
}

/* the two points made one */
static void solve_point(Joint *j, double dt)
{
	D3 vrel = d3_sub(d3_add(body_vel(j->ia), d3_cross(body_spin(j->ia), j->ra)),
			 d3_add(body_vel(j->ib), d3_cross(body_spin(j->ib), j->rb)));
	D3 err = d3_sub(j->pa, j->pb);
	D3 want = d3_sub(d3_scale(err, -0.2 / dt), vrel);
	double im = tb[j->ia].inv_mass + (j->ib >= 0 ? tb[j->ib].inv_mass : 0);
	double K[3][3];
	D3 e[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	for (int c = 0; c < 3; c++) {
		D3 col = d3_add(d3_scale(e[c], im), d3_cross(spin_push(j->ia, d3_cross(j->ra, e[c])), j->ra));
		if (j->ib >= 0)
			col = d3_add(col, d3_cross(spin_push(j->ib, d3_cross(j->rb, e[c])), j->rb));
		K[0][c] = col.x, K[1][c] = col.y, K[2][c] = col.z;
	}
	double det = K[0][0] * (K[1][1] * K[2][2] - K[1][2] * K[2][1]) - K[0][1] * (K[1][0] * K[2][2] - K[1][2] * K[2][0]) +
		     K[0][2] * (K[1][0] * K[2][1] - K[1][1] * K[2][0]);
	if (fabs(det) < 1e-12)
		return;
	double w[3] = { want.x, want.y, want.z }, P[3];
	for (int c = 0; c < 3; c++) {
		double M[3][3];
		memcpy(M, K, sizeof M);
		for (int r = 0; r < 3; r++)
			M[r][c] = w[r];
		P[c] = (M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) +
			M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0])) / det;
	}
	D3 imp = { P[0], P[1], P[2] };
	push_at(j->ia, j->ra, imp);
	push_at(j->ib, j->rb, d3_scale(imp, -1));
}

/* a turn along t, of the two (one turned, the other back), so the speed
 * they turn apart along t is want: how hard (its push, limited) */
static double solve_turn(Joint *j, D3 t, double want, double *acc, double lo, double hi)
{
	double k = d3_dot(t, spin_push(j->ia, t)) + d3_dot(t, spin_push(j->ib, t));
	if (k < 1e-12)
		return 0;
	double now = d3_dot(d3_sub(body_spin(j->ia), body_spin(j->ib)), t);
	double l = (want - now) / k;
	if (acc) {
		double was = *acc;
		*acc = fmax(lo, fmin(hi, was + l));
		l = *acc - was;
	}
	turn_push(j->ia, d3_scale(t, l));
	turn_push(j->ib, d3_scale(t, -l));
	return l;
}

static double hinge_angle(const Joint *j, double Ra[3][3], double Rb[3][3])
{
	D3 a = m3_apply(Ra, j->refa), b = m3_apply(Rb, j->refb);
	return atan2(d3_dot(d3_cross(b, a), j->A), d3_dot(a, b));
}

static void solve_joint(Joint *j, double dt)
{
	if (j->kind == JOINT_ROPE) {
		D3 d = d3_sub(j->pa, j->pb);
		double len = d3_len(d);
		if (len <= j->length || len < 1e-9)
			return;
		D3 n = d3_scale(d, 1 / len);
		D3 vrel = d3_sub(d3_add(body_vel(j->ia), d3_cross(body_spin(j->ia), j->ra)),
				 d3_add(body_vel(j->ib), d3_cross(body_spin(j->ib), j->rb)));
		double vn = d3_dot(vrel, n);
		D3 rna = d3_cross(j->ra, n), rnb = d3_cross(j->rb, n);
		double k = tb[j->ia].inv_mass + d3_dot(rna, spin_push(j->ia, rna));
		if (j->ib >= 0)
			k += tb[j->ib].inv_mass + d3_dot(rnb, spin_push(j->ib, rnb));
		double l = -(vn + 0.2 / dt * (len - j->length)) / k;
		double was = j->rope_push;
		j->rope_push = fmin(was + l, 0);   /* (a rope pulls, never pushes) */
		l = j->rope_push - was;
		push_at(j->ia, j->ra, d3_scale(n, l));
		push_at(j->ib, j->rb, d3_scale(n, -l));
		return;
	}
	solve_point(j, dt);
	if (j->kind != JOINT_HINGE)
		return;
	/* the two lines kept one: turned toward each other, across */
	D3 A = j->A;
	D3 t1 = fabs(A.x) < 0.9 ? d3_cross(A, (D3){ 1, 0, 0 }) : d3_cross(A, (D3){ 0, 1, 0 });
	t1 = d3_scale(t1, 1 / d3_len(t1));
	D3 t2 = d3_cross(A, t1);
	D3 err = d3_cross(A, j->B);
	solve_turn(j, t1, 0.2 / dt * d3_dot(t1, err), NULL, 0, 0);
	solve_turn(j, t2, 0.2 / dt * d3_dot(t2, err), NULL, 0, 0);
	if (j->motor)
		solve_turn(j, A, j->speed, &j->motor_push, -j->strength * dt, j->strength * dt);
	if (j->limited) {
		double Ra[3][3], Rb[3][3];
		memcpy(Ra, tb[j->ia].R, sizeof Ra);
		D3 xb;
		if (j->ib >= 0)
			memcpy(Rb, tb[j->ib].R, sizeof Rb);
		else if (j->b >= 0)
			still_frame(&shapes[j->b], &xb, Rb);
		else {
			memset(Rb, 0, sizeof Rb);
			Rb[0][0] = Rb[1][1] = Rb[2][2] = 1;
		}
		double ang = hinge_angle(j, Ra, Rb);
		if (ang < j->low)
			solve_turn(j, A, 0.2 / dt * (j->low - ang), &j->limit_push, 0, 1e300);
		else if (ang > j->high)
			solve_turn(j, A, 0.2 / dt * (j->high - ang), &j->limit_push, -1e300, 0);
	}
}

/* two shapes held by a joint don't meet each other */
static int held_together(int sa, int sb)
{
	for (int k = 0; k < njoints; k++)
		if (joints[k].alive && ((joints[k].a == sa && joints[k].b == sb) || (joints[k].a == sb && joints[k].b == sa)))
			return 1;
	return 0;
}

/* one frame for every shape that tumbles in a world */
static void tumble_step(int64_t world_id, double gravity)
{
	ntb = 0;
	for (int i = 0; i < nshapes; i++) {
		Shape *s = &shapes[i];
		if (s->world != world_id || !s->alive || !s->tumbles || s->joined)
			continue;
		if (ntb == cap_tb)
			tb = realloc(tb, sizeof *tb * (size_t)(cap_tb = cap_tb * 2 + 16));
		TBody *b = &tb[ntb++];
		memset(b, 0, sizeof *b);
		b->slot = i;
		b->r = rigid_of(s);
		b->ball = s->model < 0 && s->mesh == MESH_BALL;
		b->cyl = s->model < 0 && !s->own && s->mesh == MESH_CYLINDER;
		b->radius = s->w / 2 * s->scale;
		q_matrix(b->r->q, b->R);
		b->x = d3_add((D3){ s->x, s->y, s->z }, m3_apply(b->R, b->r->off));
		b->v = (D3){ s->vx, s->vy, s->vz };
		double m = shape_mass(s);
		b->inv_mass = 1 / m;
		D3 h = b->r->half;
		if (b->ball) {
			double I = 0.4 * m * b->radius * b->radius;
			b->inv_inertia = (D3){ 1 / I, 1 / I, 1 / I };
		} else if (b->cyl) {
			double r = h.x, tall = 2 * h.y;
			double side = m * (3 * r * r + tall * tall) / 12, round = 0.5 * m * r * r;
			b->inv_inertia = (D3){ 1 / side, 1 / round, 1 / side };
		} else {
			b->inv_inertia = (D3){ 3 / (m * (h.y * h.y + h.z * h.z)), 3 / (m * (h.x * h.x + h.z * h.z)),
					       3 / (m * (h.x * h.x + h.y * h.y)) };
		}
		b->friction = s->friction;
		b->bounce = s->bounce;
		body_iw(b);
	}
	if (!ntb)
		return;
	if (nshapes > cap_tb_of)
		tb_of = realloc(tb_of, sizeof *tb_of * (size_t)(cap_tb_of = nshapes * 2));
	for (int i = 0; i < nshapes; i++)
		tb_of[i] = -1;
	for (int i = 0; i < ntb; i++)
		tb_of[tb[i].slot] = i;
	int any_joint = 0;
	for (int k = 0; k < njoints; k++)
		any_joint |= joints[k].alive && joints[k].world == world_id;
	/* (what doesn't move, once: it doesn't, this step) */
	int nstills = 0;
	for (int j = 0; j < nshapes; j++) {
		Shape *o = &shapes[j];
		if (o->world != world_id || !o->alive || !o->solid)
			continue;
		Shape *root = &shapes[roots[j] - 1];
		if (root->tumbles || root->falls)
			continue;   /* (another that tumbles: below; one that falls meets it itself) */
		if (nstills == cap_stills)
			stills = realloc(stills, sizeof *stills * (size_t)(cap_stills = cap_stills * 2 + 64));
		stills[nstills++] = j;
	}
	if (ntb > cap_tb_box) {
		cap_tb_box = ntb * 2;
		tb_lo = realloc(tb_lo, sizeof *tb_lo * (size_t)cap_tb_box);
		tb_hi = realloc(tb_hi, sizeof *tb_hi * (size_t)cap_tb_box);
		tb_order = realloc(tb_order, sizeof *tb_order * (size_t)cap_tb_box);
	}
	const int steps = 2;
	double dt = PHYSICS_DT / steps;
	for (int step = 0; step < steps; step++) {
		for (int i = 0; i < ntb; i++) {
			if (tb[i].r->quiet > 30)
				continue;   /* (asleep: still, on something) */
			tb[i].v.y -= gravity * dt;
		}
		/* what each meets: what doesn't move (unless it's asleep on it),
		 * then each other, only those whose boxes overlap (found left to
		 * right: many crates, not each against every other) */
		ntc = 0;
		for (int i = 0; i < ntb; i++) {
			TBody *a = &tb[i];
			D3 reach = a->ball ? (D3){ a->radius, a->radius, a->radius }
					   : (D3){ fabs(a->R[0][0]) * a->r->half.x + fabs(a->R[0][1]) * a->r->half.y + fabs(a->R[0][2]) * a->r->half.z,
						   fabs(a->R[1][0]) * a->r->half.x + fabs(a->R[1][1]) * a->r->half.y + fabs(a->R[1][2]) * a->r->half.z,
						   fabs(a->R[2][0]) * a->r->half.x + fabs(a->R[2][1]) * a->r->half.y + fabs(a->R[2][2]) * a->r->half.z };
			tb_lo[i] = d3_sub(a->x, reach), tb_hi[i] = d3_add(a->x, reach);
			tb_order[i] = i;
		}
		qsort(tb_order, (size_t)ntb, sizeof *tb_order, by_left);
		for (int i = 0; i < ntb; i++) {
			TBody *a = &tb[i];
			if (a->r->quiet > 30)
				continue;   /* (asleep: it stays as it is on what it's on) */
			D3 lo = tb_lo[i], hi = tb_hi[i];
			for (int q = 0; q < nstills; q++) {
				int j = stills[q];
				if (j == a->slot || roots[j] == a->slot + 1)
					continue;   /* (its own parts) */
				Body ob = still[j];
				if (ob.lo.x > hi.x || ob.hi.x < lo.x || ob.lo.y > hi.y || ob.hi.y < lo.y || ob.lo.z > hi.z ||
				    ob.hi.z < lo.z)
					continue;
				if (any_joint && held_together(a->slot, j))
					continue;   /* (a door doesn't meet the post it hangs on) */
				contacts_still(i, j);
			}
		}
		for (int oi = 0; oi < ntb; oi++) {
			int i = tb_order[oi];
			for (int ok = oi + 1; ok < ntb && tb_lo[tb_order[ok]].x <= tb_hi[i].x; ok++) {
				int k = tb_order[ok];
				if (tb_lo[k].y > tb_hi[i].y || tb_hi[k].y < tb_lo[i].y || tb_lo[k].z > tb_hi[i].z || tb_hi[k].z < tb_lo[i].z)
					continue;
				if (tb[i].r->quiet > 30 && tb[k].r->quiet > 30)
					continue;   /* (both asleep) */
				int x = i < k ? i : k, y = i < k ? k : i;
				if (!any_joint || !held_together(tb[x].slot, tb[y].slot))
					contacts_between(x, y);
			}
		}
		/* blows that break something: what's due to break isn't met */
		int kept = 0;
		for (int c = 0; c < ntc; c++) {
			TContact *t = &tc[c];
			D3 vrel = d3_sub(point_velocity(t->a, -1, t->p), point_velocity(t->b, t->o_slot, t->p));
			double speed = -d3_dot(vrel, t->n);
			Shape *sa = &shapes[tb[t->a].slot], *sb = t->b >= 0 ? &shapes[tb[t->b].slot] : &shapes[t->o_slot];
			int gone = 0;
			if (sa->melts && (sb->falls || sb->tumbles))
				melt_due(sa);   /* (touched by what moves) */
			if (sb->melts)
				melt_due(sb);
			if (speed > 0) {
				gone |= break_due(sa, t->p, d3_scale(vrel, -1), speed);
				gone |= break_due(sb, t->p, vrel, speed);
			}
			if (!gone && !(sa->broken || sb->broken))
				tc[kept++] = *t;
		}
		ntc = kept;
		for (int c = 0; c < ntc; c++) {
			TContact *t = &tc[c];
			D3 vrel = d3_sub(point_velocity(t->a, -1, t->p), point_velocity(t->b, t->o_slot, t->p));
			double vn = d3_dot(vrel, t->n);
			double e = tb[t->a].bounce;
			t->target = vn < -1.0 ? -e * vn : 0;
			tb[t->a].touching = 1;
			if (t->b >= 0)
				tb[t->b].touching = 1;
			/* (woken: something new touching it, moving) */
			if (fabs(vn) > 0.2) {
				tb[t->a].r->quiet = 0;
				if (t->b >= 0)
					tb[t->b].r->quiet = 0;
			}
		}
		int live = 0;
		for (int k = 0; k < njoints; k++) {
			Joint *j = &joints[k];
			if (!j->alive || j->world != world_id)
				continue;
			if (!joint_frame(j)) {
				j->alive = 0;   /* (one of its shapes gone, or no longer tumbling) */
				continue;
			}
			j->motor_push = j->limit_push = j->rope_push = 0;
			live = 1;
		}
		for (int it = 0; it < 10; it++) {
			for (int c = 0; c < ntc; c++)
				solve_contact(&tc[c], dt);
			for (int k = 0; live && k < njoints; k++)
				if (joints[k].alive && joints[k].world == world_id)
					solve_joint(&joints[k], dt);
		}
		/* out of what it went into: the deepest point of each pair, partly,
		 * by their masses (moved, not given speed) */
		for (int c = 0; c < ntc; c++) {
			TContact *t = &tc[c];
			/* (a pair's contacts are found together, one after another) */
			int deepest = 1;
			for (int d = c - 1; d >= 0 && deepest && tc[d].a == t->a && tc[d].b == t->b && tc[d].o_slot == t->o_slot; d--)
				if (tc[d].depth >= t->depth)
					deepest = 0;
			for (int d = c + 1; d < ntc && deepest && tc[d].a == t->a && tc[d].b == t->b && tc[d].o_slot == t->o_slot; d++)
				if (tc[d].depth > t->depth)
					deepest = 0;
			if (!deepest)
				continue;
			double out = fmax(t->depth - 0.003, 0) * 0.5;
			double ia = tb[t->a].inv_mass, ib = t->b >= 0 ? tb[t->b].inv_mass : 0;
			if (out <= 0 || ia + ib <= 0)
				continue;
			tb[t->a].x = d3_add(tb[t->a].x, d3_scale(t->n, out * ia / (ia + ib)));
			if (t->b >= 0)
				tb[t->b].x = d3_sub(tb[t->b].x, d3_scale(t->n, out * ib / (ia + ib)));
		}
		/* moved, and turned, by what it has now */
		for (int i = 0; i < ntb; i++) {
			TBody *b = &tb[i];
			if (b->r->quiet > 30) {
				b->v = (D3){ 0, 0, 0 };
				b->r->spin = (D3){ 0, 0, 0 };
				continue;
			}
			b->x = d3_add(b->x, d3_scale(b->v, dt));
			D3 w = b->r->spin;
			double wq[4] = { 0, w.x, w.y, w.z }, dq[4];
			q_mul(wq, b->r->q, dq);
			for (int k = 0; k < 4; k++)
				b->r->q[k] += 0.5 * dt * dq[k];
			double len = sqrt(b->r->q[0] * b->r->q[0] + b->r->q[1] * b->r->q[1] + b->r->q[2] * b->r->q[2] +
					  b->r->q[3] * b->r->q[3]);
			for (int k = 0; k < 4; k++)
				b->r->q[k] /= len;
			q_matrix(b->r->q, b->R);
			body_iw(b);
		}
	}
	/* what each stands on (an asleep one: as it was) */
	for (int i = 0; i < ntb; i++)
		tb[i].on = -1;
	for (int c = 0; c < ntc; c++) {
		int on = tc[c].b >= 0 ? tb[tc[c].b].slot + 1 : tc[c].o_slot + 1;
		if (tc[c].n.y > 0.7)
			tb[tc[c].a].on = on;
		if (tc[c].b >= 0 && tc[c].n.y < -0.7)
			tb[tc[c].b].on = tb[tc[c].a].slot + 1;
	}
	/* written back to the shapes */
	for (int i = 0; i < ntb; i++) {
		TBody *b = &tb[i];
		Shape *s = &shapes[b->slot];
		Rigid *r = b->r;
		if (r->quiet > 30) {
			s->vx = s->vy = s->vz = 0;
			continue;   /* (asleep: as it was, on what it was on) */
		}
		/* (a little slowing in the air, and on the ground more, as rolling does) */
		r->spin = d3_scale(r->spin, b->touching ? 0.995 : 0.999);
		double speed = d3_len(b->v), turn = d3_len(r->spin);
		if (b->touching && speed < 0.06 && turn < 0.1)
			r->quiet++;
		else
			r->quiet = 0;
		D3 place = d3_sub(b->x, m3_apply(b->R, r->off));
		s->x = place.x, s->y = place.y, s->z = place.z;
		s->vx = b->v.x, s->vy = b->v.y, s->vz = b->v.z;
		angles_of_q(r->q, &s->yaw, &s->pitch, &s->roll);
		r->yaw = s->yaw, r->pitch = s->pitch, r->roll = s->roll;
		s->on_ground = b->on >= 0;
		s->standing_on = b->on >= 0 ? b->on : 0;
		moved(world_id, b->slot + 1);
	}
}

/* a shape that falls (s) meeting one that tumbles (o) at p, along n (from
 * o to s): o pushed back, by their masses */
static void push_tumbler(Shape *s, Shape *o, D3 p, D3 n)
{
	Rigid *r = rigid_of(o);
	double R[3][3];
	q_matrix(r->q, R);
	D3 x = d3_add((D3){ o->x, o->y, o->z }, m3_apply(R, r->off));
	D3 rp = d3_sub(p, x);
	D3 vo = d3_add((D3){ o->vx, o->vy, o->vz }, d3_cross(r->spin, rp));
	D3 vs = { s->vx, s->vy, s->vz };
	double vn = d3_dot(d3_sub(vs, vo), n);
	if (vn >= 0)
		return;
	double mo = shape_mass(o), ms = shape_mass(s);
	TBody t;
	memset(&t, 0, sizeof t);
	t.r = r;
	memcpy(t.R, R, sizeof R);
	t.x = x;
	D3 h = r->half;
	int ball = o->model < 0 && o->mesh == MESH_BALL;
	double rad = o->w / 2 * o->scale;
	t.inv_inertia = ball ? (D3){ 1 / (0.4 * mo * rad * rad), 1 / (0.4 * mo * rad * rad), 1 / (0.4 * mo * rad * rad) }
			     : (D3){ 3 / (mo * (h.y * h.y + h.z * h.z)), 3 / (mo * (h.x * h.x + h.z * h.z)),
				     3 / (mo * (h.x * h.x + h.y * h.y)) };
	D3 rn = d3_cross(rp, n);
	double k = 1 / ms + 1 / mo + d3_dot(rn, inv_inertia_times(&t, rn));
	double j = -vn / k;
	double vy = s->vy;
	s->vx += n.x * j / ms, s->vy += n.y * j / ms, s->vz += n.z * j / ms;
	if ((s->capsule > 0 || s->climb > 0) && !s->was_on_ground && n.y < 0.7 && s->vy > fmax(vy, 0))
		s->vy = fmax(vy, 0);   /* (a hero: as meet_still) */
	o->vx -= n.x * j / mo, o->vy -= n.y * j / mo, o->vz -= n.z * j / mo;
	r->spin = d3_sub(r->spin, inv_inertia_times(&t, d3_scale(rn, j)));
	r->quiet = 0;
}

/* ---- joints, made */

static Joint *new_joint(int64_t a_id, int64_t b_id, int kind, D3 p)
{
	Shape *a = shape(a_id);
	if (!a->tumbles)
		fail("%s", "a joint holds a shape that tumbles (set_tumbles true): this one doesn't");
	Shape *b = b_id ? shape(b_id) : NULL;
	if (b == a)
		fail("%s", "a shape can't be joined to itself");
	joints = realloc(joints, sizeof *joints * (size_t)(njoints + 1));
	Joint *j = &joints[njoints++];
	memset(j, 0, sizeof *j);
	j->world = (int)a->world;
	j->alive = 1;
	j->kind = kind;
	j->a = (int)(a - shapes), j->a_gen = a->gen;
	j->b = b ? (int)(b - shapes) : -1, j->b_gen = b ? b->gen : 0;
	/* its ends, each in its shape's own frame */
	Rigid *ra = rigid_of(a);
	double R[3][3];
	q_matrix(ra->q, R);
	D3 xa = d3_add((D3){ a->x, a->y, a->z }, m3_apply(R, ra->off));
	j->la = m3_back(R, d3_sub(p, xa));
	ra->quiet = 0;
	if (b) {
		D3 xb;
		double Rb[3][3];
		if (b->tumbles) {
			Rigid *rb = rigid_of(b);
			q_matrix(rb->q, Rb);
			xb = d3_add((D3){ b->x, b->y, b->z }, m3_apply(Rb, rb->off));
			rb->quiet = 0;
		} else {
			still_frame(b, &xb, Rb);
		}
		j->lb = m3_back(Rb, d3_sub(p, xb));
	} else {
		j->lb = p;
	}
	return j;
}

/* (b's frame, turned: its way of a world way) */
static D3 b_way(const Joint *j, D3 w)
{
	if (j->b < 0)
		return w;
	Shape *b = &shapes[j->b];
	double R[3][3];
	D3 x;
	if (b->tumbles)
		q_matrix(rigid_of(b)->q, R);
	else
		still_frame(b, &x, R);
	return m3_back(R, w);
}

static D3 a_way(const Joint *j, D3 w)
{
	double R[3][3];
	q_matrix(rigid_of(&shapes[j->a])->q, R);
	return m3_back(R, w);
}

int64_t cby_world_shape_pin(int64_t a, int64_t b, double x, double y, double z)
{
	new_joint(a, b, JOINT_PIN, (D3){ x, y, z });
	return njoints;
}

int64_t cby_world_shape_hinge(int64_t a, int64_t b, double x, double y, double z, double ax, double ay, double az)
{
	D3 axis = { ax, ay, az };
	double len = d3_len(axis);
	if (len < 1e-9)
		fail("%s", "a hinge's line goes some way: not 0, 0, 0");
	axis = d3_scale(axis, 1 / len);
	Joint *j = new_joint(a, b, JOINT_HINGE, (D3){ x, y, z });
	j->axa = a_way(j, axis);
	j->axb = b_way(j, axis);
	D3 across = fabs(axis.x) < 0.9 ? d3_cross(axis, (D3){ 1, 0, 0 }) : d3_cross(axis, (D3){ 0, 1, 0 });
	across = d3_scale(across, 1 / d3_len(across));
	j->refa = a_way(j, across);
	j->refb = b_way(j, across);
	return njoints;
}

int64_t cby_world_shape_rope(int64_t a, int64_t b, double x, double y, double z, double tx, double ty, double tz)
{
	Joint *j = new_joint(a, b, JOINT_ROPE, (D3){ x, y, z });
	/* (its other end, on b) */
	D3 t = { tx, ty, tz };
	if (j->b >= 0) {
		Shape *o = &shapes[j->b];
		double R[3][3];
		D3 xb;
		if (o->tumbles) {
			Rigid *rb = rigid_of(o);
			q_matrix(rb->q, R);
			xb = d3_add((D3){ o->x, o->y, o->z }, m3_apply(R, rb->off));
		} else {
			still_frame(o, &xb, R);
		}
		j->lb = m3_back(R, d3_sub(t, xb));
	} else {
		j->lb = t;
	}
	j->length = d3_len(d3_sub((D3){ x, y, z }, t));
	return njoints;
}

static Joint *joint(int64_t id)
{
	if (id < 1 || id > njoints || !joints[id - 1].alive)
		fail("%s", "that joint has been removed (or a shape it held has)");
	return &joints[id - 1];
}

void cby_world_joint_set_motor(int64_t id, double speed, double strength)
{
	Joint *j = joint(id);
	if (j->kind != JOINT_HINGE)
		fail("%s", "a motor turns a hinge");
	if (!(strength >= 0))
		fail("%s", "a motor's strength is 0 (off) or more, in newton metres");
	j->motor = strength > 0;
	j->speed = speed;
	j->strength = strength;
}

void cby_world_joint_set_limits(int64_t id, double low, double high)
{
	Joint *j = joint(id);
	if (j->kind != JOINT_HINGE)
		fail("%s", "limits are a hinge's");
	if (!(low <= high))
		fail("%s", "a hinge's lowest angle is no more than its highest");
	j->limited = 1;
	j->low = low * M_PI / 180, j->high = high * M_PI / 180;
}

void cby_world_joint_set_length(int64_t id, double len)
{
	Joint *j = joint(id);
	if (j->kind != JOINT_ROPE)
		fail("%s", "a length is a rope's");
	if (!(len >= 0))
		fail("%s", "a rope's length is 0 or more");
	j->length = len;
}

double cby_world_joint_angle(int64_t id)
{
	Joint *j = joint(id);
	if (j->kind != JOINT_HINGE)
		return 0;
	Shape *a = &shapes[j->a];
	double Ra[3][3], Rb[3][3];
	q_matrix(rigid_of(a)->q, Ra);
	D3 xb;
	if (j->b < 0) {
		memset(Rb, 0, sizeof Rb);
		Rb[0][0] = Rb[1][1] = Rb[2][2] = 1;
	} else if (shapes[j->b].tumbles) {
		q_matrix(rigid_of(&shapes[j->b])->q, Rb);
	} else {
		still_frame(&shapes[j->b], &xb, Rb);
	}
	j->A = m3_apply(Ra, j->axa);
	return hinge_angle(j, Ra, Rb) * 180 / M_PI;
}

void cby_world_joint_remove(int64_t id) { joint(id)->alive = 0; }
