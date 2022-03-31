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

#ifndef APP_PROFILE_H
#define APP_PROFILE_H

/**
 * \file
 *
 * An application profile interface for configuring GPU offloading.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PROFILE_VERSION_MAJOR 0
#define PROFILE_VERSION_MINOR 0

/**
 * Hints that can be passed to \p glvndProfileLoad. The hints are passed as an
 * array of (name, value) pairs, ending with zero.
 */
enum
{
    // Start the attributes with 1, because 0 is used to terminate the array.

    /**
     * Specifies the name of the executable to look up. If not specified, then
     * the library will try to find this on its own.
     */
    GLVND_PROFILE_HINT_EXECUTABLE_NAME = 1,

    /**
     * Specifies which API library is loading the profile. This should be a
     * string, such as "glx", "egl", or "vulkan".
     */
    GLVND_PROFILE_HINT_API_NAME,
};

/**
 * An opaque type to hold an application profile.
 */
typedef struct GLVNDProfileRec GLVNDProfile;

/**
 * Returns the version number of the app profile library.
 */
void glvndProfileGetVersion(int *major, int *minor);

/**
 * Loads the application profile for the current process.
 *
 * \param hints A zero-terminated array of (name, value) pairs, or NULL. See
 *      the descriptions for the individual \c PROFILE_HINT_* values for the
 *      type and expected values for each hint.
 *
 * \return A GLVNDProfile pointer, or NULL if there was some internal error.
 *
 * \note This function may still return a non-NULL value even if GPU offloading
 *      is disabled.
 */
GLVNDProfile *glvndProfileLoad(const uintptr_t *hints);

/**
 * Frees a GLVNDProfile structure.
 */
void glvndProfileFree(GLVNDProfile *profile);

/**
 * Returns a string, pointer, or binary attribute for a profile.
 *
 * For string values, \p valueSizes will return the length of each string,
 * including the nul terminator.
 *
 * For values which are pointer-sized handles but are not dereferenceable,
 * \p valueSizes will return zero.
 *
 * \param profile The profile structure.
 * \param name The attribute to look up.
 * \param max The maximum number of values to return.
 * \param[out] valueSizes Returns the size of each value in bytes, or NULL to
 *      not return the sizes.
 * \param[out] values Returns the values of the attribute, or NULL to not return
 *      the values.
 *
 * \return The number of values that would be returned, which may be greater
 *      than \p max. If the attribute is not defined, then this returns -1.
 */
int glvndProfileGetPointerAttribute(GLVNDProfile *profile, int name, int max,
        size_t *valueSizes, const void **values);

#ifdef __cplusplus
}
#endif

#endif // APP_PROFILE_H
