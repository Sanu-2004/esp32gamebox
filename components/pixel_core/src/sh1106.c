#include "pixel/sh1106.h"
#include <string.h>

bool sh1106_set_contrast(Sh1106 *d, uint8_t contrast) {
    const uint8_t packet[]={0x00,0x81,contrast};
    return d->write && d->write(d->arg,packet,sizeof packet);
}
bool sh1106_set_orientation(Sh1106 *d, bool flipped) {
    const uint8_t packet[]={0x00,flipped?0xA0:0xA1,flipped?0xC0:0xC8};
    return d->write && d->write(d->arg,packet,sizeof packet);
}
bool sh1106_init(Sh1106 *d, Sh1106Write write, void *arg, uint8_t offset,
                 uint8_t contrast, bool flipped) {
    d->write=NULL; d->valid_pages=0;
    if (!write || offset>4) return false;
    d->write=write; d->arg=arg; d->offset=offset;
    const uint8_t setup[]={0x00,0xAE,0xD5,0x80,0xA8,0x3F,0xD3,0x00,0x40,
                           0xAD,0x8B,0xDA,0x12,0xD9,0x22,0xDB,0x35,0xA4,0xA6};
    const uint8_t on[]={0x00,0xAF};
    bool ok=write(arg,setup,sizeof setup) && sh1106_set_contrast(d,contrast) &&
            sh1106_set_orientation(d,flipped) && write(arg,on,sizeof on);
    if (!ok) d->write=NULL;
    return ok;
}
bool sh1106_present_page(Sh1106 *d, const uint8_t frame[PX_FRAME_BYTES], unsigned page) {
    if (!d->write || page>=8) return false;
    const uint8_t *src=frame+PX_WIDTH*page;
    uint8_t *prev=d->previous+PX_WIDTH*page;
    unsigned first=0,last=PX_WIDTH;
    if (d->valid_pages & (1u<<page)) {
        while (first<last && src[first]==prev[first]) ++first;
        if (first==last) return true;
        while (last>first && src[last-1]==prev[last-1]) --last;
    }
    unsigned col=d->offset+first;
    uint8_t addr[]={0x00,(uint8_t)(0xB0|page),(uint8_t)(col&15),(uint8_t)(0x10|(col>>4))};
    uint8_t data[PX_WIDTH+1];
    data[0]=0x40;
    memcpy(data+1,src+first,last-first);
    if (!d->write(d->arg,addr,sizeof addr) ||
        !d->write(d->arg,data,last-first+1)) {
        d->valid_pages &= (uint8_t)~(1u<<page);
        return false;
    }
    memcpy(prev+first,src+first,last-first);
    d->valid_pages |= (uint8_t)(1u<<page);
    return true;
}
bool sh1106_present(Sh1106 *d, const uint8_t frame[PX_FRAME_BYTES]) {
    for (unsigned page=0;page<8;++page)
        if (!sh1106_present_page(d,frame,page)) return false;
    return true;
}
