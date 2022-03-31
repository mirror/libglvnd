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

typedef struct
{
    char *vendor;
    uint8_t uuid[16];
} GLVNDProfileDevice;

struct GLVNDProfileRec
{
    GLVNDProfileDevice **devices;
    int deviceCount;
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

PUBLIC GLVNDProfile *glvndProfileLoad(const uintptr_t *hints)
{
    GLVNDProfile *profile;

    // If we're running setuid, then don't read anything.
    if (getuid() != geteuid() || getgid() != getegid()) {
        return NULL;
    }

    profile = calloc(1, sizeof(GLVNDProfile));
    if (profile == NULL) {
        return NULL;
    }

    if (ReadConfigFile(profile, hints) != 0) {
        glvndProfileFree(profile);
        return NULL;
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
    } else {
        return -1;
    }
}

int AddDeviceID(GLVNDProfile *profile, const char *vendor, const uint8_t *deviceUUID)
{
    GLVNDProfileDevice **buf;
    GLVNDProfileDevice *device;
    size_t vendorLen;
    int i;

    // Make sure that the vendor name is something sane.
    if (vendor == NULL || vendor[0] == '\x00'
            || strchr(vendor, '/') != NULL) {
        return 0;
    }
    if (deviceUUID == NULL) {
        return 0;
    }

    for (i=0; i<profile->deviceCount; i++) {
        if (strcmp(profile->devices[i]->vendor, vendor) == 0
                && memcmp(profile->devices[i]->uuid, deviceUUID, sizeof(profile->devices[i]->uuid)) == 0) {
            // The device is already in the list, so just return.
            return 0;
        }
    }

    buf = realloc(profile->devices, (profile->deviceCount + 1) * sizeof(GLVNDProfileDevice *));
    if (buf == NULL) {
        return -1;
    }
    profile->devices = buf;

    vendorLen = strlen(vendor) + 1;
    device = malloc(sizeof(GLVNDProfileDevice) + vendorLen);
    if (device == NULL) {
        return -1;
    }
    device->vendor = (char *) (device + 1);
    memcpy(device->vendor, vendor, vendorLen);
    memcpy(device->uuid, deviceUUID, sizeof(device->uuid));

    profile->devices[profile->deviceCount] = device;
    profile->deviceCount++;
    return 0;
}
