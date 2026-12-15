/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef SMK37_WHEEL_H
#define SMK37_WHEEL_H
#include <stdint.h>
/* The web simulator already supplies MIDI values, never board ADC readings. */
#if defined(SMK37_MODEL_PRO) || defined(SMK37_MODEL_ELITE)
#define SMK37_WHEEL_DEVICE 1
struct wheel_cal {
    uint16_t down,up,pitch;
    uint8_t swap,invert;
};
extern struct wheel_cal smk37_wheel;
extern unsigned smk37_cal_step,smk37_wheel_dirty,smk37_wheel_ready;
int smk37_wheel_commit(void);
int smk37_wheel_valid(const struct wheel_cal *c);
const char *smk37_wheel_step(unsigned start,unsigned save,unsigned cancel);
#endif
#endif
