/*
 * Copyright (c) 2022, NVIDIA CORPORATION.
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <unistd.h>
#include <semaphore.h>
#include <assert.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>

#include "dummy/EGL_dummy.h"

void check_init_count(int line, EGLDisplay dpy, int initializeCount, int terminateCount)
{
    DummyEGLDisplay *disp = (DummyEGLDisplay *) dpy;

    if (disp->initializeCount != initializeCount)
    {
        printf("ERROR: initializeCount is wrong at line %d: Expected %d, got %d\n",
                line, initializeCount, disp->initializeCount);
        exit(2);
    }

    if (disp->terminateCount != terminateCount)
    {
        printf("ERROR: terminateCount is wrong at line %d: Expected %d, got %d\n",
                line, terminateCount, disp->terminateCount);
        exit(2);
    }
}

void run_test(EGLDisplay dpy, EGLBoolean trackReferences)
{
    EGLint major, minor;

    check_init_count(__LINE__, dpy, 0, 0);

    if (!eglInitialize(dpy, &major, &minor)) {
        printf("ERROR: First eglInitialize failed\n");
        exit(2);
    }
    check_init_count(__LINE__, dpy, 1, 0);

    if (!eglInitialize(dpy, &major, &minor)) {
        printf("ERROR: Second eglInitialize failed\n");
        exit(2);
    }
    // Libglvnd is supposed to keep track of the init count internally, so it
    // shouldn't call the vendor's eglInitialize on an already-initialized
    // display.
    check_init_count(__LINE__, dpy, 1, 0);

    if (!eglTerminate(dpy)) {
        printf("ERROR: First eglTerminate failed\n");
        exit(2);
    }
    if (trackReferences) {
        // If EGL_TRACK_REFERENCES_KHR is set, then the display is still
        // initialized, so libglvnd shouldn't have called the vendor's
        // eglTerminate yet.
        check_init_count(__LINE__, dpy, 1, 0);
    } else {
        check_init_count(__LINE__, dpy, 1, 1);
    }

    if (!eglTerminate(dpy)) {
        printf("ERROR: Second eglTerminate failed\n");
        exit(2);
    }
    check_init_count(__LINE__, dpy, 1, 1);

    if (!eglTerminate(dpy)) {
        printf("ERROR: Third eglTerminate failed\n");
        exit(2);
    }
    check_init_count(__LINE__, dpy, 1, 1);
}

int main(int argc, char **argv)
{
    EGLAttrib attribs[] = { EGL_TRACK_REFERENCES_KHR, EGL_FALSE, EGL_NONE };
    EGLDisplay trackDpy;
    EGLDisplay noTrackDpy;

    attribs[1] = EGL_FALSE;
    noTrackDpy = eglGetPlatformDisplay(EGL_DUMMY_PLATFORM, DUMMY_VENDOR_NAME_0, attribs);
    if (noTrackDpy == EGL_NO_DISPLAY) {
        printf("eglGetPlatformDisplay(EGL_TRACK_REFERENCES_KHR -> EGL_FALSE) failed\n");
        return 2;
    }

    attribs[1] = EGL_TRUE;
    trackDpy = eglGetPlatformDisplay(EGL_DUMMY_PLATFORM, DUMMY_VENDOR_NAME_0, attribs);
    if (trackDpy == EGL_NO_DISPLAY) {
        printf("eglGetPlatformDisplay(EGL_TRACK_REFERENCES_KHR -> EGL_TRUE) failed\n");
        return 2;
    }

    if (trackDpy == noTrackDpy) {
        printf("Got the same EGLDisplay for both EGL_TRACK_REFERENCES_KHR values\n");
        return 2;
    }

    printf("Testing with EGL_TRACK_REFERENCES_KHR -> EGL_FALSE\n");
    run_test(noTrackDpy, EGL_FALSE);

    printf("Testing with EGL_TRACK_REFERENCES_KHR -> EGL_TRUE\n");
    run_test(trackDpy, EGL_TRUE);

    return 0;
}

