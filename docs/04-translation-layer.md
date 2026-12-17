# The translation layer: Android apps without booting Android

## Loading Java apps

For Java apps the manifest reader and the linker index each APK with
`pread` and a sliding buffer of at most 131,116 bytes. This avoids reserving
a contiguous address range for the entire APK at launch. Dalvik reuses the linker's index for
`classes*.dex` and owns the resulting bytes. Stored files are read directly
with `pread`, and compressed input is fed to zlib in 16 KiB chunks. File
descriptors for stored assets still point at the original APK. Boot jars,
other engines and independent class loader files retain their mapped path.

The Java launcher takes the package name from the same manifest read
that selects the activity. The native host leaves the package override
unset. This prevents a failed preliminary lookup from replacing the
manifest package with a placeholder. Separate package and launcher
queries also use the ZIP index without mapping the entire APK.

Husk checks the base APK and its splits for ARM libraries. The directory
in `ApplicationInfo.nativeLibraryDir` and the library paths in
`/proc/self/maps` use `lib/arm64` for arm64-v8a or `lib/arm` for 32-bit ARM.
Apps without ARM libraries keep the plain `lib` directory. A library stub
resolves to the matching ABI entry in the APK that supplies it. Read-only
`fopen` and `freopen` use a seekable copy of the entry in the APK cache
so a successful open of the stub exposes the full library. Write and
update modes keep their original paths.

Some native modules build callbacks in their own data segment. On a
dual-mapped JIT image their function pointers can still name the writable
view after guest `mprotect`. Husk tracks explicit execute requests on
4 KiB guest pages inside a single loaded image. An instruction fetch
fault at such an address resumes at the same offset in the executable
view. Host permissions stay unchanged. Removing guest execute permission
on that range clears the corresponding entries.

LuaJIT also uses anonymous read/write mappings for its heap. When
the same mapping call site requests the exact end of an existing
private read/write allocation as its next hint, Husk keeps the new
allocation on the normal writable path even if the hint is near the
JIT region. Otherwise a garbage collection pass can fault on each
write to an ordinary Lua object. Independent near-code requests still
use the JIT region. When checking this on a phone, watch for frames
continuing after the game receives its first server reply. In Time
Profiler, sustained signal handling under Lua loading or GC indicates
that data pages are still being treated as code.

On an Apple Silicon Mac, `sh tests/translation-layer/run_java_host.sh`
exercises a callback across the two views and checks page boundaries
and revocation. Pass an APK containing `lib/arm64-v8a/libgame.so` to
also verify the stream's ELF header and length against its ZIP entry.

For a Java app, both `/proc/self/maps` and `/proc/<pid>/maps` list
libraries loaded from the APK under `/data/data/<package>/lib/<isa>`.
Libraries loaded by path within the app data directory keep their
relative paths under the same package prefix. These names resolve
through the existing app data mapping. Runtime libraries and mapping
addresses remain unchanged.
The loader keeps full source paths up to the host path limit so the
filename remains available for lookups in long iOS container paths.

Raw ARM64 Linux `exit` ends the calling thread. `exit_group` follows
the same guest shutdown path as libc `exit()` when a host is present.
The zlib bridge also exports `get_crc_table` from the host library.

For `com.shanghailvbing.hhw.azsy` with GH main plugin 1.6.25, Husk
treats a raw `exit_group(0)` as worker completion only when the native
thread entry and the first guest caller both belong to the same
`libacc.so` in that plugin's directory. Otherwise a normal worker
shutdown would disable input while the GL thread continued rendering.
Nonzero statuses and other callers retain the guest shutdown path.

After that module accepts `NativeCore.setAccScale(float)`, Husk scales
the intervals returned to the Cocos2d `CCTime` wrapper in `libgame.so`
on the GL thread. The accumulated offset keeps scene time continuous
when switching back to 1×. System time and other clock callers are
unchanged. This affects local actions and scheduled updates. At low
frame rates the effective speed can be lower because this engine resets
intervals above 200 ms to a single frame. Husk caps scaled intervals
just below that limit and passes long pauses through unscaled.

To check on device, compare the progress of the same timed Cocos action
against host monotonic time at 1× and at the selected rate. Check input
after the worker exits and again after switching back to 1×.

For the GH plugin, check native initialization and story behavior
separately. A successful offset lookup and hook registration must be
followed by sustained rendering. Verify a known dialogue in gameplay
without tapping through it. Frame rate and speed selection alone do
not establish whether the plugin skipped a dialogue.

For a DEX opened at run time, `System.loadLibrary` asks the caller's class
loader for a path. On first load an explicit file takes precedence over an
APK entry of the same name. The linker still reuses already loaded libraries
by name. JNI export names come from the original DEX class descriptor.
Reflection resolves field types, object arrays and runtime annotations
in the declaring DEX's namespace.

An `AssetManager` with an added APK can supply its own resources and
layouts, even when the host app uses the same resource IDs. Resource
tables and asset streams belong to that manager. The framework table
remains shared. File descriptor access still uses the installed APKs.

After an iOS app update the data container UUID can change. Husk
resolves cached absolute paths under the same game's data directory
against the current container. Paths for other games and paths with
parent-directory components are excluded from this remapping.

The `jar:file:` handlers for stat, directory listing and extraction reuse the
linker's index. For a separate archive the cache holds an index and a file
descriptor. Each operation selects the archive again under the cache lock.
Both `readdir_r` and `readdir64_r` copy a guest directory entry into the
caller's buffer and set the result pointer to null at end of directory.

When the existing address space probe reports a limited range, main,
render and Java worker threads start with 32, 16 and 4 MiB stacks. On
other devices the defaults remain 256, 64 and 32 MiB. Dalvik checks the
actual stack size on each thread. The interpreter reserves an OutOfMemoryError at
startup so a failed new-instance or new-array can raise it without
allocating another exception. The first four JNI allocation failures
report the requested size and up to ten Java frames.

Resource lookups index only the requested type within a package. Each
type's map keeps both dotted names and their underscore aliases. Merging
split tables clears the affected package's index. For ARGB_8888 bitmaps,
copying to an array-backed ByteBuffer writes premultiplied RGBA directly
to the destination slice, avoiding two temporary pixel arrays.

Husk hosts the app and its services in one process. For a self-kill on
a background looper with a private-process service or one of its nested
classes on the stack, Husk quits that looper. This approximates a service
shutting down. It does not provide separate heaps or full process isolation.

For Java apps, `/proc/self/cmdline` and the path for the PID returned by
`android.os.Process.myPid()` expose the default process name as the package
name followed by a NUL byte.

DEX and JNI field references resolve by name and type descriptor, including
inherited fields. An obfuscated class can use the same name for a boolean and
an object. If a method invocation receives a low or misaligned reference, Dalvik logs
the caller, register and target before raising a Java internal error.

When multiple runtime DEX files define the same class, reflective lookups
check the requested loader's namespace before the global class table.

Run the allocation, directory and bitmap tests on an Apple Silicon Mac from
the repository root. Pass a ZIP or APK to compare mapped reads with
reads from the file descriptor, including the central directory.

~~~sh
sh tests/translation-layer/run_java_host.sh /path/to/example.apk
~~~

With JDK 17, an Android SDK and the Java runtime built, check resource
lookup and split-table merging against the bundled framework resources.

~~~sh
out=$(mktemp -d)
sdk="$ANDROID_HOME/platforms/android-35/android.jar"
javac -cp "$sdk" -d "$out" src/java-framework/src/android/content/res/ResTable.java tests/translation-layer/ResourceNamesTest.java
java -ea -cp "$out:$sdk" android.content.res.ResourceNamesTest build/java-runtime/framework-res.apk
~~~

Sources read for this document, September 2026:

- Android Translation Layer (ATL) `b4bd403` (2026-09-23),
  `gitlab.com/android_translation_layer/android_translation_layer`
- its `bionic_translation` `b36c17d` and `art_standalone` `66a5d90`
- AetherPS4 `bachata-core` `b7127f0` (2026-09-11), the FEXCore port

## Why

Husk runs an APK by booting a whole Android system under QEMU's TCG and showing
one app's surface. It works, and before the first frame it costs a kernel, an
init, `system_server`, zygote and minutes of emulated CPU, all translated through
a software MMU (see [00-architecture.md](00-architecture.md)).

ATL shows that none of that is needed to run an app. Its own architecture notes
put the cut "directly between the Apps and the Java APIs provided by the android
frameworks": keep the app's Dex and its `.so` files, run them in a normal host
process, and give them a reimplementation of the framework. On iOS that means no
guest at all, and an app's native code runs on the real CPU rather than under
TCG.

## What ATL actually is

Read from the sources, not from its README:

| Piece | What it is | Licence | On iOS |
|---|---|---|---|
| `art_standalone` | ART, libcore and their dependencies, "frankenstained" onto AOSP's android-6.0.1 dalvik branch and built for glibc/musl hosts. About 20,000 files. | Apache-2.0 (AOSP); libcore's OpenJDK parts GPLv2 + Classpath Exception | **Port.** `kPageSize` is a compile-time `4096` (`libartbase/base/globals.h`), and iOS pages are 16 KiB. The JIT code cache already supports a dual RW/RX view (`jit_code_cache.cc`: `exec_pages_` / `non_exec_pages_`), which is exactly the shape of Husk's `vm_remap` pair. Only its `memfd_create` allocation has to change. |
| `bionic_translation` | Loads bionic-linked `.so` files on glibc/musl: the old AOSP linker (BSD), plus libc and pthread wrappers from android2gnulinux | Linker BSD; the wrappers carry **no licence notice at all** | **Replace.** Its libc shim targets glibc/musl structure layouts, and the wrappers cannot be used anyway: an unlicensed file is not something a GPL project can take (compare BreakpointJIT in [01-licensing.md](01-licensing.md)). |
| `src/api-impl` | The Android framework, reimplemented in Java: 819 files, 329 of them carrying AOSP's Apache header | GPL-3.0 (ATL) + Apache-2.0 | Java runs anywhere ART runs, **but see Licensing.** |
| `src/api-impl-jni` | The framework's native half: 83 C files on GTK4, Wayland, EGL, WebKitGTK, ALSA, libavcodec, libportal | GPL-3.0 | **Rewrite** against UIKit, Metal and CoreAudio. None of GTK/Wayland exists on iOS. |
| `src/libandroid` | The NDK's `libandroid.so` over GTK, EGL and Vulkan | GPL-3.0 | **Rewrite.** EGL/GLES comes from ANGLE, which Husk already builds for iOS. |

## Option 1 or option 2

**Option 1, an iOS-native translation layer.** Husk ships ART built for
`arm64-apple-ios`, a framework layer whose native half is UIKit/Metal, and its
own loader for the app's arm64 `.so` files.

**Option 2, run ATL under FEXCore.** Not a good fit, and the reason is in the
FEXCore port itself. `bachata-core` builds FEXCore *only*
(`runtime/patches/fex-fexcore-only.patch` adds `BUILD_FEXCORE_ONLY`). That is
FEX's x86-64 → arm64 JIT, with FEX's Linux frontend (its ELF loader and syscall
layer) left out, and AetherPS4's HLE bridge supplying the OS. FEXCore translates
*x86* code. The work a translation layer does on an iPhone is arm64 through and
through: ART built for arm64, and the `arm64-v8a` libraries almost every APK
carries. There is nothing for FEX to translate unless everything is first
rebuilt for x86-64, which then costs a translation on every instruction the
iPhone could have run directly. FEX's Linux frontend passes system calls to a
Linux kernel, so it would not help either: the Linux → Darwin work remains.
(QEMU's user mode is no shortcut for the same reason: it only runs on Linux and
BSD hosts.)

Where FEXCore *does* have a place is later and narrow. An APK whose native code
is x86-only could have just those libraries run through FEXCore, bridged to the
same framework the way AetherPS4 bridges HLE calls. The scanner already
recognises those apps ("Native code for x86 only").

**Decision: option 1.** It is also what was preferred.

## Licensing: the constraint that decides the layout

Every piece of an Android runtime worth reusing is under a licence that cannot
be combined with QEMU's GPLv2 in one program:

- ART and AOSP's framework code: **Apache-2.0**, which is incompatible with
  GPLv2. (This is the same trap as UTM's app code in
  [01-licensing.md](01-licensing.md).)
- ATL itself: **GPL-3.0**, also incompatible with GPLv2-only code.

Husk links `libqemu-aarch64-softmmu.dylib` into its own process today. A
process that also loads ART is one combined work containing GPLv2-only and
Apache-2.0 code, which nobody can distribute.

What this change does about it: **everything under `src/translation-layer/` is
Husk's own code, GPL-2.0-or-later, and none of it comes from ATL or AOSP.** It is
compiled into the app, not into the QEMU library. Nothing licence-sensitive
ships yet. The decision is needed **before milestone 2**, the first time ART
enters the build. The realistic choices:

1. **A separate build of Husk without QEMU** for the translation layer.
   Unambiguous.
2. **One IPA, never both in one process lifetime.** QEMU and the runtime become
   separately `dlopen`ed libraries, and Husk loads one or the other per launch.
   Whether that counts as "mere aggregation" is a legal question, not an
   engineering one, and is not decided here.

Husk-written code stays GPL-2.0-or-later either way. Under GPLv3 it can go
alongside ATL-derived or Apache code, and under GPLv2 alongside QEMU.

## The target

```
┌───────────────────────────────────────────────────────────────┐
│ Husk.app — library, one UIView/CAMetalLayer per Activity      │
├───────────────────────────────────────────────────────────────┤
│ framework (Java, dex)          │ framework native half         │
│   android.app, .view, .widget  │   UIKit/Metal/CoreAudio,      │
│                                │   ANGLE for EGL/GLES          │
├───────────────────────────────────────────────────────────────┤
│ ART for arm64-apple-ios — interpreter first, JIT on Husk's    │
│ RW/RX pair later                                              │
├───────────────────────────────────────────────────────────────┤
│ Husk's loader — the app's arm64 .so files into JIT memory,    │
│ bionic's ABI mapped onto Darwin's libc                        │
├───────────────────────────────────────────────────────────────┤
│ JIT substrate (StikDebug / MAP_JIT / TrollStore), shared with │
│ QEMU mode once it is its own library                          │
└───────────────────────────────────────────────────────────────┘
```

## The hard problems, and how each is being answered

Each item says whether it is **measured**, **handled** or still **open**.

### Executable memory for libraries: measured on the phone

A library's code has to execute, and its data has to be writable, a fixed
distance away: compiled code finds its globals PC-relatively (`adrp`). So each
library image needs ordinary memory directly beside executable memory. Husk's
JIT memory comes in one region, granted once, so the loader has to carve
images out of it. Two layouts are possible, and the device checks try both with
real generated code:

- **carve**: map executable memory, then replace the data pages inside it with
  ordinary memory;
- **place**: reserve ordinary memory, then map an executable page at a chosen
  address in front of the data.

Both pass on arm64 Linux under qemu-user (`tests/translation-layer/run.sh`),
which proves the code the checks generate. Whether XNU allows either is
what the phone answers. The checks run where dynamic code execution is available (devices
where dynamic-codesigning allows MAP_JIT, TrollStore via its enable-jit fallback, and iOS versions
where a debugger is enough). The region a *trap-servicing*
debugger grants belongs to the allocator compiled into the QEMU library, so that
case is reported as not measured. Measuring it means moving
`src/ios-jit/husk-ios-jit.c` into a small library of its own, which both modes
link.

Budget: the region is one-shot (see [02-jit-substrate.md](02-jit-substrate.md)),
so it must hold every library an app loads, plus ART's code cache. A Unity
IL2CPP game's `libil2cpp.so` alone is tens of megabytes.

### 16 KiB pages: handled, per library

iOS pages are 16 KiB. A library linked for 4 KiB pages can have code and
writable data in the same 16 KiB page, which would have to be executable and
writable at once. The scanner lays every arm64 library out on 16 KiB pages
exactly as the loader will (`tl_page_plan` in `husk-tl-elf.c`) and counts those
pages. Writable bytes under `PT_GNU_RELRO` are not counted: they are written only
while relocating, which the loader does through the RW alias. Since November 2025
Google Play has required 16 KiB-compatible native code in new apps and updates
that target Android 15 or later, so current APKs from Play come out clean. Older ones show up as
"needs work", and the fix is write emulation for those few pages.

### The thread register: measured on the phone

Clang's Android target reads the stack-protector cookie from
`TPIDR_EL0 + 0x28` in every protected function. The test suite confirms this on
the fixtures: `mrs x8, TPIDR_EL0; ldr x9, [x8, #0x28]`. On glibc, ATL gets
away with it because glibc's thread pointer is where bionic's slots can be made
to live. Darwin keeps its thread pointer in `TPIDRRO_EL0` instead, so
`TPIDR_EL0` may simply be free. The `tpidr` check measures that: whether it is
zero, whether a value set on four threads survives hundreds of context switches,
and whether it survives into a signal handler. If it passes, Android code runs
as it is. If it fails, every `mrs Xn, tpidr_el0` has to be rewritten at load
time, and the scanner already counts them per library.

### x18: measured on the phone

Clang reserves x18 for both Android and iOS targets (checked: it allocates x18
for `aarch64-linux-gnu` and never for `aarch64-linux-android` or
`arm64-apple-ios`), so ordinary Android code never touches it. Code built with
shadow call stacks, and possibly libraries from older compilers, would. The
`x18` check measures whether XNU preserves it.

### Direct system calls: counted, open

bionic makes system calls itself, so the shim replaces them wholesale. But some
code issues `svc #0` with Linux numbers inline (Go's runtime, some anti-tamper
code), and iOS would treat those as Darwin calls. The scanner counts `svc`
instructions per library. The loader will have to patch each one into a call to
the shim.

### bionic on Darwin's libc: open

This is the largest mechanical part of the loader. Structure layouts (`stat`,
`dirent`, `sigaction`), `errno` values, `open`/`mmap` flags, signal numbers,
`pthread_mutex_t` sizes (40 bytes on bionic arm64, 64 on Darwin), and bionic's
`__sF` stdio all differ. The scanner's per-app "Android libraries it needs"
list is the list of what has to be provided.

### 32-bit apps: not possible natively

Apple's CPUs have not executed AArch32 code since the A11. An APK with only
`armeabi-v7a` libraries would need a CPU emulator, and the scanner says so.

### ART: open

Built for `arm64-apple-ios`, with `kPageSize` = 16 KiB. It starts
interpreter-only: `-Xusejit:false`, and no boot-image dex2oat (ATL's README
gives the same workaround for Apple Silicon Linux). The JIT follows once the
code cache sits on Husk's RW/RX pair.

## Milestones

| # | What | State |
|---|---|---|
| M0 | Setting, the translation layer's own APK store, per-app reports, device checks | **built** — host-tested; not yet run on a phone |
| M1 | Device checks pass on hardware; the JIT substrate becomes its own library so the trap-servicer case can be measured too | not started |
| M2 | ART for `arm64-apple-ios`, interpreter only, runs a `main()` from a Dex file in-process. **Licensing decision first.** | not started |
| M3 | Husk's loader: an arm64 `.so` into JIT memory, relocated against a first bionic shim; `JNI_OnLoad` runs | not started |
| M4 | Framework with a UIKit native half: a pure-Java app shows an Activity with text and buttons | not started |
| M5 | GLES through ANGLE: a NativeActivity game draws | not started |
| M6 | Audio, input, IME, storage, network | not started |
| later | ART's JIT on the RW/RX pair; FEXCore for x86-only libraries | — |

Nothing above M0 should be described as working until it has been seen working
on hardware.

## What exists now

- `src/translation-layer/`, in C and compiled into the app:
  - `husk-tl-zip.c`: an APK reader (ZIP, ZIP64, stored and deflated entries),
    written for untrusted input.
  - `husk-tl-elf.c`: ELF analysis, including the 16 KiB page planner the loader
    will reuse, and decoders for Android's packed relocations (APS2) and RELR.
  - `husk-tl-scan.c`: the per-app report.
  - `husk-tl-probe.c`: the device checks.
- `src/app/Husk/TranslationLayer.swift`: the setting, the APK store
  (`Documents/TranslationLayer/`, apart from Android's), the reports and the
  checks screen.
- `tests/translation-layer/run.sh`:
  - the page planner on layouts worked out by hand;
  - the scanner on real arm64 Android libraries built by clang and lld, with
    relocation, import and stack-guard counts checked against `llvm-readelf`
    and `llvm-objdump`;
  - the device checks, run as arm64 code under qemu-user.

  `fuzz.c` is a libFuzzer harness for the two parsers. Neither has crashed in
  300,000 runs under ASan and UBSan.

### Java text input on iOS

The Java runtime uses a UIKit text field for keyboard composition. With a
Pinyin keyboard, type `ni` and select `你` in a field that accepts Chinese.
The Android editor should receive `你` once, with no intermediate Latin
letters. Backspace during composition edits the pending text. After a commit,
backspace and Return go to the Android input connection.

### WebViews over a game

Husk hosts WKWebView below the Metal layer. After drawing the game, the
renderer clears each visible WebView rectangle to transparent before drawing
the Android UI. This keeps menus above the page and the rest of the game
visible around it. Android supplies top-left pixel coordinates. The GL
scissor uses the bottom-left origin of the surface.

### Returning to a singleTask activity

Husk keeps one activity stack for a Java app. When a web or login screen
starts an existing `singleTask` activity, Husk closes the screens above it
and delivers the intent to `onNewIntent`. The original activity and its
renderer stay together. A stopped activity restarts before delivery, while
a paused activity can resume without a second `onStart`.

Libraries that discover the foreground activity by reflection can read
`ActivityThread.mActivities`. Each record follows the activity's paused
state until destruction. `WindowManagerImpl.mGlobal.mViews` publishes
a snapshot of the attached root views in drawing order when a window
opens or closes. These windows stay inside the game.

A window with `FLAG_NOT_FOCUSABLE` receives touches inside its bounds
and lets outside touches reach windows below it. A focusable modal dialog
continues to block outside touches. Applying a floating window's theme
preserves an explicit dim amount and an explicit choice to clear
`FLAG_DIM_BEHIND`.

The GL thread starts the renderer after the surface is created. Some
renderers read the dimensions set by `onSizeChanged` only once, during
`onSurfaceCreated`. Starting on attachment can give them a zero viewport.

An `AnimationSet` notifies its listener when the first child starts
and when the last child ends. Dialogs can dismiss themselves from
the end callback. The final frame still uses the animation transform,
so an outgoing view stays transparent at the end of a fade.

Run `tests/translation-layer/run_single_task.sh` with JDK 17 to exercise
both paths, repeated intents, activity records, window snapshots,
floating window dim and touch behavior, GL startup, exit animations
and isolation of additional APK resources. The first draw of a dialog logs
its class and bounds without recording any text from the window.
