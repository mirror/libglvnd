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

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>

#include "profileLayer.h"
#include "utils_misc.h"

static VkBool32 CheckExtensions(InstanceLayerData *layer, VkPhysicalDevice dev)
{
    VkPhysicalDeviceProperties props;
    VkExtensionProperties *extensions;
    VkBool32 foundExtension = VK_FALSE;
    uint32_t count = 0;
    uint32_t i;

    // Make sure that the device supports Vulkan 1.1 so that we can use
    // vkGetPhysicalDeviceProperties2. Vulkan 1.1 also promotes
    // VkPhysicalDeviceIDProperties to core, so we don't have to separately
    // check for it.
    layer->fpGetPhysicalDeviceProperties(dev, &props);
    if (VK_VERSION_MAJOR(props.apiVersion) != 1 || VK_VERSION_MINOR(props.apiVersion) < 1) {
        return VK_FALSE;
    }
    if (VK_VERSION_MINOR(props.apiVersion) >= 2) {
        // With Vulkan 1.2 or later, VkPhysicalDeviceIDProperties and
        // VkPhysicalDeviceDriverProperties are promoted to core.
        return VK_TRUE;
    }

    if (layer->fpEnumerateDeviceExtensionProperties(dev, NULL, &count, NULL) != VK_SUCCESS) {
        return VK_FALSE;
    }
    if (count == 0) {
        return VK_FALSE;
    }

    extensions = malloc(count * sizeof(VkExtensionProperties));
    if (extensions == NULL) {
        return VK_FALSE;
    }

    if (layer->fpEnumerateDeviceExtensionProperties(dev, NULL, &count, extensions) != VK_SUCCESS) {
        free(extensions);
        return VK_FALSE;
    }

    // Check for VK_KHR_driver_properties
    for (i=0; i<count; i++) {
        if (strcmp(extensions[i].extensionName, VK_KHR_DRIVER_PROPERTIES_EXTENSION_NAME) == 0) {
            foundExtension = VK_TRUE;
            break;
        }
    }
    if (!foundExtension) {
        free(extensions);
        return VK_FALSE;
    }

    free(extensions);
    return VK_TRUE;
}

typedef struct {
    VkPhysicalDevice dev;
    VkBool32 extensionsSupported;
    VkPhysicalDeviceProperties2 props;
    VkPhysicalDeviceIDPropertiesKHR deviceIDProps;
    VkPhysicalDeviceDriverPropertiesKHR driverProps;
} DeviceInfo;

static VkBool32 DeviceMatchesProfile(const DeviceInfo *dev, const char *vendor, const uint8_t *uuid)
{
    const char *deviceVendor = NULL;

    if (!dev->extensionsSupported) {
        return VK_FALSE;
    }

    if (vendor == NULL || uuid == NULL) {
        return VK_FALSE;
    }

    // Convert the VkDriverId to a name that would be in the app profile
    switch (dev->driverProps.driverID) {
        case VK_DRIVER_ID_NVIDIA_PROPRIETARY:
            deviceVendor = "nvidia";
            break;
        case VK_DRIVER_ID_MESA_RADV:
        case VK_DRIVER_ID_INTEL_OPEN_SOURCE_MESA:
            deviceVendor = "mesa";
            break;
        // TODO: Add strings for the other VkDriverId values
        default:
            deviceVendor = NULL;
            break;
    }
    if (deviceVendor == NULL) {
        return VK_FALSE;
    }
    if (strcmp(vendor, deviceVendor) != 0) {
        return VK_FALSE;
    }

    // Check the device UUID
    if (memcmp(dev->deviceIDProps.deviceUUID, uuid, VK_UUID_SIZE) != 0) {
        return VK_FALSE;
    }

    return VK_TRUE;
}

VKAPI_ATTR VkResult VKAPI_CALL vk_profileEnumeratePhysicalDevices(
    VkInstance                                  instance,
    uint32_t*                                   pPhysicalDeviceCount,
    VkPhysicalDevice*                           pPhysicalDevices)
{
    InstanceLayerData *layer = (InstanceLayerData *) GetInstanceLayerData(instance);
    VkPhysicalDevice *devices;
    DeviceInfo *info;
    uint32_t count = 0;
    uint32_t outIndex = 0;
    uint32_t i, j;
    int profileDevCount;
    const char **deviceVendors;
    const uint8_t **deviceUUIDs;
    uintptr_t shouldFilter = 0;
    VkResult result;

    /*
     * This layer works by sorting the VkPhysicalDevice list so that the
     * devices listed in the profile (if any) show up first in the list. That
     * should be sufficient for any application that just grabs the first
     * usable device that it finds.
     *
     * Another option would be to filter the list so that an application only
     * sees the selected devices, or to intercept WSI functions so that only
     * the selected device supports a particular window system.
     *
     * On the application side, a new Vulkan extension could allow an
     * application to just query a preferred device.
     */

    if (layer->profile == NULL) {
        return layer->fpEnumeratePhysicalDevices(instance, pPhysicalDeviceCount, pPhysicalDevices);
    }

    profileDevCount = glvndProfileGetAttribute(layer->profile,
            GLVND_PROFILE_ATTRIB_OFFLOAD_DEVICE_UUID, 0, NULL, NULL);
    if (profileDevCount <= 0) {
        return layer->fpEnumeratePhysicalDevices(instance, pPhysicalDeviceCount, pPhysicalDevices);
    }
    deviceVendors = alloca(profileDevCount * sizeof(const char *));
    deviceUUIDs = alloca(profileDevCount * sizeof(const uint8_t *));

    if (glvndProfileGetAttribute(layer->profile, GLVND_PROFILE_ATTRIB_OFFLOAD_VENDOR_NAME,
            profileDevCount, NULL, (uintptr_t *) deviceVendors) != profileDevCount) {
        return layer->fpEnumeratePhysicalDevices(instance, pPhysicalDeviceCount, pPhysicalDevices);
    }
    if (glvndProfileGetAttribute(layer->profile, GLVND_PROFILE_ATTRIB_OFFLOAD_DEVICE_UUID,
            profileDevCount, NULL, (uintptr_t *) deviceUUIDs) != profileDevCount) {
        return layer->fpEnumeratePhysicalDevices(instance, pPhysicalDeviceCount, pPhysicalDevices);
    }

    if (glvndProfileGetAttribute(layer->profile, GLVND_PROFILE_ATTRIB_FILTER_DEVICES, 1, NULL, &shouldFilter) <= 0) {
        shouldFilter = 0;
    }

    result = layer->fpEnumeratePhysicalDevices(instance, &count, NULL);
    if (result != VK_SUCCESS) {
        return result;
    }
    if (count == 0) {
        *pPhysicalDeviceCount = 0;
        return VK_SUCCESS;
    }

    devices = malloc(count * sizeof(VkPhysicalDevice));
    info = malloc(count * sizeof(DeviceInfo));
    if (devices == NULL || info == NULL) {
        free(devices);
        free(info);
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }

    result = layer->fpEnumeratePhysicalDevices(instance, &count, devices);
    if (result != VK_SUCCESS) {
        free(devices);
        free(info);
        return result;
    }

    for (i=0; i<count; i++) {
        DeviceInfo *dev = &info[i];
        dev->dev = devices[i];
        dev->extensionsSupported = CheckExtensions(layer, devices[i]);
        if (dev->extensionsSupported)
        {
            dev->props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
            dev->props.pNext = &dev->deviceIDProps;
            dev->deviceIDProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES;
            dev->deviceIDProps.pNext = &dev->driverProps;
            dev->driverProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
            dev->driverProps.pNext = NULL;

            layer->fpGetPhysicalDeviceProperties2(devices[i], &dev->props);
        }
    }

    // Look through each device ID from the profile and try to find a matching
    // VkPhysicalDevice.
    for (i=0; i<profileDevCount; i++) {
        for (j=0; j<count; j++) {
            if (info[j].dev != NULL && DeviceMatchesProfile(&info[j], deviceVendors[i], deviceUUIDs[i])) {
                // We found a match. Add it to the device list, and then set
                // info.dev to NULL so that we know we already added it.
                devices[outIndex++] = info[j].dev;
                info[j].dev = NULL;
                break;
            }
        }
    }

    // Now go through the device list and add the remaining devices. If the
    // profile says to filter out and only return the profile's devices, then
    // we skip this step.
    if (!shouldFilter || outIndex == 0) {
        for (i=0; i<count; i++) {
            if (info[i].dev != NULL) {
                devices[outIndex++] = info[i].dev;
            }
        }
    }

    if (pPhysicalDevices != NULL) {
        if (outIndex > *pPhysicalDeviceCount) {
            outIndex = *pPhysicalDeviceCount;
            result = VK_INCOMPLETE;
        } else {
            *pPhysicalDeviceCount = outIndex;
            result = VK_SUCCESS;
        }
        memcpy(pPhysicalDevices, devices, outIndex * sizeof(VkPhysicalDevice));
    } else {
        *pPhysicalDeviceCount = outIndex;
        result = VK_SUCCESS;
    }
    free(devices);
    free(info);
    return result;
}
