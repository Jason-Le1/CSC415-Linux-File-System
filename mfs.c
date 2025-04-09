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

int fs_mkdir(const char *pathname, mode_t mode){


    return 0;
}



int fs_rmdir(const char *pathname){


    return 0;
}


fdDir * fs_opendir(const char *pathname){


    return;
}


char * fs_getcwd(char *pathname, size_t size){

    return;
}



int fs_setcwd(char *pathname){


    return 0;
}

int fs_isFile(char * filename){


    return 0;
}


int fs_isDir(char * pathname){


    return 0;
}


struct fs_diriteminfo *fs_readdir(fdDir *dirp){

    return;
}

int fs_closedir(fdDir *dirp){


    return 0;
}



int fs_stat(const char *path, struct fs_stat *buf){

    return 0;
}