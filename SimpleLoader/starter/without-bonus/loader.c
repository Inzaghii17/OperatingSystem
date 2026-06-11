#include "loader.h"

Elf32_Ehdr *ehdr=NULL;
Elf32_Phdr *phdr=NULL;
int fd;

/*
 * release memory and other cleanups
 */
void loader_cleanup() {

    ehdr = NULL;
    phdr = NULL;

    if(ehdr){
      free(ehdr);
    }
    if(phdr){
      free(phdr);
    }
    if(fd>=0){
      close(fd);
      fd=-1;
    }
  
}

/*
 * Load and run the ELF executable file
 */
void load_and_run_elf(char** exe) {
    fd = open(*exe, O_RDONLY);
  // 1. Load entire binary content into the memory from the ELF file.


    if(fd<0){

        perror("Failed to open the ELF");
        exit(1);
    }

    off_t fd_space = lseek(fd,0,SEEK_END);
    if(fd_space<0){
        perror("Failed to determine the size of the ELF");
        exit(1);
    }

    if(lseek(fd,0,SEEK_SET)<0){
        perror("Failed to reset the offset of the ELF");
        exit(1);
    }

    char *heap_memory = (char *)malloc(fd_space);
    if(!heap_memory){
        perror("NO memory allocated");
        exit(1);
    }

    ssize_t fd_read = read(fd , heap_memory,fd_space);

    if(fd_read < 0 || (size_t)fd_read != fd_space){
        perror("Reading Failed");
        exit(1);
    }


    ehdr = (Elf32_Ehdr *)heap_memory;
    if(ehdr->e_type != ET_EXEC){
        perror("Unsupported File");
        free(heap_memory);
        loader_cleanup();
        exit(1);
    }
    
    
  // 2. Iterate through the PHDR table and find the section of PT_LOAD 
  // type that contains the address of the entrypoint method in fib.c
    phdr = (Elf32_Phdr *)(heap_memory + ehdr->e_phoff);
    unsigned int entry = ehdr->e_entry;
    Elf32_Phdr *temp = phdr;
    int total_phdr = ehdr->e_phnum;
    void *virtual_mem = NULL;
    void *entry_addr = NULL;

    int pointer=0;
// 3. Allocate memory of the size "p_memsz" using mmap function 
//    and then copy the segment content
    while(pointer<total_phdr){

        if(temp->p_type == PT_LOAD){

	//as given in the assignment 1 2025
            virtual_mem = mmap(NULL, temp->p_memsz, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANONYMOUS | MAP_PRIVATE, 0, 0);

            memcpy(virtual_mem , heap_memory+temp->p_offset ,temp->p_memsz );
            // 4. Navigate to the entrypoint address into the segment loaded in the memory in above step
            if (virtual_mem == MAP_FAILED) {
                perror("Memory mapping failed");
                exit(1);
            }
            entry_addr = virtual_mem + (entry-temp->p_vaddr);
            if (entry_addr >= virtual_mem && entry_addr <= (virtual_mem + temp->p_offset)){
                break;
            }



        }
        pointer++;
        temp++;
    }
    // 5. Typecast the address to that of function pointer matching "_start" method in fib.c.
    if(entry_addr !=NULL){

        int (*_start)(void) = (int (*)(void))entry_addr;

        // 6. Call the "_start" method and print the value returned from the "_start"
        int result = _start();
        printf("User _start return value = %d\n",result);


    }
    else{
        printf("Error");
        free(heap_memory);
        exit(1);
    }
    close(fd);

}

int main(int argc, char** argv) 
{
  if(argc != 2) {
    printf("Usage: %s <ELF Executable> \n",argv[0]);
    exit(1);
  }
  // 1. carry out necessary checks on the input ELF file
  FILE *ELF_File = fopen(argv[1], "rb");
  if (!ELF_File)
    {
        printf("Unable to open ELF file.\n");
        exit(1);
    }
  fclose(ELF_File);
  // 2. passing it to the loader for carrying out the loading/execution
  load_and_run_elf(&argv[1]);
  // 3. invoke the cleanup routine inside the loader  
  loader_cleanup();
  return 0;
}
