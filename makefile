all: task2 task1

task2: task2.o start.o startup.o
	ld -m elf_i386 -T linking_script -o task2 start.o startup.o task2.o

task2.o: task2.c
	gcc -m32 -c task2.c -o task2.o -fno-stack-protector

task1: task1.c
	gcc -m32 -o task1 task1.c

start.o: start.s
	nasm -f elf32 start.s -o start.o

startup.o: startup.s
	nasm -f elf32 startup.s -o startup.o

clean:
	rm -f task2 task2.o start.o startup.o task1