#include "nelva/io/project.h"
#include <stdio.h>
#include <string.h>

/* Simple CRC32 implementation */
static u32 crc32(const u8 *data, nelva_size_t len) {
    u32 crc = 0xFFFFFFFF;
    for (nelva_size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ (0xEDB88320 & (-(crc & 1)));
        }
    }
    return ~crc;
}

nelva_result_t nelva_project_save(const char *path, const nelva_project_t *proj) {
    FILE *f = fopen(path, "wb");
    if (!f) NELVA_FAIL(NELVA_ERR_IO, "Failed to open project for writing");

    nelva_project_t temp = *proj;
    temp.magic = NELVA_PROJECT_MAGIC;
    temp.version = NELVA_PROJECT_VER;
    
    /* Calculate checksum over everything except the checksum field */
    temp.checksum = crc32((const u8 *)&temp, offsetof(nelva_project_t, checksum));
    
    if (fwrite(&temp, sizeof(temp), 1, f) != 1) {
        fclose(f);
        NELVA_FAIL(NELVA_ERR_IO, "Failed to write project data");
    }

    fclose(f);
    return NELVA_OK;
}

nelva_result_t nelva_project_load(const char *path, nelva_project_t *out_proj) {
    FILE *f = fopen(path, "rb");
    if (!f) NELVA_FAIL(NELVA_ERR_IO, "Failed to open project");

    if (fread(out_proj, sizeof(*out_proj), 1, f) != 1) {
        fclose(f);
        NELVA_FAIL(NELVA_ERR_IO, "Failed to read project data");
    }
    fclose(f);

    if (out_proj->magic != NELVA_PROJECT_MAGIC) {
        NELVA_FAIL(NELVA_ERR_PARSE, "Not a valid Nelva project file");
    }

    u32 expected = crc32((const u8 *)out_proj, offsetof(nelva_project_t, checksum));
    if (out_proj->checksum != expected) {
        NELVA_FAIL(NELVA_ERR_PARSE, "Project file corrupt (checksum mismatch)");
    }

    return NELVA_OK;
}