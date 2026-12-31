// Export the actual SSD1306 framebuffer using example data only.
#include <assert.h>
#include <stdio.h>
#include "controls.h"

static void emit(screen_info v)
{
    char lines[4][48];
    uint8_t pixels[1024];
    screen_lines(&v,lines);
    screen_pixels(lines,pixels);
    assert(fwrite(pixels,1,sizeof pixels,stdout)==sizeof pixels);
}

int main(void)
{
    emit((screen_info){.setup=true,.name="AB04"});
    emit((screen_info){.online=true,.ip="192.0.2.1",.id=""});
    emit((screen_info){.held_ms=5000});
    emit((screen_info){.setup=true});
    screen_info v={.online=true,.ip="192.0.2.1",.id="000000000001",.speaker="双音箱"};
    emit(v);
    v.pairing_s=120;
    emit(v);
    v.pairing_s=0; v.paired=true;
    emit(v);
    v.live=v.sending=true; v.rate=44100;
    emit(v);
    return 0;
}
