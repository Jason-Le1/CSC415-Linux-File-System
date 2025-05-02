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
	int currentBlockIndex; //holds the current block number
	int totalBlock; //holds total number of blocks
	int flags; //holds access mode for O_RDONLY, O_WRONLY, O_RDWR
	int fileIndex;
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

    if (!(flags == O_RDONLY || flags == O_WRONLY || flags == O_RDWR ||
		(flags & O_CREAT) || (flags & O_TRUNC) || (flags & O_APPEND))) {	// validates access flags
        return -3;  // invalids flag error
    }

	if (0 == startup) b_init(); // ensures the system is initialized
	FileDirectory * info = GetFileInfo(filename);

	//O_CREATE case
	if(info == NULL){
		if(flags & O_CREAT){
			if(fs_CREATE(filename) != 0){
				printf("fs_create failed");
				return -1;
			}
		info = GetFileInfo(filename);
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
		info = GetFileInfo(filename);

		if(info == NULL){
			printf("File info empty");
			return -1;
		}
	}

	 // allocate buffer for file
    char *buf;
    buf = (char *) malloc(B_CHUNK_SIZE);
    if (NULL == buf)
    {
        return -1;
    }
	b_io_fd fd = b_getFCB();
	
	if(fd < 0){
		free(buf);
		return (-2);
	}				

 	fcbArray[fd].fi = info;
    fcbArray[fd].buf = buf;
    fcbArray[fd].index = 0;
    fcbArray[fd].buflen = 0;
    fcbArray[fd].currentBlockIndex = 0;
	fcbArray[fd].fileIndex = 0;
	fcbArray[fd].totalBlock = (info->size + B_CHUNK_SIZE - 1)/B_CHUNK_SIZE;
	fcbArray[fd].flags = flags & (O_RDONLY| O_WRONLY | O_RDWR);

	//O_APPEND case
	if(flags & O_APPEND){
		int fileSize = fs_APPEND(filename);
		if(fileSize < 0){
			printf("FileSize Error b_io_fd b_open");
			return -1;
		}
		//move index to EOF and then move block pointer
		fcbArray[fd].index = info->size % B_CHUNK_SIZE;
		fcbArray[fd].currentBlockIndex = info->size / B_CHUNK_SIZE;
	}

	return (fd);						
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
            newOffset = (fcbArray[fd].currentBlockIndex * B_CHUNK_SIZE) + fcbArray[fd].index + offset;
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
    fcbArray[fd].currentBlockIndex = newOffset / B_CHUNK_SIZE;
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
		printf("Buffer or required bytes read is invalid in b_write");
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
			if(LBAwrite(fcbArray[fd].buf, 1, fcbArray[fd].currentBlockIndex + fcbArray[fd].fi->location) != 1){
				printf("Error with writing in b_write");
				return -1;
			}
			
			//move to the next block and then reset buffer to beginning
			fcbArray[fd].currentBlockIndex += 1;
			fcbArray[fd].index = 0;
		}
	}

	//calculate the file offset
	currentOffset = (fcbArray[fd].currentBlockIndex * B_CHUNK_SIZE) + fcbArray[fd].index;

	//update the file size
	if(currentOffset > fcbArray[fd].fi->size){
		fcbArray[fd].fi->size = currentOffset;
	}

	//return the bytes written. it should match the count given
	if(totalBytesWritten != count){
	
	if(count < 0){
		printf("bytes copied does not match bytes required in b_write");
		return -1;
	}
	}

	if(count != 0){
		printf("bytes copied does not match bytes required in b_write");
		return -1;
	}

	ppinfo info;

	char* path;
	
	path = malloc(strlen(fcbArray[fd].fi->name) + 1);

	if(path == NULL){
		return -1;
	}

	strcpy(path,fcbArray[fd].fi->name);
	
	if(parsePath(path,&info) != 0){
		if(info.parent!=NULL){
			free(info.parent);
		}
		free(path);
		return -1;
	}	

	FileDirectory *loadArray = &info.parent[info.index];
	
	int rootSize = sizeof(FileDirectory);

    int blockSize = VCBPtr->blockSize;

    int dirSize = MAX_DIRECTORY_SIZE * rootSize;

    int dirBlock = (dirSize + (blockSize - 1))/ (blockSize); //calculate how many block we need
	//update the file size and last modified time
    loadArray->size = fcbArray[fd].fi->size;
	loadArray->timeModified = time(NULL);

	//write the updated directory block to the disk
    LBAwrite(info.parent, dirBlock, info.parent[0].location);


	free(info.parent);
	free(path);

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
		
	b_fcb *fcb;
    fcb = &fcbArray[fd];

    // checks for how many bytes are remaining in the file
    int remaining;
    remaining = fcb->fi->size - fcb->fileIndex;
    if (remaining <= 0)
        return 0;
    // doesn't read more than what is left in the file
    if (count > remaining)
        count = remaining;

    int bytesCopied = 0;
    // main loop to fill caller buffer from internal buffer
    while (bytesCopied < count)
    {
        // loads the buffer if empty
        if (fcb-> index >= fcb->buflen)
        {
            // calculates the correct block to read next
            fcb->currentBlockIndex = fcb->fi->location + (fcb->fileIndex / B_CHUNK_SIZE);

            int bytesLeft;
            bytesLeft = fcb->fi->size - fcb->fileIndex;
            int toRead = (bytesLeft > B_CHUNK_SIZE) ? B_CHUNK_SIZE : bytesLeft;

            //reads 1 block into the internal buffer
            uint64_t blocksRead;
            blocksRead = LBAread(fcb->buf, 1, fcb->currentBlockIndex);
            if (blocksRead != 1)
                break; // reading eroor

            fcb->buflen = toRead;
            fcb-> index = 0;
        }
        //copy the data from the internal buffer to users buffer
        int bytesAvailable;
        bytesAvailable = fcb->buflen - fcb-> index;
        int bytesToCopy;
        bytesToCopy = (count - bytesCopied < bytesAvailable) ? (count - bytesCopied) : bytesAvailable;

        memcpy(buffer + bytesCopied, fcb->buf + fcb-> index, bytesToCopy);
        // updates the position and counters
        fcb-> index += bytesToCopy;
        fcb->fileIndex += bytesToCopy;
        bytesCopied += bytesToCopy;
    }

    return bytesCopied;
	}
	
// Interface to Close the file	
int b_close (b_io_fd fd)
	{
  //validates the file descriptor
    if (0 > fd || fd >= MAXFCBS || NULL == fcbArray[fd].fi)
        return -1;
	//If any unwritten data in buffer , write it to the disk before close.
	if(fcbArray[fd].index != 0){
		LBAwrite(fcbArray[fd].buf, 1, fcbArray[fd].currentBlockIndex + fcbArray[fd].fi->location);
	}
    //frees the internal buffer
    if (fcbArray[fd].buf != NULL)
    {
        free(fcbArray[fd].buf);
        fcbArray[fd].buf = NULL;
    }
    // marks that the file control block is free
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
