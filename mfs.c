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

// This function allocates a new block for directory,initialize the . and .. 
//, write them to disk. Then it loads the parent directory entries into memory 
// to update with the new folder's metadata.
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
	
	ptr = dirArray; //reset the ptr to start of array
	
	int i = 0;

	while(i < 2){
		if(i == 0){
			//set the first directory to "."
			strncpy(ptr->name,".",MAX_NAME_LENGTH); 
		}
		else{
			//set the second directory entry to ".."
			strncpy(ptr->name,"..",MAX_NAME_LENGTH); 
		}

	ptr->size = dirSize;  //set the size of directory
	ptr->location = newDirectoryBlock;
	ptr->fileType = FT_DIRECTORY;
	ptr->timeCreated = time(NULL); //set the timestamp to current time
	ptr->timeModified = time(NULL); //set the timestamp to current time

	ptr++;
	i++;
	}


    LBAwrite(dirArray, dirBlock, newDirectoryBlock);
    
    free(dirArray);

	FileDirectory *loadArray = (FileDirectory*)malloc(dirSize);
		if(loadArray == NULL){
		printf("loadArray failed to allocate memory\n");
		return -1;
	}
	//set the pointer to the beginning and end
	
	FileDirectory *start = loadArray;
	
	FileDirectory *end =  loadArray + MAX_DIRECTORY_SIZE;
	//use them to traverse the directory
	while(start < end){
		if(*start->name == 0){ // empty space to write
			strncpy(start->name, pathname, MAX_NAME_LENGTH);
			*(start->name + MAX_DIRECTORY_SIZE) = '\0'; //null terminator
			//set the information
			start->size = dirSize;
			start->location = newDirectoryBlock;
			start->fileType = FT_DIRECTORY;
			start->timeCreated = time(NULL);
			start->timeModified = time(NULL);
			
			break;
			}
		
		start++;	
	}

    LBAwrite(loadArray, dirBlock, VCBPtr->rootptr);
    
    free(loadArray);

    return 0;
}



// int fs_rmdir(const char *pathname){


//     return 0;
// }

// This function opens a folder so we can read its contents.
// It sets everything up to start reading from the first entry.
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

//this function checks if the given pathname matches a directory in the root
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

//This function gives the next item in the folder. If there are no more items,
//it returns NULL.
struct fs_diriteminfo *fs_readdir(fdDir *dirp){
	
	int rootSize = sizeof(FileDirectory);

    int blockSize = VCBPtr->blockSize;

    int dirSize = MAX_DIRECTORY_SIZE * rootSize;

    int dirBlock = (dirSize + (blockSize - 1))/ (blockSize); //calculate how many block we need
	//track the status of currently open directories
	FileDirectory *dirArray = (FileDirectory*)malloc(dirSize); 
	
	if(dirArray == NULL){
		printf("dirArray failed to allocate memory\n");
		return NULL;
	}

	LBAread(dirArray,dirBlock,VCBPtr->rootptr);
	//SET a pointers to loop through directory entries
	FileDirectory *start =  dirArray + dirp->dirEntryPosition;
	
	FileDirectory *end =  dirArray + MAX_DIRECTORY_SIZE;
	// check each entry until we find a valid one or hit the end
	while(start < end){
		if(*start->name != 0){
			strncpy(dirp->di->d_name, start->name, MAX_DIRECTORY_SIZE);
			*(dirp->di->d_name + MAX_DIRECTORY_SIZE) = '\0';
			dirp->di->d_reclen = sizeof(struct fs_diriteminfo);
			dirp->di->fileType = start->fileType;
			dirp->dirEntryPosition = (start - dirArray) + 1;
			return dirp->di; // return the current entry info
			}
		//keep going
		start++;
		dirp->dirEntryPosition++;
		
	}


    free(dirArray);
	
	return NULL;
}

//function to close an open directory and frees the used resources.
int fs_closedir(fdDir *dirp){
	//check for valid directory
	if(dirp == NULL){
		return -1;
	}

	//free allocated structure pointers if they exist
	if(dirp->di != NULL){
		free(dirp->di);
		dirp->di = NULL;
	}

	//free and null the pointer itself
	free(dirp);
	dirp = NULL;

	return 0;
}

//this function grabs all data relating to the directory files using
//the path and the fs_stat structure
int fs_stat(const char *path, struct fs_stat *buf){
	//check to see if the path and fs_stat structure exists
	if(path == NULL || buf == NULL){
		return -1;
	}

	//grab the size of the directory entry, block size, byte size,
	//and the needed blocks for the directory
	int fileDirectorySize = sizeof(FileDirectory);
	int blockSize = VCBPtr->blockSize;
	int directorySize = MAX_DIRECTORY_SIZE * fileDirectorySize;
	int directoryBlock = (directorySize + (blockSize - 1)) / blockSize;

	//allocate memory for the entire root directory for search
	FileDirectory *directoryArray = (FileDirectory *)malloc(directorySize);

	//load the root directory
	//LBA

	//check if properly allocated
	if(!directoryArray){
		return -1;
	}

	return 0;
}



FileDirectory *GetFileInfo(char * pathname){
	
	int rootSize = sizeof(FileDirectory);

    int blockSize = VCBPtr->blockSize;

    int dirSize = MAX_DIRECTORY_SIZE * rootSize;

    int dirBlock = (dirSize + (blockSize- 1))/ (blockSize); //calculate how many block we need

    FileDirectory *dirArray = (FileDirectory*)malloc(dirSize);

	if(dirArray == NULL){
		printf("dirArray failed to allocate memory\n");
		return NULL;
	}

	LBAread(dirArray,dirBlock,VCBPtr->rootptr);

	//check each item to see if it match the name and type
	for (int i = 0; i < MAX_DIRECTORY_SIZE; i++){
		if((strncmp(dirArray[i].name,pathname, MAX_NAME_LENGTH) == 0))
			if(dirArray[i].fileType == FT_DIRECTORY){
				FileDirectory *fi = (FileDirectory *)malloc(sizeof(FileDirectory));
				*fi = dirArray[i];
				return fi;
			}
	}

	free(dirArray);

    return NULL;
}


//helper function suggested in the parsepath outline. What it does
//is searches the directory to find the index of given path name
//and returns an error if not found. Suggested helper function to be
//used in-class
int findInDirectory(FileDirectory *dir, const char *name){
	for(int i = 0; i < MAX_DIRECTORY_SIZE; i++){
		if(strncmp(dir[i].name, name, MAX_NAME_LENGTH) == 0){
			return i;
		}
	}

	return -1;
}

//checks if given entry is a file directory and returns 
//1 if true and 0 if false
//another suggested helper function
int isDirectoryEntryADirectory(FileDirectory *entry){
	return entry->fileType == FT_DIRECTORY;
}

//loads directory at block location of the entry into memory returns 
//a pointer to it
FileDirectory *LoadDirectory(FileDirectory *entry){
	int rootSize = sizeof(FileDirectory);
	int blockSize = VCBPtr->blockSize;
	int directorySize = MAX_DIRECTORY_SIZE * rootSize;
	int directoryBlock = (directorySize + (blockSize - 1)) / blockSize;

	//allocate enough memory for the whole directory
	FileDirectory *tempDirectory = (FileDirectory *)malloc(directorySize);

	//check to see the array is allocated
	if(!tempDirectory){
		return NULL;
	}
	
	//read the directory from disk
	LBAread(tempDirectory, directoryBlock, entry->location);

	return tempDirectory;
}
