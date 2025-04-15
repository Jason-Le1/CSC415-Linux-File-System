/**************************************************************
* Class::  CSC-415-03 Spring 2024
* Name:: Jason Le, Cheuk Lun Tang, Rudy Liu, Bigyan Shrestha
* Student IDs:: 923407560, 923232372, 912523864
* GitHub-Name:: Jason-Le1
* Group-Name:: Anything
* Project:: Basic File System
*
* File:: mfs.c
*
* Description:: 
*	
*
**************************************************************/


#include "mfs.h"
#include "fsInit.h"


int fs_mkdir(const char *pathname, mode_t mode){
    int rootSize = sizeof(FileDirectory);

    int blockSize = VCBPtr->blockSize;

    int dirSize = MAX_DIRECTORY_SIZE * rootSize;

    int dirBlock = (dirSize + (blockSize - 1))/ (blockSize); //calculate how many block we need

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
        int newDirectoryBlock = allocateBlock(VCBPtr->totalBlocks, blockSize, VCBPtr);
		if(newDirectoryBlock < 0){
			free(dirArray);
			return -1;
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
	dirArray[i].location = newDirectoryBlock;
	dirArray[i].fileType = FT_DIRECTORY;
	dirArray[i].timeCreated = time(NULL); //set the timestamp to current time
	dirArray[i].timeModified = time(NULL); //set the timestamp to current time
	
	}


    LBAwrite(dirArray, dirBlock, newDirectoryBlock);
    
    free(dirArray);
    
    return 0;
}



// int fs_rmdir(const char *pathname){


//     return 0;
// }


fdDir * fs_opendir(const char *pathname){
    
	int rootSize = sizeof(FileDirectory);

    int blockSize = VCBPtr->blockSize;

    int dirSize = MAX_DIRECTORY_SIZE * rootSize;

    int dirBlock = (dirSize + (blockSize - 1))/ (blockSize); //calculate how many block we need
	//track the status of currently open directories
	fdDir *dirArray = (fdDir*)malloc(sizeof(fdDir)); 
	if(dirArray == NULL){
		printf("dirArray failed to allocate memory\n");
		return NULL;
	}
	//used to store information for one file or folder
	struct fs_diriteminfo *dirItem = (struct fs_diriteminfo*)malloc(sizeof(struct fs_diriteminfo));
	
	if(dirItem == NULL){
		printf("dirItem failed to allocate memory\n");
		free(dirArray);
		return NULL;
	}
	// link to current directory entry
	dirArray->di = dirItem;
	// set size of each directory entry for reading
	dirArray->d_reclen = rootSize; 
	//start reading from the the first item in this directory
	dirArray->dirEntryPosition = 0;

    return dirArray;
}


// char * fs_getcwd(char *pathname, size_t size){

//     return;
// }



// int fs_setcwd(char *pathname){


//     return 0;
// }

// int fs_isFile(char * filename){


//     return 0;
// }


int fs_isDir(char * pathname){
	
	int rootSize = sizeof(FileDirectory);

    int blockSize = VCBPtr->blockSize;

    int dirSize = MAX_DIRECTORY_SIZE * rootSize;

    int dirBlock = (dirSize + (blockSize- 1))/ (blockSize); //calculate how many block we need

    FileDirectory *dirArray = (FileDirectory*)malloc(dirSize);

	if(dirArray == NULL){
		printf("dirArray failed to allocate memory\n");
		return -1;
	}

	LBAread(dirArray,dirSize,VCBPtr->rootptr);

	int directoryCheck = 0;
	//check each item to see if it match the name and type
	for (int i = 0; i < MAX_DIRECTORY_SIZE; i++){
		if(!(strncmp(dirArray[i].name,pathname, MAX_NAME_LENGTH)))
			if(dirArray[i].fileType == FT_DIRECTORY){
				directoryCheck = 1;
			}
	}

	free(dirArray);

    return directoryCheck;
}


// struct fs_diriteminfo *fs_readdir(fdDir *dirp){

//     return;
// }

// int fs_closedir(fdDir *dirp){


//     return 0;
// }



// int fs_stat(const char *path, struct fs_stat *buf){

//     return 0;
// }