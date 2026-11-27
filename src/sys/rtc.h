/* SPDX-License-Identifier: MIT */
/* rtc.h — 内蔵 RTC の現在時刻。本作では演出だけに使う（仕様 §3: 進行には関係させない） */
#ifndef RTC_H
#define RTC_H
#include "../types.h"
typedef struct { u16 year; u8 mon, day, hour, min, sec; } DateTime;
void rtc_read(DateTime *dt);
#endif
