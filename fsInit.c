/**************************************************************
* Class::  CSC-415-0# Spring 2024
* Name::
* Student IDs::
* GitHub-Name::
* Group-Name::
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
#include "mfs.h"

#define MAX_TYPE_LENGTH 50
#define SIGNATURE "UniqueSign"
#define BLOCK_SIZE 512

typedef struct {
	unsigned int totalBlocks; // total number of block
	unsigned int blockSize; // size of each block
	unsigned int freeBlock; // number of free blocks available
	unsigned int bitBegin; // tracking begins
	unsigned int rootptr; // pointer to root directory
	unsigned int dataStart; //the beginning of the data section
	char type[MAX_TYPE_LENGTH]; // type of volume
} VolumeControlBlock;

VolumeControlBlock *VCBPtr;




int initFileSystem (uint64_t numberOfBlocks, uint64_t blockSize)
{
	printf ("Initializing File System with %ld blocks with a block size of %ld\n", numberOfBlocks, blockSize);
	/* TODO: Add any code you need to initialize your file system. */

	//allocate memory for VCB
	VCBPtr = malloc(blockSize);
	if(VCBPtr == NULL){
		printf("VCB failed to allocate memory\n");
		return -1;
	}

	//read from the virtual disk at block 0
	LBAread(VCBPtr, 1, 0);

	//check for the signature if it's matching the initialized one
	if((strncmp(VCBPtr->type,SIGNATURE, strlen(SIGNATURE))) == 0){
		printf("Volume already initialized\n");
		return 0;
	}
	
	//set the VCM block fields and size
	VCBPtr->totalBlocks = numberOfBlocks;
	VCBPtr->blockSize = blockSize;

	//store the signature
	strcpy(VCBPtr->type, SIGNATURE);

	// initialize free space
	// we can use formula (m+(n-1))/n
	int bitBlocks = (VCBPtr->totalBlocks + (blockSize * 8 - 1))/ (blockSize * 8); // m is total number of block and n is number of bits per block

	printf("%d \n",bitBlocks); // we need 5 blocks

	int bitSize = blockSize * bitBlocks;

	unsigned char *freeMap = (unsigned char*)malloc(bitSize);

	if(freeMap == NULL){
		printf("freeMap failed to allocate memory\n");
		return -1;
	}

	memset(freeMap, 0, bitSize);

	//current amount of blocks in use
	int marked = 6;

	//calculate the amount of free blocks
	VCBPtr->freeBlock = numberOfBlocks - marked;

	//This loop is to set the blocks in the bitmap as used
	//using "marked"
	for(int i = 0; i < marked; i++){
		freeMap[i / 8] |= (1 << (i % 8));
	}

	//store the bitmap for tracking
	VCBPtr->bitBegin = 1;

	//write to the disk
	LBAwrite(freeMap, bitBlocks, VCBPtr->bitBegin);
	
	//free the bitmap when unneeded
	free(freeMap);



//initialize the root directory






	LBAwrite(VCBPtr, 1, 0);


	return 0;
	
}
	
	
void exitFileSystem ()
	{
	printf ("System exiting\n");
	}