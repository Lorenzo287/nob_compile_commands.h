#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NOB_COMPILE_COMMANDS_IMPLEMENTATION
#include "nob_compile_commands.h"

typedef struct {
    const char **items;
    size_t count;
} Test_Cmd;

static char *read_file(const char *path) {
    FILE *file = NULL;
#if defined(_MSC_VER)
    if (fopen_s(&file, path, "rb") != 0)
        return NULL;
#else
    file = fopen(path, "rb");
#endif
    if (!file)
        return NULL;
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    long size = ftell(file);
    if (size < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    char *data = malloc((size_t)size + 1);
    if (!data) {
        fclose(file);
        return NULL;
    }
    if (fread(data, 1, (size_t)size, file) != (size_t)size) {
        free(data);
        fclose(file);
        return NULL;
    }
    data[size] = '\0';
    fclose(file);
    return data;
}

int main(void) {
    const char *arguments[] = {
        "clang",
        "-DNAME=\"quoted\"",
        "-Ipath with spaces",
        "src/main.c",
        "-o",
        "build/main.o",
    };
    Test_Cmd cmd = {
        .items = arguments,
        .count = sizeof(arguments) / sizeof(arguments[0]),
    };
    Nob_Compile_Command command = NOB_COMPILE_COMMANDS_FROM_NOB(
        "C:\\project\nname", "src/main.c", "build/main.o", cmd);

    const char *path = "nob_compile_commands_test.json";
    if (!nob_compile_commands_write(path, &command, 1))
        return 1;

    char *json = read_file(path);
    if (!json)
        return 1;

    bool valid = strstr(json, "\"directory\": \"C:\\\\project\\nname\"") &&
                 strstr(json, "\"file\": \"src/main.c\"") &&
                 strstr(json, "\"output\": \"build/main.o\"") &&
                 strstr(json, "\"-DNAME=\\\"quoted\\\"\"") &&
                 strstr(json, "\"-Ipath with spaces\"");
	printf("%s\n", json);
    free(json);
    remove(path);
    return valid ? 0 : 1;
}
