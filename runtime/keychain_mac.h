/* keychain_mac.h — the keyring on a Mac: its Keychain (included by
 * secrets.c). A secret is a generic password in the login keychain, its
 * service "Cabby: PROGRAM" and its account the secret's own name, so it
 * shows in Keychain Access as "cabweb: vault key". The keychain unlocks as
 * one logs in, so a program's secret is there for it with nothing to type.
 *
 * Security.framework and CoreFoundation are found when first needed
 * (dlopen and dlsym), as the other Mac parts of the runtime are, so no
 * program needs linking with them: their constants (kSecClass and the
 * rest) are CFStringRefs the frameworks export, and dlsym gives where each
 * is kept. */

typedef const void *KcRef;
typedef int32_t KcStatus;

static struct {
	int tried, ok;
	/* CoreFoundation */
	KcRef (*string)(KcRef, const char *, uint32_t);
	KcRef (*data)(KcRef, const unsigned char *, long);
	KcRef (*dict)(KcRef, long, const void *, const void *);
	void (*set)(KcRef, KcRef, KcRef);
	void (*release)(KcRef);
	long (*data_length)(KcRef);
	const unsigned char *(*data_bytes)(KcRef);
	int (*string_c)(KcRef, char *, long, uint32_t);
	const void *key_callbacks, *value_callbacks;
	KcRef yes;
	/* Security */
	KcStatus (*add)(KcRef, KcRef *);
	KcStatus (*update)(KcRef, KcRef);
	KcStatus (*copy_matching)(KcRef, KcRef *);
	KcStatus (*remove)(KcRef);
	KcRef (*error_message)(KcStatus, void *);
	KcRef class_, generic_password, service, account, label, value_data, return_data, match_limit, match_one;
} kc;

#define KC_UTF8 0x08000100u   /* (kCFStringEncodingUTF8) */
#define KC_NOT_FOUND (-25300) /* (errSecItemNotFound) */
#define KC_DUPLICATE (-25299) /* (errSecDuplicateItem) */

static char kc_problem[512] = "the Mac's keychain couldn't be opened";

/* a constant the framework keeps (a CFStringRef or CFBooleanRef): what's
 * kept where dlsym says */
static KcRef kc_constant(void *h, const char *name)
{
	KcRef *at = (KcRef *)dlsym(h, name);
	return at ? *at : NULL;
}

static int keychain(void)
{
	if (kc.tried)
		return kc.ok;
	kc.tried = 1;
	void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY | RTLD_LOCAL);
	void *sec = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY | RTLD_LOCAL);
	if (!cf || !sec)
		return 0;
	*(void **)&kc.string = dlsym(cf, "CFStringCreateWithCString");
	*(void **)&kc.data = dlsym(cf, "CFDataCreate");
	*(void **)&kc.dict = dlsym(cf, "CFDictionaryCreateMutable");
	*(void **)&kc.set = dlsym(cf, "CFDictionarySetValue");
	*(void **)&kc.release = dlsym(cf, "CFRelease");
	*(void **)&kc.data_length = dlsym(cf, "CFDataGetLength");
	*(void **)&kc.data_bytes = dlsym(cf, "CFDataGetBytePtr");
	*(void **)&kc.string_c = dlsym(cf, "CFStringGetCString");
	kc.key_callbacks = dlsym(cf, "kCFTypeDictionaryKeyCallBacks");
	kc.value_callbacks = dlsym(cf, "kCFTypeDictionaryValueCallBacks");
	kc.yes = kc_constant(cf, "kCFBooleanTrue");
	*(void **)&kc.add = dlsym(sec, "SecItemAdd");
	*(void **)&kc.update = dlsym(sec, "SecItemUpdate");
	*(void **)&kc.copy_matching = dlsym(sec, "SecItemCopyMatching");
	*(void **)&kc.remove = dlsym(sec, "SecItemDelete");
	*(void **)&kc.error_message = dlsym(sec, "SecCopyErrorMessageString");
	kc.class_ = kc_constant(sec, "kSecClass");
	kc.generic_password = kc_constant(sec, "kSecClassGenericPassword");
	kc.service = kc_constant(sec, "kSecAttrService");
	kc.account = kc_constant(sec, "kSecAttrAccount");
	kc.label = kc_constant(sec, "kSecAttrLabel");
	kc.value_data = kc_constant(sec, "kSecValueData");
	kc.return_data = kc_constant(sec, "kSecReturnData");
	kc.match_limit = kc_constant(sec, "kSecMatchLimit");
	kc.match_one = kc_constant(sec, "kSecMatchLimitOne");
	/* (no keychain to keep them in, as with HOME somewhere else, a test's:
	 * none used, so the Mac never stops to ask where one is, with a dialog
	 * nobody may see) */
	KcStatus (*copy_default)(KcRef *) = NULL;
	*(void **)&copy_default = dlsym(sec, "SecKeychainCopyDefault");
	if (copy_default) {
		KcRef found = NULL;
		KcStatus st = copy_default(&found);
		/* (named, but not there: its file's gone, or never was) */
		KcStatus (*get_status)(KcRef, uint32_t *) = NULL;
		*(void **)&get_status = dlsym(sec, "SecKeychainGetStatus");
		uint32_t how = 0;
		if (st == 0 && found && get_status)
			st = get_status(found, &how);
		void (*let_go)(KcRef) = NULL;
		*(void **)&let_go = dlsym(cf, "CFRelease");
		if (found && let_go)
			let_go(found);
		if (st != 0 || !found) {
			snprintf(kc_problem, sizeof kc_problem, "there's no keychain here (%d)", (int)st);
			return 0;
		}
	}
	kc.ok = kc.string && kc.data && kc.dict && kc.set && kc.release && kc.data_length && kc.data_bytes &&
		kc.string_c && kc.key_callbacks && kc.value_callbacks && kc.yes && kc.add && kc.update &&
		kc.copy_matching && kc.remove && kc.class_ && kc.generic_password && kc.service && kc.account &&
		kc.label && kc.value_data && kc.return_data && kc.match_limit && kc.match_one;
	return kc.ok;
}

/* (what went wrong, kept for secrets.keyring_problem: the Mac's own words) */
static void kc_failed(KcStatus status)
{
	snprintf(kc_problem, sizeof kc_problem, "the Mac's keychain said no (%d)", (int)status);
	KcRef said = kc.error_message ? kc.error_message(status, NULL) : NULL;
	if (said) {
		char text[400];
		if (kc.string_c(said, text, sizeof text, KC_UTF8))
			snprintf(kc_problem, sizeof kc_problem, "the Mac's keychain said: %s (%d)", text, (int)status);
		kc.release(said);
	}
}

/* the question that finds a secret: its kind, its service and account
 * (released by the caller) */
static KcRef kc_query(const char *program, const char *name, KcRef *service, KcRef *account)
{
	char svc[512];
	snprintf(svc, sizeof svc, "Cabby: %s", program);
	*service = kc.string(NULL, svc, KC_UTF8);
	*account = kc.string(NULL, name, KC_UTF8);
	KcRef q = kc.dict(NULL, 0, kc.key_callbacks, kc.value_callbacks);
	kc.set(q, kc.class_, kc.generic_password);
	kc.set(q, kc.service, *service);
	kc.set(q, kc.account, *account);
	return q;
}

static void kc_done(KcRef q, KcRef service, KcRef account)
{
	kc.release(q);
	kc.release(service);
	kc.release(account);
}

int cby_secrets_can_use_keyring(void) { return keychain(); }

/* true if it's kept (a secret already kept by that name is changed) */
int cby_secrets_keyring_keep(const char *program, const char *name, const char *secret)
{
	if (!keychain())
		return 0;
	KcRef service, account;
	KcRef q = kc_query(program, name, &service, &account);
	KcRef value = kc.data(NULL, (const unsigned char *)secret, (long)strlen(secret));
	char label_text[512];
	snprintf(label_text, sizeof label_text, "%s: %s", program, name);
	KcRef label = kc.string(NULL, label_text, KC_UTF8);
	/* (changed, if it's there; else added) */
	KcRef change = kc.dict(NULL, 0, kc.key_callbacks, kc.value_callbacks);
	kc.set(change, kc.value_data, value);
	KcStatus s = kc.update(q, change);
	kc.release(change);
	if (s == KC_NOT_FOUND) {
		kc.set(q, kc.label, label);
		kc.set(q, kc.value_data, value);
		s = kc.add(q, NULL);
	}
	kc.release(value);
	kc.release(label);
	kc_done(q, service, account);
	if (s != 0) {
		kc_failed(s);
		return 0;
	}
	return 1;
}

/* its length, or -1 if there's none (or no keychain) */
int64_t cby_secrets_keyring_get(const char *program, const char *name)
{
	if (!keychain())
		return -1;
	KcRef service, account;
	KcRef q = kc_query(program, name, &service, &account);
	kc.set(q, kc.return_data, kc.yes);
	kc.set(q, kc.match_limit, kc.match_one);
	KcRef found = NULL;
	KcStatus s = kc.copy_matching(q, &found);
	kc_done(q, service, account);
	if (s != 0 || !found) {
		if (s != KC_NOT_FOUND && s != 0)
			kc_failed(s);
		return -1;
	}
	long n = kc.data_length(found);
	int64_t r = n > 0 ? hand_n((const char *)kc.data_bytes(found), (size_t)n) : hand("");
	kc.release(found);
	return r;
}

/* true if it's gone (or wasn't there) */
int cby_secrets_keyring_remove(const char *program, const char *name)
{
	if (!keychain())
		return 0;
	KcRef service, account;
	KcRef q = kc_query(program, name, &service, &account);
	KcStatus s = kc.remove(q);
	kc_done(q, service, account);
	if (s != 0 && s != KC_NOT_FOUND) {
		kc_failed(s);
		return 0;
	}
	return 1;
}

int64_t cby_secrets_keyring_problem(void) { return hand(kc_problem); }
