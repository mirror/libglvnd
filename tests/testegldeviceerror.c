/*
 * Copyright (c) 2016, NVIDIA CORPORATION.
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

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dummy/EGL_dummy.h"
#include "egl_test_utils.h"

#define DUMMY_ERROR 0x10000

int test_partial_failure_count(EGLint failIndex, EGLint vendorNum)
{
    EGLint expectedNum;
    EGLint num = -1;
    EGLint error;

    printf("Testing partial failure in eglQueryDevicesEXT(count)\n");
    printf("    Vendor index: %d\n", failIndex);
    printf("    Device count: %d\n", vendorNum);

    dummyFuncs[failIndex].ForceQueryDevicesError(vendorNum, DUMMY_EGL_DEVICE_COUNT, DUMMY_ERROR);

    if (!ptr_eglQueryDevicesEXT(0, NULL, &num)) {
        printf("eglQueryDevicesEXT(count) failed with error 0x%04x, but should have succeeded\n", eglGetError());
        return 1;
    }

    error = eglGetError();
    if (error != EGL_SUCCESS) {
        printf("eglQueryDevicesEXT(count) returned error 0x%04x, expected EGL_SUCCESS (0x%04x)\n",
                error, EGL_SUCCESS);
        return 1;
    }

    if (vendorNum <= 0) {
        expectedNum = (DUMMY_VENDOR_COUNT - 1) * DUMMY_EGL_DEVICE_COUNT;
    } else {
        expectedNum = DUMMY_TOTAL_DEVICE_COUNT;
    }
    if (num != expectedNum) {
        printf("eglQueryDevicesEXT(count) returned %d devices, expected %d\n", num, expectedNum);
        return 1;
    }

    dummyFuncs[failIndex].ForceQueryDevicesError(DUMMY_EGL_DEVICE_COUNT, DUMMY_EGL_DEVICE_COUNT, EGL_SUCCESS);
    return 0;
}

int test_partial_failure_get(EGLint failIndex, EGLint vendorNum)
{
    EGLint expectedNum;
    EGLDeviceEXT devices[DUMMY_TOTAL_DEVICE_COUNT];
    EGLint num = -1;
    EGLint error;

    printf("Testing partial failure in eglQueryDevicesEXT(get)\n");
    printf("    Vendor index: %d\n", failIndex);
    printf("    Device count: %d\n", vendorNum);

    dummyFuncs[failIndex].ForceQueryDevicesError(DUMMY_EGL_DEVICE_COUNT, vendorNum, DUMMY_ERROR);

    if (!ptr_eglQueryDevicesEXT(DUMMY_TOTAL_DEVICE_COUNT, devices, &num)) {
        printf("eglQueryDevicesEXT(get) failed with error 0x%04x, but should have succeeded\n", eglGetError());
        return 1;
    }

    error = eglGetError();
    if (error != EGL_SUCCESS) {
        printf("eglQueryDevicesEXT(get) returned error 0x%04x, expected EGL_SUCCESS (0x%04x)\n",
                error, EGL_SUCCESS);
        return 1;
    }

    if (vendorNum <= 0) {
        expectedNum = (DUMMY_VENDOR_COUNT - 1) * DUMMY_EGL_DEVICE_COUNT;
    } else {
        expectedNum = DUMMY_TOTAL_DEVICE_COUNT;
    }
    if (num != expectedNum) {
        printf("eglQueryDevicesEXT(get) returned %d devices, expected %d\n", num, expectedNum);
        return 1;
    }

    dummyFuncs[failIndex].ForceQueryDevicesError(DUMMY_EGL_DEVICE_COUNT, DUMMY_EGL_DEVICE_COUNT, EGL_SUCCESS);
    return 0;
}

/**
 * Tests handling when every vendor's eglQueryDevicesEXT fails when getting the
 * number of devices.
 */
int test_full_failure_count(EGLint vendorNum)
{
    const EGLint expectedError = vendorNum < 0 ? DUMMY_ERROR : EGL_BAD_ALLOC;
    EGLint num = -1;
    EGLint error;
    int i;

    printf("Testing full failure in count, vendorNum=%d\n", vendorNum);

    for (i=0; i<DUMMY_VENDOR_COUNT; i++) {
        dummyFuncs[i].ForceQueryDevicesError(vendorNum, DUMMY_EGL_DEVICE_COUNT, DUMMY_ERROR);
    }

    if (ptr_eglQueryDevicesEXT(0, NULL, &num)) {
        printf("eglQueryDevicesEXT(count) succeeded, but should have failed\n");
        return 1;
    }

    error = eglGetError();
    if (error != expectedError) {
        printf("eglQueryDevicesEXT(count) returned error 0x%04x, expected 0x%04x\n",
                error, expectedError);
        return 1;
    }

    for (i=0; i<DUMMY_VENDOR_COUNT; i++) {
        dummyFuncs[i].ForceQueryDevicesError(DUMMY_EGL_DEVICE_COUNT, DUMMY_EGL_DEVICE_COUNT, EGL_SUCCESS);
    }
    return 0;
}

/**
 * Tests handling when every vendor's eglQueryDevicesEXT succeeds when getting the
 * number of devices, but fails when getting the EGLDeviceEXT handles.
 */
int test_full_failure_get(EGLint vendorNum)
{
    EGLDeviceEXT devices[DUMMY_TOTAL_DEVICE_COUNT];
    const EGLint expectedError = vendorNum < 0 ? DUMMY_ERROR : EGL_BAD_ALLOC;
    EGLint num = -1;
    EGLint error;
    int i;

    printf("Testing full failure in get, vendorNum=%d\n", vendorNum);

    /*
     * First, arrange for the vendor's eglQueryDevicesEXT to succeed when
     * returning the number of devices, but to fail when returning the
     * EGLDeviceEXT handles themselves.
     *
     * When we call eglQueryDevices with (devices == NULL), that should
     * succeed, because libglvnd should only query the counts from the
     * vendor libraries.
     */

    for (i=0; i<DUMMY_VENDOR_COUNT; i++) {
        dummyFuncs[i].ForceQueryDevicesError(DUMMY_EGL_DEVICE_COUNT, vendorNum, DUMMY_ERROR);
    }

    if (!ptr_eglQueryDevicesEXT(0, NULL, &num)) {
        printf("eglQueryDevicesEXT(count) failed with error 0x%04x, but should have succeeded\n", eglGetError());
        return 1;
    }

    error = eglGetError();
    if (error != EGL_SUCCESS) {
        printf("eglQueryDevicesEXT(count) returned error 0x%04x, expected EGL_SUCCESS (0x%04x)\n",
                error, EGL_SUCCESS);
        return 1;
    }

    if (num != DUMMY_TOTAL_DEVICE_COUNT) {
        printf("eglQueryDevicesEXT(count) returned %d devices, expected %d\n", num, DUMMY_TOTAL_DEVICE_COUNT);
        return 1;
    }

    /*
     * Now when we try to get the actual EGLDeviceEXT handles, libglvnd should fail.
     */

    if (ptr_eglQueryDevicesEXT(DUMMY_TOTAL_DEVICE_COUNT, devices, &num)) {
        printf("eglQueryDevicesEXT(get) succeeded, but should have failed\n");
        return 1;
    }

    error = eglGetError();
    if (error != expectedError) {
        printf("eglQueryDevicesEXT(get) returned error 0x%04x, expected 0x%04x\n",
                error, expectedError);
        return 1;
    }

    for (i=0; i<DUMMY_VENDOR_COUNT; i++) {
        dummyFuncs[i].ForceQueryDevicesError(DUMMY_EGL_DEVICE_COUNT, DUMMY_EGL_DEVICE_COUNT, EGL_SUCCESS);
    }
    return 0;
}

int main(int argc, char **argv)
{
    EGLint i;

    loadEGLExtensions();
    loadDummyVendorExtensions();

    for (i=0; i<DUMMY_VENDOR_COUNT; i++) {
        printf("Testing vendor index %d\n", i);

        if (test_partial_failure_count(i, 0) != 0) {
            return 1;
        }
        if (test_partial_failure_count(i, -1) != 0) {
            return 1;
        }

        if (test_partial_failure_get(i, 0) != 0) {
            return 1;
        }
        if (test_partial_failure_get(i, -1) != 0) {
            return 1;
        }
    }

    if (test_full_failure_count(0)) {
        return 1;
    }
    if (test_full_failure_count(-1)) {
        return 1;
    }

    if (test_full_failure_get(0)) {
        return 1;
    }
    if (test_full_failure_get(-1)) {
        return 1;
    }

    return 0;
}
