/* camera_android.h — the camera library on Android (included by camera.c):
 * the phone's cameras through the NDK's Camera2 (libcamera2ndk), their
 * pictures through an image reader (libmediandk), as YUV, turned into RGBA
 * here, and turned the way the phone is held upright (a phone's camera
 * sees sideways). A camera's path is Android's id for it ("0", "1"); its
 * name says which way it faces.
 *
 * Android asks the person, the first time, whether the app may use the
 * camera at all: opening one waits for the answer (a minute at most).
 *
 * Its settings: brightness (the exposure's compensation, in Android's
 * steps), auto_exposure, and torch (the light, on a camera that has one). */

#include <camera/NdkCameraDevice.h>
#include <camera/NdkCameraManager.h>
#include <camera/NdkCameraMetadata.h>
#include <dlfcn.h>
#include <media/NdkImageReader.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>

static ACameraManager *manager;

static ACameraManager *the_manager(void)
{
	if (!manager)
		manager = ACameraManager_create();
	return manager;
}

/* a camera's way: 0 front, 1 back, 2 external; its turn (0, 90, 180, 270);
 * its exposure's compensation (least, most); whether it has a light */
typedef struct {
	int facing, turn, ae_min, ae_max, light;
} Facts;

static int facts_of(const char *id, Facts *f)
{
	ACameraMetadata *m = NULL;
	memset(f, 0, sizeof *f);
	f->facing = 1;
	if (!the_manager() || ACameraManager_getCameraCharacteristics(manager, id, &m) != ACAMERA_OK || !m)
		return 0;
	ACameraMetadata_const_entry e;
	if (ACameraMetadata_getConstEntry(m, ACAMERA_LENS_FACING, &e) == ACAMERA_OK && e.count)
		f->facing = e.data.u8[0];
	if (ACameraMetadata_getConstEntry(m, ACAMERA_SENSOR_ORIENTATION, &e) == ACAMERA_OK && e.count)
		f->turn = e.data.i32[0];
	if (ACameraMetadata_getConstEntry(m, ACAMERA_CONTROL_AE_COMPENSATION_RANGE, &e) == ACAMERA_OK && e.count >= 2) {
		f->ae_min = e.data.i32[0];
		f->ae_max = e.data.i32[1];
	}
	if (ACameraMetadata_getConstEntry(m, ACAMERA_FLASH_INFO_AVAILABLE, &e) == ACAMERA_OK && e.count)
		f->light = e.data.u8[0] != 0;
	ACameraMetadata_free(m);
	return 1;
}

/* the sizes it gives YUV pictures at (as the sensor has them: wide) */
static int sizes_of(const char *id, int sizes[][2], int room)
{
	ACameraMetadata *m = NULL;
	if (!the_manager() || ACameraManager_getCameraCharacteristics(manager, id, &m) != ACAMERA_OK || !m)
		return 0;
	int count = 0;
	ACameraMetadata_const_entry e;
	if (ACameraMetadata_getConstEntry(m, ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS, &e) == ACAMERA_OK)
		for (uint32_t i = 0; i + 3 < e.count && count < room; i += 4) {
			if (e.data.i32[i] != AIMAGE_FORMAT_YUV_420_888 || e.data.i32[i + 3])
				continue;   /* (YUV, and given out, not taken in) */
			int w = e.data.i32[i + 1], h = e.data.i32[i + 2], seen = 0;
			for (int k = 0; k < count; k++)
				seen |= sizes[k][0] == w && sizes[k][1] == h;
			if (!seen) {
				sizes[count][0] = w;
				sizes[count][1] = h;
				count++;
			}
		}
	ACameraMetadata_free(m);
	for (int i = 0; i < count; i++)
		for (int j = i + 1; j < count; j++)
			if (sizes[j][0] * sizes[j][1] > sizes[i][0] * sizes[i][1]) {
				int t0 = sizes[i][0], t1 = sizes[i][1];
				sizes[i][0] = sizes[j][0];
				sizes[i][1] = sizes[j][1];
				sizes[j][0] = t0;
				sizes[j][1] = t1;
			}
	return count;
}

static int turned(const Facts *f) { return f->turn == 90 || f->turn == 270; }

/* the cameras: "0\tBack camera" */
int64_t cby_camera_list_length(void)
{
	say_reset();
	ACameraIdList *ids = NULL;
	if (the_manager() && ACameraManager_getCameraIdList(manager, &ids) == ACAMERA_OK && ids) {
		int fronts = 0, backs = 0, others = 0;
		for (int i = 0; i < ids->numCameras; i++) {
			Facts f;
			facts_of(ids->cameraIds[i], &f);
			const char *way = f.facing == 0 ? "Front camera" : f.facing == 1 ? "Back camera" : "Camera";
			int n = f.facing == 0 ? ++fronts : f.facing == 1 ? ++backs : ++others;
			if (n > 1)
				say("%s\t%s %d\n", ids->cameraIds[i], way, n);
			else
				say("%s\t%s\n", ids->cameraIds[i], way);
		}
		ACameraManager_deleteCameraIdList(ids);
	}
	if (test_on())
		say("test\tTest pattern\n");
	return (int64_t)said_len;
}

/* its sizes, as its pictures come (upright: tall on a phone) */
int64_t cby_camera_sizes_length(const char *path)
{
	say_reset();
	if (strcmp(path, "test") == 0) {
		say("1280x720\n640x480\n320x240\n");
		return (int64_t)said_len;
	}
	int sizes[64][2];
	int n = sizes_of(path, sizes, 64);
	Facts f;
	facts_of(path, &f);
	for (int i = 0; i < n; i++)
		say("%dx%d\n", turned(&f) ? sizes[i][1] : sizes[i][0], turned(&f) ? sizes[i][0] : sizes[i][1]);
	return (int64_t)said_len;
}

/* ---- its settings, kept for each camera, and given to it as it's open */

typedef struct {
	char id[32];
	int brightness, auto_exposure, torch;
} Setting;

static Setting settings[8];

static Setting *setting_of(const char *id)
{
	for (int i = 0; i < 8; i++)
		if (settings[i].id[0] && strcmp(settings[i].id, id) == 0)
			return &settings[i];
	for (int i = 0; i < 8; i++)
		if (!settings[i].id[0]) {
			snprintf(settings[i].id, sizeof settings[i].id, "%s", id);
			settings[i].brightness = 0;
			settings[i].auto_exposure = 1;
			settings[i].torch = 0;
			return &settings[i];
		}
	return &settings[7];
}

int64_t cby_camera_controls_length(const char *path)
{
	say_reset();
	if (strcmp(path, "test") == 0) {
		for (int i = 0; i < 4; i++)
			say("%s\t%d\t%d\t%d\t1\t%d\t%d\n", test_names[i], test_kinds[i], test_min[i], test_max[i], test_def[i], test_value[i]);
		return (int64_t)said_len;
	}
	Facts f;
	if (!facts_of(path, &f))
		return 0;
	Setting *s = setting_of(path);
	if (f.ae_max > f.ae_min)
		say("brightness\t1\t%d\t%d\t1\t0\t%d\n", f.ae_min, f.ae_max, s->brightness);
	say("auto_exposure\t2\t0\t1\t1\t1\t%d\n", s->auto_exposure);
	if (f.light)
		say("torch\t2\t0\t1\t1\t0\t%d\n", s->torch);
	return (int64_t)said_len;
}

/* ---- streams */

typedef struct {
	int used, test, w, h, turn, mirror;
	char id[32];
	ACameraDevice *dev;
	AImageReader *reader;
	ANativeWindow *window;
	ACaptureSessionOutputContainer *outputs;
	ACaptureSessionOutput *output;
	ACameraOutputTarget *target;
	ACaptureRequest *request;
	ACameraCaptureSession *session;
	uint8_t *rgba;
	long frame;
} Stream;

static Stream streams[4];

static void apply(Stream *s)
{
	if (!s->request || !s->session)
		return;
	Setting *set = setting_of(s->id);
	int32_t comp = set->brightness;
	uint8_t ae = set->auto_exposure ? ACAMERA_CONTROL_AE_MODE_ON : ACAMERA_CONTROL_AE_MODE_OFF;
	uint8_t flash = set->torch ? ACAMERA_FLASH_MODE_TORCH : ACAMERA_FLASH_MODE_OFF;
	ACaptureRequest_setEntry_i32(s->request, ACAMERA_CONTROL_AE_EXPOSURE_COMPENSATION, 1, &comp);
	ACaptureRequest_setEntry_u8(s->request, ACAMERA_CONTROL_AE_MODE, 1, &ae);
	ACaptureRequest_setEntry_u8(s->request, ACAMERA_FLASH_MODE, 1, &flash);
	ACameraCaptureSession_setRepeatingRequest(s->session, NULL, 1, &s->request, NULL);
}

int cby_camera_set_control(const char *path, const char *name, int64_t value)
{
	if (strcmp(path, "test") == 0) {
		int i = test_index(name);
		if (i < 0 || value < test_min[i] || value > test_max[i])
			return 0;
		test_value[i] = (int)value;
		return 1;
	}
	Facts f;
	if (!facts_of(path, &f))
		return 0;
	Setting *set = setting_of(path);
	if (strcmp(name, "brightness") == 0 && f.ae_max > f.ae_min && value >= f.ae_min && value <= f.ae_max)
		set->brightness = (int)value;
	else if (strcmp(name, "auto_exposure") == 0 && (value == 0 || value == 1))
		set->auto_exposure = (int)value;
	else if (strcmp(name, "torch") == 0 && f.light && (value == 0 || value == 1))
		set->torch = (int)value;
	else
		return 0;
	for (int i = 0; i < 4; i++)
		if (streams[i].used && strcmp(streams[i].id, path) == 0)
			apply(&streams[i]);
	return 1;
}

/* ---- Android's question: may the app use the camera? */

static atomic_int permission_answer;   /* 0 waiting, 1 yes, 2 no */

static void answered(void *data, const char *permission, bool granted)
{
	(void)data, (void)permission;
	atomic_store(&permission_answer, granted ? 1 : 2);
}

static int may_use_camera(void)
{
	static int known;   /* 1 yes */
	if (known)
		return 1;
	void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
	bool (*ask)(const char *, void (*)(void *, const char *, bool), void *) =
		sdl ? (bool (*)(const char *, void (*)(void *, const char *, bool), void *))dlsym(sdl, "SDL_RequestAndroidPermission")
		    : NULL;
	if (!ask)
		return 1;   /* (no SDL: let Android say no as it opens) */
	atomic_store(&permission_answer, 0);
	if (!ask("android.permission.CAMERA", answered, NULL))
		return 0;
	for (int i = 0; i < 6000 && atomic_load(&permission_answer) == 0; i++)
		usleep(10000);
	known = atomic_load(&permission_answer) == 1;
	return known;
}

static void cam_gone(void *ctx, ACameraDevice *d) { (void)ctx, (void)d; }
static void cam_error(void *ctx, ACameraDevice *d, int err) { (void)ctx, (void)d, (void)err; }
static void session_closed(void *ctx, ACameraCaptureSession *s) { (void)ctx, (void)s; }
static void session_ready(void *ctx, ACameraCaptureSession *s) { (void)ctx, (void)s; }
static void session_active(void *ctx, ACameraCaptureSession *s) { (void)ctx, (void)s; }

static void stream_close(Stream *s)
{
	if (s->session) {
		ACameraCaptureSession_stopRepeating(s->session);
		ACameraCaptureSession_close(s->session);
	}
	if (s->request)
		ACaptureRequest_free(s->request);
	if (s->target)
		ACameraOutputTarget_free(s->target);
	if (s->outputs) {
		if (s->output)
			ACaptureSessionOutputContainer_remove(s->outputs, s->output);
		ACaptureSessionOutputContainer_free(s->outputs);
	}
	if (s->output)
		ACaptureSessionOutput_free(s->output);
	if (s->dev)
		ACameraDevice_close(s->dev);
	if (s->reader)
		AImageReader_delete(s->reader);
	free(s->rgba);
	memset(s, 0, sizeof *s);
}

int64_t cby_camera_open(const char *path, int64_t want_w, int64_t want_h)
{
	int at = -1;
	for (int i = 0; i < 4 && at < 0; i++)
		if (!streams[i].used)
			at = i;
	if (at < 0)
		return 0;
	Stream *s = &streams[at];
	memset(s, 0, sizeof *s);
	if (strcmp(path, "test") == 0) {
		s->used = s->test = 1;
		s->w = want_w > 0 ? (int)want_w : 640;
		s->h = want_h > 0 ? (int)want_h : 480;
		s->rgba = malloc((size_t)s->w * (size_t)s->h * 4);
		return at + 1;
	}
	Facts f;
	if (!facts_of(path, &f) || !may_use_camera())
		return 0;
	/* the size nearest the one wanted (asked for upright: the sensor's turned) */
	int sizes[64][2];
	int n = sizes_of(path, sizes, 64);
	if (n < 1)
		return 0;
	long ww = want_w > 0 ? want_w : 640, wh = want_h > 0 ? want_h : 480;
	if (turned(&f)) {
		long t = ww;
		ww = wh;
		wh = t;
	}
	int best = 0;
	long best_gap = -1;
	for (int i = 0; i < n; i++) {
		long gap = labs(sizes[i][0] - ww) + labs(sizes[i][1] - wh);
		if (best_gap < 0 || gap < best_gap) {
			best_gap = gap;
			best = i;
		}
	}
	int sw = sizes[best][0], sh = sizes[best][1];
	snprintf(s->id, sizeof s->id, "%s", path);
	s->turn = f.turn;
	s->mirror = f.facing == 0;   /* (the front camera: as a mirror shows) */
	s->w = turned(&f) ? sh : sw;
	s->h = turned(&f) ? sw : sh;
	ACameraDevice_StateCallbacks dc = { .context = s, .onDisconnected = cam_gone, .onError = cam_error };
	ACameraCaptureSession_stateCallbacks sc = { .context = s, .onClosed = session_closed, .onReady = session_ready,
						    .onActive = session_active };
	s->used = 1;
	if (AImageReader_new(sw, sh, AIMAGE_FORMAT_YUV_420_888, 4, &s->reader) != AMEDIA_OK ||
	    AImageReader_getWindow(s->reader, &s->window) != AMEDIA_OK ||
	    ACameraManager_openCamera(manager, path, &dc, &s->dev) != ACAMERA_OK ||
	    ACaptureSessionOutputContainer_create(&s->outputs) != ACAMERA_OK ||
	    ACaptureSessionOutput_create(s->window, &s->output) != ACAMERA_OK ||
	    ACaptureSessionOutputContainer_add(s->outputs, s->output) != ACAMERA_OK ||
	    ACameraDevice_createCaptureRequest(s->dev, TEMPLATE_PREVIEW, &s->request) != ACAMERA_OK ||
	    ACameraOutputTarget_create(s->window, &s->target) != ACAMERA_OK ||
	    ACaptureRequest_addTarget(s->request, s->target) != ACAMERA_OK ||
	    ACameraDevice_createCaptureSession(s->dev, s->outputs, &sc, &s->session) != ACAMERA_OK) {
		stream_close(s);
		return 0;
	}
	apply(s);
	s->rgba = malloc((size_t)s->w * (size_t)s->h * 4);
	return at + 1;
}

static Stream *stream_of(int64_t id)
{
	return id >= 1 && id <= 4 && streams[id - 1].used ? &streams[id - 1] : NULL;
}

int64_t cby_camera_width(int64_t id) { Stream *s = stream_of(id); return s ? s->w : 0; }
int64_t cby_camera_height(int64_t id) { Stream *s = stream_of(id); return s ? s->h : 0; }

static uint8_t clamp8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* the picture, YUV 4:2:0 (in planes, however Android lays them out), as
 * RGBA, turned upright */
static void picture_of(Stream *s, AImage *img)
{
	uint8_t *y = NULL, *u = NULL, *v = NULL;
	int yl = 0, ul = 0, vl = 0, ys = 0, us = 0, vs = 0, ups = 1, vps = 1, iw = 0, ih = 0;
	AImage_getWidth(img, &iw);
	AImage_getHeight(img, &ih);
	AImage_getPlaneData(img, 0, &y, &yl);
	AImage_getPlaneData(img, 1, &u, &ul);
	AImage_getPlaneData(img, 2, &v, &vl);
	AImage_getPlaneRowStride(img, 0, &ys);
	AImage_getPlaneRowStride(img, 1, &us);
	AImage_getPlaneRowStride(img, 2, &vs);
	AImage_getPlanePixelStride(img, 1, &ups);
	AImage_getPlanePixelStride(img, 2, &vps);
	if (!y || !u || !v)
		return;
	int ow = s->w, oh = s->h;
	for (int py = 0; py < ih; py++)
		for (int px = 0; px < iw; px++) {
			int Y = y[py * ys + px] - 16;
			int ci = (py / 2) * us + (px / 2) * ups, cv = (py / 2) * vs + (px / 2) * vps;
			int U = (ci < ul ? u[ci] : 128) - 128, V = (cv < vl ? v[cv] : 128) - 128;
			int c = 298 * Y;
			/* where it goes, turned (the sensor's turn, clockwise) */
			int ox, oy;
			switch (s->turn) {
			case 90: ox = ih - 1 - py; oy = px; break;
			case 180: ox = iw - 1 - px; oy = ih - 1 - py; break;
			case 270: ox = py; oy = iw - 1 - px; break;
			default: ox = px; oy = py; break;
			}
			if (s->mirror)
				ox = ow - 1 - ox;
			if (ox < 0 || oy < 0 || ox >= ow || oy >= oh)
				continue;
			uint8_t *o = s->rgba + ((size_t)oy * ow + ox) * 4;
			o[0] = clamp8((c + 409 * V + 128) >> 8);
			o[1] = clamp8((c - 100 * U - 208 * V + 128) >> 8);
			o[2] = clamp8((c + 516 * U + 128) >> 8);
			o[3] = 255;
		}
}

static void test_picture(Stream *s)
{
	int shift = (int)(s->frame++ * 4 % s->w);
	for (int y = 0; y < s->h; y++)
		for (int x = 0; x < s->w; x++) {
			int bar = ((x + shift) % s->w) * 8 / s->w;
			uint8_t *p = s->rgba + ((size_t)y * s->w + x) * 4;
			p[0] = (uint8_t)((bar & 1) ? 235 : 16);
			p[1] = (uint8_t)((bar & 2) ? 235 : 16);
			p[2] = (uint8_t)((bar & 4) ? 235 : 16);
			p[3] = 255;
		}
}

int64_t cby_camera_next(int64_t id, int64_t wait_ms)
{
	Stream *s = stream_of(id);
	if (!s)
		return 0;
	if (s->test) {
		test_picture(s);
		return cby_image_from_rgba(s->w, s->h, s->rgba);
	}
	AImage *img = NULL;
	for (int64_t waited = 0;; waited += 5) {
		if (AImageReader_acquireLatestImage(s->reader, &img) == AMEDIA_OK && img)
			break;
		img = NULL;
		if (waited >= wait_ms)
			return 0;
		usleep(5000);
	}
	picture_of(s, img);
	AImage_delete(img);
	return cby_image_from_rgba(s->w, s->h, s->rgba);
}

void cby_camera_close(int64_t id)
{
	Stream *s = stream_of(id);
	if (s)
		stream_close(s);
}
