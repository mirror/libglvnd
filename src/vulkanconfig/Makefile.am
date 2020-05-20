# Copyright (c) 2019, NVIDIA CORPORATION.
#
# Permission is hereby granted, free of charge, to any person obtaining a
# copy of this software and/or associated documentation files (the
# "Materials"), to deal in the Materials without restriction, including
# without limitation the rights to use, copy, modify, merge, publish,
# distribute, sublicense, and/or sell copies of the Materials, and to
# permit persons to whom the Materials are furnished to do so, subject to
# the following conditions:
#
# The above copyright notice and this permission notice shall be included
# unaltered in all copies or substantial portions of the Materials.
# Any additions, deletions, or changes to the original source files
# must be clearly indicated in accompanying documentation.
#
# THE MATERIALS ARE PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
# EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
# MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
# IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
# CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
# TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
# MATERIALS OR THE USE OR OTHER DEALINGS IN THE MATERIALS.

lib_LTLIBRARIES = libVkAppProfile.la

libVkAppProfile_la_CFLAGS =  -I$(top_srcdir)/src/util/uthash/src
libVkAppProfile_la_CFLAGS += -I$(top_srcdir)/src/util
libVkAppProfile_la_CFLAGS += -I$(top_srcdir)/include
libVkAppProfile_la_CFLAGS += -I$(top_srcdir)/src/app_profile

# Required library flags
libVkAppProfile_la_CFLAGS += $(PTHREAD_CFLAGS)
libVkAppProfile_la_CFLAGS += $(VULKAN_CFLAGS)

# Required libraries
libVkAppProfile_la_LIBADD = ../util/libutils_misc.la
libVkAppProfile_la_LIBADD += $(PTHREAD_LIBS)
libVkAppProfile_la_LIBADD += $(top_builddir)/src/app_profile/libGlvndAppProfile.la
libVkAppProfile_la_LDFLAGS = -shared -Wl,-Bsymbolic -version-info 0 $(LINKER_FLAG_NO_UNDEFINED)

libVkAppProfile_la_SOURCES =
libVkAppProfile_la_SOURCES += profileLayer.c
libVkAppProfile_la_SOURCES += profileLayer.h
libVkAppProfile_la_SOURCES += instanceMap.c
libVkAppProfile_la_SOURCES += instanceMap.h
libVkAppProfile_la_SOURCES += physDevice.c

EXTRA_DIST = \
	glvnd_device_config.json

layerjsondir = $(datadir)/vulkan/implicit_layer.d
layerjson_DATA = glvnd_device_config.json
