/* pdfs_android.h — use pdfs on Android (included by pdfs.h): Android's own
 * PDF renderer (android.graphics.pdf.PdfRenderer), through CabbyPdf.java,
 * which CabbyActivity's static methods reach from any thread. A page drawn
 * and its size, everywhere; its text, where words are and its links where
 * the phone's Android has them (15 on: before that, "" and empty lists). A
 * document's title, author and contents aren't given by Android: "", and
 * an empty list. */

#include <jni.h>

static JNIEnv *(*pdf_env_of)(void);
static jobject (*pdf_activity)(void);
static jclass pdf_class;   /* CabbyActivity's, kept */
static jmethodID pm_open, pm_problem, pm_close, pm_pages, pm_sizes, pm_draw, pm_text, pm_find, pm_links;
static pthread_mutex_t pdf_java_lock = PTHREAD_MUTEX_INITIALIZER;

static JNIEnv *pdf_java(void)
{
	pthread_mutex_lock(&pdf_java_lock);
	if (!pdf_class) {
		void *sdl = dlopen("libSDL3.so", RTLD_NOW | RTLD_NOLOAD);
		pdf_env_of = sdl ? (JNIEnv * (*)(void)) dlsym(sdl, "SDL_GetAndroidJNIEnv") : NULL;
		pdf_activity = sdl ? (jobject(*)(void))dlsym(sdl, "SDL_GetAndroidActivity") : NULL;
		JNIEnv *env = pdf_env_of ? pdf_env_of() : NULL;
		jobject act = env && pdf_activity ? pdf_activity() : NULL;
		if (act) {
			jclass c = (*env)->GetObjectClass(env, act);
			pdf_class = (jclass)(*env)->NewGlobalRef(env, c);
			(*env)->DeleteLocalRef(env, c);
			(*env)->DeleteLocalRef(env, act);
			pm_open = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfOpen", "(Ljava/lang/String;)I");
			pm_problem = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfProblem", "()Ljava/lang/String;");
			pm_close = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfClose", "(I)V");
			pm_pages = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfPages", "(I)I");
			pm_sizes = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfSizes", "(I)[F");
			pm_draw = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfDraw", "(IIII)[I");
			pm_text = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfText", "(II)Ljava/lang/String;");
			pm_find = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfFind", "(IILjava/lang/String;)Ljava/lang/String;");
			pm_links = (*env)->GetStaticMethodID(env, pdf_class, "cabbyPdfLinks", "(II)Ljava/lang/String;");
			if ((*env)->ExceptionCheck(env)) {
				(*env)->ExceptionClear(env);
				pm_open = NULL;
			}
		}
	}
	pthread_mutex_unlock(&pdf_java_lock);
	if (!pdf_class || !pm_open)
		rt_panic(NULL, 0, 0, "%s", "PDFs on this phone: the app's activity has no PDF reader (its classes.dex is older than Cabby: make android)");
	return pdf_env_of();
}

static void pdf_java_check(JNIEnv *env)
{
	if ((*env)->ExceptionCheck(env)) {
		(*env)->ExceptionDescribe(env);
		(*env)->ExceptionClear(env);
	}
}

/* a Java string handed to Cabby (pdf_give), and let go */
static int64_t pdf_give_java(JNIEnv *env, jstring s)
{
	pdf_java_check(env);
	if (!s)
		return pdf_give("");
	const char *c = (*env)->GetStringUTFChars(env, s, NULL);
	int64_t n = pdf_give(c);
	if (c)
		(*env)->ReleaseStringUTFChars(env, s, c);
	(*env)->DeleteLocalRef(env, s);
	return n;
}

static int64_t pdf_json_java(JNIEnv *env, jstring s)
{
	pdf_give_java(env, s);
	return cby_json_read(pdf_given ? pdf_given : "[]");
}

typedef struct {
	int jid;      /* CabbyPdf's number for it */
	int pages;
	double *w, *h;
} PdfDoc;

static PdfDoc **pdf_docs;
static int64_t npdf_docs;
static pthread_mutex_t pdf_table = PTHREAD_MUTEX_INITIALIZER;
static char pdf_problem[600];

static PdfDoc *pdf_doc(int64_t id)
{
	pthread_mutex_lock(&pdf_table);
	PdfDoc *d = id >= 1 && id <= npdf_docs ? pdf_docs[id - 1] : NULL;
	pthread_mutex_unlock(&pdf_table);
	if (!d)
		rt_panic(NULL, 0, 0, "%s", "a PDF used after it was closed (or never opened)");
	return d;
}

static PdfDoc *pdf_read(const char *path)
{
	JNIEnv *env = pdf_java();
	jstring jp = (*env)->NewStringUTF(env, path);
	int jid = (*env)->CallStaticIntMethod(env, pdf_class, pm_open, jp);
	pdf_java_check(env);
	(*env)->DeleteLocalRef(env, jp);
	if (jid <= 0) {
		jstring why = (jstring)(*env)->CallStaticObjectMethod(env, pdf_class, pm_problem);
		pdf_give_java(env, why);
		snprintf(pdf_problem, sizeof pdf_problem, "%s", pdf_given ? pdf_given : "it can't be read");
		return NULL;
	}
	PdfDoc *d = calloc(1, sizeof *d);
	d->jid = jid;
	d->pages = (*env)->CallStaticIntMethod(env, pdf_class, pm_pages, jid);
	d->w = calloc((size_t)(d->pages > 0 ? d->pages : 1), sizeof *d->w);
	d->h = calloc((size_t)(d->pages > 0 ? d->pages : 1), sizeof *d->h);
	jfloatArray sizes = (jfloatArray)(*env)->CallStaticObjectMethod(env, pdf_class, pm_sizes, jid);
	pdf_java_check(env);
	if (sizes) {
		jsize n = (*env)->GetArrayLength(env, sizes);
		jfloat *f = (*env)->GetFloatArrayElements(env, sizes, NULL);
		for (int i = 0; i < d->pages && i * 2 + 1 < n; i++) {
			d->w[i] = f[i * 2];
			d->h[i] = f[i * 2 + 1];
		}
		(*env)->ReleaseFloatArrayElements(env, sizes, f, JNI_ABORT);
		(*env)->DeleteLocalRef(env, sizes);
	}
	pdf_problem[0] = 0;
	return d;
}

static void pdf_free(PdfDoc *d)
{
	JNIEnv *env = pdf_java();
	(*env)->CallStaticVoidMethod(env, pdf_class, pm_close, d->jid);
	pdf_java_check(env);
	free(d->w);
	free(d->h);
	free(d);
}

int64_t cby_pdf_open(const char *path)
{
	PdfDoc *d = pdf_read(path);
	if (!d)
		rt_panic(NULL, 0, 0, "%s", pdf_problem);
	pthread_mutex_lock(&pdf_table);
	int64_t i = 0;
	while (i < npdf_docs && pdf_docs[i])
		i++;
	if (i == npdf_docs) {
		pdf_docs = realloc(pdf_docs, sizeof *pdf_docs * (size_t)(npdf_docs + 1));
		npdf_docs++;
	}
	pdf_docs[i] = d;
	pthread_mutex_unlock(&pdf_table);
	return i + 1;
}

int cby_pdf_can_open(const char *path)
{
	PdfDoc *d = pdf_read(path);
	if (!d)
		return 0;
	pdf_free(d);
	return 1;
}

int64_t cby_pdf_problem(void) { return pdf_give(pdf_problem); }

void cby_pdf_close(int64_t id)
{
	PdfDoc *d = pdf_doc(id);
	pthread_mutex_lock(&pdf_table);
	pdf_docs[id - 1] = NULL;
	pthread_mutex_unlock(&pdf_table);
	pdf_free(d);
}

int64_t cby_pdf_pages(int64_t id) { return pdf_doc(id)->pages; }

static void pdf_page_check(PdfDoc *d, int64_t page)
{
	if (page < 0 || page >= d->pages) {
		char what[96];
		snprintf(what, sizeof what, "there's no page %lld: this PDF's pages are 0 to %d", (long long)page, d->pages - 1);
		rt_panic(NULL, 0, 0, "%s", what);
	}
}

double cby_pdf_page_width(int64_t id, int64_t page)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	return d->w[page];
}

double cby_pdf_page_height(int64_t id, int64_t page)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	return d->h[page];
}

int64_t cby_pdf_title(int64_t id)
{
	(void)pdf_doc(id);
	return pdf_give("");
}

int64_t cby_pdf_author(int64_t id)
{
	(void)pdf_doc(id);
	return pdf_give("");
}

int64_t cby_pdf_page_picture(int64_t id, int64_t page, double scale)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	if (!(scale > 0))
		rt_panic(NULL, 0, 0, "%s", "a page is drawn at a scale more than 0 (1: a pixel to a point)");
	int w = (int)(d->w[page] * scale + 0.5), h = (int)(d->h[page] * scale + 0.5);
	if (w < 1)
		w = 1;
	if (h < 1)
		h = 1;
	if (w > 16384 || h > 16384)
		rt_panic(NULL, 0, 0, "%s", "a page drawn that big would be more than 16384 pixels across: a smaller scale");
	Picture *p = make(w, h);
	JNIEnv *env = pdf_java();
	jintArray px = (jintArray)(*env)->CallStaticObjectMethod(env, pdf_class, pm_draw, d->jid, (jint)page, w, h);
	pdf_java_check(env);
	if (px && (*env)->GetArrayLength(env, px) >= w * h) {
		jint *a = (*env)->GetIntArrayElements(env, px, NULL);
		for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
			uint32_t v = (uint32_t)a[i];   /* (ARGB) */
			p->px[i * 4] = (uint8_t)(v >> 16);
			p->px[i * 4 + 1] = (uint8_t)(v >> 8);
			p->px[i * 4 + 2] = (uint8_t)v;
			p->px[i * 4 + 3] = 255;
		}
		(*env)->ReleaseIntArrayElements(env, px, a, JNI_ABORT);
	} else
		memset(p->px, 255, (size_t)w * (size_t)h * 4);
	if (px)
		(*env)->DeleteLocalRef(env, px);
	return add(p);
}

int64_t cby_pdf_page_fitted(int64_t id, int64_t page, int64_t width, int64_t height)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	double pw = d->w[page] > 0 ? d->w[page] : 1, ph = d->h[page] > 0 ? d->h[page] : 1;
	double s = fmin((double)width / pw, (double)height / ph);
	return cby_pdf_page_picture(id, page, s > 0 ? s : 1);
}

int64_t cby_pdf_page_text(int64_t id, int64_t page)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	JNIEnv *env = pdf_java();
	return pdf_give_java(env, (jstring)(*env)->CallStaticObjectMethod(env, pdf_class, pm_text, d->jid, (jint)page));
}

int64_t cby_pdf_find(int64_t id, int64_t page, const char *words)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	JNIEnv *env = pdf_java();
	jstring jw = (*env)->NewStringUTF(env, words ? words : "");
	jstring r = (jstring)(*env)->CallStaticObjectMethod(env, pdf_class, pm_find, d->jid, (jint)page, jw);
	(*env)->DeleteLocalRef(env, jw);
	return pdf_json_java(env, r);
}

int64_t cby_pdf_links(int64_t id, int64_t page)
{
	PdfDoc *d = pdf_doc(id);
	pdf_page_check(d, page);
	JNIEnv *env = pdf_java();
	return pdf_json_java(env, (jstring)(*env)->CallStaticObjectMethod(env, pdf_class, pm_links, d->jid, (jint)page));
}

int64_t cby_pdf_outline(int64_t id)
{
	(void)pdf_doc(id);
	return cby_json_read("[]");
}
