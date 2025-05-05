/**************************************************************
 * Class::  CSC-415-03 Spring 2025
 * Name:: Jason Le, Cheuk Lun Tang, Rudy Liu, Bigyan Shrestha
 * Student IDs:: 923407560, 923232372, 912523864
 * GitHub-Name:: Jason-Le1
 * Group-Name:: Anything
 * Project:: Basic File System
 *
 * File:: mfs.c
 *
 * Description:: Implements core file and directory operations
 *               for a file system.
 *
 **************************************************************/

#include "mfs.h"
#include "fsInit.h"

static char currPath[MAX_NAME_LENGTH] = "/";

// get cwd
char *fs_getcwd(char *pathname, size_t size)
{
	if (!pathname || size == 0)
		return NULL;
	strncpy(pathname, currPath, size);
	pathname[size - 1] = '\0';
	return pathname;
}

// setcwd
int fs_setcwd(char *pathname)
{
	if (!pathname || strlen(pathname) == 0)
		return -1;

	if (strcmp(pathname, ".") == 0)
		return 0;

	if (strcmp(pathname, "..") == 0)
	{
		if (strcmp(currPath, "/") == 0)
			return 0;
		char *lastSlash = strrchr(currPath, '/');
		if (lastSlash != NULL)
		{
			if (lastSlash == currPath)
				*(lastSlash + 1) = '\0';
			else
				*lastSlash = '\0';
		}
		return 0;
	}

	char newPath[MAX_NAME_LENGTH + 1];

	if (pathname[0] == '/')
	{
		strncpy(newPath, pathname, MAX_NAME_LENGTH);
		newPath[MAX_NAME_LENGTH] = '\0';
	}
	else
	{
		if (strcmp(currPath, "/") == 0)
		{
			snprintf(newPath, MAX_NAME_LENGTH + 1, "/%s", pathname);
		}
		else
		{
			snprintf(newPath, MAX_NAME_LENGTH + 1, "%s/%s", currPath, pathname);
		}
	}

	if (fs_isDir(newPath))
	{
		strncpy(currPath, newPath, MAX_NAME_LENGTH);
		currPath[MAX_NAME_LENGTH - 1] = '\0';
		return 0;
	}
	return -1;
}

// Delete a regular file by locating  it through parsepath(), 
// checking its type, freeing its data block, clearing its 
// directory entry, and writing the updated directory back to disk.
// Return 0 on success, -1 otherwise.
int fs_delete(char *filename)
{
	if (filename == NULL)
	{
		return -1;
	}

	ppinfo info;

	char *path;
	// make a copy of pathname
	path = malloc(strlen(filename) + 1);

	if (path == NULL)
	{
		return -1;
	}

	strcpy(path, filename);

	// parse the path into parent
	if (parsePath(path, &info) != 0)
	{
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(path);
		return -1;
	}
	// Invalid if name or parent is missing
	if (info.lastElementName == NULL || info.parent == NULL)
	{
		free(info.parent);
		free(path);
		return -1;
	}
	//find the file in the parent directory
	int find = findInDirectory(info.parent, info.lastElementName);

	if (find < 0)
	{
		free(info.parent);
		free(path);
		return -1;
	}

	int rootSize = sizeof(FileDirectory);

	int blockSize = VCBPtr->blockSize;

	int dirSize = MAX_DIRECTORY_SIZE * rootSize;

	int dirBlock = (dirSize + (blockSize - 1)) / (blockSize); // calculate how many block we need

	FileDirectory *start = &(info.parent[find]);
	// make sure we are deleting a file
	if (start->fileType != FT_REGFILE)
	{
		free(info.parent);
		free(path);
		return -1;
	}
	//free the block
	freeBlock(start->location);
	// clear the file's directory entry
	memset(start, 0, sizeof(FileDirectory));
	// write back to disk
	LBAwrite(info.parent, dirBlock, info.parent[0].location);

	free(info.parent);
	free(path);

	return 0;
}

// This function allocates a new block for directory,initialize the . and ..
//, write them to disk. Then it loads the parent directory entries into memory
// to update with the new folder's metadata.
int fs_mkdir(const char *pathname, mode_t mode)
{

	if (pathname == NULL)
	{
		return -1;
	}

	ppinfo info;

	char *path;
	// make a copy of pathname
	path = malloc(strlen(pathname) + 1);

	if (path == NULL)
	{
		return -1;
	}

	strcpy(path, pathname);

	// parse the path into parent
	if (parsePath(path, &info) != 0)
	{
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(path);
		return -1;
	}
	// Invalid if name or parent is missing
	if (info.lastElementName == NULL || info.parent == NULL)
	{
		free(info.parent);
		free(path);
		return -1;
	}
	// check if the directory already exist
	int find = findInDirectory(info.parent, info.lastElementName);

	if (find >= 0)
	{
		free(info.parent);
		free(path);
		return -1;
	}

	int rootSize = sizeof(FileDirectory);

	int blockSize = VCBPtr->blockSize;

	int dirSize = MAX_DIRECTORY_SIZE * rootSize;
	// calculate how many block we need
	int dirBlock = (dirSize + (blockSize - 1)) / (blockSize);
	// Allocate memory for new directory entires
	FileDirectory *dirArray = (FileDirectory *)malloc(dirSize);

	if (dirArray == NULL)
	{
		free(info.parent);
		free(path);
		return -1;
	}
	FileDirectory *ptr = dirArray;

	for (int i = 0; i < MAX_DIRECTORY_SIZE; i++, ptr++)
	{
		// initialize each directory entry structure to be in a known free state
		memset(ptr, 0, rootSize);
	}
	// Allocate a block for the new directory
	int newDirectoryBlock = allocateBlock(VCBPtr->totalBlocks, blockSize, VCBPtr);
	if (newDirectoryBlock < 0)
	{
		free(dirArray);
		free(info.parent);
		free(path);
		return -1;
	}

	ptr = dirArray; // reset the ptr to start of array

	int i = 0;
	// set up "." and ".."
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
		ptr->location = newDirectoryBlock;
		ptr->fileType = FT_DIRECTORY;
		ptr->timeCreated = time(NULL);	// set the timestamp to current time
		ptr->timeModified = time(NULL); // set the timestamp to current time

		ptr++;
		i++;
	}

	// write the structure to disk
	LBAwrite(dirArray, dirBlock, newDirectoryBlock);

	free(dirArray);
	// add the new directory entry info to parent directory
	if (info.parent != NULL && info.index >= -1)
	{
		FileDirectory *start = info.parent;

		FileDirectory *end = info.parent + MAX_DIRECTORY_SIZE;
		// use them to traverse the directory
		while (start < end)
		{
			if (start->name[0] == '\0')
			{ // empty space to write
				strncpy(start->name, info.lastElementName, MAX_NAME_LENGTH);
				start->name[MAX_NAME_LENGTH - 1] = '\0'; // null terminator
				// set the information
				start->size = dirSize;
				start->location = newDirectoryBlock;
				start->fileType = FT_DIRECTORY;
				start->timeCreated = time(NULL);
				start->timeModified = time(NULL);

				break;
			}

			start++;
		}
		// update parent directory block on disk
		LBAwrite(info.parent, dirBlock, info.parent->location);
	}

	free(info.parent);
	free(path);

	return 0;
}

//Creates a new empty file by parsing the given path, checking for 
// name conflicts, and allocating a new block. If space is available,
// it fills in the file metadata and inserts it into the parent directory.
// Finally, it writes the updated directory to disk. 
// Returns 0 on success, -1 otherwise.
int fs_CREATE(const char *pathname)
{
	// check for valid pathnames
	if (pathname == NULL)
	{
		printf("Pathname doesn't exist in fs_create");
		return -1;
	}

	ppinfo info;

	char *path;
	// make a copy of pathname
	path = malloc(strlen(pathname) + 1);

	// check if path allocated
	if (path == NULL)
	{
		printf("Path failed to allocate in fs_create");
		return -1;
	}

	strcpy(path, pathname);

	// check if parsing succeeded
	if (parsePath(path, &info) != 0)
	{
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(path);
		printf("Parsepath in fs_create failed");
		return -1;
	}

	// check for valid lastElementNames and parents
	if (info.lastElementName == NULL || info.parent == NULL)
	{
		printf("no valid lastElement or parent in fs_create");
		free(info.parent);
		free(path);
		return -1;
	}

	int find = findInDirectory(info.parent, info.lastElementName);

	// check if the file already exists
	if (find >= 0)
	{
		printf("File already exists in fs_create");
		free(info.parent);
		free(path);
		return -1;
	}

	int rootSize = sizeof(FileDirectory);

	int blockSize = VCBPtr->blockSize;

	int dirSize = MAX_DIRECTORY_SIZE * rootSize;

	int dirBlock = (dirSize + (blockSize - 1)) / (blockSize); // calculate how many block we need

	// check for successful allocation
	int newFileBlock = allocateBlock(VCBPtr->totalBlocks, blockSize, VCBPtr);
	if (newFileBlock < 0)
	{
		printf("newFileBlock failed to allocate in fs_create");
		free(path);
		return -1;
	}

	FileDirectory *start = info.parent;

	FileDirectory *end = info.parent + MAX_DIRECTORY_SIZE;
	// use them to traverse the directory
	while (start < end)
	{
		if (start->name[0] == '\0')
		{ // empty space to write
			// strncpy(start->name, info.lastElementName, MAX_NAME_LENGTH);
			// start->name[MAX_NAME_LENGTH-1] = '\0'; //null terminator
			snprintf(start->name, MAX_NAME_LENGTH, "%s", info.lastElementName);

			// set the information
			start->size = 0;
			start->location = newFileBlock;
			start->fileType = FT_REGFILE;
			start->timeCreated = time(NULL);
			start->timeModified = time(NULL);

			break;
		}

		start++;
	}

	// check if there is space in the directory
	if (start == end)
	{
		printf("No available directory entry slots in fs_create");
		freeBlock(newFileBlock);
		free(info.parent);
		free(path);
		return -1;
	}

	// check for successful LBAwrite
	if (LBAwrite(info.parent, dirBlock, info.parent[0].location) < dirBlock)
	{
		printf("LBAwrite failed in fs_create");
		free(info.parent);
		free(path);
		return -1;
	}

	free(info.parent);
	free(path);

	return 0;
}


// a helper method to truncate a file to size 0
int fs_TRUNC(const char *pathname)
{

	if (pathname == NULL)
	{
		return -1;
	}

	ppinfo info;

	char *path;
	// make a copy of pathname
	path = malloc(strlen(pathname) + 1);

	if (path == NULL)
	{
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		return -1;
	}

	strcpy(path, pathname);

	if (parsePath(path, &info) != 0)
	{
		free(path);
		return -1;
	}

	FileDirectory *loadArray = &info.parent[info.index];

	if (loadArray == NULL)
	{
		free(path);
		return -1;
	}

	if (!isDirectoryEntryAFile(loadArray))
	{
		printf("Not a file");
		free(path);
		return -1;
	}
	// free the files's current data block
	freeBlock(loadArray->location);

	int rootSize = sizeof(FileDirectory);

	int blockSize = VCBPtr->blockSize;

	int dirSize = MAX_DIRECTORY_SIZE * rootSize;

	int dirBlock = (dirSize + (blockSize - 1)) / (blockSize); // calculate how many block we need
	// allocate a new block for the truncated file
	int newFileBlock = allocateBlock(VCBPtr->totalBlocks, blockSize, VCBPtr);
	if (newFileBlock < 0)
	{
		free(path);
		return -1;
	}
	// update the file's metadata
	loadArray->size = 0;
	loadArray->location = newFileBlock;
	loadArray->timeModified = time(NULL);
	// save the updated parent directory to disk
	LBAwrite(info.parent, dirBlock, info.parent->location);

	free(info.parent);
	free(path);

	return 0;
}

// file a file by the pathname and return the current size
// of the file so we can append to EOF.
int fs_APPEND(const char *pathname)
{
	// check valid pathname
	if (pathname == NULL)
	{
		printf("path invalid fs_APPEND");
		return -1;
	}

	ppinfo info;

	char *path = malloc(strlen(pathname) + 1);

	// check for proper allocation
	if (path == NULL)
	{
		printf("path failed to allocate fs_APPEND");
		return -1;
	}

	strcpy(path, pathname);

	// check for valid parsing to find file/path
	if (parsePath(path, &info) != 0)
	{
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(path);
		return -1;
	}

	FileDirectory *fileEntry = &info.parent[info.index];

	// no file entry
	if (fileEntry == NULL)
	{
		printf("No file fs_append");
		free(info.parent);
		free(path);
		return -1;
	}

	// check if the entry is a file
	if (!isDirectoryEntryAFile(fileEntry))
	{
		printf("Not a valid file fs_APPEND");
		free(info.parent);
		free(path);
		return -1;
	}

	int fileSize = fileEntry->size;

	free(info.parent);
	free(path);

	return fileSize;
}

// file system function to remove a directory given the
// path name. It will
int fs_rmdir(const char *pathname)
{
	// check if the path is valid and or the root directory
	if (pathname == NULL || strcmp(pathname, "/") == 0)
	{
		printf("path invalid fs_rmdir");
		return -1;
	}

	ppinfo info;

	char *filePathCopy = strdup(pathname);

	// check if copied correctly
	if (!filePathCopy)
	{
		printf("Copy unsuccesful");
		return -1;
	}

	// parse the path to get index and parent
	// of chosen entry
	if (parsePath(filePathCopy, &info) != 0)
	{
		printf("Parsing failed");
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(filePathCopy);
		return -1;
	}

	FileDirectory *directoryToRemove = &info.parent[info.index];

	// check if the path given is a directory
	if (!isDirectoryEntryADirectory(&info.parent[info.index]))
	{
		printf("Not a directory");
		free(info.parent);
		free(filePathCopy);
		return -1;
	}

	// load directory
	FileDirectory *currentDirectory = loadDirectory(directoryToRemove);

	// check for successfull load
	if (!currentDirectory)
	{
		printf("Failed to load directory");
		free(filePathCopy);
		free(info.parent);
		return -1;
	}

	// loop starting from 2 to skip "." and ".." and
	// look to see if their are items in the directory.
	// it looks to see if there is a entry name that is
	// not empty
	for (int i = 2; i < MAX_DIRECTORY_SIZE; i++)
	{
		if (currentDirectory[i].name[0] != '\0')
		{
			free(currentDirectory);
			free(filePathCopy);
			free(info.parent);
			return -1;
		}
	}

	free(currentDirectory);

	// free data block in the same directory
	if (freeBlock(directoryToRemove->location) != 0)
	{
		free(filePathCopy);
		return -1;
	}

	// remove the entry from parent directory
	memset(directoryToRemove, 0, sizeof(FileDirectory));

	// write and update parent directory
	int rootSize = sizeof(FileDirectory);
	int directorySize = MAX_DIRECTORY_SIZE * rootSize;
	int directoryBlock = (directorySize + (VCBPtr->blockSize - 1)) / VCBPtr->blockSize;

	LBAwrite(info.parent, directoryBlock, info.parent[0].location);

	free(info.parent);
	free(filePathCopy);

	return 0;
}

// This function opens a folder so we can read its contents.
// It sets everything up to start reading from the first entry.
fdDir *fs_opendir(const char *pathname)
{

	if (pathname == NULL)
	{
		return NULL;
	}

	ppinfo info;

	char *path;
	// make a copy of pathname
	path = malloc(strlen(pathname) + 1);

	if (path == NULL)
	{
		return NULL;
	}

	strcpy(path, pathname);

	if (parsePath(path, &info) != 0)
	{
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(path);
		return NULL;
	}

	FileDirectory *loadArray = NULL;

	if (info.index == -2)
	{
		loadArray = info.parent;
	}
	else
	{
		if (!isDirectoryEntryADirectory(&info.parent[info.index]))
		{
			free(info.parent);
			free(path);
			return NULL;
		}
		// load the target folder
		loadArray = loadDirectory(&info.parent[info.index]);
		if (!loadArray)
		{
			free(info.parent);
			free(path);
			return NULL;
		}

		free(info.parent);
	}

	// track the status of currently open directories
	fdDir *dirArray = (fdDir *)malloc(sizeof(fdDir));
	if (dirArray == NULL)
	{
		free(path);
		free(loadArray);
		return NULL;
	}
	// used to store information for one file or folder
	struct fs_diriteminfo *dirItem = (struct fs_diriteminfo *)malloc(sizeof(struct fs_diriteminfo));

	if (dirItem == NULL)
	{
		free(loadArray);
		free(dirArray);
		free(path);
		return NULL;
	}
	// link to current directory entry
	dirArray->di = dirItem;
	// set size of each directory entry for reading
	dirArray->d_reclen = sizeof(FileDirectory);
	// start reading from the the first item in this directory
	dirArray->dirEntryPosition = 0;

	dirArray->directory = loadArray;

	free(path);

	return dirArray;
}

// this function checks if the given pathname matches a directory in the root
int fs_isDir(char *pathname)
{

	if (pathname == NULL)
	{
		return 0;
	}

	ppinfo info;

	char *path;
	// make a copy of pathname
	path = malloc(strlen(pathname) + 1);

	if (path == NULL)
	{
		return -1;
	}

	strcpy(path, pathname);

	if (parsePath(path, &info) != 0)
	{
		free(path);
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		return -1;
	}

	int directoryCheck = 0;
	if (info.index == -2)
	{
		directoryCheck = 1;
	}
	// if is a directory , set it to 1.
	else if (isDirectoryEntryADirectory(&info.parent[info.index]))
	{
		directoryCheck = 1;
	}

	free(path);
	free(info.parent);

	return directoryCheck;
}

// This function gives the next item in the folder. If there are no more items,
// it returns NULL.
struct fs_diriteminfo *fs_readdir(fdDir *dirp)
{

	int rootSize = sizeof(FileDirectory);

	int blockSize = VCBPtr->blockSize;

	int dirSize = MAX_DIRECTORY_SIZE * rootSize;

	int dirBlock = (dirSize + (blockSize - 1)) / (blockSize); // calculate how many block we need
	// track the status of currently open directories

	// SET a pointers to loop through directory entries
	FileDirectory *start = dirp->directory + dirp->dirEntryPosition;

	FileDirectory *end = dirp->directory + MAX_DIRECTORY_SIZE;
	// check each entry until we find a valid one or hit the end
	while (start < end)
	{
		if (start->name[0] != '\0' && (start->fileType == FT_REGFILE || start->fileType == FT_DIRECTORY))
		{
			strncpy(dirp->di->d_name, start->name, MAX_NAME_LENGTH);
			dirp->di->d_name[MAX_NAME_LENGTH - 1] = '\0';
			dirp->di->d_reclen = sizeof(struct fs_diriteminfo);
			dirp->di->fileType = start->fileType;
			dirp->dirEntryPosition = (start - dirp->directory) + 1;
			return dirp->di; // return the current entry info
		}
		// keep going
		start++;
		dirp->dirEntryPosition++;
	}

	return NULL;
}

// function to close an open directory and frees the used resources.
int fs_closedir(fdDir *dirp)
{
	// check for valid directory
	if (dirp == NULL)
	{
		return -1;
	}

	// free allocated structure pointers if they exist
	if (dirp->di != NULL)
	{
		free(dirp->di);
		dirp->di = NULL;
	}

	if (dirp->directory != NULL)
	{
		free(dirp->directory);
		dirp->directory = NULL;
	}

	// free and null the pointer itself
	free(dirp);
	dirp = NULL;

	return 0;
}

// Checks whether the given path refers to a valid file. 
// It parses the file name and looks at the final location.
// Return 1 if it is a file, 0 if not and -1 on error.
int fs_isFile(char *filename)
{
	if (filename == NULL)
	{
		return -1;
	}

	ppinfo info;

	char *path;
	// make a copy of filename
	path = malloc(strlen(filename) + 1);

	if (path == NULL)
	{
		return -1;
	}

	strcpy(path, filename);

	if (parsePath(path, &info) != 0)
	{
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(path);
		return -1;
	}

	int fileCheck = 0;
	// if is a file , set it to 1.
	if (isDirectoryEntryAFile(&info.parent[info.index]))
	{
		fileCheck = 1;
	}

	free(info.parent);
	free(path);

	return fileCheck;
}

// this function grabs all data relating to the directory files using
// the path and the fs_stat structure
int fs_stat(const char *path, struct fs_stat *buf)
{
	ppinfo info;

	// check if the path or buffer exists
	if (path == NULL || buf == NULL)
	{
		printf("Filepath or buffer does not exist");
		return -1;
	}

	char *filePathCopy = strdup(path);

	// check again if the path exist and copied correctly
	if (!filePathCopy)
	{
		printf("filePathCopy failed to copy");
		return -1;
	}

	// check to see if path
	if (parsePath(filePathCopy, &info) != 0 || info.index < 0)
	{
		printf("path doesn't exist");
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(filePathCopy);
		return -1;
	}

	// create the fileEntry using given fileDirectory index
	FileDirectory *fileEntry = &info.parent[info.index];

	// add relevant fileStats to the structure
	buf->st_size = fileEntry->size;
	buf->st_blksize = VCBPtr->blockSize;
	buf->st_blksize = VCBPtr->blockSize;
	buf->st_accesstime = fileEntry->timeModified;
	buf->st_modtime = fileEntry->timeModified;
	buf->st_createtime = fileEntry->timeCreated;

	// free the copy when finished
	free(filePathCopy);
	free(info.parent);

	return 0;
}


// Breaks a path into components to locate the final target and 
// its parent folder. It loads and traverses through directories 
// one by one. On success, it fills the ppi structure, where parent 
// points to the parent folder, index is the position of the target,
// and lastElementName stores the name of the folder.
// Return 0 on success, -1 or -2 otherwise.
int parsePath(char *path, ppinfo *ppi)
{
	if (path == NULL || ppi == NULL)
	{
		printf("Filepath or buffer does not exist");
		return -1;
	}

	FileDirectory *parent;
	FileDirectory *startParent;
	char *savePTR;
	char *token1;
	char *token2;

	int rootSize = sizeof(FileDirectory);
	int directorySize = MAX_DIRECTORY_SIZE * rootSize;
	int directoryBlock = (directorySize + (VCBPtr->blockSize - 1)) / VCBPtr->blockSize;

	if (path[0] == '/')
	{
		FileDirectory temp;
		temp.location = VCBPtr->rootptr;
		startParent = loadDirectory(&temp);
		if (!startParent)
		{
			printf("Failed to load root directory (parsepath)");
			return -1;
		}
	}
	else
	{
		FileDirectory *info = GetFileInfo(currPath);
		if (info == NULL)
		{
			return -1;
		}
		startParent = loadDirectory(info);
		free(info);
	}

	// LBAread(startParent, directoryBlock, VCBPtr->rootptr);
	parent = startParent;

	// tokenize the path
	token1 = strtok_r(path, "/", &savePTR);

	// if it is the root
	if (token1 == NULL)
	{
		ppi->parent = parent;
		ppi->index = -2; // abritary value from lecture
		ppi->lastElementName = NULL;
		return 0;
	}

	while (1)
	{
		int idx = findInDirectory(parent, token1);
		token2 = strtok_r(NULL, "/", &savePTR);

		if (token2 == NULL)
		{
			ppi->parent = parent;
			ppi->index = idx;
			ppi->lastElementName = strdup(token1);
			return 0;
		}

		if (idx == -1 || parent[idx].fileType != FT_DIRECTORY)
		{
			free(parent);
			return -2;
		}

		FileDirectory *tempParent = loadDirectory(&parent[idx]);
		if (!tempParent)
		{
			free(parent);
			return -2;
		}
		free(parent);
		parent = tempParent;
		token1 = token2;
	}
}


// This function returns a copy of the file or folder metadata 
// at the given path.If the path is root , it builds and returns
// a root directory object. Otherwise, it parses the path and 
// copies its information into FileDirectorystructure. 
// Return a pointer on success, NULL otherwise.
FileDirectory *GetFileInfo(char *pathname)
{
	if (pathname == NULL)
	{
		return NULL;
	}

	ppinfo info;

	// this block is added to check if the path is a root
	// directory and make a special case if the path is "/"
	// If it is root, return the root entry
	if (strcmp(pathname, "/") == 0)
	{
		FileDirectory *rootDirectory = malloc(sizeof(FileDirectory));

		if (!rootDirectory)
		{
			printf("Root failed to allocate");
			return NULL;
		}

		strncpy(rootDirectory->name, "/", MAX_NAME_LENGTH);

		rootDirectory->location = VCBPtr->rootptr;
		rootDirectory->size = MAX_DIRECTORY_SIZE * sizeof(FileDirectory);
		rootDirectory->fileType = FT_DIRECTORY;
		rootDirectory->timeCreated = 0;
		rootDirectory->timeModified = 0;
		return rootDirectory;
	}

	char *path;
	// make a copy of pathname
	path = malloc(strlen(pathname) + 1);

	if (path == NULL)
	{
		return NULL;
	}

	strcpy(path, pathname);

	if (parsePath(path, &info) != 0)
	{
		if (info.parent != NULL)
		{
			free(info.parent);
		}
		free(path);
		return NULL;
	}

	if (!(isDirectoryEntryADirectory(&info.parent[info.index]) || isDirectoryEntryAFile(&info.parent[info.index])))
	{
		free(info.parent);
		free(path);
		return NULL;
	}

	FileDirectory *dirArray = (FileDirectory *)malloc(sizeof(FileDirectory));

	if (dirArray == NULL)
	{
		printf("dirArray failed to allocate memory\n");
		return NULL;
	}
	// copy information from the parent directory entry
	strncpy(dirArray->name, info.parent[info.index].name, MAX_NAME_LENGTH);
	dirArray->size = info.parent[info.index].size;
	dirArray->location = info.parent[info.index].location;
	dirArray->fileType = info.parent[info.index].fileType;
	dirArray->timeCreated = info.parent[info.index].timeCreated;
	dirArray->timeModified = info.parent[info.index].timeModified;

	free(path);
	free(info.parent);

	return dirArray;
}

// helper function suggested in the parsepath outline. What it does
// is searches the directory to find the index of given path name
// and returns an error if not found. Suggested helper function to be
// used in-class
int findInDirectory(FileDirectory *dir, const char *name)
{
	for (int i = 0; i < MAX_DIRECTORY_SIZE; i++)
	{
		if (strncmp(dir[i].name, name, MAX_NAME_LENGTH) == 0)
		{
			return i;
		}
	}

	return -1;
}

// checks if given entry is a file directory and returns
// 1 if true and 0 if false
// another suggested helper function
int isDirectoryEntryADirectory(FileDirectory *entry)
{
	return entry->fileType == FT_DIRECTORY;
}

// checks if a given entry is a directory entry.
// suggested helper function from lecture
int isDirectoryEntryAFile(FileDirectory *entry)
{
	return entry->fileType == FT_REGFILE;
}

// loads current directory stored in blocks of the file directory entry
// and reads into memory. This takes the previous implementation of
// getFileInfo to be a helper function to parsepath
FileDirectory *loadDirectory(FileDirectory *entry)
{
	int rootSize = sizeof(FileDirectory);
	int blockSize = VCBPtr->blockSize;
	int dirSize = MAX_DIRECTORY_SIZE * sizeof(FileDirectory);
	int dirBlock = (dirSize + (blockSize - 1)) / (blockSize); // calculate how many block we need

	FileDirectory *dirArray = (FileDirectory *)malloc(dirBlock * blockSize);

	// check if properly allocated
	if (dirArray == NULL)
	{
		printf("dirArray failed to allocate memory\n");
		return NULL;
	}

	// read risk to memory
	LBAread(dirArray, dirBlock, entry->location);

	return dirArray;
}