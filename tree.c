#include "tree.h"
#include "index.h"
#include "pes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// Forward declaration
int object_write(ObjectType type, const void *data, size_t len, ObjectID *id_out);

#define MODE_FILE      0100644
#define MODE_EXEC      0100755
#define MODE_DIR       0040000
uint32_t get_file_mode(const char *path) {
    struct stat st;
    if (lstat(path, &st) != 0) return 0;

    if (S_ISDIR(st.st_mode))  return 0040000; // MODE_DIR
    if (st.st_mode & S_IXUSR) return 0100755; // MODE_EXEC
    return 0100644; // MODE_FILE
}
// ─── PROVIDED (MUST BE IN THE FILE) ──────────────────────────────────────────

int tree_parse(const void *data, size_t len, Tree *tree_out) {
    tree_out->count = 0;
    const uint8_t *ptr = (const uint8_t *)data;
    const uint8_t *end = ptr + len;
    while (ptr < end && tree_out->count < MAX_TREE_ENTRIES) {
        TreeEntry *entry = &tree_out->entries[tree_out->count];
        const uint8_t *space = memchr(ptr, ' ', end - ptr);
        if (!space) return -1;
        char mode_str[16] = {0};
        memcpy(mode_str, ptr, space - ptr);
        entry->mode = strtol(mode_str, NULL, 8);
        ptr = space + 1;
        const uint8_t *null_byte = memchr(ptr, '\0', end - ptr);
        if (!null_byte) return -1;
        strncpy(entry->name, (char *)ptr, sizeof(entry->name) - 1);
        ptr = null_byte + 1;
        if (ptr + HASH_SIZE > end) return -1;
        memcpy(entry->hash.hash, ptr, HASH_SIZE);
        ptr += HASH_SIZE;
        tree_out->count++;
    }
    return 0;
}

static int compare_tree_entries(const void *a, const void *b) {
    return strcmp(((const TreeEntry *)a)->name, ((const TreeEntry *)b)->name);
}

int tree_serialize(const Tree *tree, void **data_out, size_t *len_out) {
    size_t max_size = tree->count * 300;
    uint8_t *buffer = malloc(max_size);
    if (!buffer) return -1;
    Tree sorted = *tree;
    qsort(sorted.entries, sorted.count, sizeof(TreeEntry), compare_tree_entries);
    size_t offset = 0;
    for (int i = 0; i < sorted.count; i++) {
        int written = sprintf((char *)buffer + offset, "%o %s", sorted.entries[i].mode, sorted.entries[i].name);
        offset += written + 1;
        memcpy(buffer + offset, sorted.entries[i].hash.hash, HASH_SIZE);
        offset += HASH_SIZE;
    }
    *data_out = buffer;
    *len_out = offset;
    return 0;
}

// ─── TODO: The Recursive Logic ───────────────────────────────────────────────

static int build_tree_recursive(const Index *index, int start, int end, int prefix_len, ObjectID *id_out) {
    Tree tree; tree.count = 0;
    for (int i = start; i < end; ) {
        const IndexEntry *entry = &index->entries[i];
        const char *rel = entry->path + prefix_len;
        const char *slash = strchr(rel, '/');
        if (!slash) {
            TreeEntry *te = &tree.entries[tree.count++];
            te->mode = entry->mode;
            strncpy(te->name, rel, sizeof(te->name)-1);
            te->hash = entry->hash;
            i++;
        } else {
            char dname[256]; size_t dlen = slash - rel;
            strncpy(dname, rel, dlen); dname[dlen] = '\0';
            int s_end = i;
            while (s_end < end) {
                const char *next = index->entries[s_end].path + prefix_len;
                if (strncmp(next, dname, dlen) == 0 && next[dlen] == '/') s_end++;
                else break;
            }
            ObjectID sub_hash;
            build_tree_recursive(index, i, s_end, prefix_len + dlen + 1, &sub_hash);
            TreeEntry *te = &tree.entries[tree.count++];
            te->mode = MODE_DIR; strncpy(te->name, dname, sizeof(te->name)-1);
            te->hash = sub_hash;
            i = s_end;
        }
    }
    void *d; size_t l;
    tree_serialize(&tree, &d, &l);
    object_write(OBJ_TREE, d, l, id_out);
    free(d);
    return 0;
}

int tree_from_index(ObjectID *id_out) {
    Index idx;
    if (index_load(&idx) != 0) return -1;
    return build_tree_recursive(&idx, 0, idx.count, 0, id_out);
}
