
#include <stdbool.h>
#include <stddef.h> 
#include <string.h>

#include "strutils.h"

bool starts_with(const char* str, const char* prefix) {
    if (str == NULL && prefix != NULL) {
        return false;
    }
    if (prefix == NULL) {
        return true;
    }
    if (strlen(str) < strlen(prefix)) {
        return false;
    }
    for (int i = 0; i < strlen(prefix); i++) {
        if (str[i] != prefix[i]) {
            return false;
        }
    }
    return true;
}

uint32_t parse_int(const char *str, bool *is_hex) {
    if (!str) return 0;

    char *end;
    unsigned long val = strtoul(str, &end, 0); // base 0 auto-detects 0x

    if (is_hex) {
        *is_hex = (str[0] == '0' && (str[1] == 'x' || str[1] == 'X'));
    }

    return (uint32_t) val;
}