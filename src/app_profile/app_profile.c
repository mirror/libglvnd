/*
 * Copyright (c) 2019, NVIDIA CORPORATION.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and/or associated documentation files (the
 * "Materials"), to deal in the Materials without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Materials, and to
 * permit persons to whom the Materials are furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * unaltered in all copies or substantial portions of the Materials.
 * Any additions, deletions, or changes to the original source files
 * must be clearly indicated in accompanying documentation.
 *
 * THE MATERIALS ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * MATERIALS OR THE USE OR OTHER DEALINGS IN THE MATERIALS.
 */

#include "app_profile_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "compiler.h"
#include "utils_misc.h"

typedef struct
{
    char *vendor;
    uint8_t uuid[16];
} GLVNDProfileDevice;

struct GLVNDProfileRec
{
    GLVNDProfileDevice **devices;
    int deviceCount;

    int filterDevices;
};

PUBLIC void glvndProfileGetVersion(int *major, int *minor)
{
    if (major != NULL) {
        *major = PROFILE_VERSION_MAJOR;
    }
    if (minor != NULL) {
        *minor = PROFILE_VERSION_MINOR;
    }
}

/**
 * Parses a UUID from a string.
 *
 * This will accept any string that has exactly 32 hexadecimal digits in it.
 * Any non-digit characters are ignored, so spacing or separators don't matter.
 */
static int ParseUUID(const char *str, uint8_t *uuid)
{
    uint8_t digits[32];
    int count = 0;
    const char *ptr;
    int i;

    // Extract the values of each hex digit
    for (ptr = str; *ptr != '\x00' && count < 32; ptr++) {
        if (*ptr >= '0' && *ptr <= '9') {
            digits[count++] = *ptr - '0';
        } else if (*ptr >= 'a' && *ptr <= 'f') {
            digits[count++] = 10 + *ptr - 'a';
        } else if (*ptr >= 'A' && *ptr <= 'F') {
            digits[count++] = 10 + *ptr - 'A';
        }
    }
    if (count != 32) {
        // There are too few digits in the string
        return -1;
    }

    // Make sure that we don't have any extra digits
    for ( ; *ptr != '\x00'; ptr++) {
        if (isxdigit(*ptr)) {
            return -1;
        }
    }

    // Fill in the binary UUID value
    for (i=0; i<16; i++) {
        uint8_t *pair = &digits[i * 2];
        uuid[i] = pair[0] << 4 | pair[1];
    }

    return 0;
}

/**
 * Parses the device ID in the __GLVND_PROFILE_DEVICE environment variable.
 */
static int ParseDeviceID(GLVNDProfile *profile, const char *env)
{
    char **strings = SplitString(env, NULL, ":");
    int count = 0;
    int i;

    if (strings == NULL) {
        return -1;
    }

    for (i=0; strings[i] != NULL; i++) {
        char *str = strings[i];

        if (AddDeviceID(profile, str) < 0) {
            count = -1;
            break;
        }
        count++;
    }

    free(strings);
    return count;
}

PUBLIC GLVNDProfile *glvndProfileLoad(const uintptr_t *hints)
{
    const char *env;
    GLVNDProfile *profile;

    // If we're running setuid, then don't read anything.
    if (getuid() != geteuid() || getgid() != getegid()) {
        return NULL;
    }

    profile = calloc(1, sizeof(GLVNDProfile));
    if (profile == NULL) {
        return NULL;
    }

    // First, check to see if the user has explicitly configured the device.
    env = getenv("__GLVND_PROFILE_DEVICE");
    if (env != NULL) {
        int ret = ParseDeviceID(profile, env);
        if (ret < 0) {
            glvndProfileFree(profile);
            return NULL;
        }
    } else {
        if (ReadConfigFile(profile, hints) != 0) {
            glvndProfileFree(profile);
            return NULL;
        }
    }

    env = getenv("__GLVND_PROFILE_FILTER_DEVICE");
    if (env != NULL) {
        profile->filterDevices = (atoi(env) != 0);
    }

    return profile;
}

PUBLIC void glvndProfileFree(GLVNDProfile *profile)
{
    if (profile != NULL) {
        int i;
        for (i=0; i<profile->deviceCount; i++) {
            free(profile->devices[i]);
        }
        free(profile->devices);
        free(profile);
    }
}

PUBLIC int glvndProfileGetAttribute(GLVNDProfile *profile, int name, int max,
        size_t *valueSizes, uintptr_t *values)
{
    int count, i;

    if (profile == NULL) {
        return -1;
    }

    if (name == GLVND_PROFILE_ATTRIB_OFFLOAD_DEVICE_UUID) {
        count = (max < profile->deviceCount ? max : profile->deviceCount);

        if (values != NULL) {
            for (i=0; i<count; i++) {
                values[i] = (uintptr_t) profile->devices[i]->uuid;
            }
        }
        if (valueSizes != NULL) {
            for (i=0; i<count; i++) {
                valueSizes[i] = sizeof(profile->devices[i]->uuid);
            }
        }

        return profile->deviceCount;
    } else if (name == GLVND_PROFILE_ATTRIB_OFFLOAD_VENDOR_NAME) {
        count = (max < profile->deviceCount ? max : profile->deviceCount);
        if (values != NULL) {
            for (i=0; i<count; i++) {
                values[i] = (uintptr_t) profile->devices[i]->vendor;
            }
        }
        if (valueSizes != NULL) {
            for (i=0; i<count; i++) {
                valueSizes[i] = strlen(profile->devices[i]->vendor);
            }
        }

        return profile->deviceCount;
    } else if (name == GLVND_PROFILE_ATTRIB_FILTER_DEVICES) {
        if (max > 0) {
            if (values != NULL) {
                values[0] = (uintptr_t) profile->filterDevices;
            }
            if (valueSizes != NULL) {
                valueSizes[0] = 0;
            }
        }
        return 1;
    } else {
        return -1;
    }
}

int AddDeviceID(GLVNDProfile *profile, const char *deviceString)
{
    GLVNDProfileDevice **buf;
    GLVNDProfileDevice *device;
    const char *sep;
    size_t vendorLen;
    uint8_t uuid[16];
    int i;

    sep = strchr(deviceString, '/');
    if (sep == NULL || sep == deviceString) {
        return 0;
    }

    vendorLen = sep - deviceString;
    if (ParseUUID(sep + 1, uuid) != 0) {
        return 0;
    }

    for (i=0; i<profile->deviceCount; i++) {
        if (strncmp(profile->devices[i]->vendor, deviceString, vendorLen) == 0
                && memcmp(profile->devices[i]->uuid, uuid, sizeof(profile->devices[i]->uuid)) == 0) {
            // The device is already in the list, so just return.
            return 0;
        }
    }

    buf = realloc(profile->devices, (profile->deviceCount + 1) * sizeof(GLVNDProfileDevice *));
    if (buf == NULL) {
        return -1;
    }
    profile->devices = buf;

    device = malloc(sizeof(GLVNDProfileDevice) + vendorLen + 1);
    if (device == NULL) {
        return -1;
    }
    device->vendor = (char *) (device + 1);
    memcpy(device->vendor, deviceString, vendorLen);
    device->vendor[vendorLen] = '\x00';
    memcpy(device->uuid, uuid, sizeof(device->uuid));

    profile->devices[profile->deviceCount] = device;
    profile->deviceCount++;
    return 0;
}

