/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * Scaled board units match production gl_prc (10-bit ADC * 5 / 8).
 * Filtering stays in the IRQ. Mapping, calibration and storage run on control. */
#include "wheel.h"
struct wheel_cal smk37_wheel;
unsigned smk37_cal_step,smk37_wheel_dirty,smk37_wheel_ready;
static u16 wheel_pos[2],pitch_rest;
static unsigned wheel_seen,wheel_refresh;
static unsigned distance_u(unsigned a,unsigned b) {return a>b?a-b:b-a;}
int smk37_wheel_valid(const struct wheel_cal *c)
{
    return c->swap<2 && c->invert<2 && c->pitch>=48 && c->pitch<=591 &&
           c->down<=639 && c->up<=639 && distance_u(c->up,c->down)>=64;
}
static void wheel_output(unsigned index)
{
    if(!smk37_wheel_ready || smk37_cal_step || !(wheel_seen & (1U<<index)))return;
    const struct wheel_cal *c=&smk37_wheel;
    int v=wheel_pos[index];
    unsigned mod=index^c->swap;
    if(!mod) {
        v-=c->pitch?c->pitch:pitch_rest;
        if(c->invert)v=-v;
        if(v>-7 && v<7)v=0;
        v+=64;
    } else {
        if(!c->pitch)return;
        int d=(int)c->up-c->down;
        v-=c->down;
        if(d<0){d=-d;v=-v;}
        /* Two counts of endpoint tolerance, monotone and symmetric. */
        v=((v-2)*127+(d-4)/2)/(d-4);
    }
    smk37_control_event(SMK37_FADER,4+mod,v<0?0:v>127?127:v);
}
static void wheel_input(unsigned index,u16 value)
{
    if(!index && !(wheel_seen&1))pitch_rest=value;
    wheel_pos[index]=value;
    wheel_seen|=1U<<index;
    wheel_output(index);
}
static void wheel_sync(void)
{
    if(smk37_wheel_ready==1 || wheel_refresh) {
        smk37_wheel_ready=2;wheel_refresh=0;wheel_output(0);wheel_output(1);
    }
}
/* HOME never commits partial endpoints. SAVE confirms one physical stop. */
__attribute__((minsize,noinline,cold))
const char *smk37_wheel_step(unsigned start,unsigned save,unsigned cancel)
{
    static u16 low[2];
    static struct wheel_cal next;
    const char *result="CAL CANCELLED";
    if(cancel)goto done;
    if(start) {
        if(!smk37_wheel_ready || wheel_seen!=3)return "WHEELS NOT READY";
        smk37_cal_step=1;
        smk37_control_event(SMK37_FADER,4,64);
        smk37_control_event(SMK37_FADER,5,0);
    } else if(save) {
        if(smk37_cal_step==1) {
            memcpy(low,wheel_pos,sizeof low);
        } else if(smk37_cal_step==2) {
            unsigned p=distance_u(low[0],wheel_pos[0])>=64,m=p^1U;
            next=(struct wheel_cal){low[m],wheel_pos[m],low[p],p,0};
            if(distance_u(low[p],wheel_pos[p])>8 || !smk37_wheel_valid(&next))
#ifdef SMK37_MODEL_ELITE
                return "2/3 MOD MAX PITCH REST >RETRY <EXIT";
#else
                return "MOD TO MAX  SAVE RETRY  HOME EXIT";
#endif
        } else {
            unsigned p=next.swap;
            if(distance_u(wheel_pos[p^1],next.down)>8 ||
               distance_u(wheel_pos[p],next.pitch)<40)
#ifdef SMK37_MODEL_ELITE
                return "3/3 MOD MIN PITCH UP  >RETRY <EXIT";
#else
                return "MOD MIN + PITCH UP  SAVE RETRY";
#endif
            next.invert=wheel_pos[p]<next.pitch;
            struct wheel_cal old=smk37_wheel;
            smk37_wheel=next;
            if(smk37_wheel_commit()) {
                /* A failure after the journal commit can recover on reboot.
                 * Never acknowledge an incomplete flash transaction as saved. */
                smk37_wheel=old;
#ifdef SMK37_MODEL_ELITE
                return "WRITE ERROR  >RETRY  <EXIT";
#else
                return "WRITE ERROR  SAVE RETRY  HOME EXIT";
#endif
            }
            result="SAVED  RELEASE PITCH";
            goto done;
        }
        ++smk37_cal_step;
    }
    return "HOLD STEADY   > CONFIRM   < EXIT";
done:
    smk37_cal_step=0;wheel_refresh=1;
    return result;
}
