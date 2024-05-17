# Application Profile Format

Libglvnd will read application profiles from a set of TOML files. The parser
uses TOML version 0.5.

The specification for TOML can be found at

# Directory Structure

The parser will scan a list of well-known directories for config files. In
order, it will search:
- `$XDG_CONFIG_HOME/glvnd/profiles.d`
- `$SYSCONFDIR/glvnd/profiles.d` (usually /etc/glvnd/profiles.d)
- `$DATADIR/glvnd/profiles.d` (usually /usr/share/glvnd/profiles.d)

In each directory, it will look for files that end with the suffix `.toml`, and
it will read them in lexicographic order. The parser will ignore any file
that's unreadable or otherwise invalid.

Each file can contain a list of profiles. As soon as the parser finds a profile
that matches the current process, it will stop.

That means that earlier files will override later ones (e.g., a user's home
directory takes precedence over system-wide directories), and an earlier
profile in a file takes precedence over a later one.

# Config File Structure

Each config file must be a TOML 0.5 file. The specification for TOML can be
found at
https://github.com/toml-lang/toml/tree/v0.5.0 .

Each config file contains three top-level elements:
- [version](#version-number) specifies the version number of the file format.
- [profile](#profile-list) is an array of application profiles.
- [alias](#device-aliases) is a table of device aliases.

## Version Number

Each file must contain a `version` string, which specifies the major and minor
version number of the config format. The parser uses this to determine if it
knows how to read the file. The current version number is 1.0:

```toml
version = "1.0"
```

## Profile List

The profile list is an array, with a table for each app profile. The parser
will go through the array in order, and it will stop when it finds the first
profile that matches the current process.

The profile may contain the following elements:
- [match](#profile-matching) -- A list of rules to match the current process.
- [devices](#device-list) -- A list of devices to use for offloading.
- [alias](#device-aliases) -- A symbolic alias for a device list.
- [filter\_devices](#device-filtering-in-vulkan) -- Controls how device
  selection works in Vulkan.

### Profile Matching

Each profile must contain a `match` table. Values in this table specify
rules that must match the current process.

Each profile must have at least one rule. If a profile has multiple rules, then
all rules must match.

The parser currently supports the following rules:
- [exe](#exe-rule) matches the target of `/proc/self/exe`.
- [comm](#comm-rule) matches the command name found in `/proc/self/comm`.
- [cmdline](#cmdline-rule) matches a command-line argument from
  `/proc/self/cmdline`
- [api](#api-rule) matches the name of the rendering API in use.

#### exe Rule

The `exe` rule is used to match the path the path that `/proc/self/exe` points
to.

The value of this rule is an array of one or more glob expressions, as per
`fnmatch(3)`. If there's more than one expression, then any expression may
match.

Some examples:

-   Match only the path `/usr/bin/glxgears`.

    ```toml
    match.exe = [ "/usr/bin/glxgears" ]
    ```

-   Match the filename only. This will match `/usr/bin/glxgears` or
    `/foo/glxgears`, but not `/foo/Xglxgears`.

    ```toml
    match.exe = [ "*/glxgears" ]
    ```

-   If an application has more than one executable, you can use a single
    profile for all of them:

    ```toml
    match.exe = [ "/opt/app/main_program", "/opt/app/other_program" ]
    ```

-   For an application that runs through Wine, /proc/self/exe just points to
    the Wine binary, but you can match based on the command line:

    ```toml
    [[profile]]
    # device or alias settings...
    [[profile.match.cmdline]]
    # Match based on the first argument. Wine adjusts its own argv so that the
    # argv[0] contains the Windows path to the .exe file.
    index = 0
    ignore_case = true
    patterns = [ '*\\game.exe' ]
    ```

#### comm Rule

The `comm` rule works exactly the same way as the `exe` rule above, except that
it matches the contents of `/proc/self/comm`.

This rule can be useful for programs that run through Wine or an interpreter,
where /proc/self/exe doesn't point to anything useful.

#### cmdline Rule

The `cmdline` rule matches one or more command-line arguments, as read from
`/proc/self/cmdline`.

The `cmdline` rule should be an array of tables. Each table can contain:
- `index` -- An integer which specifies which command-line argument to match.
  If not given, then it defaults to zero.
- `ignore_case` -- If this is true, then the pattern is matched
  case-insensitively. Note that this requires support for the `FNM_CASEFOLD`
  flag for `fnmatch(3)`.
- `patterns` -- An array of glob patterns, as with the `exe` and `comm` rules.

This rule is useful for programs that run through Wine, because Wine will
adjust /proc/self/cmdline so that the first element is the .exe file.

#### api Rule

The `api` rule matches an API name, which should be one of `"glx"`, `"egl"`,
or `"vulkan"`.

The profile can provide a list of API's, in which case it any of them may
match.

### Device List

The `devices` value in the profile contains a list of devices that should be
used for GPU offloading. The devices are in order of preference, so if the
first device isn't available, then the program should fall back to the second,
and so on.

Note that the term "device" in this context is somewhat abstract, but in
general should correspond to a VkPhysicalDevice in Vulkan or an EGLDeviceEXT in
EGL.

Each device is identified by a string of the form `vendor_name/device_uuid`.
The `vendor_name` substring is the name of the vendor library, as you would use
with the `__GLX_VENDOR_LIBRARY_NAME` environment variable.

The `device_uuid` substring is the UUID for the physical device, in the usual
8-4-4-4-12 hexadecimal notation. For Vulkan, this is the same value as
`VkPhysicalDeviceIDProperties::deviceUUID`. For EGL, this is the UUID returned
by `EGL_DEVICE_UUID_EXT` in the EGL\_EXT\_device\_persistent\_id extension.

The config file does not use the driver UUID, because the config file is
supposed to stay valid (absent any physical hardware changes), and the driver
UUID by definition changes with every version of a driver. If two drivers can
support the same physical device and they both use the same device UUID, then
the vendor name is used to select one driver or the other.

If a profile doesn't have a device list, or if the device list is empty, then
GPU offloading will be disabled for the process.

A profile can also specify a device list using an [alias](#device-aliases).

### Device Filtering in Vulkan

In Vulkan, the application is responsible for selecting a device to use. GPU
offloading is implemented by sorting the list of devices to put the user's
selected device first.

For applications that just pick the first device that they can use, that's
enough. If an application tries to pick a different device anyway, then you can
add a `filter_devices` attribute to tell it to instead filter out all other
devices:
```toml
# Only let the application see this device, even if other devices are available
devices = [ 'vendor/device' ]
filter_devices = true
```

## Device Aliases

Rather than explicitly listing devices, a profile can instead use a symbolic
alias. This allows distros, drivers, or applications to define profiles using
static config files, without having to know what the specific hardware
configuration will be.

If a profile gives an alias name, then that name is used as a key into an
`alias` table, which in turn contains the device list:
```toml
[[profile]]
match.exe = [ "/usr/bin/foo" ]
alias = "performance"

# Define a device list for the "performance" alias
[alias.performance]
devices = [ "vendor/device" ]
```

The alias does not need to be defined in the same config file as the profile.
The parser will search each config file for a matching alias just like it
searches for profiles, and it will use the first one it finds.

That way, the alias definitions could be manually configured by a user, or they
could be generated at boot time or in response to hotplug events.

# Storing Extra Profile or Alias Data

The parser will ignore any direct children of a profile, an alias, or of the
root table with a key that starts with "X-". Other tools can use that to store
additional data for a profile or an alias:
```toml
[[profile]]
match.exe = [ "/usr/bin/foo" ]
X-SomeEditor-data = "Extra data for some editor"
```

# Related Formats

For better integration with a desktop environment, a `.desktop` file can
specify the match rules that should be used in an app profile.

Note that the `Exec` key in a .desktop file is not sufficient by itself,
because it will frequently point to a wrapper script, or even a command to run
a program under another already-running process (e.g., Steam or Lutris).

To provide the executable path for a program, a .desktop file can include an
`X-libglvnd-profile` group. In that group, it can define string array values
For the `exe` or `comm` lists.

For example:
```
[Desktop Entry]
# The Exec key could be a wrapper script that runs a binary program
Exec=/usr/bin/program

[X-libglvnd-profile]
# Specify the path to the binary that libglvnd will see
exe=/opt/program/bin/real-program
```

As long as the executable paths are unique, they can also be used to 
used to map from an app profile back to a .desktop file.

# Example Config File

```toml
version = "0.0"

[[profile]]
# Match a suffix. This will match a program that could get installed to
# different directories on different systems.
match.exe = [ "*/steamapps/common/SomeGame/game" ]
devices = [ "vendor/device0" ]

[[profile]]
# Specify two devices. If the first device isn't available (e.g., an external
# GPU that's not connected), then it can fall back to the second.
match.exe = [ "/usr/bin/program1" ]
devices = [ "vendor/device0", "vendor/alternate_device" ]

[[profile]]
# Profiles are matched in order, so you can disable offloading for a program
# that would otherwise be enabled in a later profile.
match.exe = [ "/usr/bin/program2" ]
devices = []

[[profile]]
# This will match anything that ends with "/program2", except for
# /usr/bin/program2, which is already matched by the previous profile.
match.exe = [ "*/program2" ]
devices = [ "vendor/device0" ]

[[profile]]
# If a program has more than one executable, you can put them all in one profile
match.exe = [
    "/usr/bin/program_main",
    "/usr/bin/program_sub1",
    "/usr/bin/program_sub2",
]
devices = [ "vendor/device0" ]

[[profile]]
# If a Vulkan program still tries to pick the wrong device, then you can filter
# the devices so that it only sees the selected devices.
match.exe = [ "/usr/bin/uncooperative_program" ]
devices = [ "vendor/device0" ]
filter_devices = true

[[profile]]
# Run on a "performance" device.
match.exe = [ "/usr/bin/program3" ]
alias = "performance"

[[profile]]
# Enable offloading for all Vulkan applications. This might break if an
# application doesn't work with offloading.
match.api = [ "vulkan" ]
devices = [ "vendor/device0" ]

# Define which device to use for the "performance" alias. You could implement
# any device selection policy you want by generating a config file that defines
# an alias.
[alias.performance]
devices = [ "vendor/device0" ]
```

