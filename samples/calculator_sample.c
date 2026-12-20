#include "lswf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DIGITS 15
#define ZERO_KEY 16

extern const lv_font_t lv_font_montserrat_32;

static lv_obj_t *display;
static lv_obj_t *operation;
static char entry[32] = "0";
static double acc;
static char pending;
static bool fresh = true;
static bool error;

static const char *const keys[] = {
    "C", "<", "%", "/", "\n",
    "7", "8", "9", "*", "\n",
    "4", "5", "6", "-", "\n",
    "1", "2", "3", "+", "\n",
    "0", ".", "=", "",
};

static void show(const char *text)
{
    lv_label_set_text(display, text);
}

static void show_operation(void)
{
    char text[32] = "";
    if (pending && !error) snprintf(text, sizeof(text), "%.10g %c", acc, pending);
    lv_label_set_text(operation, text);
}

static void show_number(double value)
{
    snprintf(entry, sizeof(entry), "%.10g", value);
    show(entry);
}

static void show_error(void)
{
    error = true;
    pending = 0;
    fresh = true;
    show_operation();
    show("Error");
}

static double apply(double a, char op, double b)
{
    switch (op) {
        case '+': return a + b;
        case '-': return a - b;
        case '*': return a * b;
        default:  return a / b;
    }
}

static bool settle(void)
{
    double value = atof(entry);
    if (!pending) {
        acc = value;
        return true;
    }
    if (pending == '/' && value == 0) {
        show_error();
        return false;
    }
    acc = apply(acc, pending, value);
    show_number(acc);
    return true;
}

static void add_digit(char digit)
{
    size_t len = strlen(entry);
    if (error || fresh) {
        entry[0] = digit;
        entry[1] = '\0';
        error = false;
        fresh = false;
    } else if (strcmp(entry, "0") == 0) {
        entry[0] = digit;
    } else if (len < MAX_DIGITS) {
        entry[len] = digit;
        entry[len + 1] = '\0';
    }
    show(entry);
}

static void add_dot(void)
{
    size_t len = strlen(entry);
    if (error || fresh) {
        strcpy(entry, "0.");
        error = false;
        fresh = false;
    } else if (!strchr(entry, '.') && len < MAX_DIGITS) {
        entry[len] = '.';
        entry[len + 1] = '\0';
    }
    show(entry);
}

static void set_operator(char op)
{
    if (error) return;
    if (!(pending && fresh)) {
        if (!settle()) return;
        fresh = true;
    }
    pending = op;
    show_operation();
}

static void equals(void)
{
    if (error || !pending) return;
    if (!settle()) return;
    pending = 0;
    fresh = true;
    show_operation();
}

static void percent(void)
{
    if (error) return;
    show_number(atof(entry) / 100);
    fresh = true;
}

static void backspace(void)
{
    size_t len = strlen(entry);
    if (error || fresh) return;
    if (len <= 1) {
        strcpy(entry, "0");
    } else {
        entry[len - 1] = '\0';
    }
    show(entry);
}

static void clear(void)
{
    strcpy(entry, "0");
    acc = 0;
    pending = 0;
    fresh = true;
    error = false;
    show_operation();
    show(entry);
}

static void press(const char *key)
{
    char c = key[0];
    if (c >= '0' && c <= '9') add_digit(c);
    else if (c == '.') add_dot();
    else if (c == '+' || c == '-' || c == '*' || c == '/') set_operator(c);
    else if (c == '=') equals();
    else if (c == '%') percent();
    else if (c == '<') backspace();
    else if (c == 'C') clear();
}

static void on_click(lv_event_t *event)
{
    lv_indev_t *indev = lv_indev_get_act();
    if (indev && lv_indev_get_type(indev) == LV_INDEV_TYPE_KEYPAD) return;
    lv_obj_t *matrix = lv_event_get_target(event);
    const char *key = lv_buttonmatrix_get_button_text(matrix, lv_buttonmatrix_get_selected_button(matrix));
    if (key) press(key);
}

static void on_key(lv_event_t *event)
{
    uint32_t key = lv_event_get_key(event);
    char text[2] = {(char)key, '\0'};
    if (key == LV_KEY_ENTER || key == '=') press("=");
    else if (key == LV_KEY_BACKSPACE) press("<");
    else if (key == LV_KEY_ESC || key == 'c' || key == 'C') press("C");
    else if (key > 0x20 && key < 0x7f && strchr("0123456789.+-*/%", (int)key)) press(text);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (!lswf_init("LSWF - Calculator", 320, 440)) {
        return 1;
    }

    lv_obj_t *screen = lv_screen_active();
    display = lv_label_create(screen);
    lv_obj_set_width(display, 300);
    lv_obj_set_style_text_align(display, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_font(display, &lv_font_montserrat_32, 0);
    lv_obj_align(display, LV_ALIGN_TOP_MID, 0, 20);
    show(entry);

    operation = lv_label_create(screen);
    lv_obj_set_width(operation, 300);
    lv_obj_set_style_text_align(operation, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(operation, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_align(operation, LV_ALIGN_TOP_MID, 0, 62);
    show_operation();

    lv_obj_t *matrix = lv_buttonmatrix_create(screen);
    lv_buttonmatrix_set_map(matrix, keys);
    lv_buttonmatrix_set_button_width(matrix, ZERO_KEY, 2);
    lv_obj_set_size(matrix, 300, 300);
    lv_obj_align(matrix, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_add_event_cb(matrix, on_click, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(matrix, on_key, LV_EVENT_KEY, NULL);
    lv_group_focus_obj(matrix);

    lswf_run();
    lswf_deinit();
    return 0;
}
