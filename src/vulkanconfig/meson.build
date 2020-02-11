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

libVkAppProfile = shared_library(
  'VkAppProfile',
  [
    'profileLayer.c',
    'instanceMap.c',
    'physDevice.c',
  ],
  include_directories : [
    inc_include,
    inc_uthash,
  ],
  link_args : '-Wl,-Bsymbolic',
  dependencies : [
    dep_threads,
    idep_utils_misc,
    idep_AppProfile,
  ],
  version : '0',
  install : true,
  gnu_symbol_visibility : 'hidden',
)

install_data(['glvnd_device_config.json'],
  install_dir : join_paths(get_option('prefix'),
      get_option('datadir'),
      'vulkan/implicit_layer.d')
)
