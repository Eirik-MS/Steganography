#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "argparse.h"
#include "utils.h"
#include "bmp.h"
#include "env.h"

#include "prng.h"
#include "share.h"
#include "stego.h"

ProgramOptions options = {0};

int main (int argc, char *argv[]) {
    int num_of_img = 0;

    // Parse arguemnts and open the BMP file.
    if (argparse(argc, argv, &options) != 0){
        return ARGPARSE_ERROR;
    }
    


    if (options.distribute){
        //---------------------------------------------------------------------
        //Running the distribution logic
        BMPImage_t Image = {0}; 
        num_of_img = 1;
        printf("Distributing with k=%d and n=%d\n", options.k, options.n);
        char *compleatePATH = build_filepath(options.filepath, options.image_name);
        if (read_bmp_file(compleatePATH, &Image)){
            return BMPFILEHEADER_ERROR;
        }
        if (Image.infoHeader.biBitCount != 8) {
            fprintf(stderr, "Error: Secret image must be 8bpp BMP\n");
            free_bmp_img(&Image);
            return BMPFILEHEADER_ERROR;
        }

        //FIXME: This error check should be in read_bmp_file 
        size_t pixel_count = Image.infoHeader.biSizeImage;
        if (pixel_count == 0) {
            fprintf(stderr, "Error: empty image\n");
            free_bmp_img(&Image);
            return -1;
        }

        /* Determine carrier directory from secret filepath */
        char *secret_path = options.filepath;
        char *last_slash = strrchr(secret_path, '/');
        char dirbuf[1024];
        if (last_slash) {
            size_t len = (size_t)(last_slash - secret_path);
            if (len >= sizeof(dirbuf)) len = sizeof(dirbuf)-1;
            memcpy(dirbuf, secret_path, len);
            dirbuf[len] = '\0';
        } else {
            strcpy(dirbuf, ".");
        }

        StringList_t *candidates = find_validate_bmp_files(options.filepath); //Works when using options.filepath instead of dirbuf
        if (candidates == NULL) {
            fprintf(stderr, "Error: could not list carrier files in %s\n", dirbuf);
            free_bmp_img(&Image);
            return -1;
        }

        /* Filter carriers to match size and 8bpp if k==8, and NEVER use the secret file itself as a carrier */
        int available = 0;
        for (int i = 0; i < candidates->count; ++i) {
            if (strcmp(candidates->items[i], options.filepath) == 0) {
                continue;
            }
            BMPImage_t tmp = {0};
            if (read_bmp_file(candidates->items[i], &tmp) != 0) continue;
            if (tmp.infoHeader.biBitCount == 8 && tmp.infoHeader.biWidth == Image.infoHeader.biWidth && tmp.infoHeader.biHeight == Image.infoHeader.biHeight) {
                available++;
            }
            free_bmp_img(&tmp);
        }

        //REMOVE: this is checked in argparse
        int n = options.n;
        if (n <= 0) n = available;
        if (n < options.k) {
            fprintf(stderr, "Error: not enough carriers (need n >= k). available=%d, requested n=%d, k=%d\n", available, options.n, options.k);
            free_stringlist(candidates);
            free_bmp_img(&Image);
            return -1;
        }

        /* Pad to a multiple of k for block-wise sharing */
        size_t padded_len = ((pixel_count + (size_t)options.k - 1) / (size_t)options.k) * (size_t)options.k;

        /* Generate seed and random table R */
        uint16_t seed = (uint16_t)(rand() & 0xFFFF);
        prng_set_seed((int64_t)seed);
        uint8_t *R = malloc(padded_len); //FIXME
        if (!R) { free_stringlist(candidates); free_bmp_img(&Image); return ENOMEM; }
        prng_fill_bytes(R, padded_len);

        /* Compute Q = O XOR R, padding with zeros beyond the original length */
        uint8_t *Q = calloc(padded_len, 1); //FIXME: 
        if (!Q) { free(R); free_stringlist(candidates); free_bmp_img(&Image); return ENOMEM; }
        memcpy(Q, Image.pixel, pixel_count);
        xor_with_table(Q, R, padded_len);

        /* Generate shares */
        uint8_t **shares = malloc(sizeof(uint8_t*) * n);
        size_t share_len = 0;
        if (share_generate_block(Q, padded_len, options.k, n, shares, &share_len) != 0) {
            fprintf(stderr, "Error: failed to generate shares\n");
            free(Q); free(R); free(shares); free_stringlist(candidates); free_bmp_img(&Image);
            return -1;
        }

        /* Embed each share into a carrier and write to disk as shadow_<i+1>_<basename>.bmp in same dir */
        int embedded = 0;

        /* Create shadows directory if it doesn't exist */
        char shadow_dir[1200];
        snprintf(shadow_dir, sizeof(shadow_dir), "%s/shadows", dirbuf);

        struct stat st = {0};
        if (stat(shadow_dir, &st) == -1) {
            if (mkdir(shadow_dir, 0755) != 0) {
                perror("mkdir");
                return -1;
            }
        }

        printf("Num of candidates: %d, n: %d,and its statment, ", candidates->count, n);
        printf("%s", embedded < n ? "true\n" : "false\n");
        for (int i = 0; i < candidates->count && embedded < n; ++i) {
            printf("Starting embedding process\n");
            if (strcmp(candidates->items[i], options.filepath) == 0) {
                printf("strcmp failed");
                continue;
            }
            BMPImage_t carrier = {0};
            if (read_bmp_file(candidates->items[i], &carrier) != 0) {
                printf("Failed to read file\n");
                continue; //No need to check if !=0 its default
            }

            if (!(carrier.infoHeader.biBitCount == 8 && carrier.infoHeader.biWidth == Image.infoHeader.biWidth && carrier.infoHeader.biHeight == Image.infoHeader.biHeight)) {
                free_bmp_img(&carrier);
                printf("Wrong dimentions\n");
                continue;
            }
            char *orig = candidates->items[i];
            char *base = strrchr(orig, '/');
            const char *basename = base ? base+1 : orig;
            char outpath[1200];
            snprintf(outpath, sizeof(outpath), "%s/shadow_%d_%s", shadow_dir, embedded + 1, basename);

            if (stego_embed_bytes(&carrier, shares[embedded], share_len, options.k, seed, (uint16_t)(embedded+1)) != 0) {
                fprintf(stderr, "Warning: failed to embed into %s\n", orig);
                free_bmp_img(&carrier);
                continue;
            }

            if (write_bmp_file(&carrier, outpath) != 0) {
                fprintf(stderr, "Warning: failed to write shadow to %s\n", outpath);
            } else {
                printf("Wrote shadow: %s\n", outpath);
            }
            embedded++;
            free_bmp_img(&carrier);
        }

        if (embedded < n) {
            fprintf(stderr, "Error: could not embed all shadows, embedded=%d expected=%d\n", embedded, n);
        }

        /* cleanup */
        for (int i = 0; i < n; ++i) free(shares[i]);
        free(shares);
        free(Q);
        free(R);
        free_stringlist(candidates);
        free_bmp_img(&Image);
        free(compleatePATH);
    } else {
        //---------------------------------------------------------------------
        //Finding all the bmp files in the directory
        printf("Recovering with k=%d\n", options.k);
        StringList_t *bmp_files = find_validate_bmp_files(options.filepath);
        if (!bmp_files) return -1;
        num_of_img = bmp_files->count;
        if (num_of_img < options.k) {
            fprintf(stderr, "Error: not enough carrier images in directory (found %d, need k=%d)\n", num_of_img, options.k);
            free_stringlist(bmp_files);
            return -1;
        }

        BMPImage_t *ImageList = malloc(sizeof(BMPImage_t)*num_of_img);
        for (int img = 0; img < num_of_img; img++){
            if (read_bmp_file(bmp_files->items[img], &ImageList[img]) != 0){
                for (int j = 0; j < img; ++j) free_bmp_img(&ImageList[j]);
                free(ImageList);
                free_stringlist(bmp_files);
                return BMPFILEHEADER_ERROR;
            }
        }

        /* Validate sizes and bitdepth for k==8 */
        if (options.k == 8) {
            int w = ImageList[0].infoHeader.biWidth;
            int h = ImageList[0].infoHeader.biHeight;
            for (int i = 0; i < num_of_img; ++i) {
                if (ImageList[i].infoHeader.biWidth != w || ImageList[i].infoHeader.biHeight != h || ImageList[i].infoHeader.biBitCount != 8) {
                    fprintf(stderr, "Error: all carrier images must be 8bpp and same size for k==8\n");
                    for (int j = 0; j < num_of_img; ++j) free_bmp_img(&ImageList[j]);
                    free(ImageList);
                    free_stringlist(bmp_files);
                    return -1;
                }
            }
        }

        size_t pixel_count = ImageList[0].infoHeader.biSizeImage;
        if (pixel_count == 0) {
            fprintf(stderr, "Error: empty carrier image\n");
            for (int j = 0; j < num_of_img; ++j) free_bmp_img(&ImageList[j]);
            free(ImageList);
            free_stringlist(bmp_files);
            return -1;
        }
        size_t padded_len = ((pixel_count + (size_t)options.k - 1) / (size_t)options.k) * (size_t)options.k;
        size_t share_len = padded_len / (size_t)options.k;

        /* Extract k shadows and metadata */
        uint8_t **shares = malloc(sizeof(uint8_t*) * options.k);
        int *share_ids = malloc(sizeof(int) * options.k);
        uint16_t found_seed = 0xFFFF;
        for (int i = 0; i < options.k; ++i) {
            shares[i] = malloc(share_len);
            uint16_t seed = 0, order = 0;
            if (stego_extract_bytes(&ImageList[i], shares[i], share_len, options.k, &seed, &order) != 0) {
                fprintf(stderr, "Error: failed to extract shadow from image %d\n", i);
                for (int j = 0; j <= i; ++j) free(shares[j]);
                free(shares); free(share_ids);
                for (int j = 0; j < num_of_img; ++j) free_bmp_img(&ImageList[j]);
                free(ImageList); free_stringlist(bmp_files);
                return -1;
            }
            if (found_seed == 0xFFFF) found_seed = seed;
            else if (found_seed != seed) {
                fprintf(stderr, "Error: inconsistent seed across shares\n");
                // continue, but warn
            }
            share_ids[i] = (int)order;
        }

        /* Recover Q */
        uint8_t *Q = malloc(padded_len);
        if (!Q) return ENOMEM;
        if (share_recover_block((const uint8_t **)shares, share_ids, options.k, share_len, Q) != 0) {
            fprintf(stderr, "Error: failed to recover randomized image Q\n");
            free(Q);
            // cleanup
            for (int i = 0; i < options.k; ++i) free(shares[i]);
            free(shares); free(share_ids);
            for (int j = 0; j < num_of_img; ++j) free_bmp_img(&ImageList[j]);
            free(ImageList); free_stringlist(bmp_files);
            return -1;
        }

        /* Rebuild R and recover O = Q XOR R */
        prng_set_seed((int64_t)found_seed);
        uint8_t *R = malloc(padded_len);
        if (!R) return ENOMEM;
        prng_fill_bytes(R, padded_len);
        xor_with_table(Q, R, padded_len); /* now Q holds original O */

        /* Build output image using header of first carrier */
        BMPImage_t out = ImageList[0];
        out.pixel = malloc(pixel_count);
        if (!out.pixel) return ENOMEM;
        memcpy(out.pixel, Q, pixel_count);

        /* Construct output path: options.filepath is directory */
        char outpath[1200];
        snprintf(outpath, sizeof(outpath), "%s/%s", options.filepath, options.image_name);
        if (write_bmp_file(&out, outpath) != 0) {
            fprintf(stderr, "Error: failed to write recovered image to %s\n", outpath);
        } else {
            printf("Recovered image written to %s\n", outpath);
        }

        // Free allocated
        free(out.pixel);
        free(Q); free(R);
        for (int i = 0; i < options.k; ++i) free(shares[i]);
        free(shares); free(share_ids);

        //Free the memmory allocated for the bmp files
        for (int img = 0; img < num_of_img; img++){
            free_bmp_img(&ImageList[img]);
        }
        free(ImageList);
        free_stringlist(bmp_files);

    }

    //Free the runtime options struct
    argparse_free(&options);
    return 0;
}