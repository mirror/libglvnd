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

#define _GNU_SOURCE

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <unistd.h>
#include <dirent.h>
#include <fnmatch.h>

#include "app_profile_internal.h"
#include "utils_misc.h"
#include "toml.h"

#define PROFILE_FORMAT_VERSION_MAJOR 1
#define PROFILE_FORMAT_VERSION_MINOR 0

/// The maximum length of the value in /proc/self/comm.
#define COMM_LENGTH 16

/**
 * The directory relative to $XDG_CONFIG_HOME to look for user-specific config
 * files.
 */
static const char *USER_PROFILE_DIR = "glvnd/profiles.d";

/**
 * System-wide directories to look for config files.
 *
 * This list uses the same $SYSCONF/glvnd and $DATADIR/glvnd directories that
 * we use for the EGL JSON files.
 */
static const char *PROFILE_DIRS[] =
{
    SYSCONFDIR "/glvnd/profiles.d",
    DATADIR "/glvnd/profiles.d",
};
static const int PROFILE_DIR_COUNT = sizeof(PROFILE_DIRS) / sizeof(PROFILE_DIRS[0]);

/**
 * The pattern to use with fnmatch(3) to identify config files.
 */
static const char *CONFIG_FILE_PATTERN = "*.toml";

/**
 * Returns codes for the ConfigFileCallback callback.
 */
typedef enum
{
    /**
     * Indicates that we should stop searching any more config files and return
     * success.
     */
    PARSE_SUCCESS,

    /**
     * Indicates that we should continue on to the next config file or
     * directory.
     */
    PARSE_CONTINUE,

    /**
     * Indicates that we should stop searching any more config files and return
     * failure.
     */
    PARSE_ERROR,
} ParseFileResult;

typedef struct
{
    GLVNDProfile *profile;
    char *configHome;
    const char **configDirs;

    const char *api;
    char *exe;
    char comm[COMM_LENGTH];

    char *cmdlineBuf;
    const char **cmdline;
    size_t cmdlineCount;

    char *userConfigDirBuf;
} ParserState;

/**
 * A callback used to process each config file in \c ScanConfigFiles.
 *
 * \param parser The parser state.
 * \param path The full path of the file to parse.
 * \param root The root table from the config file.
 * \return A ParseFileResult value. ScanConfigFiles will stop scanning if
 *      the callback returns a value other than PARSE_CONTINUE.
 */
typedef ParseFileResult (*ConfigFileCallback) (ParserState *parser, const char *path, toml_table_t *root, void *param);

/**
 * Removes any trailing slashes from \p path.
 *
 * This will not reduce the path to an empty string, so it's safe to pass the
 * root directory "/".
 */
static void TrimSlashes(char *path)
{
    size_t len = strlen(path);
    while (len > 1 && path[len - 1] == '/') {
        path[--len] = '\x00';
    }
}

/**
 * Looks up or constructs $XDG_CONFIG_HOME.
 */
static int GetUserConfigDir(char **path)
{
    const char *env;

    env = getenv("XDG_CONFIG_HOME");
    if (env != NULL) {
        *path = strdup(env);
        if (path == NULL) {
            return -1;
        }
        TrimSlashes(*path);
        return 0;
    }

    env = getenv("HOME");
    if (env != NULL) {
        if (glvnd_asprintf(path, "%s/.config", env) < 0) {
            *path = NULL;
            return -1;
        }
        TrimSlashes(*path);
        return 0;
    }

    *path = NULL;
    return 0;
}

/**
 * Fills in the default list of directories to look for config files.
 */
static int GetDefaultConfigDirs(ParserState *parser)
{
    int i;
    int index = 0;
    int count = PROFILE_DIR_COUNT;

    if (parser->configHome != NULL) {
        if (glvnd_asprintf(&parser->userConfigDirBuf, "%s/%s", parser->configHome, USER_PROFILE_DIR) < 0) {
            parser->userConfigDirBuf = NULL;
            return -1;
        }
        count++;
    }

    // Allocate enough space for the directories plus a NULL terminator.
    parser->configDirs = malloc(sizeof(const char *) * (count + 1));
    if (parser->configDirs == NULL) {
        return -1;
    }

    if (parser->userConfigDirBuf != NULL) {
        parser->configDirs[index++] = parser->userConfigDirBuf;
    }

    for (i=0; i<PROFILE_DIR_COUNT; i++) {
        parser->configDirs[index++] = PROFILE_DIRS[i];
    }
    parser->configDirs[index] = NULL;
    parser->configDirs = parser->configDirs;

    return 0;
}

/**
 * Resolves a symbolic link.
 *
 * \param path The path to resolve.
 * \return The resolved path, or NULL if it couldn't be resolved. The string is
 *      allocated with malloc, so the caller must free it.
 */
static char *ResolveSymlink(const char *path)
{
    ssize_t size = 256;
    char *buf = NULL;

    while (size < INT_MAX / 2) {
        ssize_t n;
        buf = malloc(size);
        if (buf == NULL) {
            return NULL;
        }

        n = readlink(path, buf, size - 1);
        if (n < 0) {
            free(buf);
            return NULL;
        }

        // If readlink didn't use up the whole buffer, then the buffer was big
        // enough.
        if (n < size - 1) {
            buf[n] = '\x00';
            return buf;
        }

        // Otherwise, free the buffer and we'll try again with a bigger one.
        free(buf);
        size *= 2;
    }

    return NULL;
}

static size_t ReadFileInto(const char *filename, char *buf, size_t bufSize)
{
    FILE *f;
    size_t n;

    f = fopen(filename, "r");
    if (f == NULL) {
        return 0;
    }

    n = fread(buf, 1, bufSize - 1, f);
    fclose(f);

    buf[n] = '\x00';
    return n;
}

/**
 * Allocates a buffer big enough to read an entire file. The returned buffer
 * will have one extra nul character appended to the end.
 *
 * \param filename The name of the file to read
 * \param[out] ret_size Returns the size of the file. This does not include the
 *      extra nul byte added to the buffer.
 * \return The buffer, or NULL on failure.
 */
static char *ReadFile(const char *filename, size_t *ret_size)
{
    FILE *f;
    static const size_t INITIAL_SIZE = 1024;
    char *buf = NULL;
    size_t size = 0;
    size_t allocSize = INITIAL_SIZE;

    f = fopen(filename, "rb");
    if (f == NULL) {
        return NULL;
    }

    while (1) {
        size_t n;
        char *newBuf;

        // Allocate one extra byte for a nul terminator
        newBuf = realloc(buf, allocSize + 1);
        if (newBuf == NULL) {
            free(buf);
            return NULL;
        }
        buf = newBuf;

        n = fread(buf + size, 1, allocSize - size, f);
        size += n;
        if (n < allocSize - size) {
            break;
        }

        // Double the buffer size and keep reading
        allocSize *= 2;
    }
    buf[size] = '\x00';

    fclose(f);

    if (ret_size != NULL) {
        *ret_size = size;
    }
    return buf;
}

/**
 * Splits the contents of /proc/self/cmdline into tokens.
 *
 * \param data The contents of /proc/self/cmdline, which must be
 *      nul-terminated.
 * \param size The size of the buffer.
 * \param[out] ret_count Returns the number of tokens.
 * \return A NULL-terminated array of tokens. The caller must free the array.
 */
static const char **SplitCommandLine(const char *data, size_t size, size_t *ret_count)
{
    size_t count = 0;
    const char **cmdline;
    size_t i;

    // Count up the number of nul characters to find the number of tokens.
    for (i=0; i<size; i++) {
        if (data[i] == '\x00') {
            count++;
        }
    }

    cmdline = malloc((count + 1) * sizeof(char *));
    if (cmdline == NULL) {
        return NULL;
    }

    if (count > 0) {
        count = 0;
        cmdline[count++] = data;
        for (i=1; i<size; i++) {
            if (data[i - 1] == '\x00') {
                cmdline[count++] = &data[i];
            }
        }
    }
    cmdline[count] = NULL;

    if (ret_count != NULL) {
        *ret_count = count;
    }
    return cmdline;
}

static int ReadCommandLine(ParserState *parser)
{
    size_t size = 0;

    parser->cmdline = NULL;
    parser->cmdlineCount = 0;

    parser->cmdlineBuf = ReadFile("/proc/self/cmdline", &size);
    if (parser->cmdlineBuf == NULL) {
        return -1;
    }
    if (size == 0) {
        free(parser->cmdlineBuf);
        parser->cmdlineBuf = NULL;
        return -1;
    }

    // Make sure that the string ends with a nul byte. ReadFile will append an
    // extra nul to the end, so we can just increment size if we need to.
    if (parser->cmdlineBuf[size - 1] != '\x00') {
        size++;
    }

    parser->cmdline = SplitCommandLine(parser->cmdlineBuf, size, &parser->cmdlineCount);
    if (parser->cmdline == NULL) {
        free(parser->cmdlineBuf);
        parser->cmdlineBuf = NULL;
        return -1;
    }
    return 0;
}

static int InitParserState(ParserState *parser, GLVNDProfile *profile, const uintptr_t *hints)
{
    const char *env;
    size_t len;

    parser->profile = profile;

    if (hints != NULL) {
        int i;
        for (i = 0; hints[i] != 0; i++) {
            if (hints[i] == GLVND_PROFILE_HINT_EXECUTABLE_NAME) {
                parser->exe = strdup((const char *) hints[i + 1]);
                if (parser->exe == NULL) {
                    return -1;
                }
            }
            else if (hints[i] == GLVND_PROFILE_HINT_API_NAME) {
                parser->api = (const char *) hints[i + 1];
            }
        }
    }

    ReadCommandLine(parser);

    if (parser->exe == NULL) {
        parser->exe = ResolveSymlink("/proc/self/exe");
    }
    len = ReadFileInto("/proc/self/comm", parser->comm, sizeof(parser->comm));
    if (len > 0) {
        if (parser->comm[len - 1] == '\n') {
            parser->comm[--len] = '\x00';
        }
    }

    if (GetUserConfigDir(&parser->configHome) != 0) {
        return -1;
    }

    env = getenv("__GLVND_PROFILE_DIRS");
    if (env != NULL) {
        int i;
        char **dirs = SplitString(env, NULL, ":");
        if (dirs == NULL) {
            return -1;
        }
        // Trim any trailing '/' characters on these
        for (i=0; dirs[i] != NULL; i++) {
            TrimSlashes(dirs[i]);
        }
        parser->configDirs = (const char **) dirs;
    } else {
        if (GetDefaultConfigDirs(parser) != 0) {
            return -1;
        }
    }

    return 0;
}

static void FreeParserState(ParserState *parser)
{
    free(parser->configHome);
    free(parser->userConfigDirBuf);
    free(parser->configDirs);
    free(parser->exe);
    free(parser->cmdlineBuf);
    free(parser->cmdline);
}

static int ScandirFilter(const struct dirent *ent)
{
#if defined(HAVE_DIRENT_DTYPE)
    // Ignore the entry if we know that it's not a regular file or symlink.
    if (ent->d_type != DT_REG && ent->d_type != DT_LNK && ent->d_type != DT_UNKNOWN) {
        return 0;
    }
#endif

    // Otherwise, select any JSON files.
    if (fnmatch(CONFIG_FILE_PATTERN, ent->d_name, 0) == 0) {
        return 1;
    } else {
        return 0;
    }
}

static int CompareFilenames(const struct dirent **ent1, const struct dirent **ent2)
{
    return strcmp((*ent1)->d_name, (*ent2)->d_name);
}

static toml_table_t *ReadTOML(ParserState *parser, const char *path)
{
    FILE *f;
    toml_table_t *root;
    toml_datum_t data;
    int major, minor, n;

    f = fopen(path, "r");
    if (f == NULL) {
        return NULL;
    }

    root = toml_parse_file(f, NULL, 0);
    fclose(f);
    if (root == NULL) {
        return NULL;
    }

    // Check the version number in the config file. The major version number
    // must match, and the minor version can be the current or any previous
    // version.
    data = toml_string_in(root, "version");
    if (!data.ok) {
        // The version number is missing or the wrong type.
        toml_free(root);
        return NULL;
    }
    n = sscanf(data.u.s, "%d.%d", &major, &minor);
    free(data.u.s);
    if (n != 2 || major != PROFILE_FORMAT_VERSION_MAJOR
            || minor > PROFILE_FORMAT_VERSION_MINOR) {
        toml_free(root);
        return NULL;
    }

    return root;
}

/**
 * Scans the config directories for config files.
 *
 * For each file it finds, it will call \p callback. It will stop if when the
 * callback returns a value other than \c PARSE_CONTINUE.
 *
 * \param parse The parser state.
 * \param callback The callback function to call. If the callback returns
 *      any value other than \c PARSE_CONTINUE, then we'll stop scanning and
 *      return.
 * \return Zero on success. Non-zero on error, including if the callback
 *      returns \c PARSE_ERROR.
 */
static int ScanConfigFiles(ParserState *parser, ConfigFileCallback callback, void *param)
{
    int i;
    char *path;
    ParseFileResult result = PARSE_CONTINUE;

    for (i = 0; parser->configDirs[i] != NULL && result == PARSE_CONTINUE; i++) {
        int j, count;
        struct dirent **entries = NULL;

        count = scandir(parser->configDirs[i], &entries, ScandirFilter, CompareFilenames);
        if (count <= 0) {
            continue;
        }

        for (j = 0; j < count && result == PARSE_CONTINUE; j++) {
            if (glvnd_asprintf(&path, "%s/%s", parser->configDirs[i], entries[j]->d_name) >= 0) {
                // If the file isn't readable, then just ignore it.
                toml_table_t *root = ReadTOML(parser, path);
                if (root != NULL) {
                    result = callback(parser, path, root, param);
                    toml_free(root);
                }
                free(path);
            } else {
                result = PARSE_ERROR;
            }
        }
        for (j=0; j<count; j++) {
            free(entries[j]);
        }
        free(entries);
    }

    return (result == PARSE_ERROR ? -1 : 0);
}

/**
 * Parses an array of device strings from a profile.
 *
 * \param parser The parser state.
 * \param array A string array of device ID strings.
 * \return 0 on success, or -1 if there's an internal error.
 */
static int ParseDeviceArray(ParserState *parser, toml_array_t *array)
{
    if (toml_array_kind(array) == 'v' && toml_array_type(array) == 's') {
        int i;
        for (i=0; i<toml_array_nelem(array); i++) {
            toml_datum_t val = toml_string_at(array, i);
            if (!val.ok) {
                return -1;
            }
            if (AddDeviceID(parser->profile, val.u.s) != 0) {
                free(val.u.s);
                return -1;
            }
            free(val.u.s);
        }
    }
    return 0;
}

static ParseFileResult ParseConfigAlias(ParserState *parser, const char *path, toml_table_t *root, void *param)
{
    const char *aliasName = (const char *) param;
    toml_table_t *alias;
    toml_array_t *array;

    alias = toml_table_in(root, "alias");
    if (alias == NULL) {
        return PARSE_CONTINUE;
    }

    alias = toml_table_in(alias, aliasName);
    if (alias == NULL) {
        return PARSE_CONTINUE;
    }

    array = toml_array_in(alias, "devices");
    if (array != NULL) {
        if (ParseDeviceArray(parser, array) != 0) {
            return PARSE_ERROR;
        }
    }

    // Note that we could continue searching the rest of the config files here.
    // If we did, then we'd concatenate the device lists from each file and
    // remove any duplicates.
    return PARSE_SUCCESS;
}

/**
 * A helper function to match an array of strings.
 *
 * \param array The array to match.
 * \param matchValue The value to match to the profile.
 * \param useFnmatch If non-zero, then use fnmatch instead of strcmp.
 * \param matchFlags The flags to pass to fnmatch.
 * \return Nonzero if the string matches, zero if it does not.
 */
static int MatchStringArray(toml_array_t *array, const char *matchValue, int useFnmatch, int matchFlags)
{
    int i;

    if (toml_array_kind(array) != 'v' || toml_array_type(array) != 's') {
        // This isn't an array of strings. That's invalid, so treat it as a
        // mismatch.
        return 0;
    }

    if (matchValue == NULL || matchValue[0] == '\x00') {
        // We don't have whatever value we're supposed to match, so treat this
        // as a mismatch.
        return 0;
    }

    for (i = 0; i < toml_array_nelem(array); i++) {
        toml_datum_t val = toml_string_at(array, i);
        int result = 0;

        if (!val.ok) {
            return 0;
        }

        if (useFnmatch) {
            result = (fnmatch(val.u.s, matchValue, matchFlags) == 0);
        } else {
            result = (strcmp(val.u.s, matchValue) == 0);
        }
        free(val.u.s);

        if (result != 0) {
            return 1;
        }
    }

    return 0;
}

static int CheckProfileMatchCmdline(ParserState *parser, toml_table_t *cmdlineNode)
{
    int64_t index = 0;
    toml_datum_t val;
    toml_array_t *patterns;
    int flags = 0;

    if (parser->cmdlineCount == 0) {
        return 0;
    }

    val = toml_int_in(cmdlineNode, "index");
    if (val.ok) {
        index = val.u.i;
    }
    if (index < 0 || index >= parser->cmdlineCount) {
        return 0;
    }

#if HAVE_FNM_CASEFOLD
    val = toml_bool_in(cmdlineNode, "ignore_case");
    if (val.ok) {
        if (val.u.b) {
            flags |= FNM_CASEFOLD;
        }
    }
#endif // HAVE_FNM_CASEFOLD

    patterns = toml_array_in(cmdlineNode, "patterns");
    if (patterns == NULL) {
        return 0;
    }

    return MatchStringArray(patterns, parser->cmdline[index], 1, flags);
}

/**
 * Checks to see if a profile matches the current process.
 *
 * \return 1 if the profile matches. Zero if it doesn't match.
 */
static int CheckProfileMatch(ParserState *parser, toml_table_t *profileNode)
{
    toml_table_t *matchNode = toml_table_in(profileNode, "match");
    int foundAny = 0;
    toml_array_t *array;

    if (matchNode == NULL) {
        return 0;
    }

    array = toml_array_in(matchNode, "exe");
    if (array != NULL) {
        foundAny = 1;
        if (!MatchStringArray(array, parser->exe, 1, 0)) {
            return 0;
        }
    }

    array = toml_array_in(matchNode, "comm");
    if (array != NULL) {
        foundAny = 1;
        if (!MatchStringArray(array, parser->comm, 1, 0)) {
            return 0;
        }
    }

    array = toml_array_in(matchNode, "api");
    if (array != NULL) {
        foundAny = 1;
        if (!MatchStringArray(array, parser->api, 0, 0)) {
            return 0;
        }
    }

    array = toml_array_in(matchNode, "cmdline");
    if (array != NULL) {
        int i;
        foundAny = 1;
        for (i = 0; i < toml_array_nelem(array); i++) {
            toml_table_t *cmdlineNode = toml_table_at(array, i);
            if (cmdlineNode == NULL) {
                return 0;
            }
            if (!CheckProfileMatchCmdline(parser, cmdlineNode)) {
                return 0;
            }
        }
    }

    if (!foundAny) {
        return 0;
    }

    return 1;
}

/**
 * Fills in the profile data from the config file.
 *
 * \return Zero on success, non-zero on error.
 */
static int GetProfileData(ParserState *parser, toml_table_t *profileNode)
{
    toml_array_t *array;
    toml_datum_t val;

    array = toml_array_in(profileNode, "devices");
    if (array != NULL) {
        if (ParseDeviceArray(parser, array) != 0) {
            return -1;
        }
    } else {
        // See if the profile defines an alias.
        val = toml_string_in(profileNode, "alias");
        if (val.ok) {
            if (ScanConfigFiles(parser, ParseConfigAlias, val.u.s) != 0) {
                free(val.u.s);
                return -1;
            }
            free(val.u.s);
        }
    }

    val = toml_bool_in(profileNode, "filter_devices");
    if (val.ok) {
        parser->profile->filterDevices = (val.u.b != 0);
    }

    return 0;
}

static ParseFileResult ParseConfigProfile(ParserState *parser, const char *path, toml_table_t *root, void *param)
{
    toml_array_t *profileList = toml_array_in(root, "profile");
    if (profileList != NULL && toml_array_kind(profileList) == 't') {
        int i;
        for (i=0; i<toml_array_nelem(profileList); i++) {
            toml_table_t *node = toml_table_at(profileList, i);
            if (CheckProfileMatch(parser, node)) {
                if (GetProfileData(parser, node) != 0) {
                    return PARSE_ERROR;
                }
                return PARSE_SUCCESS;
            }
        }
    }

    return PARSE_CONTINUE;
}

int ReadConfigFile(GLVNDProfile *profile, const uintptr_t *hints)
{
    ParserState parser = {};
    const char *env;
    int result;

    if (InitParserState(&parser, profile, hints) != 0) {
        FreeParserState(&parser);
        return -1;
    }

    env = getenv("__GLVND_PROFILE_ALIAS");
    if (env != NULL) {
        result = ScanConfigFiles(&parser, ParseConfigAlias, (void *) env);
    } else {
        result = ScanConfigFiles(&parser, ParseConfigProfile, NULL);
    }

    FreeParserState(&parser);

    return result;
}
