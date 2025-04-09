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
#include "mfs.h"
#define MAX_TYPE_LENGTH 50
#define MAX_DIRECTORY_SIZE 50
#define SIGNATURE "UniqueSign"
#define BLOCK_SIZE 512
#define MAX_NAME_LENGTH 50  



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

int allocateBlock(unsigned int totalBlocks, unsigned int blockSize, VolumeControlBlock *VCB);
int initializeFreeSpace(unsigned int totalBlocks, unsigned int blockSize, VolumeControlBlock *VCB);



typedef struct {
    time_t timeCreated; //time when the file was created
    time_t timeModified; //time when the file was last modified
    unsigned int size; //file size in bytes
    unsigned int location; //start block
    unsigned short fileType; //file type
	char name[MAX_NAME_LENGTH];  //File name
} FileDirectory;


int checkBlock(int num);   // 0 will mean it is free and 1 will mean it is in use


int freeBlock(int num); //free a specific block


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
	//unused will be initialized to zero
	memset(VCBPtr, 0, blockSize);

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

	//initialize the free space and return error if it fails
	if(initializeFreeSpace(numberOfBlocks, blockSize, VCBPtr) < 0){
		free(VCBPtr);
		return -1;
	}

//initialize the root directory

	int rootSize = sizeof(FileDirectory);

	printf("%d \n",rootSize);

	int dirSize = MAX_DIRECTORY_SIZE * rootSize; // 80 * 50 = 4000 bytes

	int dirBlock = (dirSize + (blockSize- 1))/ (blockSize); //calculate how many block we need

	printf("%d \n",dirBlock); // we need 8 blocks

	FileDirectory *dirArray = (FileDirectory*)malloc(dirSize);

	if(dirArray == NULL){
		printf("dirArray failed to allocate memory\n");
		return -1;
	}

	FileDirectory *ptr = dirArray;
	
	for(int i = 0; i < MAX_DIRECTORY_SIZE; i++, ptr++){
		//initialize each directory entry structure to be in a known free state
		memset(ptr,0,rootSize); 

	}


	//allocate root directory block
	VCBPtr->rootptr = allocateBlock(numberOfBlocks,blockSize,VCBPtr);

	if(VCBPtr->rootptr < 0){
		free(dirArray);
		free(VCBPtr);
		return -1;
	}
	//allocate the remaining root directory block
	for(int i = 0; i < dirBlock - 1; i++){
		if(allocateBlock(numberOfBlocks, blockSize, VCBPtr) < 0){
			free(dirArray);
			free(VCBPtr);
			return -1;
		}
	}


	for(int i = 0; i < 2; i++){

		switch(i){ //set the first directory to "."
			case 0:
			strcpy(dirArray[i].name,".");
			break;

			case 1:  //set the second directory entry to ".."
			strcpy(dirArray[i].name,"..");
			break;
		}

	dirArray[i].size = dirSize;  //set the size of directory
	dirArray[i].location = VCBPtr->rootptr;
	dirArray[i].fileType = FT_DIRECTORY;
	dirArray[i].timeCreated = time(NULL); //set the timestamp to current time
	dirArray[i].timeModified = time(NULL); //set the timestamp to current time
	
	}

	//write it to the disk
	LBAwrite(dirArray, dirBlock, VCBPtr->rootptr);

	//write VCB to the disk
	LBAwrite(VCBPtr, 1, 0);

	free(dirArray); 
	
	return 0; 
}
	
//helps release the memory cleanly
void exitFileSystem() {
    printf("System exiting\n");
    if (VCBPtr) {
        free(VCBPtr);
        VCBPtr = NULL;
    }
}



//This funciton calculates the amount of blocks that the bitmap needs and tracks what
//is in use. It does this by initializing the bitmap and writes it to disk. It then
//updates to the VCB structure. It takes in the total number of blocks in the file system,
// the size of each block, and the VCB pointer
int initializeFreeSpace(unsigned int totalBlocks, unsigned int blockSize, VolumeControlBlock *VCB){
	// initialize free space
	// we can use formula (m+(n-1))/n
	int bitBlocks = (VCB->totalBlocks + (blockSize * 8 - 1))/ (blockSize * 8); // m is total number of block and n is number of bits per block

	printf("%d \n",bitBlocks); // we need 5 blocks

	int bitSize = blockSize * bitBlocks;

	//allocate memory for the freemap
	unsigned char *freeMap = (unsigned char*)malloc(bitSize);

	//check if the free map exists
	if(freeMap == NULL){
		printf("freeMap failed to allocate memory\n");
		return -1;
	}

	memset(freeMap, 0, bitSize);
	
	//the VCB amd bitmap block
	int marked = 1 + bitBlocks;

	//calculate the amount of free blocks
	VCB->freeBlock = totalBlocks - marked;
	
	//This loop is to set the blocks in the bitmap as used
	//using "marked"
	for(int i = 0; i < marked; i++){
		freeMap[i / 8] |= (1 << (i % 8));
	}


	//store the bitmap for tracking
	VCB->bitBegin = 1;
	//where to start the data from block set at "marked"
	VCB->dataStart = marked;
	//root directory starting from first data block
	VCB->rootptr = marked;
	//current number of free blocks
	VCB->freeBlock = totalBlocks - marked;
	
	//write to the disk
	LBAwrite(freeMap, bitBlocks, VCB->bitBegin);
	
	//free the bitmap when unneeded
	free(freeMap);

	return 0;
}



int allocateBlock(unsigned int totalBlocks, unsigned int blockSize, VolumeControlBlock *VCB){

	int bitBlocks = (VCB->totalBlocks + (blockSize * 8 - 1))/ (blockSize * 8); // m is total number of block and n is number of bits per block

	int bitSize = blockSize * bitBlocks;

	//allocate memory for the freemap
	unsigned char *freeMap = (unsigned char*)malloc(bitSize);

	//check if the free map exists
	if(freeMap == NULL){
		printf("freeMap failed to allocate memory\n");
		return -1;
	}

	LBAread(freeMap, bitBlocks,VCB->bitBegin);

	for(int i = VCB->dataStart; i < totalBlocks; i++){
		if(!(freeMap[i / 8] & (1 << (i % 8)))){ //loop and find unused block
			freeMap[i / 8] |= (1 << (i % 8)); // set the blocks in the bitmap as used
			VCB->freeBlock--; 
			//write to the disk
			LBAwrite(freeMap, bitBlocks, VCB->bitBegin);
			LBAwrite(VCB, 1, 0); // write back to the VCB
			//free the bitmap when unneeded
			free(freeMap);
			return i;
		}
	}

	
	//free the bitmap when unneeded
	free(freeMap);

	return -1;
}
