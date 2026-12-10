#ifndef DECDFM17_H
#define DECDFM17_H
#include <stdint.h>
#include <stdbool.h>
#include "sonde_info.h"

#define DFM_BAUD      2500u
#define DFM_FRAME_LEN 33u
#define DFM_NSL       2u

typedef struct {
    uint8_t  state, inv, lev, half;
    uint16_t nbit;
    int32_t  phase, step;
    uint32_t sr;
    uint8_t  frm[DFM_FRAME_LEN];
} dfmsl_t;

typedef struct {
    uint8_t  posmode, snCh, chMask, lastDat, battDv, posMask, datSeen;
    uint16_t measMask, hsCms, hdgCdeg;
    int16_t  vsCms;
    int32_t  dcQ8, amp, yPrev;
    uint32_t sn;
    uint16_t snHalf[2];
    int32_t  lat1e7, lon1e7, altCm;
    uint32_t measQ8[7];
    dfmsl_t  sl[DFM_NSL];
} decdfm17_t;

void decdfm17_init(decdfm17_t *d);
void decdfm17_rearm(decdfm17_t *d);
bool decdfm17_busy(const decdfm17_t *d);
bool decdfm17_push(decdfm17_t *d, uint16_t sample);
bool decdfm17_parse(decdfm17_t *d, sonde_info_t *out);
uint32_t decdfm17_rOhms(const decdfm17_t *d);
#endif
