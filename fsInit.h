/**************************************************************
* Class::  CSC-415-03 Spring 2025
* Name:: Jason Le, Cheuk Lun Tang, Rudy Liu, Bigyan Shrestha
* Student IDs:: 923407560, 923232372, 912523864
* GitHub-Name:: Jason-Le1
* Group-Name:: Anything
* Project:: Basic File System
*
* File:: fsInit.h
*
* Description:: Header file containing data structures and
* function declarations for initializing the file system             
* volume, managing the free space map, and retrieving
* file metadata.
**************************************************************/

#ifndef _FS_INIT_H
#define _FS_INIT_H

#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include "fsLow.h"
#define MAX_TYPE_LENGTH 50
#define MAX_NAME_LENGTH 50
#define MAX_DIRECTORY_SIZE 50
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

extern VolumeControlBlock *VCBPtr;


typedef struct {
    time_t timeCreated; //time when the file was created
    time_t timeModified; //time when the file was last modified
    unsigned int size; //file size in bytes
    unsigned int location; //start block
    unsigned short fileType; //file type
	char name[MAX_NAME_LENGTH];  //File name
} FileDirectory;

int allocateBlock(unsigned int totalBlocks, unsigned int blockSize, VolumeControlBlock *VCB);
int initializeFreeSpace(unsigned int totalBlocks, unsigned int blockSize, VolumeControlBlock *VCB);
int checkBlock(int num);   // 0 will mean it is free and 1 will mean it is in use
int freeBlock(int num); //free a specific block
FileDirectory *GetFileInfo(char * pathname);

#endif