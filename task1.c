#include <stdio.h>
#include <unistd.h>
#include <elf.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>

/* Helper function to get string representation of segment type */
const char* get_type_str(uint32_t type) {
    switch(type) {
        case PT_NULL: return "NULL";
        case PT_LOAD: return "LOAD";
        case PT_DYNAMIC: return "DYNAMIC";
        case PT_INTERP: return "INTERP";
        case PT_NOTE: return "NOTE";
        case PT_SHLIB: return "SHLIB";
        case PT_PHDR: return "PHDR";
        case PT_TLS: return "TLS";
        case PT_GNU_EH_FRAME: return "GNU_EH_FRAME";
        case PT_GNU_STACK: return "GNU_STACK";
        case PT_GNU_RELRO: return "GNU_RELRO";
        default: return "UNKNOWN";
    }
}

/* Helper function to format flags as R W E string */
void get_flags_str(uint32_t flags, char *buf) {
    buf[0] = (flags & PF_R) ? 'R' : ' ';
    buf[1] = ' ';
    buf[2] = (flags & PF_W) ? 'W' : ' ';
    buf[3] = ' ';
    buf[4] = (flags & PF_X) ? 'E' : ' '; /* Use 'E' for Exec as per example */
    buf[5] = '\0';
}

/* Calculate mmap protection flags from ELF flags */
int get_mmap_prot_flags(uint32_t elf_flags) {
    int prot = 0;
    if (elf_flags & PF_R) prot |= PROT_READ;
    if (elf_flags & PF_W) prot |= PROT_WRITE;
    if (elf_flags & PF_X) prot |= PROT_EXEC;
    return prot;
}

int foreach_phdr(void *map_start, void (*func)(Elf32_Phdr *, int), int arg) {
    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)map_start;
    
    if (strncmp((const char *)ehdr->e_ident, ELFMAG, SELFMAG) != 0) {
        fprintf(stderr, "Error: Not an ELF file\n");
        return -1;
    }
    
    if (ehdr->e_ident[EI_CLASS] != ELFCLASS32) {
         fprintf(stderr, "Error: Not a 32-bit ELF file\n");
         return -1;
    }

    Elf32_Off phoff = ehdr->e_phoff;
    Elf32_Half phnum = ehdr->e_phnum;
    
    Elf32_Phdr *phdr = (Elf32_Phdr *)((char *)map_start + phoff);
    for (int i = 0; i < phnum; i++) {
        func(&phdr[i], arg);
    }
    
    return 0;
}

/* 
 * Task 1a & 1b: Print program header info + mmap flags
 */
void print_phdr_info(Elf32_Phdr *phdr, int arg) {
    const char *type_str = get_type_str(phdr->p_type);
    
    char flags_str[6];
    get_flags_str(phdr->p_flags, flags_str);
    
    /* Task 1a output: Type Offset VirtAddr PhysAddr FileSiz MemSiz Flg Align */
    printf("%-8s 0x%06x 0x%08x 0x%08x 0x%05x 0x%05x %s 0x%x", 
           type_str,
           phdr->p_offset,
           phdr->p_vaddr,
           phdr->p_paddr,
           phdr->p_filesz,
           phdr->p_memsz,
           flags_str,
           phdr->p_align);

    /* Task 1b: Print mmap flags for segments that need mapping */
    /* Usually only PT_LOAD segments are mapped for execution, but instructions say 
     * "For each program header that should be mapped to memory"
     */
    if (phdr->p_type == PT_LOAD) {
        int prot = get_mmap_prot_flags(phdr->p_flags);
        int map_flags = MAP_PRIVATE | MAP_FIXED;
        printf(" \tProt: 0x%x \tMapFlags: 0x%x", prot, map_flags);
    }
    
    printf("\n");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <elf_file>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        perror("fstat");
        close(fd);
        return 1;
    }

    void *map_start = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map_start == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    /* Print header for the table */
    printf("Type     Offset   VirtAddr   PhysAddr   FileSiz MemSiz  Flg   Align\n");
    
    foreach_phdr(map_start, print_phdr_info, 0);

    munmap(map_start, st.st_size);
    close(fd);
    return 0;
}

