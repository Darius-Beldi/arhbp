# Driver project template (kernel module · library · program)

A starting point for a Linux driver and the user-space code that uses it,
in VS Code. It has three parts:

| Folder         | What                                                              |
| -------------- | ----------------------------------------------------------------- |
| `driver/`      | the kernel module, built with the kernel's own build system       |
| `driver/uapi/` | the header shared by the driver and user space (ioctl numbers)    |
| `lib/`         | a static library that wraps the driver for programs               |
| `app/`         | the program, linked with the library                              |

## Before you open it: `./make_kbuild.sh`

A module is built against the kernel it will be loaded into. Open a terminal
**in the project folder** (in Linux: the VM or WSL, not the host) and run, once:

```bash
./make_kbuild.sh
```

It makes `kbuild/`, the build tree of the kernel you are running:

- **OrbStack:** downloads that kernel version's source and builds it
  (a long time: the whole kernel is compiled).
- **WSL:** downloads Microsoft's kernel source and builds it (just as long).
- **Any other Linux:** installs your distribution's kernel headers package
  (asks for your password), and `kbuild` links to it.

Then open the folder in VS Code. If you update the kernel later, delete
`kbuild` and run the script again.

## Toolchain

| Job            | Tool                                                              |
| -------------- | ----------------------------------------------------------------- |
| Compiler       | `clang` for user space (C23 with GNU extensions); for the driver, the kernel's own compiler (GCC or clang) |
| Build          | CMake ≥ 3.25 + Ninja; CMake runs the kernel's `make` for the driver |
| Editor support | `clangd` (completion, errors, clang-tidy, formatting), in all three parts |
| Debugger       | GDB for the program, through the Microsoft C/C++ extension         |
| Format         | `clang-format`, Linux kernel style, applied on save                |
| Libraries      | GNU readline, found with `pkg-config`                              |

On Ubuntu:

```bash
sudo apt install clang clangd clang-tidy clang-format lld llvm gdb cmake ninja-build pkg-config libreadline-dev
sudo apt install build-essential git bc flex bison libelf-dev libssl-dev python3 xz-utils kmod
```

The second line is what building against a kernel tree needs.

## VS Code setup

Install the three recommended extensions. VS Code suggests them when you open
the folder (see `.vscode/extensions.json`):

- **clangd** (`llvm-vs-code-extensions.vscode-clangd`): completion, errors, formatting
- **CMake Tools** (`ms-vscode.cmake-tools`): configure, build, run
- **C/C++** (`ms-vscode.cpptools`): used *only* as the GDB debugger front-end

If clangd offers to disable IntelliSense, accept.

> **Linux VM (e.g. OrbStack):** work *inside* Linux. Install the
> **Remote - SSH** extension, connect to the VM (with OrbStack, the host is
> `orb`), open the project folder there, and install the extensions on the
> remote side.

## Everyday use

When you open the folder, CMake Tools configures the project. Choose the
**Debug** preset if it asks. The first configure also builds the driver once,
so the editor knows its flags straight away.

| What                 | In VS Code                                    | From a terminal                  |
| -------------------- | --------------------------------------------- | -------------------------------- |
| Build everything     | **Build** button, `F7`, or `Ctrl/Cmd+Shift+B` | `cmake --build --preset debug`   |
| Load the driver      | task *load driver*                            | `make -C driver load`            |
| Run the program      | **Run** (▷) button, or task *run*             | `./build/debug/app`              |
| Debug the program    | `F5` (*Debug app*)                            | `gdb ./build/debug/app`          |
| Watch the kernel log | task *kernel log*                             | `sudo dmesg -w`                  |
| Unload the driver    | task *unload driver*                          | `make -C driver unload`          |

Tasks are in **Terminal → Run Task...**. The first time in a terminal,
configure once with `cmake --preset debug`. Build the driver alone with
`make -C driver`.

Unload the driver before you load a new build of it: a module can only be
loaded once.

## The example

The example is a kernel log writer:

- **`driver/klog.c`**: a character device, `/dev/klog`. Whatever is
  written to it is printed to the kernel log. One ioctl,
  `KLOG_IOC_SET_LEVEL`, chooses whether it prints with `pr_info()`,
  `pr_warn()`, `pr_err()` or `pr_debug()`.
- **`driver/uapi/klog_ioctl.h`**: the ioctl number and the level values. The
  driver and the library both include it, so they cannot disagree.
- **`lib/klog.c`, `lib/klog.h`**: `klog_open()`, `klog_set_level()`,
  `klog_print()`, ...; programs call these instead of `ioctl()`.
- **`app/main.c`**: a prompt. Each line you type goes to the kernel log;
  `/info`, `/warn`, `/err` and `/debug` change the level.

Load the driver, start the program, and watch the kernel log in a second
terminal. It is there to show the setup working: replace it with your own.

The device number is fixed at 180:256, which a driver would not normally
do. It is a workaround for OrbStack, which only lets programs open a short
list of device numbers. The comment above `KLOG_DEVT` in `klog.c` explains
it, and shows the usual ways (`alloc_chrdev_region()`, or a misc device).

## Writing your code

- **Program:** every `.c` file in `app/` is compiled into `app`.
- **Library:** every `.c` file in `lib/` goes into the library. Headers in
  `lib/` and `driver/uapi/` can be included from the program.
- **Driver:** kbuild does not pick up files by itself: list them in
  `driver/Kbuild` (the comment there shows how). If you rename the module,
  change `MODULE` in `driver/Makefile` too.

Nothing needs to be added to `CMakeLists.txt`, except for a new library (see
the comment above `pkg_check_modules` there).

Kernel code cannot use the C library: no `printf`, `malloc` or
`<stdio.h>`. It has its own versions (`pr_info`, `kmalloc`) in
`<linux/...>` headers, which completion shows you. Only `driver/uapi/` is
shared, and a header there may only use `<linux/types.h>` types (`__u32`,
...), which exist on both sides.

## How the editor knows two sets of flags

clangd reads compiler flags from a `compile_commands.json` file, and uses the
one nearest to the file you are editing:

- `compile_commands.json` in the project root, for `app/` and `lib/`. CMake
  writes it, and CMake Tools copies it there after each configure.
- `driver/compile_commands.json`, for `driver/`. kbuild writes it after each
  driver build. It holds the kernel's flags and include paths, so completion
  and Go to Definition (F12) work for kernel functions.

`driver/.clangd` drops a few GCC-only flags from the kernel's flags, which
clang does not know.

## Code style and warnings

Code is formatted in the **Linux kernel style** (`.clang-format`): tabs shown
8 wide, 80 columns, and a function's opening brace on its own line. Saving a
file formats it. Warnings are aimed at bugs, not style (see `.clang-tidy`).
For the deeper static-analyzer checks on the user-space code, run
`run-clang-tidy -p build/debug`.

## Project layout

```
.vscode/            editor config: settings, tasks, debug configs, extensions
driver/             the kernel module
  Kbuild            which files make up the module, and their flags
  Makefile          make / make load / make unload / make clean
  uapi/             the header shared with user space
lib/                the library
app/                the program (main.c has main)
kbuild/             the kernel tree (made by make_kbuild.sh, not yours)
make_kbuild.sh      makes kbuild/
CMakeLists.txt      the build: library, program, and a target that runs make for the driver
CMakePresets.json   debug / release configurations
.clang-format       Linux kernel formatting style (applied on save)
.clang-tidy         bug-finding checks (shown live by clangd)
```

## Troubleshooting

- **CMake warns that there is no kernel tree in `kbuild/`.** Run
  `./make_kbuild.sh` in the project folder, then *CMake: Configure*.
- **Errors everywhere in `driver/klog.c` (`linux/module.h` not found).**
  `driver/compile_commands.json` does not exist yet. Build once.
- **modpost prints `WARNING: modpost: "..." undefined!`.** `kbuild/` was
  only prepared, not fully built (an older `make_kbuild.sh` did that on
  OrbStack), so it has no `Module.symvers` and modpost does not know which
  symbols the kernel exports. Delete `kbuild` and run `./make_kbuild.sh`
  again.
- **`insmod: ERROR: could not insert module: Invalid module format`.**
  `kbuild/` is not for the kernel you are running (`dmesg` says why). Delete
  `kbuild`, run `./make_kbuild.sh` again, and rebuild.
- **`insmod: ... File exists`.** The driver is already loaded: unload it first.
- **`open /dev/klog: No such file or directory`.** The driver is not loaded.
- **`open ...: Operation not permitted` (OrbStack), even as root.** The
  device number is not on OrbStack's list. Only major 180 with a minor
  above 255 is free to use; see the comment in `driver/klog.c`.
- **`insmod` fails and dmesg says `cannot get 180:256: -16`.** Another
  module already uses that number. Change the minor in `KLOG_DEVT`.
