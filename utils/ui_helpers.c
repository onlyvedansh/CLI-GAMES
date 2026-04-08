#include "ui_helpers.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef _WIN32
  #include <windows.h>
  #define CLEAR_CMD "cls"
#else
  #define CLEAR_CMD "clear"
#endif

void ui_clear_screen(void)
{
    (void)system(CLEAR_CMD);
}

void ui_print_banner(void)
{
    printf("\n");
    printf("    +-------------------------------------------------------+\n");
    printf("    |                                                       |\n");
    printf("    |        MULTIPLAYER CLI GAME SYSTEM                    |\n");
    printf("    |                                                       |\n");
    printf("    |        Play Snake, Pac-Man & Typing Master            |\n");
    printf("    |        Online with Friends!                           |\n");
    printf("    |                                                       |\n");
    printf("    +-------------------------------------------------------+\n");
    printf("\n");
}

int ui_get_menu_choice(const char **options, int num_options,
                       const char *title)
{
    while (1) {
        ui_clear_screen();
        ui_print_banner();
        printf("\n%s\n\n", title);

        for (int i = 0; i < num_options; i++)
            printf("  %d. %s\n", i + 1, options[i]);

        printf("\n  0. Exit\n");

        printf("\nEnter your choice: ");
        fflush(stdout);

        char buf[32];
        if (!fgets(buf, sizeof(buf), stdin)) return -1;

        int choice = atoi(buf);
        if (choice == 0) return -1;
        if (choice >= 1 && choice <= num_options) return choice - 1;

        printf("\nInvalid choice. Press Enter to continue...");
        fflush(stdout);
        (void)fgets(buf, sizeof(buf), stdin);
    }
}

void ui_get_input(const char *prompt, const char *default_val,
                  char *out_buf, int out_size)
{
    char line[256];

    if (default_val && *default_val)
        printf("%s [%s]: ", prompt, default_val);
    else
        printf("%s: ", prompt);

    fflush(stdout);

    if (!fgets(line, sizeof(line), stdin)) {
        if (default_val)
            strncpy(out_buf, default_val, out_size - 1);
        out_buf[out_size - 1] = '\0';
        return;
    }

    /* Strip trailing newline */
    int len = (int)strlen(line);
    if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';

    if (len == 0 && default_val && *default_val)
        strncpy(out_buf, default_val, out_size - 1);
    else
        strncpy(out_buf, line, out_size - 1);

    out_buf[out_size - 1] = '\0';
}

void ui_show_message(const char *message, int wait)
{
    printf("\n%s\n", message);
    if (wait) {
        printf("\nPress Enter to continue...");
        fflush(stdout);
        char buf[8];
        (void)fgets(buf, sizeof(buf), stdin);
    }
}

void ui_draw_box(WINDOW *win, int y, int x, int height, int width,
                 const char *title)
{
    /* Corners */
    mvwaddch(win, y,              x,             ACS_ULCORNER);
    mvwaddch(win, y,              x + width - 1, ACS_URCORNER);
    mvwaddch(win, y + height - 1, x,             ACS_LLCORNER);
    mvwaddch(win, y + height - 1, x + width - 1, ACS_LRCORNER);

    /* Horizontal lines */
    for (int i = 1; i < width - 1; i++) {
        mvwaddch(win, y,              x + i, ACS_HLINE);
        mvwaddch(win, y + height - 1, x + i, ACS_HLINE);
    }

    /* Vertical lines */
    for (int i = 1; i < height - 1; i++) {
        mvwaddch(win, y + i, x,             ACS_VLINE);
        mvwaddch(win, y + i, x + width - 1, ACS_VLINE);
    }

    /* Optional title */
    if (title && *title) {
        char buf[128];
        snprintf(buf, sizeof(buf), " %s ", title);
        int tx = x + (width - (int)strlen(buf)) / 2;
        mvwaddstr(win, y, tx, buf);
    }
}

void ui_center_text(WINDOW *win, int y, const char *text, int attr)
{
    int max_y, max_x;
    getmaxyx(win, max_y, max_x);
    (void)max_y;

    int x = (max_x - (int)strlen(text)) / 2;
    if (x < 0) x = 0;
    mvwaddstr(win, y, x, text);
    /* Apply attribute separately to avoid needing wattr variants */
    if (attr) {
        mvwchgat(win, y, x, (int)strlen(text), (attr_t)attr, 0, NULL);
    }
}
