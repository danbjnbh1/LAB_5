#include <elf.h>
#include <sys/mman.h>

/* Defines for system calls */
#define SYS_READ    3
#define SYS_WRITE   4
#define SYS_OPEN    5
#define SYS_CLOSE   6
#define SYS_LSEEK   19
#define SYS_MMAP    90
#define SYS_MUNMAP  91
#define SYS_EXIT    1

#define O_RDONLY    0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

/* External functions from assembly files */
extern int system_call(int syscall_number, ...);
extern int startup(int argc, char **argv, void (*start)());

/* --- Helper functions to replace libc (since we are -nostdlib) --- */

int my_strlen(const char *str) {
    int i = 0;
    while (str[i]) i++;
    return i;
}

void my_print(int fd, const char *str) {
    system_call(SYS_WRITE, fd, str, my_strlen(str));
}

/* Helper to print hex numbers fixed to specific width */
void print_hex(int fd, unsigned int num, int width) {
    char buf[9]; // 8 hex digits + null
    const char *digits = "0123456789abcdef";
    int i;
    
    for (i = 0; i < 8; i++) {
        buf[7-i] = digits[num & 0xF];
        num >>= 4;
    }
    buf[8] = '\0';
    
    /* We print "0x" followed by the 8 digits */
    system_call(SYS_WRITE, fd, "0x", 2);
    system_call(SYS_WRITE, fd, buf, 8);
    system_call(SYS_WRITE, fd, " ", 1);
}

/* Helper to print string with padding for alignment */
void print_str(int fd, const char *s, int width) {
    int len = my_strlen(s);
    system_call(SYS_WRITE, fd, s, len);
    
    int spaces = width - len;
    if (spaces > 0) {
        char space_buf[32];
        for(int i=0; i<spaces && i<32; i++) space_buf[i] = ' ';
        system_call(SYS_WRITE, fd, space_buf, spaces);
    }
}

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
        default: return "UNKNOWN";
    }
}

void get_flags_str(uint32_t flags, char *buf) {
    buf[0] = (flags & PF_R) ? 'R' : ' ';
    buf[1] = ' ';
    buf[2] = (flags & PF_W) ? 'W' : ' ';
    buf[3] = ' ';
    buf[4] = (flags & PF_X) ? 'E' : ' ';
    buf[5] = '\0';
}

int get_mmap_prot_flags(uint32_t elf_flags) {
    int prot = 0;
    if (elf_flags & PF_R) prot |= PROT_READ;
    if (elf_flags & PF_W) prot |= PROT_WRITE;
    if (elf_flags & PF_X) prot |= PROT_EXEC;
    return prot;
}

/* 
 * Task 2b: load_phdr function 
 * Maps PT_LOAD segments to memory.
 */
void load_phdr(Elf32_Phdr *phdr, int fd) {
    if (phdr->p_type == PT_LOAD) {
        
        /* Print info about the segment being mapped */
        char flags_str[6];
        get_flags_str(phdr->p_flags, flags_str);
        
        print_str(STDOUT_FILENO, get_type_str(phdr->p_type), 8);
        print_hex(STDOUT_FILENO, phdr->p_offset, 8);
        print_hex(STDOUT_FILENO, phdr->p_vaddr, 8);
        print_hex(STDOUT_FILENO, phdr->p_paddr, 8);
        print_hex(STDOUT_FILENO, phdr->p_filesz, 8);
        print_hex(STDOUT_FILENO, phdr->p_memsz, 8);
        print_str(STDOUT_FILENO, flags_str, 6);
        print_hex(STDOUT_FILENO, phdr->p_align, 4);
        my_print(STDOUT_FILENO, "\n");
        
        /* 
         * Alignment Logic:
         * mmap requires the offset to be page-aligned (0x1000).
         * However, the segment virtual address (vaddr) might not be page-aligned.
         * We need to map starting from the aligned address below vaddr.
         */
        
        Elf32_Addr vaddr = phdr->p_vaddr & 0xfffff000;
        Elf32_Off offset = phdr->p_offset & 0xfffff000;
        Elf32_Addr padding = phdr->p_vaddr & 0xfff;
        size_t length = phdr->p_memsz + padding;
        
        int prot = get_mmap_prot_flags(phdr->p_flags);
        int flags = MAP_PRIVATE | MAP_FIXED;
        
        /* Prepare arguments for mmap syscall (90) which takes a struct pointer */
        unsigned int mmap_args[6];
        mmap_args[0] = vaddr;
        mmap_args[1] = length;
        mmap_args[2] = prot;
        mmap_args[3] = flags;
        mmap_args[4] = fd;
        mmap_args[5] = offset;
        
        int ret = system_call(SYS_MMAP, mmap_args);
        
        if (ret == -1 || (unsigned int)ret > 0xfffff000) { 
             my_print(STDERR_FILENO, "Error: mmap failed for segment\n");
             system_call(SYS_EXIT, 1);
        }
    }
}

int foreach_phdr(void *map_start, void (*func)(Elf32_Phdr *, int), int arg) {
    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)map_start;
    Elf32_Off phoff = ehdr->e_phoff;
    Elf32_Half phnum = ehdr->e_phnum;
    
    Elf32_Phdr *phdr = (Elf32_Phdr *)((char *)map_start + phoff);
    for (int i = 0; i < phnum; i++) {
        func(&phdr[i], arg);
    }
    return 0;
}


int main(int argc, char **argv) {
    if (argc < 2) {
        my_print(STDERR_FILENO, "Usage: loader <elf_file> [args...]\n");
        return 1;
    }

    /* Open the ELF file */
    int fd = system_call(SYS_OPEN, argv[1], O_RDONLY, 0777);
    if (fd < 0) {
        my_print(STDERR_FILENO, "Error: Could not open file\n");
        return 1;
    }
    
    /* Get file size */
    int size = system_call(SYS_LSEEK, fd, 0, 2); // SEEK_END
    if (size < 0) return 1;
    system_call(SYS_LSEEK, fd, 0, 0); // SEEK_SET

    /* Map the entire file to access headers */
    unsigned int mmap_args[6];
    mmap_args[0] = 0;           
    mmap_args[1] = size;        
    mmap_args[2] = PROT_READ;   
    mmap_args[3] = MAP_PRIVATE; 
    mmap_args[4] = fd;          
    mmap_args[5] = 0;           

    void *map_start = (void*)system_call(SYS_MMAP, mmap_args);
    
    if ((int)map_start == -1 || (unsigned int)map_start > 0xfffff000) {
        my_print(STDERR_FILENO, "Error: Could not map file\n");
        return 1;
    }

    /* Iterate over headers and load segments */
    foreach_phdr(map_start, load_phdr, fd);
    
    /* Get entry point from ELF header */
    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)map_start;
    
    /* 
     * Task 2d: Pass control using startup() to handle arguments
     * We pass (argc-1) and (argv+1) so the loaded program sees its own name and arguments,
     * not the loader's name.
     */
    my_print(STDOUT_FILENO, "Starting program...\n");
    startup(argc - 1, argv + 1, (void *)(ehdr->e_entry));

    return 0;
}

