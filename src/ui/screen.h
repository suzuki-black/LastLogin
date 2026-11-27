/* SPDX-License-Identifier: MIT */
/* screen.h — 画面は関数ポインタ表 1 枚。main のループは update と draw を呼ぶだけ。
 * コードバンクの画面は SCREEN(...) の印で表をカーネルに生成させる（src/far.h）。 */
#ifndef UI_SCREEN_H
#define UI_SCREEN_H
#include "../types.h"
typedef struct {
    void (*init)(void);
    void (*update)(void);
    void (*draw)(void);      /* g_dirty が立っているときだけ main から呼ばれる */
    void (*exit)(void);
} Screen;

void screen_change(const Screen *next);
void screen_run(void);
#endif
