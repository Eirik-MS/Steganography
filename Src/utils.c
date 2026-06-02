#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

#include "utils.h"


char *build_filepath(const char *dir, const char *filename) {
    if (filename == NULL || filename[0] == '\0') return NULL;

    if (dir == NULL || dir[0] == '\0') dir = "./";

    size_t dir_len = strlen(dir);
    size_t file_len = strlen(filename);

    // Strip trailing slashes from dir
    if (dir_len > 2 && dir[dir_len - 1] == '/') {
        dir_len--;
    }
    // Strip leading slashes from filename
    if (file_len > 0 && filename[0] == '/') {
        filename++;
        file_len--;
    }
    if (file_len == 0) return NULL;  // filename was just a slash

    // Allocate: dir + '/' + filename + '\0'
    char *result = malloc(dir_len + 1 + file_len + 1);
    if (result == NULL) return NULL;

    memcpy(result, dir, dir_len);
    result[dir_len] = '/';
    memcpy(result + dir_len + 1, filename, file_len);
    result[dir_len + 1 + file_len] = '\0';

    #ifdef VERBOSE_DEBUG
    printf("Constructed filepath: %s\n", result);
    #endif

    return result;
}

int verify_make_folder(char * filename){
    struct stat st;

    // 1. Check if the directory already exists (using stat)
    if (stat(filename, &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            printf("Info: Directory '%s' already exists.\n", filename);
            return 1; 
        } else {
            perror("Error");
            fprintf(stderr, "Path %s exists but is not a directory.\n", filename);
            return 0; // Failure
        }
    }

    // 2. If stat failed (meaning the path does not exist), try to create it.
    if (mkdir(filename, 0755) == 0) {
        printf("Info: Directory '%s' created successfully.\n", filename);
        return 1;
    } else {
        perror("mkdir failed");
        return 0;
    }
}



void free_stringlist(StringList_t * list){
    for (int i = 0; i < list->count; ++i) {
        free(list->items[i]);
    }
    free(list->items);
    free(list);
}