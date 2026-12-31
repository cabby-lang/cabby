/* videos_android.c — the videos library on a phone (built for Android in
 * place of videos.c, which is FFmpeg's): Android's own MediaMetadataRetriever,
 * through CabbyVideo.java, which CabbyActivity's static methods reach from
 * any thread. What a video is (its size, length, picture and sound) and a
 * picture from any moment in it, fitted or whole: a thumbnail. Playing one
 * in a window isn't here yet (those calls say so, as anything Android
 * hasn't does). */

#include "rt.h"
#include <dlfcn.h>
#include <jni.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int64_t cby_image_from_rgba(int64_t w, int64_t h, const uint8_t *px);

static JNIEnv *(*video_env_of)(void);
static jobject (*video_activity)(void);
static jclass video_class;   /* CabbyActivity's, kept */
static jmethodID vm_open, vm_problem, vm_close, vm_facts, vm_text, vm_picture;
static pthread_mutex_t video_java_lock = PTHREAD_MUTEX_INITIALIZER;

static JNIEnv *video_java(void)
{
	pthread_mutex_lock(&video_java_lock);
	if (!video_class) {
		void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
		video_env_of = sdl ? (JNIEnv * (*)(void)) dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
		video_activity = sdl ? (jobject(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
		JNIEnv *env = video_env_of ? video_env_of() : NULL;
		jobject act = env && video_activity ? video_activity() : NULL;
		if (act) {
			jclass c = (*env)->GetObjectClass(env, act);
			video_class = (jclass)(*env)->NewGlobalRef(env, c);
			(*env)->DeleteLocalRef(env, c);
			(*env)->DeleteLocalRef(env, act);
			vm_open = (*env)->GetStaticMethodID(env, video_class, "cabbyVideoOpen", "(Ljava/lang/String;)I");
			vm_problem = (*env)->GetStaticMethodID(env, video_class, "cabbyVideoProblem", "()Ljava/lang/String;");
			vm_close = (*env)->GetStaticMethodID(env, video_class, "cabbyVideoClose", "(I)V");
			vm_facts = (*env)->GetStaticMethodID(env, video_class, "cabbyVideoFacts", "(I)[F");
			vm_text = (*env)->GetStaticMethodID(env, video_class, "cabbyVideoText", "(II)Ljava/lang/String;");
			vm_picture = (*env)->GetStaticMethodID(env, video_class, "cabbyVideoPicture", "(IFII)[I");
			if ((*env)->ExceptionCheck(env)) {
				(*env)->ExceptionClear(env);
				vm_open = NULL;
			}
		}
	}
	pthread_mutex_unlock(&video_java_lock);
	if (!video_class || !vm_open)
		rt_panic(NULL, 0, 0, "%s", "videos on this phone: the app's activity has no video reader (its classes.dex is older than Cabby: make android)");
	return video_env_of();
}

static void video_java_check(JNIEnv *env)
{
	if ((*env)->ExceptionCheck(env)) {
		(*env)->ExceptionDescribe(env);
		(*env)->ExceptionClear(env);
	}
}

/* ---- text handed to Cabby a character at a time (cby_videos_char) */

static _Thread_local char *handed;

static void handed_ends(void)
{
	free(handed);
	handed = NULL;
}

static int64_t hand(const char *s)
{
	static _Thread_local int hooked;
	if (!hooked) {
		hooked = 1;
		rt_on_thread_end(handed_ends);
	}
	free(handed);
	handed = strdup(s ? s : "");
	return (int64_t)strlen(handed);
}

char cby_videos_char(int64_t i) { return handed && i >= 0 && (size_t)i < strlen(handed) ? handed[i] : 0; }

static int64_t hand_java(JNIEnv *env, jstring s)
{
	video_java_check(env);
	if (!s)
		return hand("");
	const char *c = (*env)->GetStringUTFChars(env, s, NULL);
	int64_t n = hand(c);
	if (c)
		(*env)->ReleaseStringUTFChars(env, s, c);
	(*env)->DeleteLocalRef(env, s);
	return n;
}

/* ---- a video opened: its Java number, and what it is (asked once) */

typedef struct {
	int jid;
	char *path;
	float facts[6];   /* width, height, seconds, has a picture, has sound, pictures a second */
} AVideo;

static AVideo **videos;
static int64_t nvideos;
static pthread_mutex_t table = PTHREAD_MUTEX_INITIALIZER;

static AVideo *vid(int64_t id)
{
	pthread_mutex_lock(&table);
	AVideo *v = id >= 1 && id <= nvideos ? videos[id - 1] : NULL;
	pthread_mutex_unlock(&table);
	if (!v)
		rt_panic(NULL, 0, 0, "%s", "that video has been closed");
	return v;
}

int64_t cby_videos_open(const char *path, int panics)
{
	JNIEnv *env = video_java();
	jstring p = (*env)->NewStringUTF(env, path);
	jint jid = (*env)->CallStaticIntMethod(env, video_class, vm_open, p);
	video_java_check(env);
	(*env)->DeleteLocalRef(env, p);
	if (jid == 0) {
		if (panics) {
			jstring why = (jstring)(*env)->CallStaticObjectMethod(env, video_class, vm_problem);
			hand_java(env, why);
			rt_panic(NULL, 0, 0, "can't open the video '%s': %s", path, handed ? handed : "");
		}
		return 0;
	}
	AVideo *v = calloc(1, sizeof *v);
	v->jid = jid;
	v->path = strdup(path);
	jfloatArray f = (jfloatArray)(*env)->CallStaticObjectMethod(env, video_class, vm_facts, jid);
	video_java_check(env);
	if (f) {
		jsize n = (*env)->GetArrayLength(env, f);
		(*env)->GetFloatArrayRegion(env, f, 0, n < 6 ? n : 6, v->facts);
		(*env)->DeleteLocalRef(env, f);
	}
	pthread_mutex_lock(&table);
	int64_t i = 0;
	while (i < nvideos && videos[i])
		i++;
	if (i == nvideos) {
		videos = realloc(videos, sizeof *videos * (size_t)(nvideos + 1));
		nvideos++;
	}
	videos[i] = v;
	pthread_mutex_unlock(&table);
	return i + 1;
}

void cby_videos_close(int64_t id)
{
	if (id < 1 || id > nvideos)
		return;
	pthread_mutex_lock(&table);
	AVideo *v = videos[id - 1];
	videos[id - 1] = NULL;
	pthread_mutex_unlock(&table);
	if (!v)
		return;
	JNIEnv *env = video_java();
	(*env)->CallStaticVoidMethod(env, video_class, vm_close, v->jid);
	video_java_check(env);
	free(v->path);
	free(v);
}

/* 0 width, 1 height, 2 has a picture, 3 has sound */
int64_t cby_videos_number(int64_t id, int64_t what)
{
	AVideo *v = vid(id);
	switch (what) {
	case 0: return (int64_t)v->facts[0];
	case 1: return (int64_t)v->facts[1];
	case 2: return v->facts[3] != 0;
	case 3: return v->facts[4] != 0;
	}
	return 0;
}

/* 0 duration, 1 frame rate, 2 position (always the start: it isn't played here) */
double cby_videos_seconds(int64_t id, int64_t what)
{
	AVideo *v = vid(id);
	switch (what) {
	case 0: return v->facts[2];
	case 1: return v->facts[5];
	}
	return 0;
}

/* 0 the picture's codec, 1 the sound's (the phone says neither: ""), 2 its
 * title, 3 the file's kind (its MIME type), 4 its path */
int64_t cby_videos_text(int64_t id, int64_t what)
{
	AVideo *v = vid(id);
	if (what == 4)
		return hand(v->path);
	if (what != 2 && what != 3)
		return hand("");
	JNIEnv *env = video_java();
	jstring s = (jstring)(*env)->CallStaticObjectMethod(env, video_class, vm_text, v->jid, (jint)(what == 2 ? 2 : 0));
	return hand_java(env, s);
}

/* a picture from the phone (ARGB, after its width and height) made an
 * images.picture */
static int64_t picture(AVideo *v, double t, int64_t w, int64_t h, int panics)
{
	if (!v->facts[3]) {
		if (!panics)
			return 0;
		rt_panic(NULL, 0, 0, "%s", "this video has no picture: it's only sound");
	}
	JNIEnv *env = video_java();
	jintArray px = (jintArray)(*env)->CallStaticObjectMethod(env, video_class, vm_picture, v->jid, (jfloat)t, (jint)w, (jint)h);
	video_java_check(env);
	int64_t pic = 0;
	jsize n = px ? (*env)->GetArrayLength(env, px) : 0;
	if (n > 2) {
		jint *a = (*env)->GetIntArrayElements(env, px, NULL);
		int pw = a[0], ph = a[1];
		if (pw > 0 && ph > 0 && (int64_t)pw * ph <= n - 2) {
			uint8_t *rgba = malloc((size_t)pw * (size_t)ph * 4);
			for (size_t i = 0; i < (size_t)pw * (size_t)ph; i++) {
				uint32_t c = (uint32_t)a[2 + i];   /* (ARGB) */
				rgba[i * 4] = (uint8_t)(c >> 16);
				rgba[i * 4 + 1] = (uint8_t)(c >> 8);
				rgba[i * 4 + 2] = (uint8_t)c;
				rgba[i * 4 + 3] = 255;
			}
			pic = cby_image_from_rgba(pw, ph, rgba);
			free(rgba);
		}
		(*env)->ReleaseIntArrayElements(env, px, a, JNI_ABORT);
	}
	if (px)
		(*env)->DeleteLocalRef(env, px);
	if (!pic && panics)
		rt_panic(NULL, 0, 0, "%s", "there's no picture in this video at that time");
	return pic;
}

int64_t cby_videos_picture_at(int64_t id, double t) { return picture(vid(id), t, 0, 0, 1); }

/* fitted in width by height by the phone itself (never bigger than it is);
 * an empty picture, not a panic, if there's none */
int64_t cby_videos_picture_fitted(int64_t id, double t, int64_t width, int64_t height)
{
	AVideo *v = vid(id);
	double vw = v->facts[0] > 0 ? v->facts[0] : 1, vh = v->facts[1] > 0 ? v->facts[1] : 1;
	double s = width / vw < height / vh ? width / vw : height / vh;
	if (!(s < 1))
		return picture(v, t, 0, 0, 0);
	int64_t w = (int64_t)(vw * s + 0.5), h = (int64_t)(vh * s + 0.5);
	return picture(v, t, w > 0 ? w : 1, h > 0 ? h : 1, 0);
}

/* what reads them: not FFmpeg, on a phone */
int64_t cby_videos_ffmpeg(void) { return hand("Android's MediaMetadataRetriever"); }
