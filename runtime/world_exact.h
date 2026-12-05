/* world_exact.h: shapes solid where their triangles are (part of world.c,
 * included into it after its physics' bodies)
 *
 * A shape that doesn't fall, and isn't a plain box (a wedge, a cylinder, a
 * cone, a box turned, a mesh shape, a model), is solid where its triangles
 * are, not the box round it: a wedge is a ramp, a hill made in Blender is
 * a hill. What falls (a box or a ball) meets its triangles one at a time,
 * pushed out along each one's face. The triangles are kept as they stand
 * in the world, in a tree of boxes (each box round the triangles under
 * it), made again only when the shape moves. Rays (ray_hit, and the mouse)
 * use the same triangles. */

typedef struct Tri {
	D3 a, b, c;           /* its corners, in the world */
	D3 n;                 /* the way its face looks */
	D3 lo, hi;            /* the box round it */
} Tri;

typedef struct BNode {
	D3 lo, hi;            /* round all its triangles */
	int left, right;      /* (inner: its two halves) */
	int first, count;     /* (a leaf: count triangles from order[first]) */
} BNode;

typedef struct Exact {
	uint32_t gen;         /* the shape it's for (its slot's use) */
	int made;
	float key[17];        /* its matrix and mesh when made: made again if they change */
	Tri *tri;
	int ntri;
	int *order;
	BNode *node;
	int nnode;
} Exact;

static Exact *exacts;
static int cap_exacts;

/* solid where its triangles are (not falling: what falls is a box or a ball) */
static int is_exact(const Shape *s)
{
	if (s->tumbles)
		return s->model >= 0 || s->mesh != MESH_BALL;   /* (a box that turns as it falls: its triangles, wherever it is) */
	if (s->falls)
		return 0;
	if (s->model >= 0)
		return models[s->model].ntris > 0;
	if (s->own)
		return s->own->ni >= 3;
	if (s->mesh == MESH_WEDGE || s->mesh == MESH_CYLINDER || s->mesh == MESH_CONE)
		return 1;
	return s->mesh == MESH_BOX && (s->yaw != 0 || s->pitch != 0 || s->roll != 0 || s->joined);
}

static int break_due(Shape *s, D3 p, D3 v, double speed);
static void melt_due(Shape *s);

static D3 d3_sub(D3 a, D3 b) { return (D3){ a.x - b.x, a.y - b.y, a.z - b.z }; }
static double d3_dot(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static D3 d3_cross(D3 a, D3 b) { return (D3){ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static D3 d3_scale(D3 a, double k) { return (D3){ a.x * k, a.y * k, a.z * k }; }
static D3 d3_add(D3 a, D3 b) { return (D3){ a.x + b.x, a.y + b.y, a.z + b.z }; }
static double d3_len(D3 a) { return sqrt(d3_dot(a, a)); }

static D3 d3_lo(D3 a, D3 b) { return (D3){ fmin(a.x, b.x), fmin(a.y, b.y), fmin(a.z, b.z) }; }
static D3 d3_hi(D3 a, D3 b) { return (D3){ fmax(a.x, b.x), fmax(a.y, b.y), fmax(a.z, b.z) }; }

static double d3_axis(D3 a, int k) { return k == 0 ? a.x : k == 1 ? a.y : a.z; }

/* the tree over triangles order[first .. first+count): its node's index */
static int bvh_build(Exact *e, int first, int count)
{
	int me = e->nnode++;
	BNode nd = { { 1e300, 1e300, 1e300 }, { -1e300, -1e300, -1e300 }, -1, -1, first, count };
	D3 clo = { 1e300, 1e300, 1e300 }, chi = { -1e300, -1e300, -1e300 };
	for (int i = first; i < first + count; i++) {
		const Tri *t = &e->tri[e->order[i]];
		nd.lo = d3_lo(nd.lo, t->lo);
		nd.hi = d3_hi(nd.hi, t->hi);
		D3 mid = d3_scale(d3_add(t->lo, t->hi), 0.5);
		clo = d3_lo(clo, mid);
		chi = d3_hi(chi, mid);
	}
	if (count > 4) {
		/* (halved along its longest way, at the middle of the triangles' middles) */
		D3 span = d3_sub(chi, clo);
		int k = span.x >= span.y && span.x >= span.z ? 0 : span.y >= span.z ? 1 : 2;
		double cut = (d3_axis(clo, k) + d3_axis(chi, k)) / 2;
		int i = first, j = first + count - 1;
		while (i <= j) {
			const Tri *t = &e->tri[e->order[i]];
			if ((d3_axis(t->lo, k) + d3_axis(t->hi, k)) / 2 < cut) {
				i++;
			} else {
				int x = e->order[i];
				e->order[i] = e->order[j];
				e->order[j--] = x;
			}
		}
		int nleft = i - first;
		if (nleft == 0 || nleft == count)
			nleft = count / 2;   /* (all at one place: halved by count) */
		nd.count = 0;
		e->node[me] = nd;
		int l = bvh_build(e, first, nleft);
		int r = bvh_build(e, first + nleft, count - nleft);
		e->node[me].left = l;
		e->node[me].right = r;
		return me;
	}
	e->node[me] = nd;
	return me;
}

static void add_tri(Exact *e, V3 a, V3 b, V3 c)
{
	Tri t;
	t.a = (D3){ a.x, a.y, a.z };
	t.b = (D3){ b.x, b.y, b.z };
	t.c = (D3){ c.x, c.y, c.z };
	D3 n = d3_cross(d3_sub(t.b, t.a), d3_sub(t.c, t.a));
	double len = d3_len(n);
	if (len < 1e-12)
		return;   /* (no area: nothing to meet) */
	t.n = d3_scale(n, 1 / len);
	t.lo = d3_lo(t.a, d3_lo(t.b, t.c));
	t.hi = d3_hi(t.a, d3_hi(t.b, t.c));
	e->tri[e->ntri++] = t;
}

/* a shape's triangles as it stands now (made again if it moved) */
static Exact *exact_of(const Shape *s)
{
	int slot = (int)(s - shapes);
	if (slot < 0 || slot >= nshapes)
		return NULL;
	if (nshapes > cap_exacts) {
		int was = cap_exacts;
		cap_exacts = nshapes * 2;
		exacts = realloc(exacts, sizeof *exacts * (size_t)cap_exacts);
		memset(exacts + was, 0, sizeof *exacts * (size_t)(cap_exacts - was));
	}
	Exact *e = &exacts[slot];
	M4 m = shape_matrix(s);
	float key[17];
	memcpy(key, m.m, sizeof m.m);
	key[16] = (float)(s->model >= 0 ? 1000000 + s->model : s->own ? -1 : s->mesh);
	if (e->made && e->gen == s->gen && memcmp(key, e->key, sizeof key) == 0 && !(s->own && s->own->remade))
		return e;
	e->made = 1;
	e->gen = s->gen;
	memcpy(e->key, key, sizeof key);
	e->ntri = 0;
	e->nnode = 0;
	int most;
	if (s->model >= 0) {
		const Model *md = &models[s->model];
		most = md->ntris;
		e->tri = realloc(e->tri, sizeof *e->tri * (size_t)(most ? most : 1));
		for (int t = 0; t < md->ntris; t++) {
			const float *f = md->tris + 9 * t;
			add_tri(e, m_point(&m, v3(f[0], f[1], f[2])), m_point(&m, v3(f[3], f[4], f[5])),
				m_point(&m, v3(f[6], f[7], f[8])));
		}
	} else {
		const Mesh *me = s->own ? s->own : &meshes[s->mesh];
		most = me->ni / 3;
		e->tri = realloc(e->tri, sizeof *e->tri * (size_t)(most ? most : 1));
		for (int t = 0; t + 2 < me->ni; t += 3) {
			const float *p0 = me->v + VERT * me->ix[t], *p1 = me->v + VERT * me->ix[t + 1],
				    *p2 = me->v + VERT * me->ix[t + 2];
			add_tri(e, m_point(&m, v3(p0[0], p0[1], p0[2])), m_point(&m, v3(p1[0], p1[1], p1[2])),
				m_point(&m, v3(p2[0], p2[1], p2[2])));
		}
	}
	e->order = realloc(e->order, sizeof *e->order * (size_t)(e->ntri ? e->ntri : 1));
	for (int i = 0; i < e->ntri; i++)
		e->order[i] = i;
	e->node = realloc(e->node, sizeof *e->node * (size_t)(2 * e->ntri + 1));
	if (e->ntri)
		bvh_build(e, 0, e->ntri);
	return e;
}

/* the triangles whose boxes meet a box: their numbers, into near_found (grown) */
static int *near_found;
static int cap_near_found;

static int exact_near(const Exact *e, D3 lo, D3 hi)
{
	int nfound = 0;
	if (!e->nnode)
		return 0;
	int stack[64], top = 0;
	stack[top++] = 0;
	while (top) {
		const BNode *nd = &e->node[stack[--top]];
		if (nd->lo.x > hi.x || nd->hi.x < lo.x || nd->lo.y > hi.y || nd->hi.y < lo.y || nd->lo.z > hi.z ||
		    nd->hi.z < lo.z)
			continue;
		if (nd->count == 0) {
			if (top < 62) {
				stack[top++] = nd->left;
				stack[top++] = nd->right;
			}
			continue;
		}
		for (int i = nd->first; i < nd->first + nd->count; i++) {
			const Tri *t = &e->tri[e->order[i]];
			if (t->lo.x > hi.x || t->hi.x < lo.x || t->lo.y > hi.y || t->hi.y < lo.y || t->lo.z > hi.z ||
			    t->hi.z < lo.z)
				continue;
			if (nfound == cap_near_found)
				near_found = realloc(near_found, sizeof *near_found * (size_t)(cap_near_found = cap_near_found * 2 + 64));
			near_found[nfound++] = e->order[i];
		}
	}
	return nfound;
}

/* (a triangle's corners projected on an axis, and a box's half-extent on it,
 * apart: the box and triangle don't meet) */
static int apart_on(D3 axis, D3 v0, D3 v1, D3 v2, D3 e)
{
	double p0 = d3_dot(v0, axis), p1 = d3_dot(v1, axis), p2 = d3_dot(v2, axis);
	double r = e.x * fabs(axis.x) + e.y * fabs(axis.y) + e.z * fabs(axis.z);
	double lo = fmin(p0, fmin(p1, p2)), hi = fmax(p0, fmax(p1, p2));
	return lo > r || hi < -r;
}

/* a box (lined up with the world) and a triangle meet (the separating axes) */
static int box_meets_tri(D3 c, D3 e, const Tri *t)
{
	D3 v0 = d3_sub(t->a, c), v1 = d3_sub(t->b, c), v2 = d3_sub(t->c, c);
	D3 f[3] = { d3_sub(v1, v0), d3_sub(v2, v1), d3_sub(v0, v2) };
	D3 u[3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++) {
			D3 ax = d3_cross(u[i], f[j]);
			if (d3_dot(ax, ax) > 1e-18 && apart_on(ax, v0, v1, v2, e))
				return 0;
		}
	for (int i = 0; i < 3; i++)
		if (apart_on(u[i], v0, v1, v2, e))
			return 0;
	return !apart_on(t->n, v0, v1, v2, e);
}

/* how far a box (a) goes into a triangle's face, from the front: 0 if it
 * doesn't, or it's behind it (its middle) */
static double box_into_tri(const Body *a, const Tri *t)
{
	D3 c = d3_scale(d3_add(a->lo, a->hi), 0.5), e = d3_scale(d3_sub(a->hi, a->lo), 0.5);
	double from = d3_dot(t->n, d3_sub(c, t->a));
	if (from < 0)
		return 0;
	double r = e.x * fabs(t->n.x) + e.y * fabs(t->n.y) + e.z * fabs(t->n.z);
	if (from >= r || !box_meets_tri(c, e, t))
		return 0;
	return r - from;
}

/* the nearest point to p on a triangle */
static D3 nearest_on_tri(D3 p, const Tri *t)
{
	D3 ab = d3_sub(t->b, t->a), ac = d3_sub(t->c, t->a), ap = d3_sub(p, t->a);
	double d1 = d3_dot(ab, ap), d2 = d3_dot(ac, ap);
	if (d1 <= 0 && d2 <= 0)
		return t->a;
	D3 bp = d3_sub(p, t->b);
	double d3 = d3_dot(ab, bp), d4 = d3_dot(ac, bp);
	if (d3 >= 0 && d4 <= d3)
		return t->b;
	double vc = d1 * d4 - d3 * d2;
	if (vc <= 0 && d1 >= 0 && d3 <= 0)
		return d3_add(t->a, d3_scale(ab, d1 / (d1 - d3)));
	D3 cp = d3_sub(p, t->c);
	double d5 = d3_dot(ab, cp), d6 = d3_dot(ac, cp);
	if (d6 >= 0 && d5 <= d6)
		return t->c;
	double vb = d5 * d2 - d1 * d6;
	if (vb <= 0 && d2 >= 0 && d6 <= 0)
		return d3_add(t->a, d3_scale(ac, d2 / (d2 - d6)));
	double va = d3 * d6 - d5 * d4;
	if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0)
		return d3_add(t->b, d3_scale(d3_sub(t->c, t->b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
	double den = 1 / (va + vb + vc);
	return d3_add(t->a, d3_add(d3_scale(ab, vb * den), d3_scale(ac, vc * den)));
}

/* a ball and a triangle: how far in, and which way out (from the front) */
static double ball_into_tri(const Body *a, const Tri *t, D3 *n)
{
	if (d3_dot(t->n, d3_sub(a->c, t->a)) < 0)
		return 0;
	D3 q = nearest_on_tri(a->c, t);
	D3 d = d3_sub(a->c, q);
	double len = d3_len(d);
	if (len >= a->r)
		return 0;
	*n = len > 1e-9 ? d3_scale(d, 1 / len) : t->n;
	return a->r - len;
}

/* the deepest triangle of an exact shape a body goes into: its depth (0:
 * none), the way out, and how high the triangle goes (for climbing) */
static double exact_contact(const Shape *o, const Body *a, D3 *n, double *top)
{
	Exact *e = exact_of(o);
	if (!e)
		return 0;
	int nf = exact_near(e, a->lo, a->hi);
	double best = 0;
	for (int i = 0; i < nf; i++) {
		const Tri *t = &e->tri[near_found[i]];
		D3 way = t->n;
		double in = a->ball ? ball_into_tri(a, t, &way) : box_into_tri(a, t);
		if (in > best) {
			best = in;
			*n = way;
			*top = t->hi.y;
		}
	}
	return best;
}

/* a box and an exact shape touch (for touches) */
static int exact_touches_box(const Shape *o, V3 lo, V3 hi)
{
	Exact *e = exact_of(o);
	if (!e)
		return 0;
	D3 l = { lo.x, lo.y, lo.z }, h = { hi.x, hi.y, hi.z };
	int nf = exact_near(e, l, h);
	D3 c = d3_scale(d3_add(l, h), 0.5), ext = d3_scale(d3_sub(h, l), 0.5);
	for (int i = 0; i < nf; i++)
		if (box_meets_tri(c, ext, &e->tri[near_found[i]]))
			return 1;
	return 0;
}

/* how far along a ray (from p, the way d goes, d of length 1) it meets a
 * triangle (Möller and Trumbore's way): its distance, or 1e300; *n the
 * triangle's face */
static double ray_tri(D3 p, D3 d, const Tri *t)
{
	D3 e1 = d3_sub(t->b, t->a), e2 = d3_sub(t->c, t->a);
	D3 h = d3_cross(d, e2);
	double det = d3_dot(e1, h);
	if (fabs(det) < 1e-14)
		return 1e300;
	double f = 1 / det;
	D3 s = d3_sub(p, t->a);
	double u = f * d3_dot(s, h);
	if (u < 0 || u > 1)
		return 1e300;
	D3 q = d3_cross(s, e1);
	double v = f * d3_dot(d, q);
	if (v < 0 || u + v > 1)
		return 1e300;
	double dist = f * d3_dot(e2, q);
	return dist >= 0 ? dist : 1e300;
}

/* a ray into a box: the distance it goes in at (1e300: it misses), and the
 * side it goes in by */
static double ray_box(D3 p, D3 d, D3 lo, D3 hi, D3 *n)
{
	double t0 = 0, t1 = 1e300;
	int side = -1;
	double sign = 1;
	for (int k = 0; k < 3; k++) {
		double o = d3_axis(p, k), w = d3_axis(d, k), l = d3_axis(lo, k), h = d3_axis(hi, k);
		if (fabs(w) < 1e-15) {
			if (o < l || o > h)
				return 1e300;
			continue;
		}
		double a = (l - o) / w, b = (h - o) / w;
		double sg = -1;
		if (a > b) {
			double x = a;
			a = b, b = x, sg = 1;
		}
		if (a > t0)
			t0 = a, side = k, sign = sg;
		if (b < t1)
			t1 = b;
		if (t0 > t1)
			return 1e300;
	}
	*n = (D3){ side == 0 ? sign : 0, side == 1 ? sign : 0, side == 2 ? sign : 0 };
	return t0;
}

/* the nearest triangle of an exact shape along a ray */
static double ray_exact(const Shape *o, D3 p, D3 d, double far, D3 *n)
{
	Exact *e = exact_of(o);
	if (!e || !e->nnode)
		return 1e300;
	double best = 1e300;
	int stack[64], top = 0;
	stack[top++] = 0;
	while (top) {
		const BNode *nd = &e->node[stack[--top]];
		D3 dummy;
		double in = ray_box(p, d, nd->lo, nd->hi, &dummy);
		if (in > far || in > best)
			continue;
		if (nd->count == 0) {
			if (top < 62) {
				stack[top++] = nd->left;
				stack[top++] = nd->right;
			}
			continue;
		}
		for (int i = nd->first; i < nd->first + nd->count; i++) {
			const Tri *t = &e->tri[e->order[i]];
			double at = ray_tri(p, d, t);
			if (at < best) {
				best = at;
				*n = d3_dot(t->n, d) > 0 ? d3_scale(t->n, -1) : t->n;
			}
		}
	}
	return best;
}

static float ray_exact_v(const Shape *o, V3 p, V3 d)
{
	D3 n;
	double t = ray_exact(o, (D3){ p.x, p.y, p.z }, (D3){ d.x, d.y, d.z }, 1e300, &n);
	return t >= 1e30 ? 1e30f : (float)t;
}

static int exact_touching(const Shape *a, const Shape *b, V3 al, V3 ah, V3 bl, V3 bh, int *meet)
{
	if (is_exact(b)) {
		*meet = exact_touches_box(b, al, ah);
		return 1;
	}
	if (is_exact(a)) {
		*meet = exact_touches_box(a, bl, bh);
		return 1;
	}
	return 0;
}

/* ---- rays: what's the first solid shape along one (what's under the
 * hero's feet, in front of a car), but not what it starts inside (the
 * hero, a ray from its middle down) */

static double ray_last_dist;
static D3 ray_last_at, ray_last_n;

static int64_t ray_hit(int64_t world_id, D3 p, D3 d, double far)
{
	double len = d3_len(d);
	if (len < 1e-12)
		return 0;
	d = d3_scale(d, 1 / len);
	int64_t best = 0;
	double best_t = far;
	D3 best_n = { 0, 1, 0 };
	for (int i = 0; i < nshapes; i++) {
		Shape *s = &shapes[i];
		if (s->world != world_id || !s->alive || !s->solid)
			continue;
		V3 vlo, vhi;
		shape_box(s, &vlo, &vhi);
		D3 lo = { vlo.x, vlo.y, vlo.z }, hi = { vhi.x, vhi.y, vhi.z }, n;
		double t = ray_box(p, d, lo, hi, &n);
		if (t > best_t)
			continue;
		if (is_exact(s)) {
			t = ray_exact(s, p, d, best_t, &n);
		} else if (s->model < 0 && s->mesh == MESH_BALL && !s->joined) {
			D3 c = { s->x, s->y, s->z };
			double r = s->w / 2 * s->scale;
			D3 m = d3_sub(p, c);
			double b = d3_dot(m, d), cc = d3_dot(m, m) - r * r;
			if (cc <= 0)
				continue;   /* (it starts inside it) */
			double disc = b * b - cc;
			if (disc < 0 || b > 0)
				continue;
			t = -b - sqrt(disc);
			n = d3_scale(d3_sub(d3_add(p, d3_scale(d, t)), c), 1 / r);
		} else {
			if (p.x > lo.x && p.x < hi.x && p.y > lo.y && p.y < hi.y && p.z > lo.z && p.z < hi.z)
				continue;   /* (it starts inside it) */
			int nparts = solid_parts(s);
			if (nparts) {
				t = 1e300;
				for (int k = 0; k < nparts; k++) {
					V3 plo, phi;
					part_box(s, k, &plo, &phi);
					D3 pn;
					double pt = ray_box(p, d, (D3){ plo.x, plo.y, plo.z }, (D3){ phi.x, phi.y, phi.z }, &pn);
					if (pt < t)
						t = pt, n = pn;
				}
			}
		}
		if (t < best_t) {
			best_t = t;
			best = id_of(i);
			best_n = n;
		}
	}
	ray_last_dist = best ? best_t : 0;
	ray_last_at = best ? d3_add(p, d3_scale(d, best_t)) : p;
	ray_last_n = best_n;
	return best;
}

int64_t cby_world_ray(int64_t id, double x, double y, double z, double dx, double dy, double dz, double far)
{
	world(id);
	return ray_hit(id, (D3){ x, y, z }, (D3){ dx, dy, dz }, far > 0 ? far : 1e300);
}
double cby_world_ray_distance(void) { return ray_last_dist; }
double cby_world_ray_x(void) { return ray_last_at.x; }
double cby_world_ray_y(void) { return ray_last_at.y; }
double cby_world_ray_z(void) { return ray_last_at.z; }
double cby_world_ray_nx(void) { return ray_last_n.x; }
double cby_world_ray_ny(void) { return ray_last_n.y; }
double cby_world_ray_nz(void) { return ray_last_n.z; }
