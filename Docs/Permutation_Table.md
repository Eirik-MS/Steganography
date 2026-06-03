# Permutation Table / Random Generator Implementation (C)

This document describes the exact C implementation required for generating the permutation/random table.

The implementation MUST behave identically to Java's `java.util.Random`.

---

# Important Notes

- Use the functions `setSeed` and `nextChar` exactly as specified.
- `nextChar()` generates values in the range `[0,255]`.
- The generator internally uses a 48-bit seed.
- In C, `int64_t` is used to safely store the 48-bit value.

---

# Required Headers

```c
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <stdint.h>
```

---

# Global Seed Variable

```c
int64_t seed;
```

The seed is global.

Although the algorithm uses only 48 bits, a 64-bit integer type is used in C.

---

# setSeed Function

```c
void setSeed(int64_t s)
{
    seed = (s ^ 0x5DEECE66DL) & ((1LL << 48) - 1);
}
```

## Purpose

Initializes the pseudo-random generator using the provided seed.

## Important Details

- XOR is applied with constant:

```text
0x5DEECE66D
```

- The value is masked to 48 bits:

```c
((1LL << 48) - 1)
```

---

# nextChar Function

```c
uint8_t nextChar(void)
{
    seed = (seed * 0x5DEECE66DL + 0xBL) & ((1LL << 48) - 1);
    return (uint8_t)(seed >> 40);
}
```

## Purpose

Generates the next pseudo-random byte.

## Returned Value

Returns:

```text
[0,255]
```

as an unsigned 8-bit integer.

## Internal Formula

The seed update formula is:

```text
seed = (seed * 0x5DEECE66D + 0xB) mod 2^48
```

Then the top 8 bits are extracted:

```c
(seed >> 40)
```

---

# Complete Example

```c
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <stdint.h>

#define MAX 50
#define SET 10

/* global variable */
int64_t seed;

/* function declarations */
void setSeed(int64_t s);
uint8_t nextChar(void);

int main()
{
    int i;
    uint8_t num;

    setSeed(SET);

    for (i = 0; i < MAX; i++)
    {
        num = nextChar();
        printf("%d\t", num);
    }

    return EXIT_SUCCESS;
}

void setSeed(int64_t s)
{
    seed = (s ^ 0x5DEECE66DL) & ((1LL << 48) - 1);
}

uint8_t nextChar(void)
{
    seed = (seed * 0x5DEECE66DL + 0xBL) & ((1LL << 48) - 1);
    return (uint8_t)(seed >> 40);
}
```

---

# Relation to Java

This implementation is equivalent to:

```java
java.util.Random
```

Specifically:

```java
Random rnd = new Random();
rnd.setSeed(10);
rnd.nextInt(256);
```

produces the same sequence as:

```c
setSeed(10);
nextChar();
```

in C.

---

# Intended Usage in the Project

The generator can be used to:
- create permutation tables
- generate randomized images/tables
- generate XOR masks
- reproduce deterministic pseudo-random sequences from a seed

Because the sequence is deterministic:
- using the same seed always generates the same values
- this allows both sharing and recovery phases to reconstruct the same random table