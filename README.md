# nob_compile_commands.h

A small single-header add-on for generating Clang JSON compilation databases.
The primary API attaches to `nob.h`; the standalone writer is kept as a lower
level escape hatch.

## Nob Usage

Include `nob.h` first, then include this header in the same translation unit:

```c
#define NOB_IMPLEMENTATION
#include "nob.h"

#define NOB_COMPILE_COMMANDS_IMPLEMENTATION
#include "nob_compile_commands.h"
```

Build the common compiler command once and list the translation units in a
separate `Nob_Cmd`:

```c
#define BUILD_FOLDER "build/"

Nob_Cmd cmd = {0};
nob_cc(&cmd);
nob_cc_flags(&cmd);
nob_cmd_append(&cmd, "-Iinclude");

Nob_Cmd targets = {0};
nob_cc_inputs(&targets, "src/main.c", "src/log.c");

if (!nob_compile_commands(&cmd, &targets, BUILD_FOLDER "compile_commands.json"))
    return 1;
```

This writes one entry per target. Each entry copies `cmd`, then appends the
compiler-specific output and compile-input flags:

```text
cc -Wall -Wextra -Iinclude -o build/main.c.o -c src/main.c
```

With prefix stripping enabled by Nob, the shorter call is also available:

```c
compile_commands(&cmd, &targets, BUILD_FOLDER "compile_commands.json");
```

## Options

The third argument is the path to the JSON file. Plain C string-literal
concatenation works, so `BUILD_FOLDER "compile_commands.json"` is valid when
`BUILD_FOLDER` is a string-literal macro such as `"build/"`.

The optional `object_dir` defaults to the directory part of the JSON path. Use
`nob_compile_commands_opt()` only when you need to override that:

```c
Nob_Compile_Commands_Opt {
    const char *directory;  // default: nob_get_current_dir_temp()
    const char *object_dir; // default: directory part of output_path
    const char *object_ext; // default: ".obj" for cl.exe, ".o" otherwise
    bool omit_output;       // omit the optional JSON "output" field
}
```

Override `nob_cc_compile_output(cmd, output_path)` or
`nob_cc_compile_input(cmd, input_path)` before including the header if your
compiler needs different per-file flags.

## Standalone Writer

For non-Nob use, record exact argument vectors yourself and write them with the
lower-level API:

```c
const char *arguments[] = {
    "clang", "-std=c11", "-Iinclude", "-c", "src/main.c",
    "-o", "build/main.o",
};

Nob_Compile_Command command = {
    .directory = "C:/project",
    .file = "src/main.c",
    .output = "build/main.o",
    .arguments = arguments,
    .argument_count = sizeof(arguments) / sizeof(arguments[0]),
};

if (!nob_compile_commands_write("compile_commands.json", &command, 1))
    return 1;
```

`arguments` is emitted as a JSON array, so paths and flags do not need shell
quoting.

## Testing

From this directory:

```sh
cc -std=c11 -Wall -Wextra -Wpedantic -Werror test.c -o test
./test
cc -std=c11 -Wall -Wextra -Wpedantic -Werror test_nob.c -o test_nob
./test_nob
```

## License

MIT. See `LICENSE`.
