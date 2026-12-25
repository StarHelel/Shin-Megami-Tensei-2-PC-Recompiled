/* [TAIZO] T012 — overlay compilation on Windows set to a non-Unicode code page such as Japanese (cp932).
 *
 * The runtime compiles the game's overlays (BIN/*.BIN: battle, maps, casino...) in the background with
 * overlay_toolchain/compile_overlays.py. That script opens its text files (overlay_api.h, generated C) without an
 * encoding, so Python uses the Windows ANSI code page; on a PC whose "language for non-Unicode programs" is Japanese
 * it is cp932, overlay_api.h holds UTF-8 text, and every run failed ("UnicodeDecodeError: 'cp932' codec ...",
 * psx_last_run_report.json 2026-12-24: 10 runs, 10 failed), leaving every overlay in the interpreter.
 * Python's UTF-8 mode (PYTHONUTF8=1) makes open() default to UTF-8; set here, before main(), every Python the
 * runtime starts inherits it. A value the user set on purpose is kept. */
#include <stdlib.h>

__attribute__((constructor)) static void taizo_env_utf8_python(void) {
    if (!getenv("PYTHONUTF8")) _putenv("PYTHONUTF8=1");
}
