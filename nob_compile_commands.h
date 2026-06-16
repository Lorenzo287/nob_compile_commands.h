// SPDX-License-Identifier: MIT
#ifndef NOB_COMPILE_COMMANDS_H
#define NOB_COMPILE_COMMANDS_H

#include <stdbool.h>
#include <stddef.h>

#ifndef NOB_COMPILE_COMMANDS_DEF
#  ifdef NOBDEF
#    define NOB_COMPILE_COMMANDS_DEF NOBDEF
#  else
#    define NOB_COMPILE_COMMANDS_DEF
#  endif
#endif // NOB_COMPILE_COMMANDS_DEF

typedef struct {
    const char *directory;
    const char *file;
    const char *output;
    const char *const *arguments;
    size_t argument_count;
} Nob_Compile_Command;

NOB_COMPILE_COMMANDS_DEF bool nob_compile_commands_write(
    const char *path,
    const Nob_Compile_Command *commands,
    size_t command_count);

/*
Define these accessors before including this header if a Nob_Cmd-compatible
type uses different field names. The standalone writer itself does not require
nob.h.
*/
#ifndef NOB_COMPILE_COMMANDS_CMD_ITEMS
#define NOB_COMPILE_COMMANDS_CMD_ITEMS(cmd) ((cmd).items)
#endif

#ifndef NOB_COMPILE_COMMANDS_CMD_COUNT
#define NOB_COMPILE_COMMANDS_CMD_COUNT(cmd) ((cmd).count)
#endif

#define NOB_COMPILE_COMMANDS_FROM_NOB(directory_, file_, output_, cmd_) \
    ((Nob_Compile_Command){                                            \
        .directory = (directory_),                                      \
        .file = (file_),                                                \
        .output = (output_),                                            \
        .arguments = NOB_COMPILE_COMMANDS_CMD_ITEMS(cmd_),              \
        .argument_count = NOB_COMPILE_COMMANDS_CMD_COUNT(cmd_),         \
    })

#if defined(NOB_H_)

typedef struct {
    // Defaults to nob_get_current_dir_temp().
    const char *directory;
    // Defaults to the directory part of output_path.
    const char *object_dir;
    // Defaults to ".obj" for cl.exe and ".o" otherwise.
    const char *object_ext;
    // Keep the output argument in the command but omit the optional JSON field.
    bool omit_output;
} Nob_Compile_Commands_Opt;

#ifndef nob_cc_compile_output
#  if defined(_MSC_VER) && !defined(__clang__)
#    define nob_cc_compile_output(cmd, output_path) \
        nob_cmd_append((cmd), nob_temp_sprintf("/Fo:%s", (output_path)))
#  else
#    define nob_cc_compile_output(cmd, output_path) \
        nob_cmd_append((cmd), "-o", (output_path))
#  endif
#endif // nob_cc_compile_output

#ifndef nob_cc_compile_input
#  if defined(_MSC_VER) && !defined(__clang__)
#    define nob_cc_compile_input(cmd, input_path) \
        nob_cmd_append((cmd), "/c", (input_path))
#  else
#    define nob_cc_compile_input(cmd, input_path) \
        nob_cmd_append((cmd), "-c", (input_path))
#  endif
#endif // nob_cc_compile_input

NOB_COMPILE_COMMANDS_DEF bool nob_compile_commands_opt(
    Nob_Cmd *cmd,
    Nob_Cmd *targets,
    const char *output_path,
    Nob_Compile_Commands_Opt opt);

NOB_COMPILE_COMMANDS_DEF bool nob_compile_commands(
    Nob_Cmd *cmd,
    Nob_Cmd *targets,
    const char *output_path);

#endif // defined(NOB_H_)

#endif // NOB_COMPILE_COMMANDS_H

#ifdef NOB_COMPILE_COMMANDS_IMPLEMENTATION
#ifndef NOB_COMPILE_COMMANDS_IMPLEMENTATION_ONCE
#define NOB_COMPILE_COMMANDS_IMPLEMENTATION_ONCE

#include <errno.h>
#include <stdio.h>
#include <string.h>

static FILE *nob_compile_commands__open(const char *path, const char *mode)
{
#if defined(_MSC_VER)
    FILE *file = NULL;
    return fopen_s(&file, path, mode) == 0 ? file : NULL;
#else
    return fopen(path, mode);
#endif
}

static bool nob_compile_commands__putc(FILE *file, int value)
{
    return fputc(value, file) != EOF;
}

static bool nob_compile_commands__puts(FILE *file, const char *value)
{
    return fputs(value, file) >= 0;
}

static bool nob_compile_commands__json_string(FILE *file, const char *value)
{
    static const char hex[] = "0123456789abcdef";

    if (!value || !nob_compile_commands__putc(file, '"')) return false;

    for (const unsigned char *cursor = (const unsigned char *) value; *cursor; ++cursor) {
        switch (*cursor) {
        case '"':
            if (!nob_compile_commands__puts(file, "\\\"")) return false;
            break;
        case '\\':
            if (!nob_compile_commands__puts(file, "\\\\")) return false;
            break;
        case '\b':
            if (!nob_compile_commands__puts(file, "\\b")) return false;
            break;
        case '\f':
            if (!nob_compile_commands__puts(file, "\\f")) return false;
            break;
        case '\n':
            if (!nob_compile_commands__puts(file, "\\n")) return false;
            break;
        case '\r':
            if (!nob_compile_commands__puts(file, "\\r")) return false;
            break;
        case '\t':
            if (!nob_compile_commands__puts(file, "\\t")) return false;
            break;
        default:
            if (*cursor < 0x20) {
                if (!nob_compile_commands__puts(file, "\\u00") ||
                    !nob_compile_commands__putc(file, hex[*cursor >> 4]) ||
                    !nob_compile_commands__putc(file, hex[*cursor & 0x0f])) {
                    return false;
                }
            } else if (!nob_compile_commands__putc(file, *cursor)) {
                return false;
            }
        }
    }

    return nob_compile_commands__putc(file, '"');
}

static bool nob_compile_commands__write_command(
    FILE *file,
    const Nob_Compile_Command *command)
{
    if (!command->directory ||
        !command->file ||
        !command->arguments ||
        command->argument_count == 0) {
        return false;
    }

    if (!nob_compile_commands__puts(file, "  {\n    \"directory\": ") ||
        !nob_compile_commands__json_string(file, command->directory) ||
        !nob_compile_commands__puts(file, ",\n    \"file\": ") ||
        !nob_compile_commands__json_string(file, command->file)) {
        return false;
    }

    if (command->output &&
        (!nob_compile_commands__puts(file, ",\n    \"output\": ") ||
         !nob_compile_commands__json_string(file, command->output))) {
        return false;
    }

    if (!nob_compile_commands__puts(file, ",\n    \"arguments\": [")) return false;

    for (size_t i = 0; i < command->argument_count; ++i) {
        if (!command->arguments[i] ||
            (i > 0 && !nob_compile_commands__puts(file, ", ")) ||
            !nob_compile_commands__json_string(file, command->arguments[i])) {
            return false;
        }
    }

    return nob_compile_commands__puts(file, "]\n  }");
}

NOB_COMPILE_COMMANDS_DEF bool nob_compile_commands_write(
    const char *path,
    const Nob_Compile_Command *commands,
    size_t command_count)
{
    if (!path || (!commands && command_count > 0)) return false;

    FILE *file = nob_compile_commands__open(path, "wb");
    if (!file) return false;

    bool ok = nob_compile_commands__puts(file, "[\n");
    for (size_t i = 0; ok && i < command_count; ++i) {
        if (i > 0) ok = nob_compile_commands__puts(file, ",\n");
        if (ok) ok = nob_compile_commands__write_command(file, &commands[i]);
    }
    if (ok) ok = nob_compile_commands__puts(file, "\n]\n");
    if (fclose(file) != 0) ok = false;
    return ok;
}

#if defined(NOB_H_)

static const char *nob_compile_commands__default_object_ext(void)
{
#if defined(_MSC_VER) && !defined(__clang__)
    return ".obj";
#else
    return ".o";
#endif
}

static bool nob_compile_commands__ends_with_path_sep(const char *path)
{
    if (!path || !*path) return false;
    size_t len = strlen(path);
    return path[len - 1] == '/' || path[len - 1] == '\\';
}

static const char *nob_compile_commands__output_path_dir(const char *output_path)
{
    char *dir = nob_temp_dir_name(output_path);
    if (!dir || !*dir || strcmp(dir, ".") == 0) return NULL;
    return dir;
}

static const char *nob_compile_commands__target_object(
    const char *target,
    const char *object_dir,
    const char *object_ext)
{
    const char *ext = object_ext ? object_ext : nob_compile_commands__default_object_ext();
    const char *file_name = nob_temp_file_name(target);

    if (object_dir && *object_dir) {
        const char *sep = nob_compile_commands__ends_with_path_sep(object_dir) ? "" : "/";
        return nob_temp_sprintf("%s%s%s%s", object_dir, sep, file_name, ext);
    }

    return nob_temp_sprintf("%s%s", file_name, ext);
}

NOB_COMPILE_COMMANDS_DEF bool nob_compile_commands_opt(
    Nob_Cmd *cmd,
    Nob_Cmd *targets,
    const char *output_path,
    Nob_Compile_Commands_Opt opt)
{
    bool result = true;

    if (!cmd || !targets || !output_path) {
        nob_log(NOB_ERROR, "compile_commands: cmd, targets and output_path are required");
        return false;
    }

    if (cmd->count == 0) {
        nob_log(NOB_ERROR, "compile_commands: command prefix is empty");
        return false;
    }

    const char *directory = opt.directory ? opt.directory : nob_get_current_dir_temp();
    if (!directory) {
        nob_log(NOB_ERROR, "compile_commands: could not get current directory: %s", strerror(errno));
        return false;
    }

    FILE *file = nob_compile_commands__open(output_path, "wb");
    if (!file) {
        nob_log(NOB_ERROR, "compile_commands: could not open %s: %s", output_path, strerror(errno));
        return false;
    }

    const char *object_dir =
        opt.object_dir ? opt.object_dir : nob_compile_commands__output_path_dir(output_path);

    if (!nob_compile_commands__puts(file, "[\n")) nob_return_defer(false);

    for (size_t i = 0; i < targets->count; ++i) {
        const char *target = targets->items[i];
        if (!target) {
            nob_log(NOB_ERROR, "compile_commands: target %zu is NULL", i);
            nob_return_defer(false);
        }

        size_t temp = nob_temp_save();
        const char *object_path =
            nob_compile_commands__target_object(target, object_dir, opt.object_ext);

        Nob_Cmd compile = {0};
        nob_cmd_extend(&compile, cmd);
        nob_cc_compile_output(&compile, object_path);
        nob_cc_compile_input(&compile, target);

        Nob_Compile_Command command = {
            .directory = directory,
            .file = target,
            .output = opt.omit_output ? NULL : object_path,
            .arguments = compile.items,
            .argument_count = compile.count,
        };

        if (i > 0 && !nob_compile_commands__puts(file, ",\n")) {
            nob_cmd_free(compile);
            nob_temp_rewind(temp);
            nob_return_defer(false);
        }

        if (!nob_compile_commands__write_command(file, &command)) {
            nob_cmd_free(compile);
            nob_temp_rewind(temp);
            nob_return_defer(false);
        }

        nob_cmd_free(compile);
        nob_temp_rewind(temp);
    }

    if (!nob_compile_commands__puts(file, "\n]\n")) nob_return_defer(false);

defer:
    if (fclose(file) != 0) result = false;
    if (!result) {
        nob_log(NOB_ERROR, "compile_commands: could not write %s: %s", output_path, strerror(errno));
    } else {
        nob_log(NOB_INFO, "generated %s", output_path);
    }
    return result;
}

NOB_COMPILE_COMMANDS_DEF bool nob_compile_commands(
    Nob_Cmd *cmd,
    Nob_Cmd *targets,
    const char *output_path)
{
    return nob_compile_commands_opt(
        cmd,
        targets,
        output_path,
        (Nob_Compile_Commands_Opt) {0});
}

#endif // defined(NOB_H_)

#endif // NOB_COMPILE_COMMANDS_IMPLEMENTATION_ONCE
#endif // NOB_COMPILE_COMMANDS_IMPLEMENTATION

#if defined(NOB_H_) && !defined(NOB_COMPILE_COMMANDS_NO_SHORT_NAMES)
#  if !defined(NOB_UNSTRIP_PREFIX) || defined(NOB_STRIP_PREFIX)
#    define Compile_Command Nob_Compile_Command
#    define Compile_Commands_Opt Nob_Compile_Commands_Opt
#    define compile_commands nob_compile_commands
#    define compile_commands_opt nob_compile_commands_opt
#    define compile_commands_write nob_compile_commands_write
#  endif
#endif
