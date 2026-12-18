/**
 * Copyright (c) 2026 VASU MAKADIA
 * Licensed under the MIT License. See LICENSE for details.
 */

#define _POSIX_C_SOURCE 200809L
#ifndef __APPLE__
#define _DEFAULT_SOURCE
#endif

#include <dirent.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define COLOR_BLUE "\033[1;34m"
#define COLOR_EXECUTABLE "\033[3;32m"
#define COLOR_RESET "\033[0m"
#define DEFAULT_DEPTH 1

typedef struct {
    bool show_hidden;
    bool show_permissions;
    bool use_color;
    size_t max_depth;
} DTreeOptions;

typedef struct {
    size_t directories;
    size_t files;
} DTreeStats;

static void print_help(void);
static void print_permissions(mode_t mode);
static void free_entries(struct dirent **entries, int count);
static void print_name(const char *name, mode_t mode, const DTreeOptions *options);
static int include_entry(const struct dirent *entry);
static int include_visible_entry(const struct dirent *entry);
static int build_path(const char *parent, const char *name, char **result);
static int compare_entries(const struct dirent **a, const struct dirent **b);
static int parse_depth(const char *value, size_t *result);
static int print_tree(const char *path, size_t depth, const bool *ancestors, const DTreeOptions *options, DTreeStats *stats);

static void print_help(void) {
    puts("Usage: dtree [options] [directory]\n"
         "\nPrint a directory tree. The default directory is '.'\n"
         "\nOptions:\n"
         "  -h, --help  Show this help and exit\n"
         "  -a, --dot   Include hidden files and directories\n"
         "  -p, --perm  Show file and directory permissions\n"
         "  -d N        Show up to N levels below the root (minimum: 1; default: 1)\n"
         "              The attached form -d3 is also accepted\n"
         "  --          End options; treat the next argument as a directory\n"
         "\nExamples:\n"
         "  dtree\n"
         "  dtree --dot ~/projects\n"
         "  dtree -ap .\n"
         "  dtree -d3 ~/projects\n"
         "  dtree -- -directory");
}

int main(int argc, char **argv) {
    const char *root = NULL;
    bool end_options = false;
    bool show_help = false;
    DTreeOptions options = {false, false, isatty(STDOUT_FILENO) != 0, DEFAULT_DEPTH};
    DTreeStats stats = {0};
    struct stat info;

    // Parse options without relying on platform-specific long-option APIs.
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!end_options && strcmp(arg, "--") == 0) {
            end_options = true;
        } else if (!end_options && arg[0] == '-' && arg[1] != '\0') {
            if (strcmp(arg, "--help") == 0) {
                show_help = true;
            } else if (strcmp(arg, "--dot") == 0) {
                options.show_hidden = true;
            } else if (strcmp(arg, "--perm") == 0) {
                options.show_permissions = true;
            } else if (arg[1] != '-') {
                for (size_t j = 1; arg[j] != '\0'; j++) {
                    switch (arg[j]) {
                        case 'h': show_help = true; break;
                        case 'a': options.show_hidden = true; break;
                        case 'p': options.show_permissions = true; break;
                        case 'd': {
                            const char *value = arg + j + 1;
                            if (*value == '\0') {
                                if (i + 1 >= argc) {
                                    fprintf(stderr, "dtree: -d requires a depth\nTry 'dtree --help'.\n");
                                    return EXIT_FAILURE;
                                }
                                value = argv[++i];
                            }
                            if (parse_depth(value, &options.max_depth) != 0) {
                                return EXIT_FAILURE;
                            }
                            // The rest of this argument belongs to the depth value.
                            j = strlen(arg) - 1;
                            break;
                        }
                        default:
                            fprintf(stderr, "dtree: unknown option '-%c'\nTry 'dtree --help'.\n", arg[j]);
                            return EXIT_FAILURE;
                    }
                }
            } else {
                fprintf(stderr, "dtree: unknown option '%s'\nTry 'dtree --help'.\n", arg);
                return EXIT_FAILURE;
            }
        } else if (root == NULL) {
            root = arg;
        } else {
            fprintf(stderr, "dtree: expected at most one directory\nTry 'dtree --help'.\n");
            return EXIT_FAILURE;
        }
    }

    if (show_help) {
        print_help();
        return EXIT_SUCCESS;
    }
    if (root == NULL) {
        root = ".";
    }
    if (stat(root, &info) != 0) {
        perror(root);
        return EXIT_FAILURE;
    }
    if (!S_ISDIR(info.st_mode)) {
        fprintf(stderr, "dtree: %s: not a directory\n", root);
        return EXIT_FAILURE;
    }

    print_name(root, info.st_mode, &options);
    int result = print_tree(root, 0, NULL, &options, &stats);
    printf("\n%zu director%s, %zu file%s\n", stats.directories,
           stats.directories == 1 ? "y" : "ies", stats.files,
           stats.files == 1 ? "" : "s");

    if (fflush(stdout) == EOF) {
        perror("dtree: stdout");
        return EXIT_FAILURE;
    }
    return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * Print sorted entries up to the requested depth. Each ancestor flag keeps a vertical
 * branch visible while that ancestor still has siblings to print.
 */
static int print_tree(const char *path, size_t depth, const bool *ancestors,
                      const DTreeOptions *options, DTreeStats *stats) {
    if (depth >= options->max_depth) {
        return 0;
    }

    struct dirent **entries = NULL;
    int count = scandir(path, &entries,
                        options->show_hidden ? include_entry : include_visible_entry,
                        compare_entries);
    if (count < 0) {
        perror(path);
        return -1;
    }

    if (depth >= SIZE_MAX / sizeof(bool)) {
        fprintf(stderr, "dtree: directory nesting is too deep\n");
        free_entries(entries, count);
        return -1;
    }
    bool *child_ancestors = malloc((depth + 1) * sizeof(*child_ancestors));
    if (child_ancestors == NULL) {
        perror("malloc");
        free_entries(entries, count);
        return -1;
    }
    if (depth > 0) {
        memcpy(child_ancestors, ancestors, depth * sizeof(*ancestors));
    }

    int result = 0;
    for (int i = 0; i < count; i++) {
        char *child_path = NULL;
        struct stat info;
        bool is_last = i == count - 1;

        if (build_path(path, entries[i]->d_name, &child_path) != 0) {
            result = -1;
            break;
        }
        // Inspect links themselves so directory links cannot cause cycles.
        if (lstat(child_path, &info) != 0) {
            perror(child_path);
            free(child_path);
            result = -1;
            continue;
        }

        for (size_t j = 0; j < depth; j++) {
            fputs(ancestors[j] ? "│   " : "    ", stdout);
        }
        fputs(is_last ? "└── " : "├── ", stdout);
        print_name(entries[i]->d_name, info.st_mode, options);

        if (S_ISDIR(info.st_mode)) {
            stats->directories++;
            child_ancestors[depth] = !is_last;
            if (print_tree(child_path, depth + 1, child_ancestors, options, stats) != 0) {
                result = -1;
            }
        } else {
            stats->files++;
        }
        free(child_path);
    }

    free(child_ancestors);
    free_entries(entries, count);
    return result;
}

/** Join a parent path and entry name. The caller frees the result. */
static int build_path(const char *parent, const char *name, char **result) {
    size_t parent_len = strlen(parent);
    size_t name_len = strlen(name);
    bool needs_separator = parent_len > 0 && parent[parent_len - 1] != '/';
    size_t extra = needs_separator ? 2 : 1;
    if (parent_len > SIZE_MAX - extra || name_len > SIZE_MAX - extra - parent_len) {
        fprintf(stderr, "dtree: path is too long\n");
        return -1;
    }
    size_t length = parent_len + name_len + extra;
    char *buffer = malloc(length);
    if (buffer == NULL) {
        perror("malloc");
        return -1;
    }
    snprintf(buffer, length, "%s%s%s", parent, needs_separator ? "/" : "", name);
    *result = buffer;
    return 0;
}

/** Accept positive decimal depths without signs, whitespace, or overflow. */
static int parse_depth(const char *value, size_t *result) {
    size_t depth = 0;
    if (*value == '\0') {
        goto invalid;
    }
    for (size_t i = 0; value[i] != '\0'; i++) {
        if (value[i] < '0' || value[i] > '9') {
            goto invalid;
        }
        size_t digit = (size_t)(value[i] - '0');
        if (depth > (SIZE_MAX - digit) / 10) {
            goto invalid;
        }
        depth = depth * 10 + digit;
    }
    if (depth == 0) {
        fprintf(stderr, "dtree: depth must be at least 1\n");
        return -1;
    }
    *result = depth;
    return 0;

invalid:
    fprintf(stderr, "dtree: invalid depth '%s': expected a positive integer in range\n", value);
    return -1;
}

static int compare_entries(const struct dirent **a, const struct dirent **b) {
    return strcmp((*a)->d_name, (*b)->d_name);
}

// Never traverse the current or parent directory entries.
static int include_entry(const struct dirent *entry) {
    return strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0;
}

static int include_visible_entry(const struct dirent *entry) {
    return entry->d_name[0] != '.';
}

/** Print the file type and Unix permissions, including special mode bits. */
static void print_permissions(mode_t mode) {
    char type = '?';
    if (S_ISDIR(mode)) type = 'd';
    else if (S_ISREG(mode)) type = '-';
    else if (S_ISLNK(mode)) type = 'l';
    else if (S_ISCHR(mode)) type = 'c';
    else if (S_ISBLK(mode)) type = 'b';
    else if (S_ISFIFO(mode)) type = 'p';
    else if (S_ISSOCK(mode)) type = 's';

    const mode_t bits[] = {S_IRUSR, S_IWUSR, S_IXUSR, S_IRGRP, S_IWGRP,
                           S_IXGRP, S_IROTH, S_IWOTH, S_IXOTH};
    char permissions[11] = {0};
    permissions[0] = type;
    for (size_t i = 0; i < 9; i++) {
        permissions[i + 1] = (mode & bits[i]) ? "rwx"[i % 3] : '-';
    }
    if (mode & S_ISUID) permissions[3] = (mode & S_IXUSR) ? 's' : 'S';
    if (mode & S_ISGID) permissions[6] = (mode & S_IXGRP) ? 's' : 'S';
    if (mode & S_ISVTX) permissions[9] = (mode & S_IXOTH) ? 't' : 'T';
    printf("[%s] ", permissions);
}

static void print_name(const char *name, mode_t mode, const DTreeOptions *options) {
    if (options->show_permissions) {
        print_permissions(mode);
    }
    if (options->use_color && S_ISDIR(mode)) {
        printf("%s%s%s\n", COLOR_BLUE, name, COLOR_RESET);
    } else if (options->use_color && S_ISREG(mode) &&
               (mode & (S_IXUSR | S_IXGRP | S_IXOTH))) {
        printf("%s%s%s\n", COLOR_EXECUTABLE, name, COLOR_RESET);
    } else {
        printf("%s\n", name);
    }
}

// scandir allocates each entry and the array that holds them.
static void free_entries(struct dirent **entries, int count) {
    for (int i = 0; i < count; i++) {
        free(entries[i]);
    }
    free(entries);
}
