/**************************************************************
* Class::  CSC-415-0# Spring 2024
* Name::
* Student IDs::
* GitHub-Name::
* Group-Name::
* Project:: Basic File System
*
* File:: b_io.c
*
* Description:: Basic File System - Key File I/O Operations
*
**************************************************************/

#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>			// for malloc
#include <string.h>			// for memcpy
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include "b_io.h"
#include "fsInit.h"
#include "mfs.h"

#define MAXFCBS 20
#define B_CHUNK_SIZE 512

typedef struct b_fcb
	{
	FileDirectory *fi;
	char * buf;		//holds the open file buffer
	int index;		//holds the current position in the buffer
	int buflen;		//holds how many valid bytes are in the buffer
	int currentBlock; //holds the current block num
	int numBlock; //holds how many num of block
	int flags; //holds access mode for O_RDONLY, O_WRONLY, O_RDWR
	} b_fcb;
	
b_fcb fcbArray[MAXFCBS];

int startup = 0;	//Indicates that this has not been initialized

//Method to initialize our file system
void b_init ()
	{
	//init fcbArray to all free
	for (int i = 0; i < MAXFCBS; i++)
		{
		fcbArray[i].buf = NULL; //indicates a free fcbArray
		}
		
	startup = 1;
	}

//Method to get a free FCB element
b_io_fd b_getFCB ()
	{
	for (int i = 0; i < MAXFCBS; i++)
		{
		if (fcbArray[i].buf == NULL)
			{
			return i;		//Not thread safe (But do not worry about it for this assignment)
			}
		}
	return (-1);  //all in use
	}
	
// Interface to open a buffered file
// Modification of interface for this assignment, flags match the Linux flags for open
// O_RDONLY, O_WRONLY, or O_RDWR
b_io_fd b_open (char * filename, int flags)
	{
	b_io_fd returnFd;
	FileDirectory * fi;

    if (!(flags == O_RDONLY || flags == O_WRONLY || flags == O_RDWR ||
		(flags & O_CREAT) || (flags & O_TRUNC) || (flags & O_APPEND))) {	// validates access flags
        return -3;  // invalids flag error
    }

	if (startup == 0) b_init();  //Initialize our system
	fi = GetFileInfo(filename);

	//O_CREATE case
	if(fi == NULL){
		if(flags & O_CREAT){
			if(fs_CREATE(filename) != 0){
				printf("fs_create failed");
				return -1;
			}
		fi = GetFileInfo(filename);
		}
		else{
			printf("File does not exist and cannot be created");
			return -1;
		}

	}

	//O_TRUNC case
	if((flags & O_TRUNC)){
		if(fs_TRUNC(filename) != 0){
			printf("Truncation failed");
			return -1;
		}

		//check to make sure it has the current file info
		fi = GetFileInfo(filename);

		if(fi == NULL){
			printf("File info empty");
			return -1;
		}
	}

	char * buf = malloc(B_CHUNK_SIZE);
	if(buf == NULL){
		return(-999);
	}

	returnFd = b_getFCB();	// get our own file descriptor
	if(returnFd < 0){
		free(buf);
		return (-2);
	}				
	// check for error - all used FCB's
	fcbArray[returnFd].fi = fi;
	fcbArray[returnFd].buf = buf;
	fcbArray[returnFd].index = 0;
	fcbArray[returnFd].buflen = 0;
	fcbArray[returnFd].currentBlock = 0;
	fcbArray[returnFd].numBlock = (fi->size + (B_CHUNK_SIZE-1))/B_CHUNK_SIZE;
	fcbArray[returnFd].flags = flags & (O_RDONLY| O_WRONLY | O_RDWR);

	//O_APPEND case
	if(flags & O_APPEND){
		int fileSize = fs_APPEND(filename);
		if(fileSize < 0){
			printf("FileSize Error b_io_fd b_open");
			return -1;
		}
		//move index to EOF and then move block pointer
		fcbArray[returnFd].index = fi->size % B_CHUNK_SIZE;
		fcbArray[returnFd].currentBlock = fi->size / B_CHUNK_SIZE;
	}

	return (returnFd);						
	}


// Interface to seek function	
int b_seek(b_io_fd fd, off_t offset, int whence)
{
    if (startup == 0) b_init();  //Initialize our system
    
    // Validates the file descriptor
    // Must be within valid range [0, MAXFCBS)
    // Must refer to an open file (non-NULL buffer)
    // Otherwise it will return an error to prevent invalid memory access.
    if ((fd < 0) || (fd >= MAXFCBS) || (fcbArray[fd].buf == NULL))
        return -1; //invalid file descriptor

    int newOffset;

    switch (whence)
    {
        case SEEK_SET:
            newOffset = offset;
            break;
        case SEEK_CUR:
            newOffset = (fcbArray[fd].currentBlock * B_CHUNK_SIZE) + fcbArray[fd].index + offset;
            break;
        case SEEK_END:
            newOffset = fcbArray[fd].fi->size + offset;
            break;
        default:
            return -1; // Invalid whence
    }

    if (newOffset < 0 || newOffset > fcbArray[fd].fi->size)
        return -1; // Out of bounds seek

    // Updates the internal pointers
    fcbArray[fd].currentBlock = newOffset / B_CHUNK_SIZE;
    fcbArray[fd].index = newOffset % B_CHUNK_SIZE;
    fcbArray[fd].buflen = 0; // Invalidates the buffer to force to reload on next read/write

    return newOffset;
}


// Interface to write function	
int b_write (b_io_fd fd, char * buffer, int count)
	{
	int bytesWrite;
	int bytesReturned;
	int part1, part2, part3;
	int numberOfBlocksToCopy;
	int remainingBytesInMyBuffer;

	if (startup == 0) b_init();  //Initialize our system

	// check that fd is between 0 and (MAXFCBS-1) and or a open file
	if ((fd < 0) || (fd >= MAXFCBS || fcbArray[fd].buf == NULL))
	{
		printf("invalid file descriptor b_write");
		return (-1); 					//invalid file descriptor
	}

	//check for valid access
	if(b_O_RDONLY(fcbArray[fd].flags)){
		printf("Invalid access, reading in b_write");
		return -1;
	}
		
	//check for empty buffer and or invalid bytes read
	if(buffer == NULL || count <= 0){
		printf("Buffer or required bytes read is invalid b_read");
		return(-1);
	}
		
	int totalBytesWritten = 0;
	int leftOverByteBuffer = 0;
	int bytesToCopy = 0;
	int currentOffset = 0;

	//loop to continue writing if the amount of bytes to read
	//is more than 0
	while(count > 0){
		//calculate for space left in the buffer
		leftOverByteBuffer = B_CHUNK_SIZE - fcbArray[fd].index;

		//check if the bytes need to copy is less than the 
		//space left in the buffer
		if(count < leftOverByteBuffer){
			bytesToCopy = count;
		}
		//copy everything that you can to the buffer
		else{
			bytesToCopy = leftOverByteBuffer;
		}

		//copy content from our buffer
		memcpy(fcbArray[fd].buf + fcbArray[fd].index, buffer + totalBytesWritten, bytesToCopy);

		//move the buffer index by the bytes copied and 
		//update the total amount of bytes written.
		//afterwords, decrease the byte copy count
		fcbArray[fd].index += bytesToCopy;
		totalBytesWritten += bytesToCopy;
		count -= bytesToCopy;

		//check to see if the buffer is full when copied
		if(fcbArray[fd].index == B_CHUNK_SIZE){
			//write to disk and return an error if done incorrectly
			if(LBAwrite(fcbArray[fd].buf, 1, fcbArray[fd].currentBlock + fcbArray[fd].fi->location) != 1){
				printf("Error with writing in b_write");
				return -1;
			}
			
			//move to the next block and then reset buffer to beginning
			fcbArray[fd].currentBlock += 1;
			fcbArray[fd].index = 0;
		}
	}

	//calculate the file offset
	currentOffset = (fcbArray[fd].currentBlock * B_CHUNK_SIZE) + fcbArray[fd].index;

	//update the file size
	if(currentOffset > fcbArray[fd].fi->size){
		fcbArray[fd].fi->size = currentOffset;
	}

	//return the bytes written. it should match the count given
	if(totalBytesWritten != count){
		printf("bytes copied does not match bytes required in b_write");
		return -1;
	}

	return totalBytesWritten;
	}



// Interface to read a buffer

// Filling the callers request is broken into three parts
// Part 1 is what can be filled from the current buffer, which may or may not be enough
// Part 2 is after using what was left in our buffer there is still 1 or more block
//        size chunks needed to fill the callers request.  This represents the number of
//        bytes in multiples of the blocksize.
// Part 3 is a value less than blocksize which is what remains to copy to the callers buffer
//        after fulfilling part 1 and part 2.  This would always be filled from a refill 
//        of our buffer.
//  +-------------+------------------------------------------------+--------+
//  |             |                                                |        |
//  | filled from |  filled direct in multiples of the block size  | filled |
//  | existing    |                                                | from   |
//  | buffer      |                                                |refilled|
//  |             |                                                | buffer |
//  |             |                                                |        |
//  | Part1       |  Part 2                                        | Part3  |
//  +-------------+------------------------------------------------+--------+
int b_read (b_io_fd fd, char * buffer, int count)
	{
	int bytesRead;
	int bytesReturned;
	int part1, part2, part3;
	int numberOfBlocksToCopy;
	int remainingBytesInMyBuffer;

	if (startup == 0) b_init();  //Initialize our system

	// check that fd is between 0 and (MAXFCBS-1) and or a open file
	if ((fd < 0) || (fd >= MAXFCBS || fcbArray[fd].buf == NULL))
	{
		printf("invalid file descriptor b_read");
		return (-1); 					//invalid file descriptor
	}
	
	//check for valid access 
	if(b_O_WRONLY(fcbArray[fd].flags)){
		printf("Invalid access, writing in b_read");
		return -1;
	}

	//check for empty buffer and or invalid bytes read
	if(buffer == NULL || count <= 0){
		printf("Buffer or required bytes read is invalid b_read");
		return(-1);
	}

	remainingBytesInMyBuffer = fcbArray[fd].buflen - fcbArray[fd].index;
	int amountAlreadyDelievered = (fcbArray[fd].currentBlock * B_CHUNK_SIZE) - remainingBytesInMyBuffer;

	if((count + amountAlreadyDelievered) > fcbArray[fd].fi->size)
	{
		count = fcbArray[fd].fi->size - amountAlreadyDelievered;
	}
	if(count < 0){
		printf("ERROR");
	}

	if(remainingBytesInMyBuffer >= count){
		part1 = count;
		part2 = 0;
		part3 = 0;
	}
	else{
		part1 = remainingBytesInMyBuffer;
		part3 = count - remainingBytesInMyBuffer;
		numberOfBlocksToCopy = part3/B_CHUNK_SIZE;
		part2 = numberOfBlocksToCopy*B_CHUNK_SIZE;
		part3 = part3 - part2;
	}
	if(part1 > 0){
		memcpy(buffer,fcbArray[fd].buf + fcbArray[fd].index,part1);
		fcbArray[fd].index = fcbArray[fd].index +part1;
	}
	if(part2 > 0){
		bytesRead = LBAread(buffer+part1,numberOfBlocksToCopy,
		fcbArray[fd].currentBlock +fcbArray[fd].fi->location);
	
	fcbArray[fd].currentBlock += numberOfBlocksToCopy;
	part2 = bytesRead * B_CHUNK_SIZE;
	}

	if(part3 > 0){
		bytesRead = LBAread(fcbArray[fd].buf,1,
		fcbArray[fd].currentBlock +fcbArray[fd].fi->location);
		bytesRead = bytesRead * B_CHUNK_SIZE;
		fcbArray[fd].currentBlock +=1;
		fcbArray[fd].index = 0;
		fcbArray[fd].buflen = bytesRead;
		
		if(bytesRead<part3){
			part3 = bytesRead;
		}
		if(part3>0){
			memcpy(buffer + part1 +part2,fcbArray[fd].buf + fcbArray[fd].index,part3);
			fcbArray[fd].index = fcbArray[fd].index +part3;

		}}
	
	bytesReturned = part1 +part2 + part3;
	return(bytesReturned);
	}
	
// Interface to Close the file	
int b_close (b_io_fd fd)
	{
	// check that fd is between 0 and (MAXFCBS-1)
	if ((fd < 0) || (fd >= MAXFCBS))
	{
		return (-1); 					//invalid file descriptor
	}

	if(fcbArray[fd].buf != NULL){
		free(fcbArray[fd].buf);
	}
	fcbArray[fd].buf = NULL;
	fcbArray[fd].fi = NULL;

	return 0;


	}



//helper function to check the flag for read only
static int b_O_RDONLY(int flags){
	return (flags & O_RDONLY) != 0;
}

//helper function to check the flag for write only
static int b_O_WRONLY(int flags){
	return (flags & O_WRONLY) != 0;
}

//helper function to check the flag for read/write
static int b_O_RDWR(int flags){
	return (flags & O_RDWR) != 0;
}
