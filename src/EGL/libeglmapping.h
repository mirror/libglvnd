/*
 * Copyright (c) 2013, NVIDIA CORPORATION.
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

#if !defined(__LIB_EGL_MAPPING_H)
#define __LIB_EGL_MAPPING_H

#include "glvnd_pthread.h"
#include "libeglabipriv.h"
#include "GLdispatch.h"
#include "lkdhash.h"
#include "libeglvendor.h"

/*!
 * Structure containing per-display information.
 */
typedef struct __EGLdisplayInfoRec {
    EGLDisplay dpy;

    /**
     * The vendor that this display belongs to.
     */
    __EGLvendorInfo *vendor;

    /**
     * The number of threads that have this as the current display.
     *
     * Take the __eglDisplayInfoHashLock before touching this value.
     */
    unsigned int currentCount;

    /**
     * The number of times this display has been initialized.
     *
     * If \c trackReferences is EGL_FALSE, then this value is capped at 1.
     */
    unsigned int initCount;

    /**
     * The version number that the vendor returned from eglInitialize.
     */
    EGLint major;
    EGLint minor;

    /**
     * The value of the EGL_TRACK_REFERENCES_KHR flag.
     */
    EGLBoolean trackReferences;

    /**
     * The value of the EGL_PRIVATE_DISPLAY_EXT.
     */
    EGLBoolean privateDisplay;

    /**
     * If this is EGL_TRUE, then this display has been marked for deletion.
     */
    EGLBoolean deleted;

    UT_hash_handle hh;
} __EGLdisplayInfo;

/**
 * A hashtable that maps EGLDisplay handles to __EGLdisplayInfo structs.
 */
extern __EGLdisplayInfo *__eglDisplayInfoHash;

/**
 * A lock to protect access to __eglDisplayInfoHash.
 */
extern glvnd_rwlock_t __eglDisplayInfoHashLock;

void __eglThreadInitialize(void);

/*!
 * Initializes the mapping functions.
 */
void __eglMappingInit(void);

/*!
 * This handles freeing all mapping state during library teardown
 * or resetting locks on fork recovery.
 */
void __eglMappingTeardown(EGLBoolean doReset);

/*!
 * Allocates and initializes a __EGLdisplayInfo struct.
 *
 * The caller must fill in the EGLDisplay handle and the vendor.
 */
__EGLdisplayInfo *__eglAllocDisplayInfo(void);

/*!
 * Frees a __EGLdisplayInfo struct.
 */
void __eglFreeDisplayInfo(__EGLdisplayInfo *dpyInfo);

__EGLvendorInfo *__eglGetVendorFromDisplay(EGLDisplay dpy);

/*!
 * Checks if a display should be delted, and if so, frees it.
 *
 * The caller must be holding __eglDisplayInfoHashLock before calling this.
 */
void __eglCheckDeleteDisplay(__EGLdisplayInfo *dpyInfo);

/*!
 * Looks up a dispatch function.
 *
 * procName can be an EGL or OpenGL function.
 */
__eglMustCastToProperFunctionPointerType __eglGetEGLDispatchAddress(const char *procName);

__eglMustCastToProperFunctionPointerType __eglFetchDispatchEntry(__EGLvendorInfo *vendor, int index);

/**
 * Adds an EGLDeviceEXT handle to libglvnd's mapping.
 */
EGLBoolean __eglAddDevice(EGLDeviceEXT dev, __EGLvendorInfo *vendor);

__EGLvendorInfo *__eglGetVendorFromDevice(EGLDeviceEXT dev);

void __eglSetError(EGLint errorCode);

EGLBoolean __eglSetLastVendor(__EGLvendorInfo *vendor);

/*!
 * This is called at the beginning of every EGL function.
 */
void __eglEntrypointCommon(void);

#endif /* __LIB_EGL_MAPPING_H */
