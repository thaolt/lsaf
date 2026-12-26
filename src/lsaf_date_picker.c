#include "sdl_driver.h"
#include <time.h>

typedef struct {
    lsaf_window_t *win;
    lv_obj_t *field, *label, *popup, *calendar, *title;
    lv_calendar_date_t value;
    const lsaf_date_labels_t *labels;
} picker_t;

static const lsaf_date_labels_t defaults = {
    "Today", "Cancel", "Month", "DD/MM/YYYY",
    {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}
};

static lv_calendar_date_t today(void)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (!t) return (lv_calendar_date_t){1970, 1, 1};
    return (lv_calendar_date_t){t->tm_year + 1900, t->tm_mon + 1, t->tm_mday};
}

static void open_picker(lv_event_t *event);

static picker_t *find_picker(lv_obj_t *field)
{
    for (uint32_t i = 0; i < lv_obj_get_event_count(field); i++) {
        lv_event_dsc_t *d = lv_obj_get_event_dsc(field, i);
        if (lv_event_dsc_get_cb(d) == open_picker) return lv_event_dsc_get_user_data(d);
    }
    return NULL;
}

bool lsaf_date_picker_set(lv_obj_t *field, lv_calendar_date_t date)
{
    picker_t *p = find_picker(field);
    if (!p) return false;
    if (!date.year && !date.month && !date.day) {
        lv_label_set_text(p->label, p->labels->empty ? p->labels->empty : defaults.empty);
    } else {
        static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
        int y = date.year;
        bool leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
        if (y < 1 || y > 9999 || date.month < 1 || date.month > 12 || date.day < 1 ||
            date.day > days[date.month-1] + (date.month == 2 && leap)) return false;
        lv_label_set_text_fmt(p->label, "%02d/%02d/%04d", date.day, date.month, y);
    }
    p->value = date;
    return true;
}

lv_calendar_date_t lsaf_date_picker_get(lv_obj_t *field)
{
    picker_t *p = find_picker(field);
    return p ? p->value : (lv_calendar_date_t){0};
}

static void popup_deleted(lv_event_t *event)
{
    picker_t *p = lv_event_get_user_data(event);
    p->popup = p->win->date_popup = NULL;
    lsaf_update_back_button(p->win);
}

static void field_deleted(lv_event_t *event)
{
    picker_t *p = lv_event_get_user_data(event);
    if (p->popup) lv_obj_delete(p->popup);
    lv_free(p);
}

static void cancel(lv_event_t *event)
{
    picker_t *p = lv_event_get_user_data(event);
    lv_obj_delete(p->popup);
}

static void choose(lv_event_t *event)
{
    picker_t *p = lv_event_get_user_data(event);
    lv_calendar_date_t date = today();
    if (lv_event_get_current_target(event) == p->calendar &&
        lv_calendar_get_pressed_date(p->calendar, &date) != LV_RESULT_OK) return;
    if (!lsaf_date_picker_set(p->field, date)) return;
    lv_obj_t *field = p->field;
    lv_obj_delete(p->popup);
    lv_obj_send_event(field, LV_EVENT_VALUE_CHANGED, NULL);
}

static void show_month(picker_t *p, int year, int month)
{
    if (month == 0) { year--; month = 12; }
    if (month == 13) { year++; month = 1; }
    if (year < 1 || year > 9999) return;
    lv_calendar_set_month_shown(p->calendar, year, month);
    lv_label_set_text_fmt(p->title, "%s %d, %04d",
        p->labels->month ? p->labels->month : defaults.month, month, year);
}

static void change_month(lv_event_t *event)
{
    picker_t *p = lv_event_get_user_data(event);
    const lv_calendar_date_t *date = lv_calendar_get_showed_date(p->calendar);
    int delta = lv_obj_get_index(lv_event_get_current_target_obj(event)) == 0 ? -1 : 1;
    show_month(p, date->year, date->month + delta);
}

static lv_obj_t *box(lv_obj_t *parent, int width, int height)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, width, height);
    lv_obj_set_scrollable(obj, false);
    return obj;
}

static lv_obj_t *bar(lv_obj_t *card)
{
    lv_obj_t *row = box(card, LV_PCT(100), lv_dpx(42));
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return row;
}

static void button(picker_t *p, lv_obj_t *row, const char *name, lv_event_cb_t cb)
{
    lv_obj_t *btn = box(row, LV_SIZE_CONTENT, LV_PCT(100));
    lv_obj_set_style_pad_hor(btn, lv_dpx(16), 0);
    lv_obj_set_style_radius(btn, lv_dpx(9), 0);
    lv_obj_set_style_bg_color(btn, lv_obj_get_style_text_color(p->field, 0), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_10, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_30, LV_STATE_PRESSED);
    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, name);
    lv_obj_center(label);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, p);
}

static void open_picker(lv_event_t *event)
{
    picker_t *p = lv_event_get_user_data(event);
    if (p->win->date_popup || p->win != lsaf_window_get_current()) return;
    lv_group_focus_obj(p->field);
    p->popup = p->win->date_popup = box(lv_display_get_layer_top(p->win->display), LV_PCT(100), LV_PCT(100));
    lsaf_update_back_button(p->win);
    lv_obj_set_style_bg_color(p->popup, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(p->popup, LV_OPA_40, 0);
    lv_obj_add_event_cb(p->popup, popup_deleted, LV_EVENT_DELETE, p);
    lv_obj_add_event_cb(p->popup, cancel, LV_EVENT_CANCEL, p);
    lv_obj_add_event_cb(p->popup, cancel, LV_EVENT_CLICKED, p);

    lv_obj_t *card = box(p->popup, LV_PCT(94), LV_PCT(94));
    lv_obj_set_style_max_width(card, lv_dpx(390), 0);
    lv_obj_set_style_max_height(card, lv_dpx(430), 0);
    lv_obj_center(card);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(card, lv_color_white(), 0);
    lv_obj_set_style_radius(card, lv_dpx(18), 0);
    lv_obj_set_style_pad_all(card, lv_dpx(12), 0);
    lv_obj_set_style_pad_row(card, lv_dpx(6), 0);
    lv_obj_set_style_text_color(card, lv_obj_get_style_text_color(p->field, 0), 0);
    lv_obj_set_style_text_font(card, lv_obj_get_style_text_font(p->field, 0), 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *head = bar(card);
    button(p, head, LV_SYMBOL_LEFT, change_month);
    p->title = lv_label_create(head);
    button(p, head, LV_SYMBOL_RIGHT, change_month);

    p->calendar = lv_calendar_create(card);
    lv_obj_set_width(p->calendar, LV_PCT(100));
    lv_obj_set_flex_grow(p->calendar, 1);
    lv_obj_set_style_border_width(p->calendar, 0, 0);
    lv_obj_t *grid = lv_calendar_get_btnmatrix(p->calendar);
    lv_obj_set_style_text_font(grid, lv_obj_get_style_text_font(p->field, 0), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(grid, lv_obj_get_style_text_color(p->field, 0), LV_PART_ITEMS | LV_STATE_CHECKED);
    const char *names[7];
    for (int i = 0; i < 7; i++) {
        int j = (i + LV_CALENDAR_WEEK_STARTS_MONDAY) % 7;
        names[i] = p->labels->weekdays[j] ? p->labels->weekdays[j] : defaults.weekdays[j];
    }
    lv_calendar_set_day_names(p->calendar, names);
    lv_calendar_date_t now = today(), date = p->value.year ? p->value : now;
    lv_calendar_set_today_date(p->calendar, now.year, now.month, now.day);
    lv_calendar_set_highlighted_dates(p->calendar, &p->value, 1);
    show_month(p, date.year, date.month);
    lv_obj_add_event_cb(p->calendar, choose, LV_EVENT_VALUE_CHANGED, p);
    lv_obj_t *foot = bar(card);
    button(p, foot, p->labels->today ? p->labels->today : defaults.today, choose);
    button(p, foot, p->labels->cancel ? p->labels->cancel : defaults.cancel, cancel);
}

/* Draw a small bound calendar using native-pixel shapes, independent of fonts. */
static void calendar_icon(lv_obj_t *field)
{
    lv_obj_t *icon = box(field, lv_dpx(20), lv_dpx(20));
    lv_obj_set_clickable(icon, false);
    lv_color_t ink = lv_obj_get_style_text_color(field, 0);
    lv_obj_t *frame = box(icon, lv_dpx(20), lv_dpx(18));
    lv_obj_set_clickable(frame, false);
    lv_obj_set_y(frame, lv_dpx(2));
    lv_obj_set_style_border_width(frame, lv_dpx(2), 0);
    lv_obj_set_style_border_color(frame, ink, 0);
    lv_obj_set_style_radius(frame, lv_dpx(4), 0);
    for (int i = 0; i < 3; i++) {
        lv_obj_t *line = box(icon, lv_dpx(i ? 2 : 18), lv_dpx(i ? 6 : 2));
        lv_obj_set_pos(line, lv_dpx(i ? 5 + (i-1)*8 : 1), i ? 0 : lv_dpx(7));
        lv_obj_set_clickable(line, false);
        lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(line, ink, 0);
    }
}

lv_obj_t *lsaf_date_picker_create(lv_obj_t *parent, const lsaf_date_labels_t *labels)
{
    lsaf_window_t *win = lsaf_window_get_current();
    if (!win || !parent || lv_obj_get_display(parent) != win->display) return NULL;
    picker_t *p = lv_zalloc(sizeof(*p));
    if (!p) return NULL;
    p->win = win;
    p->labels = labels ? labels : &defaults;
    lv_obj_t *field = p->field = box(parent, lv_dpx(170), lv_dpx(44));
    lv_obj_set_style_text_color(field, lv_color_hex(0x146240), 0);
    lv_obj_set_style_border_width(field, lv_dpx(1), 0);
    lv_obj_set_style_border_color(field, lv_color_hex(0xb4cdc0), 0);
    lv_obj_set_style_radius(field, lv_dpx(10), 0);
    lv_obj_set_style_bg_color(field, lv_color_hex(0xeaf6ef), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(field, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_pad_column(field, lv_dpx(10), 0);
    lv_obj_set_flex_flow(field, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(field, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    calendar_icon(field);
    p->label = lv_label_create(field);
    lv_group_add_obj(win->group, field);
    lv_obj_add_event_cb(field, open_picker, LV_EVENT_CLICKED, p);
    lv_obj_add_event_cb(field, field_deleted, LV_EVENT_DELETE, p);
    lsaf_date_picker_set(field, today());
    return field;
}
