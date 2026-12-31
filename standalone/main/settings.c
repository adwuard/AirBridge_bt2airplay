#include "settings.h"
#include "esp_random.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

identity_t device;
static const char alphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
_Static_assert(sizeof(alphabet) == 33, "Each symbol consumes five random bits");
_Static_assert(sizeof(network) == 96, "Existing network settings must stay readable");
_Static_assert(sizeof(destination) == 186, "Keep the dest_v1 NVS record layout");

static void make_code(char code[5])
{
    // Reject all-digit and all-letter draws so the code always contains both.
    unsigned digits;
    do {
        uint32_t bits = esp_random();
        digits = 0;
        for (unsigned i = 0; i < 4; i++, bits >>= 5) {
            code[i] = alphabet[bits & 31];
            if (code[i] <= '9') ++digits;
        }
    } while (digits == 0 || digits == 4);
    code[4] = 0;
}

static void make_uuid(char uuid[37])
{
    static const char hex[] = "0123456789abcdef";
    uint8_t bytes[16];
    esp_fill_random(bytes, sizeof(bytes));
    bytes[6] = (bytes[6] & 0x0f) | 0x40;
    bytes[8] = (bytes[8] & 0x3f) | 0x80;
    char *p = uuid;
    for (unsigned i = 0; i < sizeof(bytes); i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) *p++ = '-';
        *p++ = hex[bytes[i] >> 4];
        *p++ = hex[bytes[i] & 15];
    }
    *p = 0;
}

static void make_password(char password[17])
{
    snprintf(password, 17, "%08x%08x", (unsigned)esp_random(), (unsigned)esp_random());
}

// Generate only missing values. A read error must not rotate any credentials.
static esp_err_t load_or_create(nvs_handle_t store, const char *key, char *value,
                                size_t capacity, void (*generate)(char *), bool *created)
{
    size_t size = capacity;
    esp_err_t err = nvs_get_str(store, key, value, &size);
    if (err == ESP_OK && size != capacity) return ESP_ERR_NVS_INVALID_LENGTH;
    if (err != ESP_ERR_NVS_NOT_FOUND) return err;
    generate(value);
    *created = true;
    return nvs_set_str(store, key, value);
}

esp_err_t load_identity(nvs_handle_t store, bool *new_code)
{
    bool changed = false;
    *new_code = false;
    // 'admin' is the original 16-character setup AP password. Retain it for
    // saved phone networks, but never accept it as a web credential.
    esp_err_t err = load_or_create(store, "admin", device.ap_password,
                                  sizeof(device.ap_password), make_password, &changed);
    if (err != ESP_OK) return err;
    err = load_or_create(store, "web_code", device.web_code,
                         sizeof(device.web_code), make_code, new_code);
    if (err != ESP_OK) return err;
    err = load_or_create(store, "device_uuid", device.uuid,
                         sizeof(device.uuid), make_uuid, &changed);
    if (err != ESP_OK) return err;
    return changed || *new_code ? nvs_commit(store) : ESP_OK;
}

bool load_network(nvs_handle_t store, network *cfg)
{
    size_t size = sizeof(*cfg);
    uint8_t setup = 0;
    esp_err_t err = nvs_get_u8(store, "setup", &setup);
    if ((err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) || setup) return false;
    return nvs_get_blob(store, "network", cfg, &size) == ESP_OK && size == sizeof(*cfg);
}

bool save_network(nvs_handle_t store, const char *ssid, const char *password)
{
    size_t s = strlen(ssid), p = strlen(password);
    network cfg = {0};
    if (!s || s > sizeof(cfg.ssid) || p < 8 || p >= sizeof(cfg.pass)) return false;
    memcpy(cfg.ssid, ssid, s);
    memcpy(cfg.pass, password, p);
    return nvs_set_blob(store, "network", &cfg, sizeof(cfg)) == ESP_OK &&
           nvs_set_u8(store, "setup", 0) == ESP_OK && nvs_commit(store) == ESP_OK;
}

static bool normalize_speaker(saved_speaker *s)
{
    if (s->id[12] != 0) return false;
    for (unsigned i = 0; i < 12; ++i) {
        unsigned char c = s->id[i];
        if (!isxdigit(c)) return false;
        s->id[i] = (char)toupper(c);
    }
    char *end = memchr(s->name, 0, sizeof(s->name));
    if (!end) return false;
    memset(end, 0, sizeof(s->name) - (end - s->name));
    return true;
}

static bool normalize_destination(destination *cfg)
{
    if (!normalize_speaker(&cfg->left)) return false;
    if (!cfg->right.id[0]) {
        if (cfg->right.name[0]) return false;
        memset(&cfg->right, 0, sizeof(cfg->right));
        return true;
    }
    return normalize_speaker(&cfg->right) && strcmp(cfg->left.id, cfg->right.id) != 0;
}

bool save_destination(nvs_handle_t store, const destination *cfg)
{
    destination record = *cfg;
    return normalize_destination(&record) &&
           nvs_set_blob(store, "dest_v1", &record, sizeof(record)) == ESP_OK &&
           nvs_commit(store) == ESP_OK;
}

bool load_destination(nvs_handle_t store, destination *out)
{
    size_t n = sizeof(*out);
    esp_err_t err = nvs_get_blob(store, "dest_v1", out, &n);
    bool valid = err == ESP_OK && n == sizeof(*out);
    // The previous firmware saved one ID and an optional display name.
    // Never revive that target after a damaged record or a read error.
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        memset(out, 0, sizeof(*out));
        n = sizeof(out->left.id);
        if (nvs_get_str(store, "speaker", out->left.id, &n) == ESP_OK &&
            n == sizeof(out->left.id)) {
            n = sizeof(out->left.name);
            err = nvs_get_str(store, "room", out->left.name, &n);
            valid = err == ESP_ERR_NVS_NOT_FOUND ||
                    (err == ESP_OK && n > 0 && n <= sizeof(out->left.name) &&
                     out->left.name[n-1] == 0);
        }
    }
    if (valid && normalize_destination(out)) return true;
    memset(out, 0, sizeof(*out));
    return false;
}

bool save_speaker(nvs_handle_t store, const char *id, const char *room)
{
    destination cfg = {0};
    for (unsigned i = 0; i < 12; ++i) {
        if (!id[i]) return false;
        cfg.left.id[i] = id[i];
    }
    if (id[12]) return false;
    for (size_t i = 0; i < sizeof(cfg.left.name) && room[i]; ++i)
        cfg.left.name[i] = room[i];
    return save_destination(store, &cfg);
}

void load_room(nvs_handle_t store, char room[80])
{
    destination cfg;
    load_destination(store, &cfg);
    memcpy(room, cfg.left.name, sizeof(cfg.left.name));
}

enum login_result check_code(login_guard *guard, const char *value, int64_t now_ms)
{
    if (now_ms < guard->until) return LOGIN_WAIT;
    unsigned diff = 0;
    if (strlen(value) == 4) {
        for (unsigned i = 0; i < 4; i++) {
            unsigned char c = value[i];
            if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
            diff |= c ^ device.web_code[i];
        }
        if (!diff) {
            guard->failures = 0;
            return LOGIN_OK;
        }
    }
    if (++guard->failures >= 5) {
        guard->failures = 0;
        guard->until = now_ms + 30000;
        return LOGIN_WAIT;
    }
    return LOGIN_DENIED;
}
