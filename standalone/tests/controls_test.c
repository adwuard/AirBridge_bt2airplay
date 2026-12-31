#include "controls.h"
#include "status_led.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void press(unsigned duration, enum key_event expected)
{
    key_state k={0};
    assert(key_update(&k,true,10)==NONE);
    assert(key_update(&k,false,20)==NONE);
    assert(key_update(&k,true,100)==NONE);
    assert(key_update(&k,true,140)==NONE);
    assert(key_update(&k,true,100+duration)==NONE);
    assert(key_update(&k,false,100+duration)==NONE);
    assert(key_update(&k,false,140+duration)==expected);
    assert(key_update(&k,false,180+duration)==NONE);
}

static void onboard(void)
{
    key_state k={0};
    for (int t=0; t<=700; t+=20)
        assert(boot_update(&k,t<100,t)==(t==600 ? TAP : NONE));
    for (int t=800; t<=1900; t+=20) {
        bool down=t<900 || (t>=1040 && t<1140);
        assert(boot_update(&k,down,t)==(t==1180 ? DOUBLE_TAP : NONE));
    }
    for (int t=2000; t<=7400; t+=20)
        assert(boot_update(&k,t<7000,t)==(t==7040 ? RECONFIGURE : NONE));
    for (int t=7500; t<=11200; t+=20)
        assert(boot_update(&k,t==7520 || (t>=7800 && t<10800),t)==NONE);
}

// A missing glyph or an over-wide string blanks the line. Check each 8x16
// cell as well, including both edges of the full-width hotspot password.
static void check_cells(const uint8_t pixels[1024], int row, int start, int count)
{
    assert(start >= 0 && start + 8*count <= 128);
    uint8_t background = row == 0 ? 0xff : 0;
    for (int cell = 0; cell < count; ++cell) {
        int offset = row*256 + start + 8*cell;
        bool ink = false;
        for (int x = 0; x < 8; ++x)
            ink |= pixels[offset+x] != background || pixels[offset+x+128] != background;
        assert(ink);
    }
}

static void setup_glyphs(void)
{
#ifdef AIRBRIDGE_TUYA
    char lines[4][48];
    uint8_t pixels[1024];
    screen_info info = {.setup=true, .name="AB04"};
    screen_lines(&info, lines);
    assert(!strcmp(lines[0],"Wi-Fi 配网") && !strcmp(lines[1],"Tuya App"));
    assert(!strcmp(lines[2],"AB04") && !strcmp(lines[3],"2.4 GHz"));
    screen_pixels(lines,pixels);
    check_cells(pixels,2,48,4);
    info.name=NULL;
    screen_lines(&info, lines);
    assert(!strcmp(lines[1],"No license") && !lines[2][0] && !lines[3][0]);
    info=(screen_info){.online=true, .id="", .ip="192.0.2.1"};
    screen_lines(&info, lines);
    assert(!strcmp(lines[2],"App 选音箱"));
    screen_pixels(lines,pixels);
    check_cells(pixels,2,24,3);
#else
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static const char hex[] = "0123456789abcdef";
    char name[] = "airbridge-0000", key[17] = {0}, code[5] = {0};
    screen_info info = {.setup=true, .name=name, .key=key, .code=code};
    for (unsigned i=0; i<sizeof(alphabet)-1; ++i) {
        memset(code, alphabet[i], 4);
        memset(key, hex[i%16], 16);
        memset(name+10, hex[i%16], 4);
        char lines[4][48], title[48];
        uint8_t pixels[1024];
        screen_lines(&info, lines);
        snprintf(title, sizeof(title), "管理码 %s", code);
        assert(!strcmp(lines[0], title));
        assert(!strcmp(lines[1], name));
        assert(!strcmp(lines[2], key));
        assert(!strcmp(lines[3], "192.168.4.1"));
        screen_pixels(lines, pixels);
        check_cells(pixels, 0, 20, 6);  // Three 16-pixel glyphs
        check_cells(pixels, 0, 76, 4);  // Four management code characters
        check_cells(pixels, 1, 8, 14);
        check_cells(pixels, 2, 0, 16);
        check_cells(pixels, 3, 20, 11);
    }
#endif
}

static void check(screen_info info, const char *title, const char *detail)
{
    char lines[4][48];
    uint8_t pixels[1024];
    screen_lines(&info,lines);
    screen_pixels(lines,pixels);
    assert(!strcmp(lines[0],title));
    assert(!strcmp(lines[1],detail));
    for (int i=0;i<4;i++) {
        if (!info.setup) {
            assert(!strstr(lines[i],info.key));
            assert(!strstr(lines[i],info.code));
        }
        if (!lines[i][0]) continue;
        int ink=0;
        for (int x=0;x<256;x++) ink+=pixels[i*256+x]!=(i==0?255:0);
        assert(ink>0);
    }
    if (info.sending || info.setup) assert(fwrite(pixels,1,1024,stdout)==1024);
}

int main(void)
{
    assert(status_color(true, false, false, false, false)==0x100500);
    assert(status_color(false, false, true, true, true)==0x080001);
    assert(status_color(false, true, true, true, true)==0x000b07);
    assert(status_color(false, true, true, false, false)==0x000512);
    assert(status_color(false, true, false, true, false)==0x000900);
    assert(status_color(false, true, false, false, false)==0x020202);
    press(120,TAP);
    press(800,NONE);
    press(4999,NONE);
    press(5000,RECONFIGURE);
    press(9000,RECONFIGURE);
    onboard();
    setup_glyphs();
    screen_info i={.setup=true,.name="airbridge-1a2b",.key="abcde0123456789f",.code="M7Q2",
        .ip="192.168.1.28",.id="aabbccdd0022",.speaker="卧室"};
#ifdef AIRBRIDGE_TUYA
    i.name="AB04";
    check(i,"Wi-Fi 配网","Tuya App");
#else
    check(i,"管理码 M7Q2","airbridge-1a2b");
#endif
    i.setup=false;
    check(i,"AirBridge","连接 Wi-Fi");
    i.online=true;
    i.held_ms=1350;
    check(i,"Wi-Fi 配网","再按住 4 秒");
    i.held_ms=5000;
    check(i,"Wi-Fi 配网","松开进入配网");
    i.held_ms=0;
    check(i,"AirBridge","短按配对");
    i.pairing_s=120;
    check(i,"蓝牙配对 120s","AirBridge");
    i.paired=true;
    check(i,"AirBridge","蓝牙已连接");
    i.live=i.sending=true;
    i.rate=44100;
    check(i,"AirBridge","转发 44100 Hz");
    i.speaker="🎶🎶🎶";
    char lines[4][48];
    screen_lines(&i,lines);
    assert(!strcmp(lines[2],"音箱 0022"));
}
