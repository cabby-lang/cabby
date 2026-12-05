/* world_break.h: shapes that shatter (part of world.c, included after
 * world_cloth.h)
 *
 * A shape that breaks (set_breaks: the speed, in metres a second, of a
 * blow it shatters at) is hit at least that hard, by something that
 * falls or tumbles into it or it into something: it's gone, hidden and no
 * longer solid (broken: true), and in its place are pieces of it, sent
 * on as it was going and outward from the blow, spinning. Shards, to
 * begin with: its box cut again and again by flat cuts at random (each
 * piece cut, the biggest first, through a point near its middle; a pane's
 * first few cuts go through it, not along it, and through where it was
 * hit, so it cracks out from there like glass), each piece drawn as it
 * is and meeting what's around it as the box round it. Or blocks
 * (set_shards false): its box cut at uneven places each way, each piece
 * a box. What hit it goes on
 * through, as if it weren't there. Breaking is put off to the end of the
 * frame (its pieces are new shapes, and the shapes are being gone
 * through), and the pieces don't break again. */

typedef struct Break {
	int slot;
	uint32_t gen;
	int melt;             /* (it melts, rather than breaking) */
	D3 at;                /* where it was hit */
	D3 v;                 /* how fast what hit it was going (into it) */
} Break;

static Break *breaks_due;
static int nbreaks_due, cap_breaks_due;

/* it's hit, at p, by something going v into it (n: the way out of it, to
 * what hit it), as fast along n as speed: due to break, if that's enough */
static int break_due(Shape *s, D3 p, D3 v, double speed)
{
	if (s->breaks <= 0 || s->broken || speed < s->breaks)
		return 0;
	for (int k = 0; k < nbreaks_due; k++)
		if (breaks_due[k].slot == (int)(s - shapes) && breaks_due[k].gen == s->gen)
			return 1;
	if (nbreaks_due == cap_breaks_due)
		breaks_due = realloc(breaks_due, sizeof *breaks_due * (size_t)(cap_breaks_due = cap_breaks_due * 2 + 8));
	breaks_due[nbreaks_due++] = (Break){ (int)(s - shapes), s->gen, 0, p, v };
	return 1;
}

/* it's touched by something that moves: due to melt, if it melts */
static void melt_due(Shape *s)
{
	if (!s->melts || s->melted || s->broken)
		return;
	for (int k = 0; k < nbreaks_due; k++)
		if (breaks_due[k].slot == (int)(s - shapes) && breaks_due[k].gen == s->gen)
			return;
	if (nbreaks_due == cap_breaks_due)
		breaks_due = realloc(breaks_due, sizeof *breaks_due * (size_t)(cap_breaks_due = cap_breaks_due * 2 + 8));
	breaks_due[nbreaks_due++] = (Break){ (int)(s - shapes), s->gen, 1, { s->x, s->y, s->z }, { 0, 0, 0 } };
}

/* (the same pieces each time a shape breaks the same way) */
static uint32_t break_seed;
static double break_random(void)
{
	break_seed = break_seed * 1664525u + 1013904223u;
	return (double)(break_seed >> 8) / 16777216.0;
}

/* cuts across a length into n pieces, uneven: their n + 1 edges (0 to 1) */
static void break_cuts(int n, double *cut)
{
	cut[0] = 0, cut[n] = 1;
	for (int i = 1; i < n; i++)
		cut[i] = ((double)i + (break_random() - 0.5) * 0.6) / n;
}

static int break_count(double len, double piece)
{
	int n = (int)ceil(len / piece);
	return n < 1 ? 1 : n > 5 ? 5 : n;
}

/* ---- shards: a piece of it, a convex solid, as its faces (each a flat
 * polygon, its corners in order) */

#define CHUNK_FACES 48
#define CHUNK_CORNERS 32

typedef struct Chunk {
	int nf;
	int nv[CHUNK_FACES];
	D3 v[CHUNK_FACES][CHUNK_CORNERS];
} Chunk;

static void chunk_box(Chunk *c, D3 lo, D3 hi)
{
	static const int f[6][4] = { { 0, 2, 6, 4 }, { 1, 5, 7, 3 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 }, { 0, 1, 3, 2 }, { 4, 6, 7, 5 } };
	c->nf = 6;
	for (int i = 0; i < 6; i++) {
		c->nv[i] = 4;
		for (int k = 0; k < 4; k++) {
			int b = f[i][k];
			c->v[i][k] = (D3){ b & 1 ? hi.x : lo.x, b & 2 ? hi.y : lo.y, b & 4 ? hi.z : lo.z };
		}
	}
}

static void chunk_bounds(const Chunk *c, D3 *lo, D3 *hi)
{
	*lo = (D3){ 1e300, 1e300, 1e300 }, *hi = (D3){ -1e300, -1e300, -1e300 };
	for (int i = 0; i < c->nf; i++)
		for (int k = 0; k < c->nv[i]; k++)
			*lo = d3_lo(*lo, c->v[i][k]), *hi = d3_hi(*hi, c->v[i][k]);
}

/* c cut by the plane through p, facing n: the part in front (a), behind
 * (b); 0 if the cut misses it, or leaves a piece too thin to keep */
static int chunk_cut(const Chunk *c, D3 p, D3 n, Chunk *a, Chunk *b)
{
	D3 cap[CHUNK_FACES * 2];
	int ncap = 0;
	a->nf = b->nf = 0;
	for (int i = 0; i < c->nf; i++) {
		int m = c->nv[i];
		D3 fa[CHUNK_CORNERS + 2], fb[CHUNK_CORNERS + 2];
		int na = 0, nb = 0;
		for (int k = 0; k < m; k++) {
			D3 u = c->v[i][k], w = c->v[i][(k + 1) % m];
			double du = d3_dot(d3_sub(u, p), n), dw = d3_dot(d3_sub(w, p), n);
			if (du >= 0 && na < CHUNK_CORNERS)
				fa[na++] = u;
			if (du < 0 && nb < CHUNK_CORNERS)
				fb[nb++] = u;
			if ((du >= 0) != (dw >= 0)) {
				D3 x = d3_add(u, d3_scale(d3_sub(w, u), du / (du - dw)));
				if (na < CHUNK_CORNERS)
					fa[na++] = x;
				if (nb < CHUNK_CORNERS)
					fb[nb++] = x;
				if (ncap < CHUNK_FACES * 2)
					cap[ncap++] = x;
			}
		}
		if (na >= 3 && a->nf < CHUNK_FACES - 1) {
			a->nv[a->nf] = na;
			memcpy(a->v[a->nf++], fa, sizeof *fa * (size_t)na);
		}
		if (nb >= 3 && b->nf < CHUNK_FACES - 1) {
			b->nv[b->nf] = nb;
			memcpy(b->v[b->nf++], fb, sizeof *fb * (size_t)nb);
		}
	}
	if (ncap < 3 || a->nf < 3 || b->nf < 3)
		return 0;
	/* the cut's face, on both: its corners round its middle, in order */
	D3 mid = { 0, 0, 0 };
	for (int k = 0; k < ncap; k++)
		mid = d3_add(mid, cap[k]);
	mid = d3_scale(mid, 1.0 / ncap);
	D3 u = fabs(n.x) < 0.9 ? (D3){ 1, 0, 0 } : (D3){ 0, 1, 0 };
	u = d3_sub(u, d3_scale(n, d3_dot(u, n)));
	u = d3_scale(u, 1 / d3_len(u));
	D3 v = d3_cross(n, u);
	double ang[CHUNK_FACES * 2];
	for (int k = 0; k < ncap; k++) {
		D3 d = d3_sub(cap[k], mid);
		ang[k] = atan2(d3_dot(d, v), d3_dot(d, u));
	}
	for (int i = 1; i < ncap; i++)   /* (in order round: a few, so one at a time) */
		for (int j = i; j > 0 && ang[j] < ang[j - 1]; j--) {
			double t = ang[j];
			ang[j] = ang[j - 1], ang[j - 1] = t;
			D3 q = cap[j];
			cap[j] = cap[j - 1], cap[j - 1] = q;
		}
	int m = 0;
	for (int k = 0; k < ncap; k++)   /* (each corner once) */
		if (!m || d3_len(d3_sub(cap[k], cap[m - 1])) > 1e-7)
			cap[m++] = cap[k];
	if (m > 1 && d3_len(d3_sub(cap[0], cap[m - 1])) <= 1e-7)
		m--;
	if (m < 3 || m > CHUNK_CORNERS)
		return 0;
	a->nv[a->nf] = m, b->nv[b->nf] = m;
	memcpy(a->v[a->nf++], cap, sizeof *cap * (size_t)m);
	memcpy(b->v[b->nf++], cap, sizeof *cap * (size_t)m);
	/* (neither too thin to keep) */
	D3 lo, hi;
	chunk_bounds(a, &lo, &hi);
	if (fmin(hi.x - lo.x, fmin(hi.y - lo.y, hi.z - lo.z)) < 0.004)
		return 0;
	chunk_bounds(b, &lo, &hi);
	return fmin(hi.x - lo.x, fmin(hi.y - lo.y, hi.z - lo.z)) >= 0.004;
}

/* a chunk's mesh, about c (its middle): each face a fan of triangles,
 * facing out */
static Mesh *chunk_mesh(const Chunk *ch, D3 c)
{
	Mesh *m = mesh_new();
	m->two_sided = 1;
	D3 all = { 0, 0, 0 };
	int count = 0;
	for (int i = 0; i < ch->nf; i++)
		for (int k = 0; k < ch->nv[i]; k++)
			all = d3_add(all, ch->v[i][k]), count++;
	all = d3_scale(all, 1.0 / count);
	for (int i = 0; i < ch->nf; i++) {
		int nv = ch->nv[i];
		const D3 *f = ch->v[i];
		D3 n = { 0, 0, 0 }, fm = { 0, 0, 0 };
		for (int k = 0; k < nv; k++) {
			n = d3_add(n, d3_cross(f[k], f[(k + 1) % nv]));
			fm = d3_add(fm, f[k]);
		}
		double len = d3_len(n);
		if (len < 1e-12)
			continue;
		n = d3_scale(n, 1 / len);
		fm = d3_scale(fm, 1.0 / nv);
		int flip = d3_dot(n, d3_sub(fm, all)) < 0;
		if (flip)
			n = d3_scale(n, -1);
		uint32_t base = (uint32_t)m->nv;
		for (int k = 0; k < nv; k++) {
			D3 p = d3_sub(f[flip ? nv - 1 - k : k], c);
			mesh_vertex(m, (float)p.x, (float)p.y, (float)p.z, (float)n.x, (float)n.y, (float)n.z, 0, 0);
		}
		for (int k = 1; k + 1 < nv; k++)
			mesh_triangle(m, base, base + (uint32_t)k, base + (uint32_t)k + 1);
	}
	mesh_bounds(m);
	return m;
}

static void shatter(int64_t world_id, const Break *b)
{
	Shape *s = &shapes[b->slot];
	if (!s->alive || s->gen != b->gen || s->broken)
		return;
	break_seed = (uint32_t)(b->slot * 2654435761u + s->gen);
	/* its box, its own way, and its place and turn */
	Rigid *r = s->tumbles ? rigid_of(s) : NULL;
	double q[4], R[3][3];
	if (r)
		memcpy(q, r->q, sizeof q);
	else
		q_of_angles(s->yaw, s->pitch, s->roll, q);
	q_matrix(q, R);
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
	D3 size = { (hi.x - lo.x) * sx, (hi.y - lo.y) * sy, (hi.z - lo.z) * sz };
	D3 mid = { (hi.x + lo.x) / 2 * sx, (hi.y + lo.y) / 2 * sy, (hi.z + lo.z) / 2 * sz };
	D3 place = { s->x, s->y, s->z };
	D3 middle = d3_add(place, m3_apply(R, mid));
	double piece = fmax(fmax(size.x, fmax(size.y, size.z)) / 4, 0.08);
	int nx = break_count(size.x, piece), ny = break_count(size.y, piece), nz = break_count(size.z, piece);
	/* (where it was hit, in its own frame, from its middle; and a pattern
	 * of its own for each place it's hit) */
	D3 w = d3_sub(b->at, middle);
	D3 hit = { R[0][0] * w.x + R[1][0] * w.y + R[2][0] * w.z, R[0][1] * w.x + R[1][1] * w.y + R[2][1] * w.z,
		   R[0][2] * w.x + R[1][2] * w.y + R[2][2] * w.z };
	hit.x = fmax(-size.x / 2, fmin(size.x / 2, hit.x));
	hit.y = fmax(-size.y / 2, fmin(size.y / 2, hit.y));
	hit.z = fmax(-size.z / 2, fmin(size.z / 2, hit.z));
	break_seed += (uint32_t)(int)floor(hit.x * 97) * 73856093u ^ (uint32_t)(int)floor(hit.y * 97) * 19349663u ^
		      (uint32_t)(int)floor(hit.z * 97) * 83492791u;
	/* its pieces: each where its middle is (in its own frame), and its
	 * size (a block) or its mesh (a shard) */
	int target = nx * ny * nz;
	if (target < 6)
		target = 6;
	if (target > 40)
		target = 40;
	int npieces = 0;
	D3 *pc = malloc(sizeof *pc * (size_t)target), *pd = malloc(sizeof *pd * (size_t)target);
	Mesh **pm = calloc((size_t)target, sizeof *pm);
	if (s->blocks) {
		double cx[6], cy[6], cz[6];
		break_cuts(nx, cx), break_cuts(ny, cy), break_cuts(nz, cz);
		for (int i = 0; i < nx; i++)
			for (int j = 0; j < ny; j++)
				for (int l = 0; l < nz && npieces < target; l++) {
					D3 a = { (cx[i] - 0.5) * size.x, (cy[j] - 0.5) * size.y, (cz[l] - 0.5) * size.z };
					D3 e = { (cx[i + 1] - 0.5) * size.x, (cy[j + 1] - 0.5) * size.y, (cz[l + 1] - 0.5) * size.z };
					pc[npieces] = d3_scale(d3_add(a, e), 0.5);
					pd[npieces++] = d3_sub(e, a);
				}
	} else {
		Chunk *ch = malloc(sizeof *ch * (size_t)target);
		Chunk *ca = malloc(sizeof *ca), *cb = malloc(sizeof *cb);
		chunk_box(&ch[0], d3_scale(size, -0.5), d3_scale(size, 0.5));
		int n = 1;
		/* (thin, a pane: cut through, not along; its thin way) */
		int thin = -1;
		double big = fmax(size.x, fmax(size.y, size.z));
		if (size.x < big / 4 && size.x <= size.y && size.x <= size.z)
			thin = 0;
		else if (size.y < big / 4 && size.y <= size.z)
			thin = 1;
		else if (size.z < big / 4)
			thin = 2;
		/* a pane: first, cracks out from where it was hit, through all of it */
		int radial = thin >= 0 ? 3 : 0;
		double turn = break_random() * M_PI;
		for (int r0 = 0; r0 < radial; r0++) {
			double a = turn + (r0 + (break_random() - 0.5) * 0.5) * M_PI / radial;
			D3 dir = thin == 0 ? (D3){ 0, cos(a), sin(a) } : thin == 1 ? (D3){ cos(a), 0, sin(a) } : (D3){ cos(a), sin(a), 0 };
			int had = n;
			for (int k = 0; k < had && n < target; k++)
				if (chunk_cut(&ch[k], hit, dir, ca, cb))
					ch[k] = *ca, ch[n++] = *cb;
		}
		/* then the biggest piece cut, again and again, near its middle */
		for (int tries = 0; n < target && tries < target * 8; tries++) {
			int most = 0;
			double size_most = 0;
			for (int k = 0; k < n; k++) {
				D3 lo, hi;
				chunk_bounds(&ch[k], &lo, &hi);
				double m = fmax(hi.x - lo.x, fmax(hi.y - lo.y, hi.z - lo.z));
				if (m > size_most)
					size_most = m, most = k;
			}
			if (size_most < 0.06)
				break;
			D3 lo, hi;
			chunk_bounds(&ch[most], &lo, &hi);
			D3 at = { lo.x + (hi.x - lo.x) * (0.35 + 0.3 * break_random()), lo.y + (hi.y - lo.y) * (0.35 + 0.3 * break_random()),
				  lo.z + (hi.z - lo.z) * (0.35 + 0.3 * break_random()) };
			D3 dir;
			double len;
			do {
				dir = (D3){ break_random() * 2 - 1, break_random() * 2 - 1, break_random() * 2 - 1 };
				if (thin == 0)
					dir.x = 0;
				else if (thin == 1)
					dir.y = 0;
				else if (thin == 2)
					dir.z = 0;
				/* (across its longest way, mostly: pieces not slivers) */
				D3 e = d3_sub(hi, lo);
				dir.x *= 0.5 + e.x / size_most, dir.y *= 0.5 + e.y / size_most, dir.z *= 0.5 + e.z / size_most;
				len = d3_len(dir);
			} while (len < 0.1 || len > 1.8);
			dir = d3_scale(dir, 1 / len);
			if (chunk_cut(&ch[most], at, dir, ca, cb))
				ch[most] = *ca, ch[n++] = *cb;
		}
		for (int k = 0; k < n; k++) {
			D3 lo, hi;
			chunk_bounds(&ch[k], &lo, &hi);
			pc[k] = d3_scale(d3_add(lo, hi), 0.5);
			pd[k] = d3_sub(hi, lo);
			pm[k] = chunk_mesh(&ch[k], pc[k]);
		}
		npieces = n;
		free(ch), free(ca), free(cb);
	}
	D3 v0 = { s->vx, s->vy, s->vz };
	D3 spin = r ? r->spin : (D3){ 0, 0, 0 };
	Color col = s->color;
	char *group = strdup(s->group);
	double density = s->density, bounce = s->bounce, friction = s->friction;
	int slot = b->slot;
	/* gone: hidden, not solid, still (its pieces go on) */
	s->broken = 1;
	s->visible = 0;
	s->solid = 0;
	s->falls = 0;
	s->tumbles = 0;
	double blow = d3_len(b->v);
	for (int k = 0; k < npieces; k++) {
		D3 c = pc[k], d = pd[k];
		D3 at = d3_add(middle, m3_apply(R, c));
		int64_t id = pm[k] ? new_shape(world_id, MESH_BOX, 1, 1, 1, "white", at.x, at.y, at.z)
				   : new_shape(world_id, MESH_BOX, fmax(d.x, 0.01), fmax(d.y, 0.01), fmax(d.z, 0.01), "white", at.x,
					       at.y, at.z);
		Shape *p = shape(id);
		s = &shapes[slot];   /* (shapes may have moved) */
		if (pm[k])
			p->own = pm[k];
		p->color = col;
		free(p->group);
		p->group = strdup(group);
		p->density = density, p->bounce = bounce, p->friction = friction;
		p->falls = 1;
		p->tumbles = 1;
		Rigid *pr = rigid_of(p);
		memcpy(pr->q, q, sizeof q);
		angles_of_q(q, &p->yaw, &p->pitch, &p->roll);
		pr->yaw = p->yaw, pr->pitch = p->pitch, pr->roll = p->roll;
		/* sent on, the way it was going, the way the blow went (less,
		 * further from it), and outward from it */
		D3 from = d3_sub(at, b->at);
		double far = d3_len(from);
		D3 out = far > 1e-9 ? d3_scale(from, 1 / far) : (D3){ 0, 1, 0 };
		double near = 1 / (1 + far * 3);
		D3 v = d3_add(v0, d3_add(d3_scale(b->v, 0.4 * near), d3_scale(out, 0.15 * blow * near + 0.3)));
		p->vx = v.x, p->vy = v.y, p->vz = v.z;
		pr->spin = d3_add(spin, (D3){ (break_random() - 0.5) * 8, (break_random() - 0.5) * 8, (break_random() - 0.5) * 8 });
	}
	free(pc), free(pd), free(pm);
	free(group);
}

/* ---- melting: a shape gone to fluid, as much as it was (its drops where
 * it was: in its ball, its cylinder or its box), its color, going as it
 * went; it's gone (hidden, not solid). The fluid's id. */
static int64_t melt(int64_t world_id, Shape *s)
{
	if (s->melted)
		return s->melted;
	int slot = (int)(s - shapes);
	char col[16];
	snprintf(col, sizeof col, "#%02x%02x%02x%02x", (int)(s->color.r * 255 + 0.5f), (int)(s->color.g * 255 + 0.5f),
		 (int)(s->color.b * 255 + 0.5f), (int)(fmin(s->color.a, 0.85f) * 255 + 0.5f));
	int64_t fid = cby_world_add_fluid(world_id, 0.001, 0.001, 0.001, col, 0, 0, 0);
	s = &shapes[slot];   /* (shapes may have moved: the fluid's is new) */
	Fluid *f = fluid(fid);
	/* its box, its own way */
	V3 lo, hi;
	shape_box(s, &lo, &hi);
	int ball = s->model < 0 && s->mesh == MESH_BALL, cyl = s->model < 0 && !s->own && s->mesh == MESH_CYLINDER;
	double r = s->w / 2 * s->scale;
	D3 c = { (lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2 };
	D3 v = { s->vx, s->vy, s->vz };
	/* (a big one in bigger drops: about 1500 of them, at most, not tens of
	 * thousands, each frame) */
	double vol = (hi.x - lo.x) * (hi.y - lo.y) * (hi.z - lo.z) * (ball ? M_PI / 6 : cyl ? M_PI / 4 : 1);
	f->size = fmax(DROP_SIZE, cbrt(vol / 1500));
	drop_sizes(f);
	for (double y = lo.y + drop_d / 2; y < hi.y; y += drop_d)
		for (double z = lo.z + drop_d / 2; z < hi.z; z += drop_d)
			for (double x = lo.x + drop_d / 2; x < hi.x; x += drop_d) {
				D3 p = { x, y, z };
				D3 d = d3_sub(p, c);
				if (ball && d3_dot(d, d) > r * r)
					continue;
				if (cyl && d.x * d.x + d.z * d.z > r * r)
					continue;
				if (f->n >= DROP_MAX)
					break;
				add_drop(f, p, v);
			}
	s->melted = fid;
	s->visible = 0;
	s->solid = 0;
	s->falls = 0;
	s->tumbles = 0;
	fluid_draw(f);
	return fid;
}

/* at the end of a frame: what's due to break, broken */
static void breaks_step(int64_t world_id)
{
	int n = nbreaks_due;
	nbreaks_due = 0;
	for (int k = 0; k < n; k++) {
		Break b = breaks_due[k];
		if (shapes[b.slot].world == world_id) {
			if (b.melt)
				melt(world_id, &shapes[b.slot]);
			else
				shatter(world_id, &b);
		}
	}
}

void cby_world_shape_set_breaks(int64_t id, double speed)
{
	if (!(speed >= 0))
		fail("%s", "a shape breaks at a speed, in metres a second, of what hits it (0: never)");
	shape(id)->breaks = speed;
}

int cby_world_shape_broken(int64_t id) { return shape(id)->broken; }

void cby_world_shape_set_melts(int64_t id, int on) { shape(id)->melts = on; }
int cby_world_shape_melts(int64_t id) { return shape(id)->melts; }
int cby_world_shape_melted(int64_t id) { return shape(id)->melted != 0; }
int64_t cby_world_shape_melt(int64_t id)
{
	Shape *s = shape(id);
	return melt(s->world, s);
}
int64_t cby_world_shape_melted_into(int64_t id)
{
	Shape *s = shape(id);
	if (!s->melted)
		fail("%s", "it hasn't melted (melted is false): no fluid yet");
	return s->melted;
}

/* drops on it soaked up (ground that drinks), about rate times over a second */
void cby_world_shape_set_soaks(int64_t id, double rate)
{
	if (!(rate >= 0))
		fail("%s", "how fast it soaks up a fluid is 0 (not at all) or more: 1, a drop on it gone in about a second");
	shape(id)->soaks = rate;
}
double cby_world_shape_soaks(int64_t id) { return shape(id)->soaks; }

/* it breaks into shards (to begin with), or blocks, cut straight */
void cby_world_shape_set_shards(int64_t id, int on) { shape(id)->blocks = !on; }
int cby_world_shape_shards(int64_t id) { return !shape(id)->blocks; }

/* break it now, as if hit at its middle */
void cby_world_shape_shatter(int64_t id)
{
	Shape *s = shape(id);
	if (s->broken)
		return;
	Break b = { (int)(s - shapes), s->gen, 0, { s->x, s->y, s->z }, { 0, 0, 0 } };
	shatter(s->world, &b);
}
