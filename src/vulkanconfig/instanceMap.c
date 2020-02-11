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

#include <pthread.h>
#include <vulkan/vk_layer.h>
#include <vulkan/vk_layer_dispatch_table.h>
#include <assert.h>

static pthread_mutex_t instanceMapLock = PTHREAD_MUTEX_INITIALIZER;
static InstanceLayerData *instanceMap = NULL;

static void *GetInstanceKey(VkInstance instance)
{
    VkLayerDispatchTable *dispatchTable = *(VkLayerDispatchTable **)instance;
    return dispatchTable;
}

InstanceLayerData *GetInstanceLayerData(VkInstance instance)
{
    void *key = GetInstanceKey(instance);
    InstanceLayerData *layer = NULL;

    pthread_mutex_lock(&instanceMapLock);;
    HASH_FIND_PTR(instanceMap, &key, layer);
    pthread_mutex_unlock(&instanceMapLock);
    return layer;
}

void AddInstanceLayerData(VkInstance instance, InstanceLayerData *layerData)
{
    assert (GetInstanceLayerData(instance) == NULL);

    pthread_mutex_lock(&instanceMapLock);;
    layerData->key = GetInstanceKey(instance);
    HASH_ADD_PTR(instanceMap, key, layerData);
    pthread_mutex_unlock(&instanceMapLock);
}

InstanceLayerData *RemoveInstanceLayerData(VkInstance instance)
{
    void *key = GetInstanceKey(instance);
    InstanceLayerData *layer = NULL;

    pthread_mutex_lock(&instanceMapLock);;
    HASH_FIND_PTR(instanceMap, &key, layer);
    if (layer != NULL) {
        HASH_DEL(instanceMap, layer);
    }
    pthread_mutex_unlock(&instanceMapLock);
    return layer;
}

