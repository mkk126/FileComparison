//Compiler warns without this here for some reason, even though I dont use any of the functions it enables. I guess it just needs to be there for some of the headers to work or something?
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>      
#include <stdlib.h>    
#include <string.h>     
#include <ctype.h>     
#include <fcntl.h>     
#include <unistd.h>     
#include <dirent.h>     
#include <sys/stat.h>  
#include <math.h>      
//Traversing directories must have .txt but explicit user arguments do not need it
#define FILE_SUFFIX ".txt"
// Update buffer here for read() size changes. Google said 4096 is the best for normal operation
#define READ_SIZE 4096
//stores one unique word from a file.
//Actual string, count, frequency after math, pointer to next word
typedef struct wordNode {
    char *word;
    int count;
    double freq;
    struct wordNode *next;
} wordNode;
//stores all data for one file.
//Path, Head of the wordNode linkedlist, total wc
typedef struct fileData {
    char *path;
    int wordCount;
    wordNode *words;
} fileData;
//stores one Comparison result for two files.
//names, total wc, Jensen-Shannon distance
typedef struct compareStruct {
    char *file1;
    char *file2;
    int total_words;
    double jsd;
} compareStruct;
//using struct as modifiable array
// arr pointer, how many files in list, how full array is
typedef struct fileList {
    int size;
    int capacity;
    fileData *arr;
} fileList;
// returns the basename of a path. "root/home/bruh.txt" becomes "bruh.txt".
 char *cullPath(char *path) {
     char *slash = strrchr(path, '/');
    if (slash == NULL) {
        return path;
    }
    return slash + 1;
}
// if file or direction starts with period ignore it per PDF
int checkException(char *path) {
    return cullPath(path)[0] == '.';
}
// Makes sure file ends with .txt. C doesnt have a way to do it in a library cause it's stupid like that :(
int hasSuffix(char *name, char *suffix) {
    int nameLen = strlen(name);
    int suffixLen = strlen(suffix);
    if (suffixLen > nameLen) {
        return 0;
    }
    return strcmp(name + nameLen - suffixLen, suffix) == 0;
}
//Checks if a character counts as a word character (letters, numbers, or hyphens)
int countsAsWordChar(char c) {
    return isalnum((unsigned char)c) || c == '-';
}
//Creates wordnode for a new word with count 1 and frequency 0.0.
wordNode *makeWord(char *word) {
    wordNode *node = malloc(sizeof(wordNode));
    node->word = strdup(word);
    node->count = 1;
    node->freq = 0.0;
    node->next = NULL;
    return node;
}
// Inserts word into the linked list in sorted order, or increments count if it exists.
void sortedWordInsert(wordNode **head, char *word) {
    wordNode *prev = NULL;
    wordNode *curr = *head;
    //find correct spot
    while (curr != NULL && strcmp(curr->word, word) < 0) {
        prev = curr;
        curr = curr->next;
    }
    //if its there already increment
    if (curr != NULL && strcmp(curr->word, word) == 0) {
        curr->count++;
        return;
    }
    // Otherwise make a new node and insert it
    wordNode *node = makeWord(word);
    node->next = curr;
    if (prev == NULL) {
        *head = node;
    } else {
        prev->next = node;
    }
}
//Computes frequency for every word in a file and updates
void computeFrequencies(fileData *file) {
    wordNode *curr = file->words;
    while (curr != NULL) {
        curr->freq = (double) curr->count / file->wordCount;
        curr = curr->next;
    }
}
//Adds a file to the file list, resizing the array if necessary.
void listAddFile(fileList *list, fileData file) {
    if (list->size == list->capacity) {
        if (list->capacity == 0) {
            list->capacity = 8;
        } else {
            list->capacity *= 2;
        }
        list->arr = realloc(list->arr, list->capacity * sizeof(fileData));
    }
    list->arr[list->size] = file;
    list->size++;
}
// Checks if a file with the same path is already in the list to avoid duplicates.
int fileAlreadyThere(fileList *list, char *path) {
    int i;
    for (i = 0; i < list->size; i++) {
        if (strcmp(list->arr[i].path, path) == 0) {
            return 1;
        }
    }
    return 0;
}
//Reads one file, tokenizes it, and builds the word list and counts for that file.
int readFile(fileData *file) {
    int fd = open(file->path, O_RDONLY);
    // If the file cannot be opened, print an error and return failure.
    if (fd < 0) {
        perror(file->path);
        return -1;
    }
    char buffer[READ_SIZE];
    char *word = NULL;
    int word_len = 0;
    int word_cap = 0;
    int bytes_read;
    // Read the file chunk by chunk until EOF.
    while ((bytes_read = read(fd, buffer, READ_SIZE)) > 0) {
        int i;
        // Process every character in this chunk.
        for (i = 0; i < bytes_read; i++) {
            char c = buffer[i];
            // If this is whitespace, the current word ends here.
            if (isspace((unsigned char)c)) {
                if (word_len > 0) {
                    word[word_len] = '\0';
                    sortedWordInsert(&file->words, word);
                    file->wordCount++;
                    word_len = 0;
                }
            }
            // If this is a valid word character, add it to the current word.
            else if (countsAsWordChar(c)) {
                if (word_len + 2 >= word_cap) {
                    if (word_cap == 0) {
                        word_cap = 16;
                    } else {
                        word_cap *= 2;
                    }
                    word = realloc(word, word_cap);
                }
                word[word_len] = tolower((unsigned char)c);
                word_len++;
            }
            // Otherwise it is punctuation or some other ignored character and do nothing
        }
    }

    // If there was an error reading the file, print an error and return failure.
    if (bytes_read < 0) {
        perror(file->path);
        free(word);
        close(fd);
        return -1;
    }

    //If a file doesn't have a space at the end, program will drop the last word. This checks for that if necessary
    if (word_len > 0) {
        word[word_len] = '\0';
        sortedWordInsert(&file->words, word);
        file->wordCount++;
    }

    //free buffer and close the file
    free(word);
    close(fd);

    // If the file had no words, skip it so it doesnt fuck with frequencies
    if (file->wordCount == 0) {
        return -1;
    }

    //compute frequencies at the end after all edge cases
    computeFrequencies(file);
    return 0;
}
//Forward declarations because compiler yells at me without these here
void traversePath(fileList *list, char *path);
void freeOneLinkedList(wordNode *head);
//Takes path and calls appropriate functions to do stuff with the file
void pathIntoFile(fileList *list, char *path) {
    fileData file;

    // Skip stuff we arent supposed to read
    if (checkException(path)) {
        return;
    }
    // skip already added file
    if (fileAlreadyThere(list, path)) {
        return;
    }

    //Startup record
    file.path = strdup(path);
    file.words = NULL;
    file.wordCount = 0;

    // If reading succeeds, keep the file.
    // Otherwise free the path and ignore the file.
    if (readFile(&file) == 0) {
        listAddFile(list, file);
    } else {
        freeOneLinkedList(file.words);
        free(file.path);
    }
}
//Traverses directory to process all files and subs.
void traverseDirectory(fileList *list, char *dir_path) {
    DIR *dir = opendir(dir_path);
    //Error check if cant open
    if (dir == NULL) {
        perror(dir_path);
        return;
    }
    struct dirent *entry;
    // Read each directory entry one by one, skipping hiddens
    while ((entry = readdir(dir)) != NULL) {
        char *child_path;
        if (entry->d_name[0] == '.') {
            continue;
        }
        // Allocate enough space for the directory path, a slash, the entry name, and a null terminator.
        child_path = malloc(strlen(dir_path) + strlen(entry->d_name) + 2);
        // Build the full child path.
        strcpy(child_path, dir_path);
        strcat(child_path, "/");
        strcat(child_path, entry->d_name);
        // Recursively process this path.
        traversePath(list, child_path);
        // Free the temporary child path.
        free(child_path);
    }
    closedir(dir);
}
//Decides if a path is a directory or file and processes it accordingly.
void traversePath(fileList *list, char *path) {
    struct stat st;
    // Skip hidden 
    if (checkException(path)) {
        return;
    }
    // return if fail
    if (stat(path, &st) < 0) {
        perror(path);
        return;
    }
    // If this path is a directory, recurse into it.
    if (S_ISDIR(st.st_mode)) {
        traverseDirectory(list, path);
    }
    // If this path is a regular file, include it only if suffix matches.
    else if (S_ISREG(st.st_mode)) {
        if (hasSuffix(cullPath(path), FILE_SUFFIX)) {
            pathIntoFile(list, path);
        }
    }
}
//Compute one Kullback-Leibler divergence term for one word.
double kullbackLeiberTermCompute(double fi, double mean) {
    if (fi == 0.0) {
        return 0.0;
    }
    return fi * log2(fi / mean);
}
//Computes the Jensen-Shannon distance between two files. Traverse both linked lists together at once since we sorted em earlier
double computeJensenShannon(fileData *a, fileData *b) {
    wordNode *wA = a->words;
    wordNode *wB = b->words;

    double kld_a = 0.0;
    double kld_b = 0.0;

    //Walk lists until done
    while (wA != NULL || wB != NULL) {
        // If both words exist, compare them.
        if (wA != NULL && wB != NULL) {
            int cmp = strcmp(wA->word, wB->word);
            // Same word appears in both files
            if (cmp == 0) {
                double mean = (wA->freq + wB->freq) / 2.0;
                kld_a += kullbackLeiberTermCompute(wA->freq, mean);
                kld_b += kullbackLeiberTermCompute(wB->freq, mean);
                wA = wA->next;
                wB = wB->next;
            }
            // wA word comes first, so it appears only in file a
            else if (cmp < 0) {
                double mean = wA->freq / 2.0;
                kld_a += kullbackLeiberTermCompute(wA->freq, mean);
                wA = wA->next;
            }
            // wB word comes first, so it appears only in file b
            else {
                double mean = wB->freq / 2.0;
                kld_b += kullbackLeiberTermCompute(wB->freq, mean);
                wB = wB->next;
            }
        }
        // Only file a still has remaining words
        else if (wA != NULL) {
            double mean = wA->freq / 2.0;
            kld_a += kullbackLeiberTermCompute(wA->freq, mean);
            wA = wA->next;
        }
        // Only file b still has remaining words
        else {
            double mean = wB->freq / 2.0;
            kld_b += kullbackLeiberTermCompute(wB->freq, mean);
            wB = wB->next;
        }
    }
    // JSD is the square root of the average of the two KLD values
    return sqrt((kld_a + kld_b) / 2.0);
}
//compare function for qsort to sort by decreasing combined word count
int compareResults(const void *p1, const void *p2) {
    compareStruct *a = (compareStruct *) p1;
    compareStruct *b = (compareStruct *) p2;
    // Larger combined word count should come first.
    if (a->total_words < b->total_words) {
        return 1;
    }
    if (a->total_words > b->total_words) {
        return -1;
    }
    // Tie-break by file name
    if (strcmp(a->file1, b->file1) != 0) {
        return strcmp(a->file1, b->file1);
    }
    return strcmp(a->file2, b->file2);
}
// This frees one linked list of word nodes.
void freeOneLinkedList(wordNode *head) {
    wordNode *next;
    while (head != NULL) {
        next = head->next;
        free(head->word);
        free(head);
        head = next;
    }
}
// This frees all memory used by the file list.
void freeFileList(fileList *list) {
    int i;

    for (i = 0; i < list->size; i++) {
        free(list->arr[i].path);
        freeOneLinkedList(list->arr[i].words);
    }

    free(list->arr);
}
//Main execution of collecting files, comparing every unordered pair, sorting them, and printing them.
int main(int argc, char **argv) {
    fileList files;
    compareStruct *results;
    int result_count;
    int i, j, k;

    // The file list starts empty.
    files.arr = NULL;
    files.size = 0;
    files.capacity = 0;

    // The program needs at least one file or directory argument.
    if (argc < 2) {
        fprintf(stderr, "usage: %s file_or_dir [file_or_dir ...]\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Process every argument.
    for (i = 1; i < argc; i++) {
        struct stat st;
        //Error if cant access file or directory
        if (stat(argv[i], &st) < 0) {
            perror(argv[i]);
            continue;
        }
        // If it is a regular file, include it directly regardless of suffix.
        if (S_ISREG(st.st_mode)) {
            pathIntoFile(&files, argv[i]);
        }
        // If it is a directory, recursively traverse it.
        else if (S_ISDIR(st.st_mode)) {
            traverseDirectory(&files, argv[i]);
        }
    }
    //Two or less files means no comparisons to make, so print error and exit
    if (files.size < 2) {
        fprintf(stderr, "error: fewer than two files found\n");
        freeFileList(&files);
        return EXIT_FAILURE;
    }
    // Number of unordered pairs is n(n-1)/2.
    result_count = files.size * (files.size - 1) / 2;
    // Allocate the results array.
    results = malloc(result_count * sizeof(compareStruct));
    // Build every unordered comparison pair
    k = 0;
    for (i = 0; i < files.size; i++) {
        for (j = i + 1; j < files.size; j++) {
            results[k].file1 = files.arr[i].path;
            results[k].file2 = files.arr[j].path;
            results[k].total_words = files.arr[i].wordCount + files.arr[j].wordCount;
            results[k].jsd = computeJensenShannon(&files.arr[i], &files.arr[j]);
            k++;
        }
    }
    // Sort the comparisons by decreasing combined word count.
    qsort(results, result_count, sizeof(compareStruct), compareResults);
    // Print the results in the required format.
    for (i = 0; i < result_count; i++) {
        printf("%.5f %s %s\n", results[i].jsd, results[i].file1, results[i].file2);
    }
    // Free all allocated memory.
    free(results);
    freeFileList(&files);
    return 0;
}