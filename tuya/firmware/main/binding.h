#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// TuyaOpen netconn_wifi uses two region bytes, eight token bytes, then
// up to four environment bytes. BLE transports may carry a 16-byte field.
static inline bool ab_decode_token(const uint8_t *token, unsigned n,
                                   char region[3],char code[9],char env[5])
{
    if (!token || n<10 || n>16 || memchr(token,0,n)) return false;
    memcpy(region,token,2); region[2]=0;
    memcpy(code,token+2,8); code[8]=0;
    memset(env,0,5);
    if (n==10) memcpy(env,"pro",3);
    else memcpy(env,token+10,n>14?4:n-10);
    return true;
}
