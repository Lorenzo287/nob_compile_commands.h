# nob_compile_commands.h

Generate `compile_commands.json` from your `nob.h` build.

## Usage

```c
#define NOB_IMPLEMENTATION
#include <nob.h>

#define NOB_COMPILE_COMMANDS_IMPLEMENTATION
#include "nob_compile_commands.h"
```

In your build:

```c
#define BUILD_FOLDER "build/"

Cmd cmd = {0};
nob_cc(&cmd);
nob_cc_flags(&cmd);
cmd_append(&cmd, "-Iinclude");

Cmd targets = {0};
nob_cc_inputs(&targets, "src/main.c", "src/log.c");

if (!compile_commands(&cmd, &targets, BUILD_FOLDER "compile_commands.json"))
    return 1;
```

This writes one command per target:

```text
cc -Wall -Wextra -Iinclude -o build/main.c.o -c src/main.c
cc -Wall -Wextra -Iinclude -o build/log.c.o -c src/log.c
```

If you do not strip the `nob_` prefix:

```c
nob_compile_commands(&cmd, &targets, BUILD_FOLDER "compile_commands.json");
```

## Options

Use `nob_compile_commands_opt()` when the defaults are not enough:

```c
nob_compile_commands_opt(
    &cmd,
    &targets,
    BUILD_FOLDER "compile_commands.json",
    (Nob_Compile_Commands_Opt) {
        .object_dir = BUILD_FOLDER,
        .object_ext = ".o",
        .omit_output = false,
    });
```

Use `nob_compile_commands_write()` if you are not using `nob.h` and already
have the argument vectors yourself.

## Test

```console
cc -std=c11 -Wall -Wextra -Wpedantic -Werror test.c -o test
./test

cc -std=c11 -Wall -Wextra -Wpedantic -Werror test_nob.c -o test_nob
./test_nob
```
