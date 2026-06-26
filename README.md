# PixlHide, a steganography tool
A practical implementation of Steganography

## Tasks and Requirements
The requirements for the project is translated and put into a markdown file [Practical Work Assignment](Docs/Practical_Work_Assignment_2026.md). In the [./Docs](Docs) folder you will find the documnetation from blackboard and original Spanish text for the work. 
**Due: June 8, 2026**


## Necessary programs
* [GCC](https://gcc.gnu.org) or [Clang](https://releases.llvm.org/download.html) compiler 
* [MAKE](https://www.gnu.org/software/make/#download) make build system.
* [Valgrind](https://valgrind.org/downloads/), Tool for checking for memory leaks.

Install on Ubuntu/Debian:
```bash
sudo apt install gcc make valgrind
```
Windows users should use [WSL2](https://learn.microsoft.com/en-us/windows/wsl/install).


# Make and run program 

### Targets

To run this program you will need Make and gcc (or similar) compiler. 
To see available compile targets use the command ```make```, and use ```make run``` to execute program right after compilation. ```make clean``` deletes all build-files.

```
Available targets:

  all          Build the program with debug symbols and verbose output (default)
  release      Build with optimizations (no debug symbols, no verbose) 
               Do make clean before this to remove old debug builds.
  run          Build and run the program with default arguments
  santest      Quick sanitizer run (fast, catches most memory + UB issues)
  memtest      Run with Valgrind to test for memmory leaks 
               (slower, but very thorough)
  roundtrip    Distribute then recover, to verify the round-trip works
  help         Show this help message

Override test arguments with ARGS="..."
  Example: make memtest ARGS="-r -secret out.bmp -k 2 -dir Images"
Add extra debug prints with CFLAGS+="-DVERBOSE_DEBUG" after a command
  Example: make clean
	       make run CFLAGS+="-DVERBOSE_DEBUG
```
### Flags and example runs
| Flag | Required | Description |
|------|----------|-------------|
| `-d` / `-r` | Yes | Distribute or Recover mode |
| `-secret` | Yes | Input image (distribute) or output path (recover) |
| `-k` | Yes | Minimum shadows needed to recover (2–10) |
| `-n` | No | Total shadows to create |
| `-dir` | No | Working directory to find/put images (defaults to current directory) |

Example commands for distribute and recovery of images
``` bash
pixlhide -d -secret Evassd.bmp -k 2 -n 3 -dir Images

pixlhide -r -secret Out.bmp -k 2 -dir shadows
```

## Implementation notes

### BMP handling
- 8bpp BMPs preserve their palette/color table when read and written.
- The code respects the BMP pixel offset (`bfOffBits`) when writing images.
- The reserved bytes section stores metadata as required by the assignment.
  - bytes 6–7: 2-byte PRNG seed
  - bytes 8–9: shadow order
- Little-endian encoding is used as in the assignment examples.

### k == 8 and k != 8
- For `k == 8`, carrier images must be 8bpp BMPs and the same size as the secret image.
- For `k != 8`, the project currently uses the agreed fallback:
  - fixed same-size carriers
  - carriers and the secret image always have the same size
  - `b = ceil(8 / k)` least-significant bits per carrier pixel byte
- This makes smaller `k` values more visually distorted, but keeps the implementation deterministic and testable with the provided 300x300 images.

### Padding behavior
- The implementation pads the randomized image data to a multiple of `k` when needed.
- This allows testing and recovery across multiple `k` values without requiring the secret pixel count to be divisible by `k`.

# Improvments from professor:
Executable: compiles well, readme works well; 
- when no arguments are provided, it doesn't clearly indicate how to use it. (This would be important because otherwise you have to go to the README to see what parameters are missing);
- in distribution, it considers the secret to be in the same path as the carriers (it shouldn't be like this, it should read it from the path passed to it, and it ends up being both the secret and the carrier);
- it doesn't allow using k = 10, but it does allow k = 9;
- Report: very good. The only observable issue is that it doesn't say how many LSB bits it takes depending on k.
