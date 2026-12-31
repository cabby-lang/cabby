#!/bin/bash
# tools/build-android.sh (make android): Cabby's runtime and its window
# libraries built for Android, into lib/android, for `cabby -c --android`:
#
#   lib/android/<abi>/libcabbyrt.a     the runtime
#   lib/android/<abi>/libcabbygui.a    the gui library (and game's, sound's, and
#                                      guiweb's: web pages, in Android's WebView;
#                                      videos', by Android's MediaMetadataRetriever)
#   lib/android/<abi>/libSDL3.so       SDL 3, built from its source
#   lib/android/<abi>/libssl.so, libcrypto.so, libcurl.so
#                                      OpenSSL and libcurl, for the
#                                      networks and emails libraries
#   lib/android/<abi>/libsqlite3.so    SQLite, for the databases library
#   lib/android/<abi>/libsmb2.so       libsmb2, for the shares library
#                                      (Android's own isn't for apps)
#   lib/android/classes.dex            SDL's activity, and Cabby's
#   lib/android/icon.png               an app's icon, when it has none
#
# for arm64-v8a (phones) and x86_64 (the emulator). It needs the Android
# SDK and NDK (android/README.md), cmake, git, and Java (javac).
set -e
cd "$(dirname "$0")/.."

API=28
ABIS=${ANDROID_ABIS:-"arm64-v8a x86_64"}
SDL_BRANCH=${SDL_BRANCH:-release-3.2.x}
OPENSSL_TAG=${OPENSSL_TAG:-openssl-3.4.1}
CURL_TAG=${CURL_TAG:-curl-8_11_1}
SMB2_TAG=${SMB2_TAG:-v6.0.0}
SQLITE_ZIP=${SQLITE_ZIP:-https://www.sqlite.org/2024/sqlite-amalgamation-3470200.zip}

SDK=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}}
[ -d "$SDK" ] || { echo "make android: the Android SDK wasn't found: set ANDROID_HOME (android/README.md)"; exit 1; }
NDK=${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-${ANDROID_NDK_LATEST_HOME:-}}}
if [ -z "$NDK" ]; then
	NDK=$(ls -d "$SDK"/ndk/* 2>/dev/null | sort -V | tail -1)
fi
TC=$NDK/toolchains/llvm/prebuilt/linux-x86_64
[ -x "$TC/bin/clang" ] || { echo "make android: the Android NDK wasn't found: sdkmanager \"ndk;27.2.12479018\", or set ANDROID_NDK_HOME"; exit 1; }
BT=$(ls -d "$SDK"/build-tools/* 2>/dev/null | sort -V | tail -1)
JAR=$(ls -d "$SDK"/platforms/android-*/android.jar 2>/dev/null | sort -V | tail -1)
[ -x "$BT/d8" ] && [ -f "$JAR" ] || { echo "make android: the SDK needs build-tools and a platform: sdkmanager \"build-tools;35.0.0\" \"platforms;android-35\""; exit 1; }
echo "make android: NDK $NDK, build tools $BT, $JAR"

W=build/android
mkdir -p $W lib/android
if [ ! -d $W/SDL ]; then
	git clone -q --depth 1 --branch "$SDL_BRANCH" https://github.com/libsdl-org/SDL.git $W/SDL
fi
# (SDL brought the phone's keyboard back whenever the app came back to the
# front, if it had once been shown, though nothing was being typed: put
# away by Android as the app went behind another, SDL never heard it go.
# Now only if something's being typed into. Patched in place; SDL built
# again if it hadn't been)
KB=$W/SDL/src/video/android/SDL_androidkeyboard.c
if grep -q "if (SDL_screen_keyboard_shown) {" $KB; then
	sed -i 's/if (SDL_screen_keyboard_shown) {/if (SDL_screen_keyboard_shown \&\& SDL_TextInputActive(window)) {/' $KB
	rm -f $W/*/sdl/libSDL3.so
fi
# (a keyboard's Delete sent as a key, as some send it (Samsung's, often):
# the app's box lost a letter, but SDL's copy of what's typed, which the
# keyboard reads its words from, kept it, so what was typed next was
# made from words that weren't there ("what daare"). Now taken out of
# SDL's copy too. Its Java is built each time)
python3 - $W/SDL/android-project/app/src/main/java/org/libsdl/app/SDLInputConnection.java <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
if "(Cabby)" not in s:
    old = "    public boolean sendKeyEvent(KeyEvent event) {\n"
    assert old in s, "SDL's SDLInputConnection.sendKeyEvent wasn't found: SDL has changed"
    s = s.replace(old, old + """        // (Cabby) a Delete sent as a key: out of the copy of what's typed too
        if (event.getAction() == KeyEvent.ACTION_DOWN && event.getKeyCode() == KeyEvent.KEYCODE_DEL) {
            Editable e = getEditable();
            if (e != null) {
                int a = android.text.Selection.getSelectionStart(e);
                int b = android.text.Selection.getSelectionEnd(e);
                if (a > b) { int t = a; a = b; b = t; }
                if (a >= 0 && a == b && a > 0)
                    a = e.toString().offsetByCodePoints(b, -1);
                if (a >= 0 && a < b)
                    e.delete(a, b);
                BaseInputConnection.removeComposingSpans(e);
                mCommittedText = e.toString();
            }
        }
""", 1)
    open(p, "w").write(s)
PY
if [ ! -d $W/openssl ]; then
	git -c advice.detachedHead=false clone -q --depth 1 --branch "$OPENSSL_TAG" https://github.com/openssl/openssl.git $W/openssl
fi
if [ ! -d $W/curl ]; then
	git -c advice.detachedHead=false clone -q --depth 1 --branch "$CURL_TAG" https://github.com/curl/curl.git $W/curl
fi
if [ ! -d $W/libsmb2 ]; then
	git -c advice.detachedHead=false clone -q --depth 1 --branch "$SMB2_TAG" https://github.com/sahlberg/libsmb2.git $W/libsmb2
fi
if [ ! -f $W/sqlite/sqlite3.c ]; then
	rm -rf $W/sqlite && mkdir -p $W/sqlite
	curl -fsSL "$SQLITE_ZIP" -o $W/sqlite.zip
	python3 -c "import zipfile,sys,os
z=zipfile.ZipFile(sys.argv[1])
for n in z.namelist():
	if n.endswith(('sqlite3.c','sqlite3.h')):
		open(os.path.join(sys.argv[2],os.path.basename(n)),'wb').write(z.read(n))" $W/sqlite.zip $W/sqlite
fi

RT="rt dates json csv networks markup bytes patterns hashes archives shares databases threads dbus bluetooth emails
    secrets desktop zones connections images os linux camera"

for ABI in $ABIS; do
	case $ABI in
	arm64-v8a) TRIPLE=aarch64-linux-android ;;
	x86_64) TRIPLE=x86_64-linux-android ;;
	*) echo "make android: $ABI isn't one Cabby builds for"; exit 1 ;;
	esac
	B=$W/$ABI
	OUT=lib/android/$ABI
	mkdir -p $B $OUT
	# SDL 3
	if [ ! -f $B/sdl/libSDL3.so ]; then
		cmake -S $W/SDL -B $B/sdl -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
			-DANDROID_ABI=$ABI -DANDROID_PLATFORM=android-$API -DCMAKE_BUILD_TYPE=Release \
			-DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
			-DCMAKE_SHARED_LINKER_FLAGS="-Wl,-z,max-page-size=16384" > $B/sdl-cmake.log
		cmake --build $B/sdl -j"$(nproc)" > $B/sdl-build.log || { tail -40 $B/sdl-build.log; exit 1; }
	fi
	cp $B/sdl/libSDL3.so $OUT/
	# OpenSSL, for encrypted connections (Android's own isn't for apps)
	case $ABI in arm64-v8a) SSL_TARGET=android-arm64 ;; x86_64) SSL_TARGET=android-x86_64 ;; esac
	if [ ! -f $B/ssl/lib/libssl.so ]; then
		rm -rf $B/ssl-build && mkdir -p $B/ssl-build
		( cd $B/ssl-build && ANDROID_NDK_ROOT=$NDK PATH=$TC/bin:$PATH \
			../../openssl/Configure $SSL_TARGET -D__ANDROID_API__=$API --prefix="$PWD/../ssl" --libdir=lib \
			no-tests no-docs no-apps no-ui-console shared > ../ssl-configure.log \
		  && ANDROID_NDK_ROOT=$NDK PATH=$TC/bin:$PATH make -j"$(nproc)" > ../ssl-build.log 2>&1 \
		  && ANDROID_NDK_ROOT=$NDK PATH=$TC/bin:$PATH make install_sw > ../ssl-install.log 2>&1 ) \
		  || { tail -30 $B/ssl-build.log; exit 1; }
	fi
	# libcurl, on it: the system's certificates, Android's own folder of them
	if [ ! -f $B/curl/lib/libcurl.so ]; then
		cmake -S $W/curl -B $B/curl-build -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
			-DANDROID_ABI=$ABI -DANDROID_PLATFORM=android-$API -DCMAKE_BUILD_TYPE=Release \
			-DCMAKE_INSTALL_PREFIX="$PWD/$B/curl" -DBUILD_SHARED_LIBS=ON -DBUILD_STATIC_LIBS=OFF -DBUILD_CURL_EXE=OFF \
			-DBUILD_TESTING=OFF -DBUILD_LIBCURL_DOCS=OFF -DBUILD_MISC_DOCS=OFF -DENABLE_CURL_MANUAL=OFF \
			-DCURL_LIBCURL_SOVERSION=OFF -DCURL_USE_OPENSSL=ON -DOPENSSL_ROOT_DIR="$PWD/$B/ssl" \
			-DOPENSSL_USE_STATIC_LIBS=OFF -DCURL_CA_PATH=/system/etc/security/cacerts -DCURL_CA_BUNDLE=none \
			-DCURL_USE_LIBPSL=OFF -DUSE_LIBIDN2=OFF -DCURL_USE_LIBSSH2=OFF -DUSE_NGHTTP2=OFF -DCURL_BROTLI=OFF \
			-DCURL_ZSTD=OFF -DCURL_DISABLE_LDAP=ON -DCURL_DISABLE_LDAPS=ON -DCMAKE_FIND_ROOT_PATH="$PWD/$B/ssl" \
			-DCMAKE_SHARED_LINKER_FLAGS="-Wl,-z,max-page-size=16384" > $B/curl-cmake.log 2>&1 \
		  || { tail -40 $B/curl-cmake.log; exit 1; }
		cmake --build $B/curl-build -j"$(nproc)" > $B/curl-build.log 2>&1 || { tail -40 $B/curl-build.log; exit 1; }
		cmake --install $B/curl-build > /dev/null
	fi
	cp $B/ssl/lib/libssl.so $B/ssl/lib/libcrypto.so $B/curl/lib/libcurl.so $OUT/
	# SQLite (the databases library loads it as it's first used)
	if [ ! -f $B/libsqlite3.so ]; then
		"$TC/bin/clang" --target=$TRIPLE$API -O2 -fPIC -shared -DSQLITE_THREADSAFE=1 -DSQLITE_DQS=0 \
			-DSQLITE_ENABLE_FTS5 -DSQLITE_ENABLE_JSON1 -DSQLITE_OMIT_LOAD_EXTENSION -Wl,-soname,libsqlite3.so \
			-Wl,-z,max-page-size=16384 $W/sqlite/sqlite3.c -o $B/libsqlite3.so -lm -ldl
	fi
	cp $B/libsqlite3.so $OUT/
	# libsmb2 (the shares library loads it as it's first used: network
	# drives, reached directly, as a phone has no mounts)
	if [ ! -f $B/smb2/lib/libsmb2.so ]; then
		cmake -S $W/libsmb2 -B $B/smb2 -G "Unix Makefiles" -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
			-DANDROID_ABI=$ABI -DANDROID_PLATFORM=android-$API -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON \
			-DENABLE_LIBKRB5=OFF -DENABLE_EXAMPLES=OFF -DENABLE_UTILS=OFF \
			-DCMAKE_SHARED_LINKER_FLAGS="-Wl,-z,max-page-size=16384" > $B/smb2-cmake.log 2>&1 \
		  || { tail -40 $B/smb2-cmake.log; exit 1; }
		cmake --build $B/smb2 -j"$(nproc)" > $B/smb2-build.log 2>&1 || { tail -40 $B/smb2-build.log; exit 1; }
	fi
	cp "$(ls $B/smb2/lib/libsmb2.so* | head -1)" $OUT/libsmb2.so
	for so in $OUT/*.so; do "$TC"/bin/llvm-strip --strip-unneeded $so; done
	"$TC"/bin/llvm-readelf -d $OUT/libcurl.so | grep -E "NEEDED|SONAME"
	SDL_INC=$W/SDL/include
	CC="$TC/bin/clang --target=$TRIPLE$API"
	CFLAGS="-std=c11 -O2 -fPIC -ffunction-sections -fdata-sections -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L
		-Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -Iruntime -I$SDL_INC -I$B/sdl/include
		-I$B/sdl/include-config-release -I$B/sdl/include/build_config"
	# the runtime: each part, saying which can't be built (an error stops
	# it: every part is to build)
	OBJS=""
	FAILED=""
	for f in $RT; do
		$CC $CFLAGS -c runtime/$f.c -o $B/$f.o || FAILED="$FAILED $f"
		OBJS="$OBJS $B/$f.o"
	done
	$CC $CFLAGS -c runtime/gui.c -o $B/gui.o || FAILED="$FAILED gui"
	$CC $CFLAGS -c runtime/game.c -o $B/game.o || FAILED="$FAILED game"
	# (the sound library: miniaudio plays through Android's AAudio)
	$CC $CFLAGS -c runtime/sound.c -o $B/sound.o || FAILED="$FAILED sound"
	$CC $CFLAGS -c runtime/midi.c -o $B/midi.o || FAILED="$FAILED midi"
	# (the videos library: what a video is, and a picture from it, by
	# Android's own MediaMetadataRetriever, a phone having no FFmpeg)
	$CC $CFLAGS -c runtime/videos_android.c -o $B/videos.o || FAILED="$FAILED videos_android"
	# (web pages in a gui window: Android's own WebView, laid over it)
	$CC $CFLAGS -c runtime/webview_android.c -o $B/guiweb.o || FAILED="$FAILED webview_android"
	# (other programs a program starts: the phone's own, by /system/bin/sh)
	$CC $CFLAGS -c runtime/processes.c -o $B/processes.o || FAILED="$FAILED processes"
	[ -z "$FAILED" ] || { echo "make android: these didn't build for $ABI:$FAILED"; exit 1; }
	# (what the libraries call that isn't here: a stand-in, saying so)
	"$TC"/bin/llvm-nm --defined-only -j $OBJS | sort -u > $B/rt-defined.txt
	"$TC"/bin/llvm-nm --defined-only -j $B/gui.o $B/game.o $B/sound.o $B/midi.o $B/guiweb.o $B/processes.o $B/videos.o >> $B/rt-defined.txt
	sort -u -o $B/rt-defined.txt $B/rt-defined.txt
	python3 tools/make-wasm-calls.py --missing $B/rt-defined.txt $B/rt-missing.c lib/*.hby > /dev/null
	sed -i 's/(in a browser)/(on Android)/; s/cby_wasm_missing/cby_android_missing/g' $B/rt-missing.c
	$CC $CFLAGS -c $B/rt-missing.c -o $B/rt-missing.o
	rm -f $OUT/libcabbyrt.a $OUT/libcabbygui.a $OUT/libcabbygame.a $OUT/libcabbysound.a $OUT/libcabbyguiweb.a $OUT/libcabbyprocesses.a $OUT/libcabbyvideos.a
	"$TC"/bin/llvm-ar rcs $OUT/libcabbyrt.a $OBJS $B/rt-missing.o
	"$TC"/bin/llvm-ar rcs $OUT/libcabbygui.a $B/gui.o
	"$TC"/bin/llvm-ar rcs $OUT/libcabbygame.a $B/game.o
	"$TC"/bin/llvm-ar rcs $OUT/libcabbysound.a $B/sound.o $B/midi.o
	"$TC"/bin/llvm-ar rcs $OUT/libcabbyguiweb.a $B/guiweb.o
	"$TC"/bin/llvm-ar rcs $OUT/libcabbyprocesses.a $B/processes.o
	"$TC"/bin/llvm-ar rcs $OUT/libcabbyvideos.a $B/videos.o
	echo "make android: lib/android/$ABI"
done

# the activity: SDL's Java and Cabby's, as Android runs it
J=$W/java
rm -rf $J && mkdir -p $J/classes
javac -nowarn -encoding UTF-8 -source 11 -target 11 -classpath "$JAR" -d $J/classes \
	$(find $W/SDL/android-project/app/src/main/java -name '*.java') $(find android/java -name '*.java') > $J/javac.log 2>&1 \
	|| { grep -v "^warning\|^Note:\|bootstrap class path" $J/javac.log; echo "make android: the activity's Java didn't build"; exit 1; }
"$BT"/d8 --release --min-api $API --lib "$JAR" --output lib/android $(find $J/classes -name '*.class')
cp android/icon.png lib/android/icon.png
echo "make android: lib/android/classes.dex"
