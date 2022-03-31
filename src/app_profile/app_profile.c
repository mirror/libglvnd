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

struct GLVNDProfileRec
{
    int unused;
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
        free(profile);
    }
}

PUBLIC int glvndProfileGetPointerAttribute(GLVNDProfile *profile, int name, int max,
        size_t *valueSizes, const void **values)
{
    return -1;
}
