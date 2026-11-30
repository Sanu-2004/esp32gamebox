#include "pixel/storage.h"
#include <string.h>

enum { SAVE_VERSION=1, SCORE_OFFSET=36, CHECK_OFFSET=396 };
static uint32_t read_le(const uint8_t *p, unsigned n) {
    uint32_t v=0;
    for (unsigned i=0;i<n;++i) v|=(uint32_t)p[i]<<(8*i);
    return v;
}
static void write_le(uint8_t *p, uint32_t v, unsigned n) {
    for (unsigned i=0;i<n;++i) p[i]=(uint8_t)(v>>(8*i));
}
static uint32_t checksum(const uint8_t *p) {
    uint32_t h=UINT32_C(2166136261);
    for (unsigned i=0;i<CHECK_OFFSET;++i) h=(h^p[i])*UINT32_C(16777619);
    return h;
}
void px_save_defaults(SaveData *s) {
    *s=(SaveData){.cal=px_cal_defaults(),.contrast=128};
}
void px_save_encode(const SaveData *s, uint8_t out[PX_SAVE_BYTES]) {
    memset(out,0,PX_SAVE_BYTES);
    memcpy(out,"PX32",4);
    out[4]=SAVE_VERSION;
    out[5]=s->cal.invert;
    out[6]=s->cal.deadzone;
    out[7]=s->contrast;
    out[8]=s->flipped;
    out[9]=s->calibrated;
    for (unsigned i=0;i<PX_AXES;++i) {
        AxisCal a=s->cal.axis[i];
        write_le(out+10+i*6,a.min,2);
        write_le(out+12+i*6,a.center,2);
        write_le(out+14+i*6,a.max,2);
    }
    for (unsigned i=0;i<PX_GAME_COUNT;++i) {
        uint8_t *p=out+SCORE_OFFSET+12*i;
        ScoreEntry rec=s->games[i];
        write_le(p,rec.best,4);
        write_le(p+4,rec.seed,4);
        write_le(p+8,rec.stages,2);
        write_le(p+10,rec.progress,2);
    }
    write_le(out+CHECK_OFFSET,checksum(out),4);
}
bool px_save_decode(SaveData *s, const uint8_t in[PX_SAVE_BYTES]) {
    if (memcmp(in,"PX32",4)!=0 || in[4]!=SAVE_VERSION ||
        read_le(in+CHECK_OFFSET,4)!=checksum(in) || in[8]>1 || in[9]>1) return false;
    SaveData d={.contrast=in[7],.flipped=in[8],.calibrated=in[9]};
    d.cal.invert=in[5]; d.cal.deadzone=in[6];
    for (unsigned i=0;i<PX_AXES;++i) {
        d.cal.axis[i]=(AxisCal){(uint16_t)read_le(in+10+i*6,2),
            (uint16_t)read_le(in+12+i*6,2),(uint16_t)read_le(in+14+i*6,2)};
    }
    if (!px_cal_valid(&d.cal)) return false;
    for (unsigned i=0;i<PX_GAME_COUNT;++i) {
        const uint8_t *p=in+SCORE_OFFSET+12*i;
        d.games[i]=(ScoreEntry){ read_le(p,4),read_le(p+4,4),
            (uint16_t)read_le(p+8,2),(uint16_t)read_le(p+10,2) };
    }
    *s=d;
    return true;
}
bool px_score(SaveData *s, unsigned id, uint32_t value, bool time,
              uint32_t seed, uint16_t stages) {
    if (!id || id>PX_GAME_COUNT) return false;
    ScoreEntry *rec=&s->games[id-1];
    bool changed=false;
    if (value && (!rec->best || (time ? value<rec->best : value>rec->best))) {
        rec->best=value; rec->seed=seed; changed=true;
    }
    if (stages>rec->stages) { rec->stages=stages; changed=true; }
    return changed;
}
