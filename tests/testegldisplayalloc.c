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
#include <pthread.h>
#include <semaphore.h>
#include <assert.h>

#include <EGL/egl.h>
#include <EGL/eglext.h>

#include "dummy/EGL_dummy.h"
#include "egl_test_utils.h"

static EGLBoolean is_display_valid(EGLDisplay dpy)
{
    const char *ret = ptr_eglTestDispatchDisplay(dpy, DUMMY_COMMAND_GET_VENDOR_NAME, 0);
    if (ret != NULL) {
        assert(strcmp(ret, ((DummyEGLDisplay *) dpy)->vendorName) == 0);
        return EGL_TRUE;
    } else {
        EGLint error = eglGetError();
        if (error != EGL_BAD_DISPLAY) {
            printf("Wrong error code 0x%04x, expected 0x%04x (EGL_BAD_DISPLAY)\n",
                    error, EGL_BAD_DISPLAY);
            exit(2);
        }
        return EGL_FALSE;
    }
}

static void check_display_valid(int line, EGLDisplay dpy, EGLBoolean expected_valid)
{
    EGLBoolean valid = is_display_valid(dpy);
    if (valid != expected_valid) {
        printf("check_display_valid failed at line %d: Expected %d, got %d\n",
                line, (int) expected_valid, (int) valid);
        exit(2);
    }
}

static EGLDisplay create_display(void)
{
    static const EGLAttrib ATTRIBS[] =
    {
        EGL_PRIVATE_DISPLAY_EXT, EGL_TRUE,
        EGL_NONE
    };
    EGLDisplay dpy = eglGetPlatformDisplay(EGL_DUMMY_PLATFORM, NULL, ATTRIBS);
    if (dpy == EGL_NO_DISPLAY) {
        printf("eglGetPlatformDisplay failed\n");
        exit(2);
    }

    check_display_valid(__LINE__, dpy, EGL_TRUE);
    return dpy;
}

static void test_without_init(void)
{
    EGLDisplay dpy;

    printf("Testing without eglInitialize\n");

    dpy = create_display();

    if (!ptr_eglDestroyDisplayEXT(dpy)) {
        printf("eglDestroyDisplayEXT failed\n");
        exit(2);
    }

    check_display_valid(__LINE__, dpy, EGL_FALSE);
}

static void test_initialize_terminate(void)
{
    EGLDisplay dpy;

    printf("Testing with eglInitialize and eglTerminate\n");

    dpy = create_display();

    if (!eglInitialize(dpy, NULL, NULL)) {
        printf("eglInitialize failed\n");
        exit(2);
    }

    if (!ptr_eglDestroyDisplayEXT(dpy)) {
        printf("eglDestroyDisplayEXT failed\n");
        exit(2);
    }

    // The EGLDisplay is still initialized, so libglvnd should still keep track
    // of it.
    check_display_valid(__LINE__, dpy, EGL_TRUE);

    if (!eglTerminate(dpy)) {
        printf("eglTerminate failed\n");
        exit(2);
    }

    // After eglTerminate, libglvnd should remove the EGLDisplay.
    check_display_valid(__LINE__, dpy, EGL_FALSE);
}

static void test_current_context(EGLBoolean useReleaseThread)
{
    EGLDisplay dpy;
    EGLContext ctx;

    printf("Testing with current context, useReleaseThread=%d\n", (int) useReleaseThread);

    dpy = create_display();

    if (!eglInitialize(dpy, NULL, NULL)) {
        printf("eglInitialize failed\n");
        exit(2);
    }

    if (!ptr_eglDestroyDisplayEXT(dpy)) {
        printf("eglDestroyDisplayEXT failed\n");
        exit(2);
    }
    check_display_valid(__LINE__, dpy, EGL_TRUE);

    ctx = eglCreateContext(dpy, NULL, EGL_NO_CONTEXT, NULL);
    if (ctx == NULL) {
        printf("eglCreateContext failed\n");
        exit(2);
    }

    if (!eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
        printf("eglMakeCurrent failed\n");
        exit(2);
    }
    check_display_valid(__LINE__, dpy, EGL_TRUE);

    if (!eglTerminate(dpy)) {
        printf("eglTerminate failed\n");
        exit(2);
    }

    // We called eglTerminate, but there's still a current context, so the
    // display should still be valid.
    check_display_valid(__LINE__, dpy, EGL_TRUE);

    if (useReleaseThread) {
        if (!eglReleaseThread()) {
            printf("eglReleaseThread failed\n");
            exit(2);
        }
    } else {
        if (!eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) {
            printf("eglMakeCurrent(NULL) failed\n");
            exit(2);
        }
    }
    check_display_valid(__LINE__, dpy, EGL_FALSE);
}

typedef struct
{
    EGLDisplay dpy;
    EGLContext ctx;
    EGLBoolean useReleaseThread;

    sem_t worker_sem;
    sem_t main_sem;
} WorkerThreadParam;

void *test_thread_terminate_worker(void *ptr)
{
    WorkerThreadParam *param = ptr;

    if (!eglMakeCurrent(param->dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, param->ctx)) {
        printf("eglMakeCurrent failed\n");
        exit(2);
    }

    // Notify the main thread that the eglMakeCurrent call is finished.
    sem_post(&param->main_sem);
    sem_wait(&param->worker_sem);

    if (param->useReleaseThread) {
        printf("Calling eglReleaseThread\n");
        if (!eglReleaseThread()) {
            printf("eglReleaseThread failed\n");
            exit(2);
        }
        sem_post(&param->main_sem);
        sem_wait(&param->worker_sem);
    }

    printf("Worker thread terminating\n");
    return NULL;
}

void test_thread_terminate(EGLBoolean useReleaseThread)
{
    WorkerThreadParam param;
    pthread_t thread;

    printf("Testing thread termination\n");

    param.dpy = create_display();
    param.useReleaseThread = useReleaseThread;
    sem_init(&param.worker_sem, 0, 0);
    sem_init(&param.main_sem, 0, 0);

    if (!eglInitialize(param.dpy, NULL, NULL)) {
        printf("eglInitialize failed\n");
        exit(2);
    }

    param.ctx = eglCreateContext(param.dpy, NULL, EGL_NO_CONTEXT, NULL);
    if (param.ctx == NULL) {
        printf("eglCreateContext failed\n");
        exit(2);
    }

    pthread_create(&thread, NULL, test_thread_terminate_worker, &param);

    // Wait for the worker to finish calling eglMakeCurrent.
    sem_wait(&param.main_sem);

    if (!ptr_eglDestroyDisplayEXT(param.dpy)) {
        printf("eglDestroyDisplayEXT failed\n");
        exit(2);
    }
    check_display_valid(__LINE__, param.dpy, EGL_TRUE);

    if (!eglTerminate(param.dpy)) {
        printf("eglTerminate failed\n");
        exit(2);
    }
    // The display is terminated, but there's still a current context in the
    // worker thread.
    check_display_valid(__LINE__, param.dpy, EGL_TRUE);

    if (useReleaseThread) {
        // Let the worker thread continue, and wait for it to finish calling
        // eglReleaseThread.
        sem_post(&param.worker_sem);
        sem_wait(&param.main_sem);

        check_display_valid(__LINE__, param.dpy, EGL_FALSE);
    }

    sem_post(&param.worker_sem);
    pthread_join(thread, NULL);

    check_display_valid(__LINE__, param.dpy, EGL_FALSE);
}

int main(int argc, char **argv)
{
    loadEGLExtensions();

    test_without_init();
    test_initialize_terminate();
    test_current_context(EGL_FALSE);
    test_current_context(EGL_TRUE);
    test_thread_terminate(EGL_TRUE);
    test_thread_terminate(EGL_FALSE);

    return 0;
}
