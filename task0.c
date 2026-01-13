#include <stdio.h>
#include <unistd.h>
#include <elf.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>

/* 
 * Task 0: Write an iterator over program headers in the file.
 * Implement a function with the following signature:
 * int foreach_phdr(void *map_start, void (*func)(Elf32_Phdr *,int), int arg);
 */

int foreach_phdr(void *map_start, void (*func)(Elf32_Phdr *, int), int arg) {
    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)map_start;
    
    /* Check ELF magic numbers */
    if (strncmp((const char *)ehdr->e_ident, ELFMAG, SELFMAG) != 0) {
        fprintf(stderr, "Error: Not an ELF file\n");
        return -1;
    }
    
    /* Task requirement: The argument will be the file name of a 32bit ELF formatted executable. */
    if (ehdr->e_ident[EI_CLASS] != ELFCLASS32) {
         fprintf(stderr, "Error: Not a 32-bit ELF file\n");
         return -1;
    }

    /* Get program header table offset and number of entries */
    Elf32_Off phoff = ehdr->e_phoff;
    Elf32_Half phnum = ehdr->e_phnum;
    
    /* Iterate over program headers */
    Elf32_Phdr *phdr = (Elf32_Phdr *)((char *)map_start + phoff);
    for (int i = 0; i < phnum; i++) {
        func(&phdr[i], arg);
    }
    
    return 0;
}

/* 
 * Verify that your iterator works by applying it to an 32bit ELF file, 
 * with a function that prints out a message: 
 * "Program header number i at address x" for each program header i it visits.
 */
void print_phdr_check(Elf32_Phdr *phdr, int arg) {
    static int i = 0; /* Static counter for the index */
    printf("Program header number %d at address %p\n", i, (void*)phdr);
    i++;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <elf_file>\n", argv[0]);
        return 1;
    }

    /* Open the file */
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    /* Get file size */
    struct stat st;
    if (fstat(fd, &st) < 0) {
        perror("fstat");
        close(fd);
        return 1;
    }

    /* Map file into memory */
    void *map_start = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map_start == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    /* Apply iterator */
    foreach_phdr(map_start, print_phdr_check, 0);

    /* Clean up */
    munmap(map_start, st.st_size);
    close(fd);
    return 0;
}

