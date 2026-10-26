/**
* Copyright (c) 2026 VASU MAKADIA
*
* Licensed under the MIT License.
* See the LICENSE file in the project root for details.
*/


/**
* dtree - a simple, cross-platform directory tree utility.
* 
* Usage:
*   ./dtree
*   ./dtree /path/to/directory
*
* Build on Linux or MacOS:
* cc -std=c11 -Wall -Wextra -Wpedantic -o dtree main.c
*/

#define _POSIX_C_SOURCE 200809L
#ifndef __APPLE__
#define _DEFAULT_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>
#include <stdbool.h>
#include <sys/stat.h>

// ANSI terminal colors
#define COLOR_BLUE "\033[1;34m"
#define COLOR_RESET "\033[0m"

// stats collected during traversal
typedef struct {
    size_t directories;
    size_t files;
} DTreeStats;

// Function declarations
static int print_tree (const char *path, size_t depth, const bool *ancestors, DTreeStats *stats);
static int build_path (const char *parent, const char *name, char **result);
static int compare_entries (const struct dirent **a, const struct dirent **b);
static int is_ignored_entry (const struct dirent *entry);
static void print_entry (const char *name, bool is_directory, bool is_last, size_t depth, const bool *ancestors);
static void free_entries (struct dirent **entries, int count);

/**
* Program entry point
* 
* Uses the current directory by default or accepts one directory
* path as a command-line argument
*/
int main (int argc, char **argv) {
    
    const char *root = argc > 1 ? argv[1] : ".";
    DTreeStats stats = {0};
    struct stat info;

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [directory]\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (stat(root, &info) != 0) {
        perror(root);
        return EXIT_FAILURE;
    }

    if (!S_ISDIR(info.st_mode)) {
        fprintf(stderr, "%s: not a directory\n", root);
        return EXIT_FAILURE;
    }

    printf("%s%s%s\n", COLOR_BLUE, root, COLOR_RESET);

    if (print_tree(root, 0, NULL, &stats) != 0) {
        return EXIT_FAILURE;
    }

    printf(
        "\n%zu director%s, %zu file%s\n", 
        stats.directories,
        stats.directories <= 1 ? "y" : "ies",
        stats.files,
        stats.files == 1 ? "" : "s"
    );

    return EXIT_SUCCESS;

}

/**
* Recursively traverse a directory and prints its entries.
*
* the entries are sorted before printing so that the final entry
* received the correct branch connector
*
* ancestors[i] indicates whether the ancestor at depth i has more
* siblings, determining whether a vertical line is needed or not
*/
static int print_tree (const char *path, size_t depth, const bool *ancestors, DTreeStats *stats) {
    struct dirent **entries = NULL;

    int count = scandir(path, &entries, is_ignored_entry, compare_entries);

    if (count < 0) {
        perror(path);
        return -1;
    }

    bool *child_ancestors = malloc((depth + 1) * sizeof(bool));

    if (child_ancestors == NULL) {
        perror("malloc");
        free_entries(entries, count);
        return -1;
    }

    if (depth > 0) {
        memcpy(child_ancestors, ancestors, depth * sizeof(bool));
    }

    for (int i = 0; i < count; i++) {
        char *child_path = NULL;
        struct stat info;
        bool is_last = i == count - 1;

        if (build_path(path, entries[i] -> d_name, &child_path) != 0) {
            free(child_ancestors);
            free_entries(entries, count);
            return -1;
        }

        /**
         * lstat() inspects the entry instead of following symbolic links,
         * preventing recursive link traversal
         */
        if (lstat(child_path, &info) != 0) {
            perror(child_path);
            free(child_path);
            continue;
        }

        bool is_directory = S_ISDIR(info.st_mode);

        print_entry(entries[i] -> d_name, is_directory, is_last, depth+1, ancestors);

        if (is_directory) {
            stats -> directories++;
            child_ancestors[depth] = !is_last;

            if (print_tree(child_path, depth+1, child_ancestors, stats) != 0) {
                free(child_path);
                free(child_ancestors);
                free_entries(entries, count);
                return -1;
            } 
        } else {
            stats -> files++;
        }

        free(child_path);
    }

    free(child_ancestors);
    free_entries(entries, count);

    return 0;
}

/**
 * Creates a dynamically allocated path from a parent and child
 * The caller owns the resulting string and free that
 */
static int build_path (const char *parent, const char *name, char **result) {
    size_t parent_len = strlen(parent);
    size_t name_len = strlen(name);

    bool needs_separator = (parent_len > 0 && parent[parent_len - 1] != '/');

    size_t length = parent_len + name_len + (needs_separator ? 1 : 0) + 1;

    char *buffer = malloc(length);

    if (buffer == NULL) {
        perror("malloc");
        return -1;
    }

    snprintf(buffer, length, "%s%s%s", parent, needs_separator ? "/" : "", name);

    *result = buffer;

    return 0;
}

/**
 * Compares all directory entries by name for alphabetical sorting order
 */
static int compare_entries (const struct dirent **a, const struct dirent **b) {
    return strcmp((*a) -> d_name, (*b) -> d_name);
}

/**
 * Excludes "." and ".." from directory listing
 * Return zero tells scandir() to skip the entry
 */
static int is_ignored_entry (const struct dirent *entry) {
    return strcmp (entry -> d_name, ".") != 0 && strcmp(entry -> d_name, "..") != 0;
}

/**
 * Prints an entry with the appropriate tree connectors,
 * indentation, and directory color
 */
static void print_entry (const char *name, bool _is_directory, bool is_last, size_t depth, const bool *ancestors) {
    for (size_t i = 0; i+1 < depth; i++) {
        printf("%s", ancestors[i] ? "│   " : "    ");
    }

    printf("%s", is_last ? "└── " : "├── ");

    if (_is_directory) {
        printf("%s%s%s\n", COLOR_BLUE, name, COLOR_RESET);
    } else {
        printf("%s\n", name);
    }
}

/**
 * Frees the entries and array allocated by scandir()
 */
static void free_entries (struct dirent **entries, int count) {
    for (int i = 0; i < count; i++) {
        free(entries[i]);
    }

    free(entries);
}