#include <ini.h>
#include <pkex.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <elf.h>

#define ROUND_DOWN(n, a)    ((n) & ~((a) - 1))
#define ROUND_UP(n, a)      (((n) + ((a) - 1)) & ~((a) - 1))

struct pkini_data {
    char* name;
    size_t depcount;
    char** deps;
};

#define MATCH(s, n) strcmp(s, n) == 0

int pkxkit_global_read(struct pkini_data* data, const char* name, char* value) {
    if (strcmp(name, "name") == 0) {
        data->name = strdup(value);
    } else if (strcmp(name, "deps") == 0) {
        char* next_dep = strtok(value, ",");
        data->depcount = 1;
        data->deps = malloc(sizeof(char*));
        data->deps[0] = strdup(next_dep);
        while ((next_dep = strtok(NULL, ","))) {
            data->deps = reallocarray(data->deps, ++data->depcount, sizeof(char*));
            data->deps[data->depcount - 1] = strdup(next_dep);
        }
    } else {
        return 0;
    }

    return 1;
}

int pkxkit_handler(void* user, const char* section, const char* name, const char* value) {
    struct pkini_data* data = (struct pkini_data*)user;
    int ret = 1;
    if (MATCH(section, "global")) {
        ret = pkxkit_global_read(data, name, value);
    } else {
        return 0;   // error
    }

    return ret;
}

int main(int argc, char** argv) {
    struct pkini_data pkini_data = {0};

    printf("pkeX-tool, generates v%d.%d-compliant modules\n", PKX_VMAJ(PKEX_VER), PKX_VMIN(PKEX_VER));

    if (argc != 4) {
        fprintf(stderr, "Usage: %s <path/to/elf> <path/to/conf.ini> <path/to/out.pkex>\n", argv[0]);
        return 1;
    }

    // parse ini, puts fields to config data struct
    if (ini_parse(argv[2], pkxkit_handler, &pkini_data) < 0) {
        printf("Can't parse %s\n", argv[2]);
        return 2;
    }

    printf("Module %s\n", pkini_data.name);
    if (pkini_data.deps) {
        printf("Dependencies:\n");
        for (size_t i = 0; i < pkini_data.depcount; i++) {
            printf("\t%s\n", pkini_data.deps[i]);
        }
    } else {
        printf("No dependencies.\n");
    }

    // create the header
    struct pkex_header pkex;
    memset(&pkex, 0, sizeof(struct pkex_header));
    memcpy(&pkex.magic, PKEX_MAGIC, strlen(PKEX_MAGIC));
    pkex.version = PKEX_VER;
    pkex.stroffs = ROUND_UP(sizeof(struct pkex_header), 16);
    // create the tables
    size_t strtablen = strlen(pkini_data.name) + 1;
    uint8_t* dtab = calloc(sizeof(uint8_t), pkini_data.depcount + 1);
    if (pkini_data.deps) {
        for (size_t i = 0; i < pkini_data.depcount; i++) {
            char* depname = pkini_data.deps[i];
            strtablen += strlen(depname) + 1;
        }

        pkex.doffs = pkex.stroffs + ROUND_UP(strtablen, 16);
        pkex.e_offs = pkex.doffs + ROUND_UP(sizeof(uint8_t) * (pkini_data.depcount + 1), 16);
    } else {
        pkex.e_offs = pkex.stroffs + ROUND_UP(strtablen, 16);
    }
    strtablen = ROUND_UP(strtablen, 16);
    char* strtab = malloc(strtablen);
    memset(strtab, 0, strtablen);
    strcpy(strtab, pkini_data.name);
    pkex.name_offs = 0;
    for (size_t s = strlen(pkini_data.name) + 1, d = 0; s < strtablen && d < pkini_data.depcount;) {
        strcpy(&strtab[s], pkini_data.deps[d]);
        s += strlen(pkini_data.deps[d]) + 1;
        dtab[d] = s;
    }

    // create a new file, put the header first then the ELF.
    FILE* out = fopen(argv[3], "w");
    FILE* elf = fopen(argv[1], "r");
    if (!out || !elf) {
        fprintf(stderr, "Couldn't open files!\n");

        if (pkini_data.deps) {
            for (size_t i = 0; i < pkini_data.depcount; i++) {
                free(pkini_data.deps[i]);
            }
            free(pkini_data.deps);
        }
        free(pkini_data.name);
        free(strtab);
        free(dtab);
        return 3;
    }

    Elf64_Ehdr ehdr;
    int ret = fread(&ehdr, 1, sizeof(Elf64_Ehdr), elf) == sizeof(Elf64_Ehdr) ? 0 : -1;
    ret += strncmp(ehdr.e_ident, "\x7F" "ELF", 4) == 0 ? 0 : -1;
    ret += fwrite(&pkex, 1, sizeof(struct pkex_header), out) == sizeof(struct pkex_header) ? 0 : -1;
    ret += fseek(out, pkex.stroffs, SEEK_SET) == 0 ? 0 : -1;
    ret += fwrite(strtab, 1, strtablen, out) == strtablen ? 0 : -1;
    if (pkini_data.deps) {
        ret += fseek(out, pkex.doffs, SEEK_SET) == 0 ? 0 : -1;
        ret += fwrite(dtab, sizeof(uint8_t), pkini_data.depcount + 1, out) == pkini_data.depcount + 1 ? 0 : -1;
    }
    ret += fseek(out, pkex.e_offs, SEEK_SET) == 0 ? 0 : -1;
    ret += fseek(elf, 0, SEEK_SET) == 0 ? 0 : -1;

    char elf_stream[32];
    while (fread(elf_stream, 1, sizeof(elf_stream), elf) > 0) {
        if (fwrite(&elf_stream, 1, sizeof(elf_stream), out) != sizeof(elf_stream)) {
            ret--;
            break;
        }
    }

    if (ret != 0) {
        fprintf(stderr, "Error on file operations!\n");
    }

    // closing procedure
    if (pkini_data.deps) {
        for (size_t i = 0; i < pkini_data.depcount; i++) {
            free(pkini_data.deps[i]);
        }
        free(pkini_data.deps);
    }
    free(pkini_data.name);
    free(strtab);
    free(dtab);

    fclose(elf);
    fclose(out);
    return ret;
}
