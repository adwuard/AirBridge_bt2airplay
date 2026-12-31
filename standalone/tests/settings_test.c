#include "settings.h"
#include "esp_random.h"
#include <assert.h>
#include <ctype.h>
#include <string.h>

// Substitute RAM for the IDF NVS driver. Only committed entries survive reboot.
typedef struct { char name[16]; size_t size; uint8_t data[sizeof(destination)]; } entry;
struct store { entry values[10]; };
static struct store pending, flash;
static unsigned commits, rng;
static bool io_error;

uint32_t esp_random(void) { rng = rng * 1664525u + 1013904223u; return rng; }
void esp_fill_random(void *dst, size_t count)
{
    for (size_t i=0; i<count; i++) ((uint8_t *)dst)[i] = esp_random() >> 24;
}

esp_err_t nvs_get_blob(nvs_handle_t h, const char *k, void *out, size_t *n)
{
    if (io_error) return TEST_IO_ERROR;
    for (unsigned i=0; i<10; i++) {
        entry *item = &h->values[i];
        if (strcmp(k, item->name)) continue;
        if (*n < item->size) return ESP_ERR_NVS_INVALID_LENGTH;
        *n = item->size;
        memcpy(out, item->data, *n);
        return ESP_OK;
    }
    return ESP_ERR_NVS_NOT_FOUND;
}
esp_err_t nvs_set_blob(nvs_handle_t h, const char *k, const void *data, size_t n)
{
    assert(n <= sizeof(h->values[0].data) && strlen(k) <= 15);
    for (unsigned i=0; i<10; i++) {
        entry *item = &h->values[i];
        if (*item->name && strcmp(k, item->name)) continue;
        strcpy(item->name, k);
        item->size = n;
        memcpy(item->data, data, n);
        return ESP_OK;
    }
    return TEST_IO_ERROR;
}
esp_err_t nvs_get_u8(nvs_handle_t h, const char *k, uint8_t *x)
{
    size_t n=1;
    return nvs_get_blob(h, k, x, &n);
}
esp_err_t nvs_set_u8(nvs_handle_t h, const char *k, uint8_t x)
{
    return nvs_set_blob(h, k, &x, 1);
}
esp_err_t nvs_get_str(nvs_handle_t h, const char *k, char *out, size_t *n)
{
    return nvs_get_blob(h, k, out, n);
}
esp_err_t nvs_set_str(nvs_handle_t h, const char *k, const char *value)
{
    return nvs_set_blob(h, k, value, strlen(value)+1);
}
esp_err_t nvs_commit(nvs_handle_t h) { flash = *h; commits++; return ESP_OK; }

static void boot(bool fresh)
{
    pending = flash;
    memset(&device, 0, sizeof(device));
    bool created;
    assert(load_identity(&pending, &created) == ESP_OK && created == fresh);
    assert(strlen(device.ap_password)==16 && strlen(device.web_code)==4);
    assert(strspn(device.web_code,"23456789ABCDEFGHJKLMNPQRSTUVWXYZ")==4);
    assert(strpbrk(device.web_code,"23456789") && strpbrk(device.web_code,"ABCDEFGHJKLMNPQRSTUVWXYZ"));
    assert(strlen(device.uuid)==36 && device.uuid[14]=='4' && strchr("89ab",device.uuid[19]));
    for (int i=0; i<36; i++) {
        if (i==8 || i==13 || i==18 || i==23) assert(device.uuid[i]=='-');
        else assert(isxdigit((unsigned char)device.uuid[i]));
    }
}

static void speaker_tests(nvs_handle_t h)
{
    destination cfg, readback;
    unsigned saved = commits;
    assert(load_destination(h,&cfg));
    assert(!strcmp(cfg.left.id,"AABB11223344") && !strcmp(cfg.left.name,"卧室 Test"));
    assert(!cfg.right.id[0] && !cfg.right.name[0] && commits == saved);
    cfg.right = (saved_speaker){"FEEDEDDACAFE", "卧室 (2)"};
    assert(save_destination(h,&cfg) && commits == ++saved);
    boot(false);
    assert(load_destination(h,&readback) && !memcmp(&readback,&cfg,sizeof(cfg)));
    destination swapped = {.left=cfg.right, .right=cfg.left};
    assert(save_destination(h,&swapped) && commits == ++saved);
    boot(false);
    assert(load_destination(h,&readback) && !memcmp(&readback,&swapped,sizeof(swapped)));
    char name[80];
    load_room(h,name);
    assert(!strcmp(name,swapped.left.name));

    // Invalid or duplicate endpoints must not replace either saved slot.
    readback.right = (saved_speaker){"feededdacafe","same device"};
    assert(!save_destination(h,&readback));
    readback = cfg;
    readback.left.id[0] = 'G';
    assert(!save_destination(h,&readback));
    readback = cfg;
    readback.left.id[12] = 'F';
    assert(!save_destination(h,&readback));
    readback = cfg;
    memset(readback.right.name,'a',sizeof(readback.right.name));
    assert(!save_destination(h,&readback));
    assert(commits == saved);
    boot(false);
    assert(load_destination(h,&readback) && !memcmp(&readback,&swapped,sizeof(swapped)));

    // A broken newer record must not select the legacy speaker.
    assert(nvs_set_blob(h,"dest_v1",&cfg,sizeof(cfg)-1)==ESP_OK);
    assert(!load_destination(h,&readback) && !readback.left.id[0] && !readback.right.id[0]);
    cfg.right = cfg.left;
    assert(nvs_set_blob(h,"dest_v1",&cfg,sizeof(cfg))==ESP_OK);
    assert(!load_destination(h,&readback) && !readback.left.id[0]);
    boot(false);
    assert(load_destination(h,&readback) && !memcmp(&readback,&swapped,sizeof(swapped)));

    assert(save_speaker(h,"feededdacafe","单音箱"));
    boot(false);
    assert(load_destination(h,&readback) && !strcmp(readback.left.id,"FEEDEDDACAFE"));
    assert(!strcmp(readback.left.name,"单音箱") && !readback.right.id[0] && !readback.right.name[0]);
    io_error=true;
    assert(!load_destination(h,&readback) && !readback.left.id[0]);
    io_error=false;
}

int main(void)
{
    nvs_handle_t h = &pending;
    network cfg;
    assert(!load_network(h, &cfg));
    boot(true);
    identity_t initial=device;
    boot(false);
    assert(!memcmp(&device,&initial,sizeof(device)) && commits==1);
    // Simulate an upgrade from the original 16-character web/AP password.
    memset(h, 0, sizeof(*h));
    assert(nvs_set_str(h,"admin","0123456789abcdef")==ESP_OK);
    assert(save_network(h,"Home Test","example-only"));
    assert(nvs_set_str(h,"speaker","AABB11223344")==ESP_OK);
    assert(nvs_set_str(h,"room","卧室 Test")==ESP_OK && nvs_commit(h)==ESP_OK);
    boot(true);
    assert(!strcmp(device.ap_password,"0123456789abcdef"));
    assert(strcmp(device.uuid,initial.uuid));
    identity_t upgraded=device;
    unsigned saved=commits;
    boot(false);
    assert(!memcmp(&upgraded,&device,sizeof(device)) && commits==saved);
    assert(load_network(h,&cfg) && !strcmp((char *)cfg.ssid,"Home Test"));
    assert(!strcmp((char *)cfg.pass,"example-only"));
    assert(nvs_set_u8(h,"setup",1)==ESP_OK && nvs_commit(h)==ESP_OK);
    boot(false);
    assert(!load_network(h,&cfg) && !save_network(h,"new","short"));
    assert(save_network(h,"New Home","example-new"));
    boot(false);
    assert(load_network(h,&cfg) && !strcmp((char *)cfg.ssid,"New Home"));
    assert(!memcmp(&upgraded,&device,sizeof(device)));
    char room[80], speaker[13];
    size_t n=sizeof(speaker);
    load_room(h,room);
    assert(!strcmp(room,"卧室 Test"));
    assert(nvs_get_str(h,"speaker",speaker,&n)==ESP_OK && !strcmp(speaker,"AABB11223344"));
    speaker_tests(h);
    assert(!memcmp(&upgraded,&device,sizeof(device)) && load_network(h,&cfg));
    login_guard guard={0};
    char lower[5]={0};
    for (int i=0;i<4;i++) lower[i]=(char)tolower((unsigned char)device.web_code[i]);
    assert(check_code(&guard,lower,0)==LOGIN_OK);
    assert(check_code(&guard,device.ap_password,0)==LOGIN_DENIED);
    char too_long[6] = {0};
    memcpy(too_long,device.web_code,4);
    too_long[4]='2';
    assert(check_code(&guard,too_long,0)==LOGIN_DENIED);
    for (int i=0;i<2;i++) assert(check_code(&guard,"",0)==LOGIN_DENIED);
    assert(check_code(&guard,"0000",1)==LOGIN_WAIT);
    assert(check_code(&guard,lower,30000)==LOGIN_WAIT);
    assert(check_code(&guard,lower,30001)==LOGIN_OK);
    io_error=true;
    bool fresh;
    saved=commits;
    assert(load_identity(h,&fresh)==TEST_IO_ERROR && saved==commits);
}
