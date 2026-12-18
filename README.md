# dtree

A small directory tree command written in C for Linux and macOS. It sorts entries
by name, styles entries in a terminal, and prints directory and file counts.

## Build and install

You need a C compiler and Make. On macOS, Apple's Command Line Tools provide both.

```sh
make
./dtree --help
```

To install for your user without administrator access:

```sh
make install PREFIX="$HOME/.local"
```

Add this line to your shell configuration (`~/.bashrc` for Bash or `~/.zshrc`
for Zsh), then open a new terminal:

```sh
export PATH="$HOME/.local/bin:$PATH"
```

You can now run `dtree` from any directory. For a system-wide installation in
`/usr/local/bin`, run `sudo make install` instead.

To build without Make:

```sh
cc -std=c11 -Wall -Wextra -Wpedantic -O2 -o dtree main.c
```

## Usage

```sh
dtree [options] [directory]
```

| Option | Description |
| --- | --- |
| `-h`, `--help` | Show help and exit. |
| `-a`, `--dot` | Include hidden files and directories, including `.git`. |
| `-p`, `--perm` | Show file type and permissions, such as `[drwxr-xr-x]`. |
| `-d N`, `-dN` | Show up to N levels below the root (minimum: 1; default: 1). |
| `--` | End option parsing, allowing directory names that start with `-`. |

```sh
dtree                      # List the current directory
dtree ~/projects           # List another directory
dtree --dot --perm .       # Include hidden entries and permissions
dtree -ap .                # Combine short flags
dtree -d3 ~/projects       # Show up to three levels below the root
dtree -a -d 2 .            # Include hidden entries up to two levels
dtree -- -directory        # List a directory whose name starts with '-'
```

The default depth is 1: only the selected directory's immediate children are
shown. Use `-d3` or `-d 3` to show three levels: children, grandchildren, and
great-grandchildren. The root is level 0. The same depth limit applies to hidden
and visible directories. Counts cover only the displayed entries. Depth must be
a positive integer; repeated `-d` options use the last value. Zero is rejected.

Hidden entries are excluded by default. `.` and `..` are always excluded.
Directory symlinks inside the tree are displayed without following them; an
explicit root path may point to a directory through a symlink. Counts exclude
the root and count symlinks and other non-directory entries as files.

Permissions include the file type, owner/group/other access, and special bits
(`s`, `S`, `t`, `T`). They describe Unix mode bits, not additional ACL rules.
Directories appear bold blue. Regular files with any execute permission bit
appear green and italic; italic display depends on terminal support.
Styling is disabled when output is redirected or piped. Errors go to standard
error and return a nonzero exit status; readable entries are still listed.

`--update` is reserved for a future release once a release and update source is
established. For now, rebuild and reinstall after obtaining new source changes.

## Remove or rebuild

```sh
make uninstall PREFIX="$HOME/.local"
make clean
make
```

For a system-wide installation, use `sudo make uninstall`.

## Code layout

`main.c` parses options, reads and sorts directory entries, and prints the tree.
Path construction, permission formatting, and entry cleanup use small helper
functions. The implementation uses POSIX APIs available on Linux and macOS.

Licensed under the MIT License; see [LICENSE](LICENSE).
