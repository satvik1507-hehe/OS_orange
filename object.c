// object.c — Content-addressable object store
#include "pes.h"
#include <string.h>
#include <openssl/evp.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

void hash_to_hex(const ObjectID *id, char *hex_out) {
    for (int i = 0; i < HASH_SIZE; i++) {
        sprintf(hex_out + i * 2, "%02x", id->hash[i]);
    }
    hex_out[HASH_HEX_SIZE] = '\0';
}

int hex_to_hash(const char *hex, ObjectID *id_out) {
    if (strlen(hex) < HASH_HEX_SIZE) return -1;
    for (int i = 0; i < HASH_SIZE; i++) {
        unsigned int byte;
        if (sscanf(hex + i * 2, "%2x", &byte) != 1) return -1;
        id_out->hash[i] = (uint8_t)byte;
    }
    return 0;
}

void compute_hash(const void *data, size_t len, ObjectID *id_out) {
    unsigned int hash_len;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ctx, EVP_sha256(), NULL);
    EVP_DigestUpdate(ctx, data, len);
    EVP_DigestFinal_ex(ctx, id_out->hash, &hash_len);
    EVP_MD_CTX_free(ctx);
}

void object_path(const ObjectID *id, char *path_out, size_t path_size) {
    char hex[HASH_HEX_SIZE + 1];
    hash_to_hex(id, hex);
    snprintf(path_out, path_size, "%s/%.2s/%s", OBJECTS_DIR, hex, hex + 2);
}

int object_exists(const ObjectID *id) {
    char path[512];
    object_path(id, path, sizeof(path));
    return access(path, F_OK) == 0;
}

int object_write(ObjectType type, const void *data, size_t len, ObjectID *id_out) {
    const char *type_str;
    switch (type) {
        case OBJ_BLOB:   type_str = "blob";   break;
        case OBJ_TREE:   type_str = "tree";   break;
        case OBJ_COMMIT: type_str = "commit"; break;
        default: return -1;
    }

    char header[64];
    int header_len = sprintf(header, "%s %zu", type_str, len);
    header_len++;

    size_t full_len = header_len + len;
    uint8_t *full_object = malloc(full_len);
    if (!full_object) return -1;

    memcpy(full_object, header, header_len);
    memcpy(full_object + header_len, data, len);
    compute_hash(full_object, full_len, id_out);

    if (object_exists(id_out)) { free(full_object); return 0; }

    char hex[HASH_HEX_SIZE + 1];
    hash_to_hex(id_out, hex);
    char shard_dir[512];
    snprintf(shard_dir, sizeof(shard_dir), "%s/%.2s", OBJECTS_DIR, hex);
    mkdir(shard_dir, 0755);

    char final_path[512];
    object_path(id_out, final_path, sizeof(final_path));
    char tmp_path[520];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", final_path);

    int fd = open(tmp_path, O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd < 0) { free(full_object); return -1; }

    ssize_t written = write(fd, full_object, full_len);
    free(full_object);
    if (written < 0 || (size_t)written != full_len) { close(fd); unlink(tmp_path); return -1; }

    fsync(fd); close(fd);
    if (rename(tmp_path, final_path) != 0) { unlink(tmp_path); return -1; }
    int dir_fd = open(shard_dir, O_RDONLY);
    if (dir_fd >= 0) { fsync(dir_fd); close(dir_fd); }
    return 0;
}

int object_read(const ObjectID *id, ObjectType *type_out, void **data_out, size_t *len_out) {
    // Step 1: Get the file path and read the file
    char path[512];
    object_path(id, path, sizeof(path));

    FILE *f = fopen(path, "rb");
    if (!f) return -1;

    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (file_size <= 0) { fclose(f); return -1; }

    uint8_t *file_data = malloc(file_size);
    if (!file_data) { fclose(f); return -1; }

    size_t bytes_read = fread(file_data, 1, file_size, f);
    fclose(f);
    if ((long)bytes_read != file_size) { free(file_data); return -1; }

    // Step 2: Verify integrity
    ObjectID computed_id;
    compute_hash(file_data, file_size, &computed_id);
    if (memcmp(computed_id.hash, id->hash, HASH_SIZE) != 0) {
        free(file_data); return -1;
    }

    // Step 3: Parse the header
    uint8_t *null_byte = memchr(file_data, '\0', file_size);
    if (!null_byte) { free(file_data); return -1; }

    size_t header_len = null_byte - file_data;
    char header[128];
    if (header_len >= sizeof(header)) { free(file_data); return -1; }
    memcpy(header, file_data, header_len);
    header[header_len] = '\0';

    if (strncmp(header, "blob ", 5) == 0) *type_out = OBJ_BLOB;
    else if (strncmp(header, "tree ", 5) == 0) *type_out = OBJ_TREE;
    else if (strncmp(header, "commit ", 7) == 0) *type_out = OBJ_COMMIT;
    else { free(file_data); return -1; }

    // Step 4: Extract data
    size_t data_offset = header_len + 1;
    size_t data_len = file_size - data_offset;

    void *data_buf = malloc(data_len + 1);
    if (!data_buf) { free(file_data); return -1; }
    memcpy(data_buf, file_data + data_offset, data_len);
    ((char *)data_buf)[data_len] = '\0';

    free(file_data);
    *data_out = data_buf;
    *len_out = data_len;
    return 0;
}
