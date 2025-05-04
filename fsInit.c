/**************************************************************
 * Class::  CSC-415-03 Spring 2024
 * Name:: Jason Le, Cheuk Lun Tang, Rudy Liu, Bigyan Shrestha
 * Student IDs:: 923407560, 923232372, 912523864
 * GitHub-Name:: Jason-Le1
 * Group-Name:: Anything
 * Project:: Basic File System
 *
 * File:: fsInit.c
 *
 * Description:: Main driver for file system assignment.
 *
 * This file is where you will start and initialize your system
 *
 **************************************************************/

#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include "fsLow.h"
#include "fsInit.h"
#include "mfs.h"

VolumeControlBlock *VCBPtr = NULL;


// This function returns 0 on successful return. 
// It takes as a parameter the amount of blocks in the 
// VCB and the size of said blocks. 
// It allocates and loads the VCB. Does a check to see 
// if the file system is initialized already. 
// Initiates the VCB fields, free space bitmap, initializes the root directory. 
// Allocates the root directory blocks. Creates root/default entries. 
// After all the above, write to disk and do a cleanup.
int initFileSystem(uint64_t numberOfBlocks, uint64_t blockSize)
{
	printf("Initializing File System with %ld blocks with a block size of %ld\n", numberOfBlocks, blockSize);
	/* TODO: Add any code you need to initialize your file system. */

	// allocate memory for VCB
	VCBPtr = malloc(blockSize);
	if (VCBPtr == NULL)
	{
		printf("VCB failed to allocate memory\n");
		return -1;
	}
	// unused will be initialized to zero
	memset(VCBPtr, 0, blockSize);

	// read from the virtual disk at block 0
	LBAread(VCBPtr, 1, 0);

	// check for the signature if it's matching the initialized one
	if ((strncmp(VCBPtr->type, SIGNATURE, strlen(SIGNATURE))) == 0)
	{
		printf("Volume already initialized\n");
		return 0;
	}

	// set the VCM block fields and size
	VCBPtr->totalBlocks = numberOfBlocks;
	VCBPtr->blockSize = blockSize;

	// store the signature
	strcpy(VCBPtr->type, SIGNATURE);

	// initialize the free space and return error if it fails
	if (initializeFreeSpace(numberOfBlocks, blockSize, VCBPtr) < 0)
	{
		free(VCBPtr);
		return -1;
	}

	// initialize the root directory

	int rootSize = sizeof(FileDirectory);

	printf("%d \n", rootSize);

	int dirSize = MAX_DIRECTORY_SIZE * rootSize; // 80 * 50 = 4000 bytes

	int dirBlock = (dirSize + (blockSize - 1)) / (blockSize); // calculate how many block we need

	printf("%d \n", dirBlock); // we need 8 blocks

	FileDirectory *dirArray = (FileDirectory *)malloc(dirSize);

	if (dirArray == NULL)
	{
		printf("dirArray failed to allocate memory\n");
		return -1;
	}

	FileDirectory *ptr = dirArray;

	for (int i = 0; i < MAX_DIRECTORY_SIZE; i++, ptr++)
	{
		// initialize each directory entry structure to be in a known free state
		memset(ptr, 0, rootSize);
	}

	// allocate root directory block
	VCBPtr->rootptr = allocateBlock(numberOfBlocks, blockSize, VCBPtr);

	if (VCBPtr->rootptr < 0)
	{
		free(dirArray);
		free(VCBPtr);
		return -1;
	}
	// allocate the remaining root directory block
	for (int i = 0; i < dirBlock - 1; i++)
	{
		if (allocateBlock(numberOfBlocks, blockSize, VCBPtr) < 0)
		{
			free(dirArray);
			free(VCBPtr);
			return -1;
		}
	}

	ptr = dirArray; // reset the ptr to start of array

	int i = 0;

	while (i < 2)
	{
		if (i == 0)
		{
			// set the first directory to "."
			strncpy(ptr->name, ".", MAX_NAME_LENGTH);
		}
		else
		{
			// set the second directory entry to ".."
			strncpy(ptr->name, "..", MAX_NAME_LENGTH);
		}

		ptr->size = dirSize; // set the size of directory
		ptr->location = VCBPtr->rootptr;
		ptr->fileType = FT_DIRECTORY;
		ptr->timeCreated = time(NULL);	// set the timestamp to current time
		ptr->timeModified = time(NULL); // set the timestamp to current time

		ptr++;
		i++;
	}

	// write it to the disk
	LBAwrite(dirArray, dirBlock, VCBPtr->rootptr);

	// write VCB to the disk
	LBAwrite(VCBPtr, 1, 0);

	free(dirArray);

	return 0;
}


// helps release the memory cleanly
void exitFileSystem()
{
	printf("System exiting\n");
	if (VCBPtr)
	{
		free(VCBPtr);
		VCBPtr = NULL;
	}
}


// This funciton calculates the amount of blocks that the bitmap needs and tracks what
// is in use. It does this by initializing the bitmap and writes it to disk. It then
// updates to the VCB structure. It takes in the total number of blocks in the file system,
//  the size of each block, and the VCB pointer
int initializeFreeSpace(unsigned int totalBlocks, unsigned int blockSize, VolumeControlBlock *VCB)
{
	// initialize free space
	// we can use formula (m+(n-1))/n
	int bitBlocks = (VCB->totalBlocks + (blockSize * 8 - 1)) / (blockSize * 8); // m is total number of block and n is number of bits per block

	printf("%d \n", bitBlocks); // we need 5 blocks

	int bitSize = blockSize * bitBlocks;

	// allocate memory for the freemap
	unsigned char *freeMap = (unsigned char *)malloc(bitSize);

	// check if the free map exists
	if (freeMap == NULL)
	{
		printf("freeMap failed to allocate memory\n");
		return -1;
	}

	memset(freeMap, 0, bitSize);

	// the VCB amd bitmap block
	int marked = 1 + bitBlocks;

	// calculate the amount of free blocks
	VCB->freeBlock = totalBlocks - marked;

	// This loop is to set the blocks in the bitmap as used
	// using "marked"
	for (int i = 0; i < marked; i++)
	{
		freeMap[i / 8] |= (1 << (i % 8));
	}

	// store the bitmap for tracking
	VCB->bitBegin = 1;
	// where to start the data from block set at "marked"
	VCB->dataStart = marked;
	// root directory starting from first data block
	VCB->rootptr = marked;
	// current number of free blocks
	VCB->freeBlock = totalBlocks - marked;

	// write to the disk
	LBAwrite(freeMap, bitBlocks, VCB->bitBegin);

	// free the bitmap when unneeded
	free(freeMap);

	return 0;
}


//Checks the free space bitmap and finds the first 
//free block not in use,and marks it as in use. 
//It then updates the free space bitmap by writing 
//to disk and returns a block number. 
int allocateBlock(unsigned int totalBlocks, unsigned int blockSize, VolumeControlBlock *VCB)
{

	int bitBlocks = (VCB->totalBlocks + (blockSize * 8 - 1)) / (blockSize * 8); // m is total number of block and n is number of bits per block

	int bitSize = blockSize * bitBlocks;

	// allocate memory for the freemap
	unsigned char *freeMap = (unsigned char *)malloc(bitSize);

	// check if the free map exists
	if (freeMap == NULL)
	{
		printf("freeMap failed to allocate memory\n");
		return -1;
	}

	LBAread(freeMap, bitBlocks, VCB->bitBegin);

	for (int i = VCB->dataStart; i < totalBlocks; i++)
	{
		if (!(freeMap[i / 8] & (1 << (i % 8))))
		{									  // loop and find unused block
			freeMap[i / 8] |= (1 << (i % 8)); // set the blocks in the bitmap as used
			VCB->freeBlock--;
			// write to the disk
			LBAwrite(freeMap, bitBlocks, VCB->bitBegin);
			LBAwrite(VCB, 1, 0); // write back to the VCB
			// free the bitmap when unneeded
			free(freeMap);
			return i;
		}
	}

	// free the bitmap when unneeded
	free(freeMap);

	return -1;
}


//This function frees a designated block by first validating the block 
//within range and calculating its total size and blocks used. 
//It would load the free space bitmap from the disk and then
//locate the bit for the block. The block is then freed by clearing 
//the bit and updating the VCB. It would then be written back to disk.
int freeBlock(int num)
{
	// check for value block range
	if (num < VCBPtr->dataStart || num >= VCBPtr->totalBlocks)
	{
		printf("Out of block range");
		return -1;
	}

	int bitBlocks = (VCBPtr->totalBlocks + (VCBPtr->blockSize * 8 - 1)) / (VCBPtr->blockSize * 8);
	int bitSize = VCBPtr->blockSize * bitBlocks;

	unsigned char *freeMap = (unsigned char *)malloc(bitSize);

	// check for failed allocation
	if (freeMap == NULL)
	{
		printf("freeMap didn't allocate");
		return -1;
	}

	LBAread(freeMap, bitBlocks, VCBPtr->bitBegin);

	int byteIndex = num / 8;
	int bitPosition = num % 8;
	unsigned char binShift = 1 << bitPosition;

	// check if block is free or not by using
	// the byteIndex, bitPosition, and binary
	// Shift positions
	if ((freeMap[byteIndex] & binShift) == 0)
	{
		printf("Block was already free");
		free(freeMap);
		return -1;
	}

	// set the bit to 0 to mark as free
	freeMap[byteIndex] &= ~(1 << (bitPosition));

	// update freeblock count
	VCBPtr->freeBlock++;

	// update bitmap and vcb
	LBAwrite(freeMap, bitBlocks, VCBPtr->bitBegin);
	LBAwrite(VCBPtr, 1, 0);

	free(freeMap);

	return 0;
}
