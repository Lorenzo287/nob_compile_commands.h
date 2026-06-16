#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NOB_IMPLEMENTATION
#include <nob.h>

#define NOB_COMPILE_COMMANDS_IMPLEMENTATION
#include "nob_compile_commands.h"

#define BUILD_FOLDER "nob_compile_commands_test_build/"

static char *read_file(const char *path)
{
    FILE *file = NULL;
#if defined(_MSC_VER)
    if (fopen_s(&file, path, "rb") != 0) return NULL;
#else
    file = fopen(path, "rb");
#endif
    if (!file) return NULL;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }

    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    char *data = malloc((size_t) size + 1);
    if (!data) {
        fclose(file);
        return NULL;
    }

    if (fread(data, 1, (size_t) size, file) != (size_t) size) {
        free(data);
        fclose(file);
        return NULL;
    }

    data[size] = '\0';
    fclose(file);
    return data;
}

int main(void)
{
    Cmd cmd = {0};
    cmd_append(&cmd, "clang", "-Wall", "-Iinclude");

    Cmd targets = {0};
    nob_cc_inputs(&targets, "src/main.c", "src/lib.c");

    if (!nob_mkdir_if_not_exists(BUILD_FOLDER)) return 1;

    const char *path = BUILD_FOLDER "compile_commands.json";
    if (!compile_commands(&cmd, &targets, path)) {
        return 1;
    }

    char *json = read_file(path);
    if (!json) return 1;

    bool valid =
        strstr(json, "\"file\": \"src/main.c\"") &&
        strstr(json, "\"file\": \"src/lib.c\"") &&
        strstr(json, "\"output\": \"nob_compile_commands_test_build/main.c.o\"") &&
        strstr(json, "\"output\": \"nob_compile_commands_test_build/lib.c.o\"") &&
        strstr(json, "\"arguments\": [\"clang\", \"-Wall\", \"-Iinclude\", \"-o\", \"nob_compile_commands_test_build/main.c.o\", \"-c\", \"src/main.c\"]") &&
        strstr(json, "\"arguments\": [\"clang\", \"-Wall\", \"-Iinclude\", \"-o\", \"nob_compile_commands_test_build/lib.c.o\", \"-c\", \"src/lib.c\"]");

    free(json);
    remove(path);
    nob_delete_file(BUILD_FOLDER);
    nob_cmd_free(cmd);
    nob_cmd_free(targets);
    return valid ? 0 : 1;
}
