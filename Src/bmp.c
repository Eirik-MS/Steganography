#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>

#include "utils.h"
#include "env.h"
#include "bmp.h"

static int has_bmp_extension(const char *filename);

//TODO: Add reading of colour table
int read_bmp_file(char * filepath, char *filename, BMPImage_t *image){
    
    char *compleatePATH = build_filepath(filepath, filename);
    if (access(compleatePATH, F_OK) != 0) {
        fprintf(stderr, "Error: file '%s' does not exist\n", compleatePATH);
        free(compleatePATH);
        return BMPFILEHEADER_ERROR;
    }
    FILE *file = fopen(compleatePATH, "rb");
    if (file == NULL) {
        fprintf(stderr, "Could not open file %s\n", compleatePATH);
        free(compleatePATH);
        return BMPFILEHEADER_ERROR;
    }
    
    
    fread(&image->fileHeader, sizeof(BMPFileHeader_t), 1, file);
    printf("Pixel byte offset: 0x%X\n", image->fileHeader.pxOffsetBits);

    if (image->fileHeader.bfType[0] != 'B' || image->fileHeader.bfType[1] != 'M') {
        #ifdef VERBOSE_DEBUG
        fprintf(stderr, "Error: Not a valid BMP file\n (Invalid signature: %c%c)\n", image->fileHeader.bfType[0], image->fileHeader.bfType[1]);
        #endif
        fclose(file);
        free(compleatePATH);
        return BMPFILEHEADER_ERROR;
    }

    fread(&image->infoHeaderSize, sizeof(uint32_t), 1, file);

    if (image->infoHeaderSize != 40) {
        #ifdef VERBOSE_DEBUG
        fprintf(stderr, "Error: Unsupported BMP header size: %d\n", image->infoHeaderSize);
        #endif
        fclose(file);
        free(compleatePATH);
        return BMPFILEHEADER_ERROR;
    }

    
    fread(&image->infoHeader, sizeof(BMPImageHeader_t), 1, file);
    image->width = image->infoHeader.biWidth;
    image->height = image->infoHeader.biHeight;

    /* Compute biSizeImage if zero (uncompressed BMPs often set it to 0) */
    if (image->infoHeader.biSizeImage == 0) {
        int bitsPerPixel = image->infoHeader.biBitCount;
        int rowBytes = ((bitsPerPixel * image->width + 31) / 32) * 4;
        int h = image->height < 0 ? -image->height : image->height;
        image->infoHeader.biSizeImage = (uint32_t)((long)rowBytes * (long)h);
    }

    /* Read color table if present: color table sits between headers and pixel data */
    long palette_bytes = (long)image->fileHeader.pxOffsetBits - (14 + image->infoHeaderSize);
    if (palette_bytes > 0) {
        image->colorTabSize = (int)palette_bytes;
        image->colorTab = malloc(image->colorTabSize);
        if (!image->colorTab) {
            fprintf(stderr, "Error: Could not allocate memory for color table\n");
            fclose(file);
            return ENOMEM;
        }
        fread(image->colorTab, 1, image->colorTabSize, file);
    } else {
        image->colorTab = NULL;
        image->colorTabSize = 0;
    }

    fseek(file, image->fileHeader.pxOffsetBits, SEEK_SET);
    image->pixel = malloc(image->infoHeader.biSizeImage);
    if (image->pixel == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for pixel data\n");
        fclose(file);
        free(compleatePATH);
        return ENOMEM;
    }
    fread(image->pixel, 1, image->infoHeader.biSizeImage, file);
    
    #ifdef VERBOSE_DEBUG
    printFileHeader(image->fileHeader);
    printImageHeader(image->infoHeader);
    #endif
    
    free(compleatePATH);
    fclose(file);
    return 0;
}

int write_bmp_file(BMPImage_t *image, char *filepath, char *filename){
    if (!verify_make_folder(filepath)){
        return WRITEERR;
    }
    char *outputfile = build_filepath(filepath, filename);

    if (access(outputfile, F_OK) != 0) {
        fprintf(stderr, "Info: file '%s' does not exist\n", outputfile);
    }

    FILE *file = fopen(outputfile, "wb");
    if (!file){
        free(outputfile);
        return WRITEERR;
    }
    //Write the header
    int written_bytes = 0;
    written_bytes += fwrite(&image->fileHeader, 1, sizeof(BMPFileHeader_t), file);
    written_bytes += fwrite(&image->infoHeaderSize, 1, sizeof(uint32_t), file);
    written_bytes += fwrite(&image->infoHeader, 1, sizeof(BMPImageHeader_t), file);
    printf("Written Header with %d bytes\n", written_bytes);
    written_bytes = 0;

    // Write color table if it exist
    if (image->colorTab != NULL && image->colorTabSize > 0) {
        printf("Adding colour tab");
        written_bytes += fwrite(image->colorTab, 1, image->colorTabSize, file);
        printf("colortable of %d bytes", written_bytes);
        written_bytes = 0;
    }


    //Move wite pointer to the correct offset byte according to the header and then write
    //Incase there is any form of padding
    fseek(file, image->fileHeader.pxOffsetBits, SEEK_SET);
    written_bytes += fwrite(image->pixel, 1, image->infoHeader.biSizeImage, file);
    printf("Wrote %d bytes of pixels", written_bytes);
    if (written_bytes != (int) image->infoHeader.biSizeImage) {
        fclose(file);
        free(outputfile);
        return WRITEERR;
    }

    fclose(file);
    free(outputfile);
    return 1;
}


StringList_t *find_validate_bmp_files(char * filepath){
    // Arbitrary initial size, will be resized if needed.
    StringList_t *list = malloc(sizeof(StringList_t));
    list->items = malloc(sizeof(char*) * 10);
    list->count = 0;
    list->capacity = 10;
    struct dirent *entry;

    DIR *dir = opendir(filepath);

    if (dir == NULL) {
        fprintf(stderr, "Could not open directory %s\n", filepath);
        return NULL;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (has_bmp_extension(entry->d_name)) {
            char* combined_path = build_filepath(filepath, entry->d_name);
            if (combined_path == NULL) {
                fprintf(stderr, "Could not build path to file %s\n", entry->d_name);
                continue;
            }
            FILE *file = fopen(combined_path, "rb");
            BMPFileHeader_t fileHeader;
            if (file == NULL) {
                fprintf(stderr, "Could not open file %s\n", entry->d_name);
                continue;
            }
            fread(&fileHeader, sizeof(BMPFileHeader_t), 1, file);
            if (fileHeader.bfType[0] != 'B' || fileHeader.bfType[1] != 'M') {
                fprintf(stderr, "Error: Not a valid BMP file: %s\n", entry->d_name);
                fclose(file);
                continue;
            }
            list->items[list->count++] = combined_path;
            fclose(file);            
            
        }

        //Incrementally resize the list if we exceed capacity
        if (list->count >= list->capacity) {
            list->capacity *= 2;
            char **new_list = realloc(list->items, sizeof(char*) * list->capacity);
            if (new_list == NULL) {
                fprintf(stderr, "Error: Could not reallocate memory for file list\n");
                free(list);
                closedir(dir);
                return NULL;
            }
            list->items = new_list;
        }
    }    

    closedir(dir);
    return list;
}

int write_bmp_file(BMPImage_t *image, const char *outpath) {
    if (image == NULL || outpath == NULL) return -1;
    FILE *out = fopen(outpath, "wb");
    if (!out) {
        fprintf(stderr, "Error: Could not open output file %s\n", outpath);
        return -1;
    }

    /* Write file header */
    fwrite(&image->fileHeader, sizeof(BMPFileHeader_t), 1, out);
    /* Write info header size then header */
    fwrite(&image->infoHeaderSize, sizeof(uint32_t), 1, out);
    fwrite(&image->infoHeader, sizeof(BMPImageHeader_t), 1, out);
    /* Write color table if present */
    if (image->colorTab && image->colorTabSize > 0) {
        fwrite(image->colorTab, 1, image->colorTabSize, out);
    }
    /* Ensure we are at pxOffsetBits */
    long cur = ftell(out);
    if (cur < (long)image->fileHeader.pxOffsetBits) {
        size_t pad = (size_t)image->fileHeader.pxOffsetBits - (size_t)cur;
        unsigned char *zeros = calloc(pad, 1);
        if (zeros) {
            fwrite(zeros, 1, pad, out);
            free(zeros);
        }
    }
    fwrite(image->pixel, 1, image->infoHeader.biSizeImage, out);
    fclose(out);
    return 0;
}

void free_bmp_img(BMPImage_t *image) {
    if (image->pixel) {
        free(image->pixel);
        image->pixel = NULL;
    }
    if (image->colorTab) {
        free(image->colorTab);
        image->colorTab = NULL;
    }
}


static int has_bmp_extension(const char *filename) {
    const char *dot = strrchr(filename, '.');
    if (!dot || dot == filename) return 0;
    return strcmp(dot, ".bmp") == 0;
}

void printFileHeader(BMPFileHeader_t fileHeader) {
   printf("\nType: %c%c.\n", fileHeader.bfType[0],fileHeader.bfType[1]);
   printf("Size: %d.\n", fileHeader.bfSize);
   printf("Verify (Must be 0 0): %d %d.\n" ,fileHeader.__bfReserved1, fileHeader.__bfReserved2);
   printf("Offset : %d.\n", fileHeader.pxOffsetBits);
};

void printImageHeader(BMPImageHeader_t imageHeader) {
   printf("Width: %d.\n", imageHeader.biWidth);
   printf("Height: %d.\n", imageHeader.biHeight);
   printf("Color Planes: %d.\n", imageHeader.biPlanes);
   printf("Bits per Pixel: %d.\n", imageHeader.biBitCount);
   printf("Compression: %d.\n", imageHeader.biCompression);
   printf("Image size: %d.\n", imageHeader.biSizeImage);
   printf("Preferred resolution in pixels per meter (X-Y): %d-%d.\n", imageHeader.biXPelsPerMeter, imageHeader.biYPelsPerMeter);
   printf("Number color map: %d.\n", imageHeader.biClrUsed);
   printf("Number of significant colors: %d.\n", imageHeader.biClrImportant);
}
