#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define SECTOR_SIZE 2048
#define PVD_LBA 16
#define BOOT_REC_LBA 17
#define VDT_LBA 18
#define BOOT_CAT_LBA 64
#define BOOT_IMAGE_LBA 65

typedef struct {
    uint8_t e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint32_t e_entry;
    uint32_t e_phoff;
    uint32_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf32_Ehdr;

typedef struct {
    uint32_t p_type;
    uint32_t p_offset;
    uint32_t p_vaddr;
    uint32_t p_paddr;
    uint32_t p_filesz;
    uint32_t p_memsz;
    uint32_t p_flags;
    uint32_t p_align;
} Elf32_Phdr;

#define PT_LOAD 1

static uint32_t be32(uint32_t v) {
    return ((v & 0xFF) << 24) | ((v & 0xFF00) << 8) |
           ((v & 0xFF0000) >> 8) | ((v & 0xFF000000) >> 24);
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        fprintf(stderr, "Usage: mkiso <boot16.bin> <timeros.elf> <output.iso>\n");
        return 1;
    }

    FILE* f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END);
    long boot_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t* boot = malloc(boot_size < 2048 ? 2048 : boot_size);
    fread(boot, 1, boot_size, f);
    fclose(f);
    if (boot_size < 512) boot_size = 512;

    f = fopen(argv[2], "rb");
    if (!f) { perror(argv[2]); return 1; }

    Elf32_Ehdr ehdr;
    fread(&ehdr, 1, sizeof(ehdr), f);
    if (memcmp(ehdr.e_ident, "\x7F""ELF", 4) != 0) {
        fprintf(stderr, "Not an ELF file\n");
        return 1;
    }

    int phnum = ehdr.e_phnum;
    int phent = ehdr.e_phentsize;
    Elf32_Phdr* phdrs = malloc(phnum * phent);
    fseek(f, ehdr.e_phoff, SEEK_SET);
    fread(phdrs, phent, phnum, f);

    uint32_t min_vaddr = 0xFFFFFFFF, max_end = 0;
    uint32_t bss_start = 0, bss_size = 0;
    int i;
    for (i = 0; i < phnum; i++) {
        Elf32_Phdr* ph = (Elf32_Phdr*)((uint8_t*)phdrs + i * phent);
        if (ph->p_type != PT_LOAD) continue;
        if (ph->p_vaddr < min_vaddr) min_vaddr = ph->p_vaddr;
        uint32_t end = ph->p_vaddr + ph->p_memsz;
        if (end > max_end) max_end = end;
        if (ph->p_memsz > ph->p_filesz) {
            bss_start = ph->p_vaddr + ph->p_filesz;
            bss_size = ph->p_memsz - ph->p_filesz;
        }
    }

    uint32_t kernel_size = max_end - min_vaddr;
    uint8_t* kernel_img = calloc(1, kernel_size);

    for (i = 0; i < phnum; i++) {
        Elf32_Phdr* ph = (Elf32_Phdr*)((uint8_t*)phdrs + i * phent);
        if (ph->p_type != PT_LOAD || ph->p_filesz == 0) continue;
        uint32_t offset = ph->p_vaddr - min_vaddr;
        fseek(f, ph->p_offset, SEEK_SET);
        fread(kernel_img + offset, 1, ph->p_filesz, f);
    }
    fclose(f);
    free(phdrs);

    uint32_t ksz = kernel_size;
    memcpy(boot + 0x1F0, &ksz, 4);
    memcpy(boot + 0x1F4, &bss_start, 4);
    memcpy(boot + 0x1F8, &bss_size, 4);

    int img_size = boot_size + kernel_size;
    int img_sec = (img_size + 2047) / 2048;
    int total_iso_sec = BOOT_IMAGE_LBA + img_sec + 4;
    if (total_iso_sec < 80) total_iso_sec = 80;

    uint8_t* iso = calloc(1, total_iso_sec * 2048);
    if (!iso) { fprintf(stderr, "Out of memory\n"); return 1; }

    uint8_t* pvd = iso + PVD_LBA * 2048;
    pvd[0] = 1;
    memcpy(pvd + 1, "CD001", 5);
    pvd[6] = 1;
    memset(pvd + 8, ' ', 32);
    memcpy(pvd + 8, "TIMEROS", 7);
    memset(pvd + 40, ' ', 32);
    memcpy(pvd + 40, "TIMEROS V1.0", 11);
    {
        uint32_t ns = total_iso_sec;
        uint32_t ns_be = be32(ns);
        memcpy(pvd + 80, &ns, 4);
        memcpy(pvd + 84, &ns_be, 4);
    }
    memcpy(pvd + 129, "TIMEROS", 7);

    uint8_t* br_sector = iso + BOOT_REC_LBA * 2048;
    br_sector[0] = 0;
    memcpy(br_sector + 1, "CD001", 5);
    br_sector[6] = 1;
    memset(br_sector + 7, 0, 32);
    memcpy(br_sector + 7, "EL TORITO SPECIFICATION", 23);
    {
        uint32_t bclba_le = BOOT_CAT_LBA;
        uint32_t bclba_be = be32(BOOT_CAT_LBA);
        memcpy(br_sector + 71, &bclba_le, 4);
        memcpy(br_sector + 75, &bclba_be, 4);
    }

    uint8_t* vdt = iso + VDT_LBA * 2048;
    vdt[0] = 0xFF;
    memcpy(vdt + 1, "CD001", 5);
    vdt[6] = 1;

    uint8_t* cat = iso + BOOT_CAT_LBA * 2048;
    cat[0] = 1;
    cat[1] = 0;
    memcpy(cat + 4, "TIMEROS", 7);
    {
        unsigned char sum = 0;
        int j;
        for (j = 0; j < 32; j++) sum += cat[j];
        cat[30] = (256 - sum) & 0xFF;
    }
    cat[32] = 0x88;
    cat[33] = 0x00;
    cat[34] = 0xC0;
    cat[35] = 0x07;
    cat[36] = 0x00;
    cat[37] = 0x00;
    cat[38] = (img_sec >> 8) & 0xFF;
    cat[39] = img_sec & 0xFF;
    {
        uint32_t bilba_be = be32(BOOT_IMAGE_LBA);
        memcpy(cat + 40, &bilba_be, 4);
    }

    uint8_t* bim = iso + BOOT_IMAGE_LBA * 2048;
    memcpy(bim, boot, boot_size);
    free(boot);
    memcpy(bim + boot_size, kernel_img, kernel_size);

    f = fopen(argv[3], "wb");
    if (!f) { perror(argv[3]); return 1; }
    fwrite(iso, 1, total_iso_sec * 2048, f);
    fclose(f);

    printf("ISO created: %s\n", argv[3]);
    printf("  Kernel: %u bytes, Boot image: %u bytes (%d sectors)\n", kernel_size, img_size, img_sec);
    printf("  BSS: 0x%08x - 0x%08x (%u bytes)\n", bss_start, bss_start + bss_size, bss_size);
    printf("  ISO: %d sectors (%u bytes)\n", total_iso_sec, total_iso_sec * 2048);

    free(iso);
    free(kernel_img);
    return 0;
}
