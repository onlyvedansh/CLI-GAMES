#ifndef CURSES_COMPAT_H
#define CURSES_COMPAT_H

/*
 * Portable curses include.
 * - Linux / macOS  : ncurses ships as <curses.h>
 * - Windows MinGW  : PDCurses ships as <pdcurses.h>
 *   (install with: pacman -S mingw-w64-x86_64-pdcurses)
 */

#include <curses.h>

#endif /* CURSES_COMPAT_H */
