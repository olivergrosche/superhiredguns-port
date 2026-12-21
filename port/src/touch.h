/* Playing with the fingers, see touch.c */
#ifndef TOUCH_H
#define TOUCH_H
#include "hg.h"
enum { TB_PAUSE, TB_BAG, TB_MAP, TB_TEAM, TB_GO, TB_RALLY, TB_VIEW, TB_LAMP, TB_GUN, TB_USE, TB_PULL, TB_LOAD,          /* in the mission */
       TB_CLOSE, TB_TAB, TB_TAKE, TB_EAT, TB_DROP, TB_INFO, TB_UP, TB_DOWN, TB_HOME,                                 /* in an open window */
       TB_DONE, TB_RESET, TB_COUNT };                                                                                  /* on the page that arranges the others */
typedef struct {
    float mx, my, yaw, pitch; bool run;             /* walking and looking around */
    bool tap, fire;                                 /* a tap, or a finger that rests: shoots, at the crosshair as with mouse and controller */
    uint32_t hit, held;                             /* buttons, bit per TB_ */
    int scroll, pick; float panx, pany, zoom;       /* bag, the figure whose small view was tapped (-1), map */
    float wx, wy;                                   /* direction in the order wheel */
} Touch;
void touch_reset(void);
void touch_own(const RectF *r);                 /* the view of the figure played when there are four equal ones, else NULL: a tap there shoots even on the left */
void touch_layout(float w, float h, int win, bool crate, bool food, const RectF *others);      /* others: views of the figures that are not played, w = 0 for none */
void touch_event(long long id, int what, float x, float y);                                    /* 0 down, 1 moved, 2 up; in pixels of the window */
void touch_frame(Touch *o, float dt);
void touch_draw(void);
bool touch_spot(int button, float *x, float *y);                                               /* for the self test */
/* the buttons of the mission can be put anywhere: page with all of them, one finger drags one button */
void touch_arrange(float w, float h);                                                          /* instead of touch_layout(), every picture of that page */
bool touch_arranged(void);                                                                     /* the button that ends the page was pressed */
void touch_default(void);
extern float g_touchsize;                                                                      /* 1 on tablets; more on phones, where the same part of the screen is smaller than a thumb */
#include <stdio.h>
void touch_save(FILE *f); void touch_load(FILE *f);                                            /* one line per button that was moved */
#endif
