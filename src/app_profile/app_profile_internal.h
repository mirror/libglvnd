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

#ifndef APP_PROFILE_INTERNAL_H
#define APP_PROFILE_INTERNAL_H

#include "app_profile.h"

#ifdef __cplusplus
extern "C" {
#endif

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

/**
 * Adds a device ID to a profile.
 *
 * \param profile The profile to modify.
 * \param deviceString The device ID string, which should have the format
 *      "vendor_name/device_uuid".
 * \return Zero on success, non-zero on error.
 */
int AddDeviceID(GLVNDProfile *profile, const char *deviceString);

/**
 * Reads any config files to look for an application profile.
 *
 * If there's a profile for the current process, then this function will update
 * \p profile accordingly.
 *
 * If no matching profile exists, then this will return success without
 * modifying \p profile.
 *
 * \param profile The profile to fill in.
 * \param hints The hints passed to \c glvndProfileLoad.
 * \return Zero on success, non-zero on error.
 */
int ReadConfigFile(GLVNDProfile *profile, const uintptr_t *hints);

#ifdef __cplusplus
}
#endif

#endif // APP_PROFILE_INTERNAL_H
