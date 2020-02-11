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

#include "profileLayer.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <vulkan/vk_layer.h>
#include <vulkan/vk_layer_dispatch_table.h>
#include <assert.h>

static InstanceLayerData *InitLayerData(void)
{
    InstanceLayerData *layer;

    layer = calloc(1, sizeof(InstanceLayerData));
    if (layer == NULL) {
        return NULL;
    }

    return layer;
}

static void FreeLayerData(InstanceLayerData *layer)
{
    if (layer != NULL) {
        free(layer);
    }
}

static VkResult VKAPI_CALL vk_profileCreateInstance(
    const VkInstanceCreateInfo*                 pCreateInfo,
    const VkAllocationCallbacks*                pAllocator,
    VkInstance*                                 pInstance)
{
    PFN_vkGetInstanceProcAddr fpGetInstanceProcAddr = NULL;
    PFN_vkCreateInstance fpCreateInstance = NULL;
    const VkLayerInstanceCreateInfo * chainInfo;
    InstanceLayerData *layerData;
    VkResult result;

    // Find the next vkCreateInstance down the chain.
    chainInfo = (const VkLayerInstanceCreateInfo *)pCreateInfo->pNext;
    while (chainInfo) {
        if (chainInfo->sType == VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO &&
            chainInfo->function == VK_LAYER_LINK_INFO) {

            fpGetInstanceProcAddr = chainInfo->u.pLayerInfo->pfnNextGetInstanceProcAddr;
            fpCreateInstance = (PFN_vkCreateInstance)fpGetInstanceProcAddr(NULL, "vkCreateInstance");
            break;
        }
        chainInfo = (const VkLayerInstanceCreateInfo *)chainInfo->pNext;
    }
    if (fpCreateInstance == NULL) {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    layerData = InitLayerData();
    if (layerData == NULL) {
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    ((VkLayerInstanceCreateInfo *) chainInfo)->u.pLayerInfo = chainInfo->u.pLayerInfo->pNext;
    result = fpCreateInstance(pCreateInfo, pAllocator, pInstance);
    if (result != VK_SUCCESS) {
        FreeLayerData(layerData);
        return result;
    }
    layerData->instance = *pInstance;

    // Use the chained GetInstanceProcAddr.
    layerData->fpGetInstanceProcAddr = fpGetInstanceProcAddr;
    layerData->fpDestroyInstance = (PFN_vkDestroyInstance)fpGetInstanceProcAddr(*pInstance, "vkDestroyInstance");
    layerData->fpEnumeratePhysicalDevices = (PFN_vkEnumeratePhysicalDevices)fpGetInstanceProcAddr(*pInstance, "vkEnumeratePhysicalDevices");
    layerData->fpEnumerateDeviceExtensionProperties = (PFN_vkEnumerateDeviceExtensionProperties)fpGetInstanceProcAddr(*pInstance, "vkEnumerateDeviceExtensionProperties");
    layerData->fpGetPhysicalDeviceProperties = (PFN_vkGetPhysicalDeviceProperties)fpGetInstanceProcAddr(*pInstance, "vkGetPhysicalDeviceProperties");

    /*
     * We can't rely on the app enabling VK_KHR_get_physical_device_properties2,
     * and a layer can't (currently) add an extension to an instance,
     * so instead we just rely on having vkGetPhysicalDeviceProperties2
     * as a core function.
     *
     * Ideally, we should check the API version here, but apparently a layer
     * can't look up vkEnumerateInstanceVersion.
     */
    layerData->fpGetPhysicalDeviceProperties2 = (PFN_vkGetPhysicalDeviceProperties2)fpGetInstanceProcAddr(*pInstance, "vkGetPhysicalDeviceProperties2");
    layerData->fpEnumeratePhysicalDeviceGroups = (PFN_vkEnumeratePhysicalDeviceGroups)fpGetInstanceProcAddr(*pInstance, "vkEnumeratePhysicalDeviceGroups");
    layerData->fpEnumeratePhysicalDeviceGroupsKHR = (PFN_vkEnumeratePhysicalDeviceGroups)fpGetInstanceProcAddr(*pInstance, "vkEnumeratePhysicalDeviceGroupsKHR");

    // We rely on vkGetPhysicalDeviceProperties2, so if it isn't available,
    // then don't bother loading a profile.
    if (layerData->fpGetPhysicalDeviceProperties2 != NULL) {
        static const uintptr_t PROFILE_HINTS[] = {
            GLVND_PROFILE_HINT_API_NAME, (uintptr_t) "vulkan",
            0
        };
        layerData->profile = glvndProfileLoad(PROFILE_HINTS);
        if (layerData->profile != NULL) {
            if (glvndProfileGetAttribute(layerData->profile, GLVND_PROFILE_ATTRIB_OFFLOAD_DEVICE_UUID, 0, NULL, NULL) <= 0) {
                // We don't have an offload device configured, so free the
                // profile now.
                glvndProfileFree(layerData->profile);
                layerData->profile = NULL;
            }
        }
    }

    AddInstanceLayerData(*pInstance, &layerData->base);
    return VK_SUCCESS;
}

static VKAPI_ATTR void VKAPI_CALL vk_profileDestroyInstance(
    VkInstance                                  instance,
    const VkAllocationCallbacks*                pAllocator)
{
    if (instance != NULL) {
        InstanceLayerData *layerData = (InstanceLayerData *) RemoveInstanceLayerData(instance);
        layerData->fpDestroyInstance(instance, pAllocator);
        FreeLayerData(layerData);
    }
}

static VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_profileGetInstanceProcAddr(VkInstance instance, const char *pName)
{
    if (strcmp(pName, "vkCreateInstance") == 0) {
        return (PFN_vkVoidFunction) vk_profileCreateInstance;
    } else if (strcmp(pName, "vkDestroyInstance") == 0) {
        return (PFN_vkVoidFunction)vk_profileDestroyInstance;
    } else if (strcmp(pName, "vkEnumeratePhysicalDevices") == 0) {
        return (PFN_vkVoidFunction)vk_profileEnumeratePhysicalDevices;
    } else {
        InstanceLayerData *layerData = (InstanceLayerData *) GetInstanceLayerData(instance);
        return layerData->fpGetInstanceProcAddr(instance, pName);
    }
}

VK_LAYER_EXPORT VKAPI_ATTR VkResult vk_profileNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface *pVersionStruct)
{
    if (pVersionStruct->sType != LAYER_NEGOTIATE_INTERFACE_STRUCT)
    {
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    if (pVersionStruct->loaderLayerInterfaceVersion != 2)
    {
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    pVersionStruct->pfnGetInstanceProcAddr = vk_profileGetInstanceProcAddr;
    return VK_SUCCESS;
}
