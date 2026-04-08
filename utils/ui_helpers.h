#ifndef UI_HELPERS_H
#define UI_HELPERS_H

#include "../curses_compat.h"

/* Clear the terminal screen (platform-aware). */
void ui_clear_screen(void);

/* Print the ASCII art banner. */
void ui_print_banner(void);

/*
 * Display a numbered menu and return the 0-based index chosen by the user.
 * Returns -1 if the user chose 0 (Exit) or hit Ctrl-C.
 */
int  ui_get_menu_choice(const char **options, int num_options,
                        const char *title);

/*
 * Prompt for text input with an optional default value.
 * Result stored in out_buf (size out_size).
 */
void ui_get_input(const char *prompt, const char *default_val,
                  char *out_buf, int out_size);

/* Show a message and optionally wait for Enter. */
void ui_show_message(const char *message, int wait);

/* Draw a box on a curses window at (y, x) with given height/width. */
void ui_draw_box(WINDOW *win, int y, int x, int height, int width,
                 const char *title);

/* Print centered text at row y on win. */
void ui_center_text(WINDOW *win, int y, const char *text, int attr);

#endif /* UI_HELPERS_H */
