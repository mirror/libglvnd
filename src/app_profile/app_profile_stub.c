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

/**
 * \file
 *
 * This contains stub functions for the app profile library. These are used if
 * application profiles are disaled in the build configuration.
 */

#include "app_profile.h"

void glvndProfileGetVersion(int *major, int *minor)
{
    if (major != NULL) {
        *major = PROFILE_VERSION_MAJOR;
    }
    if (minor != NULL) {
        *minor = PROFILE_VERSION_MINOR;
    }
}

GLVNDProfile *glvndProfileLoad(const uintptr_t *hints)
{
    return NULL;
}

void glvndProfileFree(GLVNDProfile *profile)
{
}

int glvndProfileGetAttribute(GLVNDProfile *profile, int name, int max,
        size_t *valueSizes, uintptr_t *values)
{
    return -1;
}
