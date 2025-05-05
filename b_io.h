/**************************************************************
* Class::  CSC-415-03 Spring 2025
* Name:: Jason Le, Cheuk Lun Tang, Rudy Liu, Bigyan Shrestha
* Student IDs:: 923407560, 923232372, 912523864
* GitHub-Name:: Jason-Le1
* Group-Name:: Anything
* Project:: Basic File System
*
* File:: b_io.h
*
* Description:: Interface of basic I/O Operations
*
**************************************************************/

#ifndef _B_IO_H
#define _B_IO_H
#include <fcntl.h>

typedef int b_io_fd;

b_io_fd b_open (char * filename, int flags);
int b_read (b_io_fd fd, char * buffer, int count);
int b_write (b_io_fd fd, char * buffer, int count);
int b_seek (b_io_fd fd, off_t offset, int whence);
int b_close (b_io_fd fd);
static int b_O_RDONLY(int flags);
static int b_O_WRONLY(int flags);
static int b_O_RDWR(int flags);


#endif

