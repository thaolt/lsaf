#ifndef LSWF_H
#define LSWF_H

#include <lvgl/lvgl.h>

bool lswf_init(const char *title, int width, int height);
void lswf_run(void);
void lswf_deinit(void);

#endif
