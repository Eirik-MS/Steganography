#include <stdio.h>
#include "../bmp.h"



int main(int argc, char* argv[]){
    if (argc < 2) {
        printf("A program to print all Metadata for a BMP image");
        printf("Usage: %s <filename>\n", argv[0]);
        return -1;
    }

    BMPImage_t image;

    read_bmp_file(argv[1], &image);
    
    printFileHeader(image.fileHeader);
    printImageHeader(image.infoHeader);
    
}