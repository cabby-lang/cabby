/* camera.c -- cameras (lib/camera.hby): which there are, what sizes they
 * give pictures at, their settings (brightness, contrast, exposure,
 * focus...), and pictures taken from them, one after another as a stream.
 *
 * On Android the phone's cameras are the NDK's Camera2's (camera_android.h).
 * On Linux a camera is a Video4Linux device (/dev/video0): it's asked by
 * ioctl, and its pictures come through buffers it fills, mapped into
 * memory, as YUYV (turned into RGBA here) or MJPEG (each a JPEG, read by
 * the images library). Elsewhere (a Mac) there are none yet.
 *
 * CABBY_CAMERA_TEST=1 adds a pretend camera, "test" ("Test pattern"), and
 * CABBY_CAMERA_TEST=only lists it alone:
 * colored bars that move, with brightness and contrast that change them,
 * for tests and for trying a program with no camera here. */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int64_t cby_image_from_rgba(int64_t w, int64_t h, const uint8_t *px);
int64_t cby_image_from_jpeg(const uint8_t *data, int64_t n);

/* ---- text handed back a character at a time (as the other libraries do) */

static char *said;
static size_t said_len, said_room;

static void say_reset(void)
{
	said_len = 0;
	if (said)
		said[0] = '\0';
}

static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void say(const char *fmt, ...)
{
	va_list ap;
	for (;;) {
		va_start(ap, fmt);
		int n = said ? vsnprintf(said + said_len, said_room - said_len, fmt, ap) : -1;
		va_end(ap);
		if (n >= 0 && said_len + (size_t)n < said_room) {
			said_len += (size_t)n;
			return;
		}
		size_t want = (said_room ? said_room * 2 : 1024) + (n > 0 ? (size_t)n : 0);
		char *bigger = realloc(said, want);
		if (!bigger)
			return;
		said = bigger;
		said_room = want;
	}
}

char cby_camera_said_char(int64_t i) { return said && i >= 0 && (size_t)i < said_len ? said[i] : 0; }

/* ---- the pretend camera's settings */

static const char *const test_names[] = { "brightness", "contrast", "saturation", "auto_exposure" };
static const int test_kinds[] = { 1, 1, 1, 2 };      /* 1 a number, 2 a switch */
static const int test_min[] = { -64, 0, 0, 0 }, test_max[] = { 64, 100, 100, 1 }, test_def[] = { 0, 50, 60, 1 };
static int test_value[] = { 0, 50, 60, 1 };
static int test_on(void) { const char *t = getenv("CABBY_CAMERA_TEST"); return t && *t && strcmp(t, "0") != 0; }
/* (CABBY_CAMERA_TEST=only: the pretend one and none of this computer's,
 * so a test sees the same cameras on any computer) */
static __attribute__((unused)) int test_only(void) { const char *t = getenv("CABBY_CAMERA_TEST"); return t && strcmp(t, "only") == 0; }

static int test_index(const char *name)
{
	for (int i = 0; i < 4; i++)
		if (strcmp(name, test_names[i]) == 0)
			return i;
	return -1;
}

#if defined(__ANDROID__)

#include "camera_android.h"

#elif defined(__linux__)

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <linux/videodev2.h>

static int xioctl(int fd, unsigned long req, void *arg)
{
	int r;
	do
		r = ioctl(fd, req, arg);
	while (r < 0 && errno == EINTR);
	return r;
}

/* 1 if the device takes pictures (not a metadata node, as a webcam's second is) */
static int captures(int fd)
{
	struct v4l2_capability cap;
	memset(&cap, 0, sizeof cap);
	if (xioctl(fd, VIDIOC_QUERYCAP, &cap) < 0)
		return 0;
	uint32_t caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps : cap.capabilities;
	return (caps & V4L2_CAP_VIDEO_CAPTURE) && (caps & V4L2_CAP_STREAMING);
}

static int numbered(const void *a, const void *b)
{
	return atoi(*(const char *const *)a + 5) - atoi(*(const char *const *)b + 5);
}

/* the cameras: a line each, "/dev/video0\tIntegrated Camera" */
int64_t cby_camera_list_length(void)
{
	say_reset();
	DIR *d = test_only() ? NULL : opendir("/sys/class/video4linux");
	if (d) {
		char *names[64];
		int count = 0;
		struct dirent *e;
		while ((e = readdir(d)) && count < 64)
			if (strncmp(e->d_name, "video", 5) == 0)
				names[count++] = strdup(e->d_name);
		closedir(d);
		qsort(names, (size_t)count, sizeof names[0], numbered);
		for (int i = 0; i < count; i++) {
			char path[300], file[300], name[256] = "";
			snprintf(path, sizeof path, "/dev/%s", names[i]);
			snprintf(file, sizeof file, "/sys/class/video4linux/%s/name", names[i]);
			FILE *f = fopen(file, "r");
			if (f) {
				if (fgets(name, sizeof name, f))
					name[strcspn(name, "\n")] = '\0';
				fclose(f);
			}
			int fd = open(path, O_RDWR | O_NONBLOCK);
			if (fd >= 0) {
				if (captures(fd))
					say("%s\t%s\n", path, *name ? name : names[i]);
				close(fd);
			}
			free(names[i]);
		}
	}
	if (test_on())
		say("test\tTest pattern\n");
	return (int64_t)said_len;
}

/* the sizes it gives pictures at, a line each, biggest first: "1280x720" */
int64_t cby_camera_sizes_length(const char *path)
{
	say_reset();
	if (strcmp(path, "test") == 0) {
		say("1280x720\n640x480\n320x240\n");
		return (int64_t)said_len;
	}
	int fd = open(path, O_RDWR | O_NONBLOCK);
	if (fd < 0)
		return 0;
	int sizes[64][2], count = 0;
	uint32_t formats[] = { V4L2_PIX_FMT_MJPEG, V4L2_PIX_FMT_YUYV };
	for (int f = 0; f < 2; f++) {
		struct v4l2_frmsizeenum s;
		memset(&s, 0, sizeof s);
		s.pixel_format = formats[f];
		for (s.index = 0; xioctl(fd, VIDIOC_ENUM_FRAMESIZES, &s) == 0 && count < 64; s.index++) {
			int w = s.type == V4L2_FRMSIZE_TYPE_DISCRETE ? (int)s.discrete.width : (int)s.stepwise.max_width;
			int h = s.type == V4L2_FRMSIZE_TYPE_DISCRETE ? (int)s.discrete.height : (int)s.stepwise.max_height;
			int seen = 0;
			for (int i = 0; i < count; i++)
				seen |= sizes[i][0] == w && sizes[i][1] == h;
			if (!seen) {
				sizes[count][0] = w;
				sizes[count][1] = h;
				count++;
			}
			if (s.type != V4L2_FRMSIZE_TYPE_DISCRETE)
				break;
		}
	}
	close(fd);
	/* (biggest first) */
	for (int i = 0; i < count; i++)
		for (int j = i + 1; j < count; j++)
			if (sizes[j][0] * sizes[j][1] > sizes[i][0] * sizes[i][1]) {
				int t0 = sizes[i][0], t1 = sizes[i][1];
				sizes[i][0] = sizes[j][0];
				sizes[i][1] = sizes[j][1];
				sizes[j][0] = t0;
				sizes[j][1] = t1;
			}
	for (int i = 0; i < count; i++)
		say("%dx%d\n", sizes[i][0], sizes[i][1]);
	return (int64_t)said_len;
}

/* a control's name as the library has it: "Auto Exposure" -> "auto_exposure" */
static void plain_name(const char *from, char *to, size_t room)
{
	size_t n = 0;
	int gap = 0;
	for (const char *c = from; *c && n + 1 < room; c++) {
		char ch = *c;
		if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
			if (gap && n > 0)
				to[n++] = '_';
			to[n++] = ch;
			gap = 0;
		} else if (ch >= 'A' && ch <= 'Z') {
			if (gap && n > 0)
				to[n++] = '_';
			to[n++] = (char)(ch - 'A' + 'a');
			gap = 0;
		} else
			gap = 1;
	}
	to[n < room ? n : room - 1] = '\0';
}

/* its settings, a line each: "brightness\t1\t-64\t64\t1\t0\t12" (its name, its
 * kind: 1 a number, 2 a switch, 3 a choice; the least, the most, the step,
 * as it starts, as it is now); a choice's choices follow on lines of their
 * own, "\tmanual\t1" */
int64_t cby_camera_controls_length(const char *path)
{
	say_reset();
	if (strcmp(path, "test") == 0) {
		for (int i = 0; i < 4; i++)
			say("%s\t%d\t%d\t%d\t1\t%d\t%d\n", test_names[i], test_kinds[i], test_min[i], test_max[i], test_def[i], test_value[i]);
		return (int64_t)said_len;
	}
	int fd = open(path, O_RDWR | O_NONBLOCK);
	if (fd < 0)
		return 0;
	struct v4l2_queryctrl q;
	memset(&q, 0, sizeof q);
	q.id = V4L2_CTRL_FLAG_NEXT_CTRL;
	while (xioctl(fd, VIDIOC_QUERYCTRL, &q) == 0) {
		int kind = q.type == V4L2_CTRL_TYPE_INTEGER ? 1 : q.type == V4L2_CTRL_TYPE_BOOLEAN ? 2 : q.type == V4L2_CTRL_TYPE_MENU ? 3 : 0;
		if (kind && !(q.flags & V4L2_CTRL_FLAG_DISABLED)) {
			struct v4l2_control c = { .id = q.id };
			int now = xioctl(fd, VIDIOC_G_CTRL, &c) == 0 ? c.value : q.default_value;
			char name[64];
			plain_name((const char *)q.name, name, sizeof name);
			say("%s\t%d\t%d\t%d\t%d\t%d\t%d\n", name, kind, q.minimum, q.maximum, q.step, q.default_value, now);
			if (kind == 3) {
				struct v4l2_querymenu m;
				for (int v = q.minimum; v <= q.maximum; v++) {
					memset(&m, 0, sizeof m);
					m.id = q.id;
					m.index = (uint32_t)v;
					if (xioctl(fd, VIDIOC_QUERYMENU, &m) == 0) {
						char item[64];
						plain_name((const char *)m.name, item, sizeof item);
						say("\t%s\t%d\n", item, v);
					}
				}
			}
		}
		q.id |= V4L2_CTRL_FLAG_NEXT_CTRL;
	}
	close(fd);
	return (int64_t)said_len;
}

/* a setting changed, by its name: 1 if it was */
int cby_camera_set_control(const char *path, const char *name, int64_t value)
{
	if (strcmp(path, "test") == 0) {
		int i = test_index(name);
		if (i < 0 || value < test_min[i] || value > test_max[i])
			return 0;
		test_value[i] = (int)value;
		return 1;
	}
	int fd = open(path, O_RDWR | O_NONBLOCK);
	if (fd < 0)
		return 0;
	struct v4l2_queryctrl q;
	memset(&q, 0, sizeof q);
	q.id = V4L2_CTRL_FLAG_NEXT_CTRL;
	int done = 0;
	while (!done && xioctl(fd, VIDIOC_QUERYCTRL, &q) == 0) {
		char plain[64];
		plain_name((const char *)q.name, plain, sizeof plain);
		if (strcmp(plain, name) == 0) {
			struct v4l2_control c = { .id = q.id, .value = (int32_t)value };
			done = xioctl(fd, VIDIOC_S_CTRL, &c) == 0 ? 1 : -1;
		}
		q.id |= V4L2_CTRL_FLAG_NEXT_CTRL;
	}
	close(fd);
	return done == 1;
}

/* ---- streams: a camera open, its pictures as they come */

typedef struct {
	int used, fd, w, h, test;
	uint32_t format;
	void *buf[4];
	size_t len[4];
	int nbuf;
	uint8_t *rgba;
	long frame;
} Stream;

static Stream streams[16];

static void stream_close(Stream *s)
{
	if (s->fd >= 0) {
		enum v4l2_buf_type t = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		xioctl(s->fd, VIDIOC_STREAMOFF, &t);
		for (int i = 0; i < s->nbuf; i++)
			if (s->buf[i] && s->buf[i] != MAP_FAILED)
				munmap(s->buf[i], s->len[i]);
		close(s->fd);
	}
	free(s->rgba);
	memset(s, 0, sizeof *s);
	s->fd = -1;
}

/* the camera open for pictures about Want_w by Want_h (the nearest size it
 * has): a stream's number, or 0 if it couldn't be */
int64_t cby_camera_open(const char *path, int64_t want_w, int64_t want_h)
{
	int at = -1;
	for (int i = 0; i < 16 && at < 0; i++)
		if (!streams[i].used)
			at = i;
	if (at < 0)
		return 0;
	Stream *s = &streams[at];
	memset(s, 0, sizeof *s);
	s->fd = -1;
	if (strcmp(path, "test") == 0) {
		s->used = s->test = 1;
		s->w = want_w > 0 ? (int)want_w : 640;
		s->h = want_h > 0 ? (int)want_h : 480;
		s->rgba = malloc((size_t)s->w * (size_t)s->h * 4);
		return at + 1;
	}
	s->fd = open(path, O_RDWR | O_NONBLOCK);
	if (s->fd < 0)
		return 0;
	if (!captures(s->fd)) {
		stream_close(s);
		return 0;
	}
	/* YUYV, if it has the size; else MJPEG (most webcams' bigger sizes) */
	uint32_t formats[] = { V4L2_PIX_FMT_YUYV, V4L2_PIX_FMT_MJPEG };
	int ok = 0;
	for (int f = 0; f < 2 && !ok; f++) {
		struct v4l2_format fmt;
		memset(&fmt, 0, sizeof fmt);
		fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		fmt.fmt.pix.width = (uint32_t)(want_w > 0 ? want_w : 640);
		fmt.fmt.pix.height = (uint32_t)(want_h > 0 ? want_h : 480);
		fmt.fmt.pix.pixelformat = formats[f];
		fmt.fmt.pix.field = V4L2_FIELD_ANY;
		if (xioctl(s->fd, VIDIOC_S_FMT, &fmt) == 0 && fmt.fmt.pix.pixelformat == formats[f]) {
			/* (YUYV at a smaller size than asked: MJPEG may have the size) */
			int near = want_w <= 0 || (int64_t)fmt.fmt.pix.width >= want_w * 3 / 4;
			if (f == 1 || near) {
				s->w = (int)fmt.fmt.pix.width;
				s->h = (int)fmt.fmt.pix.height;
				s->format = formats[f];
				ok = 1;
			}
		}
	}
	struct v4l2_requestbuffers req;
	memset(&req, 0, sizeof req);
	req.count = 4;
	req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	req.memory = V4L2_MEMORY_MMAP;
	if (!ok || xioctl(s->fd, VIDIOC_REQBUFS, &req) < 0 || req.count < 1) {
		stream_close(s);
		return 0;
	}
	s->nbuf = req.count > 4 ? 4 : (int)req.count;
	for (int i = 0; i < s->nbuf; i++) {
		struct v4l2_buffer b;
		memset(&b, 0, sizeof b);
		b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		b.memory = V4L2_MEMORY_MMAP;
		b.index = (uint32_t)i;
		if (xioctl(s->fd, VIDIOC_QUERYBUF, &b) < 0) {
			stream_close(s);
			return 0;
		}
		s->len[i] = b.length;
		s->buf[i] = mmap(NULL, b.length, PROT_READ | PROT_WRITE, MAP_SHARED, s->fd, b.m.offset);
		if (s->buf[i] == MAP_FAILED || xioctl(s->fd, VIDIOC_QBUF, &b) < 0) {
			stream_close(s);
			return 0;
		}
	}
	enum v4l2_buf_type t = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	if (xioctl(s->fd, VIDIOC_STREAMON, &t) < 0) {
		stream_close(s);
		return 0;
	}
	s->rgba = malloc((size_t)s->w * (size_t)s->h * 4);
	s->used = 1;
	return at + 1;
}

static Stream *stream_of(int64_t id)
{
	return id >= 1 && id <= 16 && streams[id - 1].used ? &streams[id - 1] : NULL;
}

int64_t cby_camera_width(int64_t id) { Stream *s = stream_of(id); return s ? s->w : 0; }
int64_t cby_camera_height(int64_t id) { Stream *s = stream_of(id); return s ? s->h : 0; }

static uint8_t clamp8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* YUYV (two pixels in four bytes: Y U Y V) as RGBA */
static void yuyv_to_rgba(const uint8_t *in, uint8_t *out, int w, int h)
{
	for (long i = 0; i < (long)w * h / 2; i++) {
		int y0 = in[0] - 16, u = in[1] - 128, y1 = in[2] - 16, v = in[3] - 128;
		int ys[2] = { y0, y1 };
		for (int k = 0; k < 2; k++) {
			int c = 298 * ys[k];
			out[0] = clamp8((c + 409 * v + 128) >> 8);
			out[1] = clamp8((c - 100 * u - 208 * v + 128) >> 8);
			out[2] = clamp8((c + 516 * u + 128) >> 8);
			out[3] = 255;
			out += 4;
		}
		in += 4;
	}
}

/* the pretend camera's picture: eight colored bars, moving a little each
 * picture, made lighter or darker, and flatter or sharper, by its settings */
static void test_picture(Stream *s)
{
	static const uint8_t bars[8][3] = { { 235, 235, 235 }, { 235, 235, 16 }, { 16, 235, 235 }, { 16, 235, 16 },
					    { 235, 16, 235 }, { 235, 16, 16 }, { 16, 16, 235 }, { 16, 16, 16 } };
	int shift = (int)(s->frame * 4 % s->w);
	double contrast = test_value[1] / 50.0;
	int bright = test_value[0];
	for (int y = 0; y < s->h; y++)
		for (int x = 0; x < s->w; x++) {
			int bar = ((x + shift) % s->w) * 8 / s->w;
			uint8_t *p = s->rgba + ((size_t)y * s->w + x) * 4;
			for (int k = 0; k < 3; k++)
				p[k] = clamp8((int)((bars[bar][k] - 128) * contrast) + 128 + bright);
			p[3] = 255;
		}
	s->frame++;
}

/* the next picture, waiting up to Wait_ms for it: a picture's number (the
 * images library's), or 0 if none came */
int64_t cby_camera_next(int64_t id, int64_t wait_ms)
{
	Stream *s = stream_of(id);
	if (!s)
		return 0;
	if (s->test) {
		test_picture(s);
		return cby_image_from_rgba(s->w, s->h, s->rgba);
	}
	struct pollfd p = { .fd = s->fd, .events = POLLIN };
	if (poll(&p, 1, (int)(wait_ms < 0 ? 0 : wait_ms)) <= 0)
		return 0;
	struct v4l2_buffer b;
	memset(&b, 0, sizeof b);
	b.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	b.memory = V4L2_MEMORY_MMAP;
	if (xioctl(s->fd, VIDIOC_DQBUF, &b) < 0)
		return 0;
	int64_t pic = 0;
	if (b.index < (uint32_t)s->nbuf) {
		if (s->format == V4L2_PIX_FMT_YUYV && b.bytesused >= (uint32_t)(s->w * s->h * 2)) {
			yuyv_to_rgba(s->buf[b.index], s->rgba, s->w, s->h);
			pic = cby_image_from_rgba(s->w, s->h, s->rgba);
		} else if (s->format == V4L2_PIX_FMT_MJPEG && b.bytesused > 0)
			pic = cby_image_from_jpeg(s->buf[b.index], (int64_t)b.bytesused);
	}
	xioctl(s->fd, VIDIOC_QBUF, &b);
	return pic;
}

void cby_camera_close(int64_t id)
{
	Stream *s = stream_of(id);
	if (s)
		stream_close(s);
}

#else

/* (no cameras here yet: a Mac's are AVFoundation's; the pretend one only) */

int64_t cby_camera_list_length(void)
{
	say_reset();
	if (test_on())
		say("test\tTest pattern\n");
	return (int64_t)said_len;
}

int64_t cby_camera_sizes_length(const char *path)
{
	say_reset();
	if (strcmp(path, "test") == 0)
		say("1280x720\n640x480\n320x240\n");
	return (int64_t)said_len;
}

int64_t cby_camera_controls_length(const char *path)
{
	say_reset();
	if (strcmp(path, "test") == 0)
		for (int i = 0; i < 4; i++)
			say("%s\t%d\t%d\t%d\t1\t%d\t%d\n", test_names[i], test_kinds[i], test_min[i], test_max[i], test_def[i], test_value[i]);
	return (int64_t)said_len;
}

int cby_camera_set_control(const char *path, const char *name, int64_t value)
{
	int i = strcmp(path, "test") == 0 ? test_index(name) : -1;
	if (i < 0 || value < test_min[i] || value > test_max[i])
		return 0;
	test_value[i] = (int)value;
	return 1;
}

static struct {
	int used, w, h;
	long frame;
	uint8_t *rgba;
} tests[4];

int64_t cby_camera_open(const char *path, int64_t want_w, int64_t want_h)
{
	if (strcmp(path, "test") != 0)
		return 0;
	for (int i = 0; i < 4; i++)
		if (!tests[i].used) {
			tests[i].used = 1;
			tests[i].w = want_w > 0 ? (int)want_w : 640;
			tests[i].h = want_h > 0 ? (int)want_h : 480;
			tests[i].rgba = malloc((size_t)tests[i].w * tests[i].h * 4);
			return i + 1;
		}
	return 0;
}

int64_t cby_camera_width(int64_t id) { return id >= 1 && id <= 4 ? tests[id - 1].w : 0; }
int64_t cby_camera_height(int64_t id) { return id >= 1 && id <= 4 ? tests[id - 1].h : 0; }

int64_t cby_camera_next(int64_t id, int64_t wait_ms)
{
	if (id < 1 || id > 4 || !tests[id - 1].used)
		return 0;
	int w = tests[id - 1].w, h = tests[id - 1].h;
	uint8_t *px = tests[id - 1].rgba;
	int shift = (int)(tests[id - 1].frame++ * 4 % w);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			int bar = ((x + shift) % w) * 8 / w;
			uint8_t *p = px + ((size_t)y * w + x) * 4;
			p[0] = (uint8_t)((bar & 1) ? 235 : 16) + 0;
			p[1] = (uint8_t)((bar & 2) ? 235 : 16);
			p[2] = (uint8_t)((bar & 4) ? 235 : 16);
			p[3] = 255;
		}
	return cby_image_from_rgba(w, h, px);
}

void cby_camera_close(int64_t id)
{
	if (id >= 1 && id <= 4 && tests[id - 1].used) {
		free(tests[id - 1].rgba);
		tests[id - 1].used = 0;
	}
}

#endif
