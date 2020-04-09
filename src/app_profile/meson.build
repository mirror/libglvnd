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

if get_option('app-profile')

  libAppProfile = shared_library(
    'GlvndAppProfile',
    [
      'app_profile.c',
      'app_profile_config.c',
      'toml.c',
    ],
    c_args : [
      '-DSYSCONFDIR="@0@"'.format(join_paths(get_option('prefix'), get_option('sysconfdir'))),
      '-DDATADIR="@0@"'.format(join_paths(get_option('prefix'), get_option('datadir'))),
    ],
    include_directories : [ inc_include ],
    link_args : '-Wl,-Bsymbolic',
    dependencies : [
      idep_utils_misc,
    ],
    version : '0.0.0',
    install : true,
    gnu_symbol_visibility : 'hidden',
  )

else

  libAppProfile = static_library(
    'GlvndAppProfile',
    [ 'app_profile_stub.c' ],
    include_directories : [ inc_include ],
    gnu_symbol_visibility : 'hidden',
  )

endif

idep_AppProfile = declare_dependency(
  link_with : libAppProfile,
  include_directories : include_directories('.'),
)

