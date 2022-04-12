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

if ENABLE_APP_PROFILE

lib_LTLIBRARIES = libGlvndAppProfile.la

# Warning settings
# Include paths
libGlvndAppProfile_la_CFLAGS = -I$(top_srcdir)/include
libGlvndAppProfile_la_CFLAGS += -I$(top_srcdir)/src/util
libGlvndAppProfile_la_CFLAGS += \
	-DSYSCONFDIR=\"@sysconfdir@\" \
	-DDATADIR=\"@datadir@\"

# Required libraries
libGlvndAppProfile_la_LIBADD = $(top_builddir)/src/util/libutils_misc.la

libGlvndAppProfile_la_LDFLAGS = -shared -Wl,-Bsymbolic -version-info 0 $(LINKER_FLAG_NO_UNDEFINED)

libGlvndAppProfile_la_SOURCES = \
	app_profile.c \
	app_profile_config.c \
	toml.c \
	toml.h \
	app_profile.h \
	app_profile_internal.h

else # ENABLE_APP_PROFILE

noinst_LTLIBRARIES = libGlvndAppProfile.la
libGlvndAppProfile_la_SOURCES = \
	app_profile_stub.c \
	app_profile_internal.h

endif # ENABLE_APP_PROFILE
