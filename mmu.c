#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

const int pageSize = 256;
const int frameSize = 256;
const int pageTableSize = 256;
const int tlbSize = 16;

// Structure for TLB
typedef struct {
    int pageNum;
    int frameNum;
} tlbEntry;

// Structure for page table
typedef struct {
    int frameNum;
    int valid;
} pageTableEntry;

int main(int argc, char *argv[]){
    if(argc < 4){ // not all columns are present
        return 1;
    }

    int numFrames = atoi(argv[1]); // 256 in phase 1, 128 in phase 2
    const char *backingStoreFile = argv[2]; // binary file to read 
    const char *addressesFile = argv[3]; // input list of addresses to read

    // define files and open
    FILE *fpStore = fopen(backingStoreFile, "rb"); // read binary file
    FILE *fpAddress = fopen(addressesFile, "r"); // read file

    if(fpStore == false || fpAddress == false){
        perror("Error opening files");
        return 1;
    }

    char outputFile[32];
    if(numFrames == 128){
        strcpy(outputFile, "output128.csv");
    }
    else if(numFrames == 256){
        strcpy(outputFile, "output256.csv");
    }
    else{
        strcpy(outputFile, "output.csv");
    }
    FILE *fpOut = fopen(outputFile, "w");
    if(fpOut == NULL){
        perror("Error creating output file");
        fclose(fpStore);
        fclose(fpAddress);
        return 1;
    }

    char *physicalMem = malloc(numFrames * frameSize); // create physical memory address for each frame

    pageTableEntry pageTable[pageTableSize]; // create page table with size 256 
    for(int i = 0; i < pageTableSize; i++){
        pageTable[i].valid = 0; // placeholder meaning none valid yet
        pageTable[i].frameNum = -1; // empty placeholder
    }

    tlbEntry tlb[tlbSize];
    for(int i = 0; i < tlbSize; i++){
        tlb[i].pageNum = -1; // empty placeholder
        tlb[i].frameNum = -1; // empty placeholder
    }


    int *frameToPage = malloc(numFrames*sizeof(int)); // track which frame is in which page
    int *lastUsed = malloc(numFrames*sizeof(int)); // stores frame access

    for(int i = 0; i<numFrames; i++){
        frameToPage[i] = -1; // empty placeholder
        lastUsed[i] = 0; // empty placeholder
    }
        

    int tlbFIFOHead = 0; // FIFO head for updating TLB table 
    int nextFreeFrame = 0; // counter for unused frames
    int totalAddresses = 0; // total logical addresses processed 
    int tlbHits = 0; // counter for TLB hits
    int pageFaults = 0; // counter for page faults
    int clockCounter = 0; // time tracking for LRU


    int logicalAddress;

    // check total number of logical addresses in file
    while(fscanf(fpAddress, "%d", &logicalAddress) == 1){
        totalAddresses++;
        clockCounter++;
    

    int virtualAddress = logicalAddress &0xFFFF; // mask for 16 rightmost bits
    
    int pageNum = (virtualAddress >> 8) & 0xFF; // get page number (bits 8-15)
    int offset = virtualAddress & 0xFF; // get offset (bits 0-7)
    
    int frameNum = -1;
    int tlbHit = 0;

    // check if page number in TLB matches the page number extracted from
    // logical address, then counts as TLB hit
    for(int i = 0; i < tlbSize; i++){
        if(tlb[i].pageNum == pageNum){
            frameNum = tlb[i].frameNum;
            tlbHit = 1; // if no matches, do page faults 
            tlbHits++;
            break;
        }
    }

    if(tlbHit == 0){
        if(pageTable[pageNum].valid){ // page is in physical memory already
            frameNum = pageTable[pageNum].frameNum;
        }
        else{
            pageFaults++;

            if(nextFreeFrame < numFrames){ // checks if there are unused frames
                frameNum = nextFreeFrame++; // assign and increment
            }
            else{

                // find the frame that has not been touched for the longest time (LRU)
                int lruIndex = 0;
                int minTime = lastUsed[0];
                for(int i = 1; i < numFrames; i++){
                    if(lastUsed[i] < minTime){
                        minTime = lastUsed[i];
                        lruIndex = i;
                    }
                }
                frameNum = lruIndex; 

                // remove page from physical RAM
                int oldPage = frameToPage[frameNum];
                if(oldPage != -1){
                    pageTable[oldPage].valid = 0;
                }
            }

            fseek(fpStore, pageNum*pageSize, SEEK_SET);
            fread(&physicalMem[frameNum*frameSize], sizeof(char), pageSize, fpStore);

            pageTable[pageNum].frameNum = frameNum;
            pageTable[pageNum].valid = 1;
            frameToPage[frameNum] = pageNum;
        }


        tlb[tlbFIFOHead].pageNum = pageNum;
        tlb[tlbFIFOHead].frameNum = frameNum;
        tlbFIFOHead = (tlbFIFOHead+1) % tlbSize;
    }

    lastUsed[frameNum] = clockCounter;

    int physicalAddress = (frameNum*frameSize) + offset;

    signed char value = physicalMem[physicalAddress];

    fprintf(fpOut, "%d,%d,%d\n", logicalAddress, physicalAddress, (int)value);
}

    double pageFaultRate = ((double)pageFaults / totalAddresses) * 100.0;
    double tlbHitRate = ((double)tlbHits / totalAddresses) * 100.0;


    fprintf(fpOut, "Page Faults Rate,%.2f%%,\n", pageFaultRate);
    fprintf(fpOut, "TLB Hits Rate,%.2f%%,", tlbHitRate);

    free(physicalMem);
    free(frameToPage);
    free(lastUsed);
    fclose(fpStore);
    fclose(fpAddress);
    fclose(fpOut);

    return 0;
}
