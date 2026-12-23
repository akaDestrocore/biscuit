/**
 * @file    libc_min.c
 * @brief   Minimal libc functions needed when linked with -nostdlib
 *
 * @details github.com/embeddedartistry/libc
 * @date    2026
 *
 */

// Keep GCC from turning the loops below into calls to memcpy/memset (infinite recursion)
#pragma GCC optimize ("no-tree-loop-distribute-patterns")

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint32_t __attribute__((__may_alias__)) LibcMin_Word_t;

extern void (*__preinit_array_start[])(void);
extern void (*__preinit_array_end[])(void);
extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);

/**
 * @brief Copies len characters from the object pointed to by src to the object pointed to by dst0.
 *
 * Copies len characters from the object pointed to by src to the object pointed to by dst0.
 * Both objects are interpreted as arrays of unsigned char.
 *
 * The behavior is undefined if access occurs beyond the end of the dest array.
 * If the objects overlap (which is a violation of the restrict contract) (since C99), the behavior
 * is undefined. The behavior is undefined if either dest or src is a null pointer.
 *
 * @param dst0 pointer to the object to copy to
 * @param src0 pointer to the object to copy from
 * @param len number of bytes to copy
 * @return a copy of dst0
 */
void* memcpy(void *dst0, const void *src0, size_t len) {

    uint8_t *dst = (uint8_t *)dst0;
    const uint8_t *src = (const uint8_t *)src0;

    if (0U == (((uintptr_t)dst | (uintptr_t)src) & 3U)) {

        LibcMin_Word_t *d32 = (LibcMin_Word_t *)dst;
        const LibcMin_Word_t *s32 = (const LibcMin_Word_t *)src;

        while (len >= 4U) {
            *d32 = *s32;
            d32++;
            s32++;
            len -= 4U;
        }

        dst = (uint8_t *)d32;
        src = (const uint8_t *)s32;
    }

    while (len > 0U) {
        *dst = *src;
        dst++;
        src++;
        len--;
    }

    return dst0;
}

/**
 * @brief Copies n characters from the object pointed to by src to the object pointed to by dest.
 *
 * Copies n characters from the object pointed to by src to the object pointed to by dest.
 * Both objects are interpreted as arrays of unsigned char.
 *
 *  The behavior is undefined if access occurs beyond the end of the dest array.
 *  The behavior is undefined if either dest or src is a null pointer.
 *
 * @param dest pointer to the object to copy to
 * @param src pointer to the object to copy from
 * @param n number of bytes to copy
 * @return a copy of dest
 */
void* memmove(void *dest, const void *src, size_t n) {

    uint8_t *pD = (uint8_t *)dest;
    const uint8_t *pS = (const uint8_t *)src;

    if ((uintptr_t)pD < (uintptr_t)pS) {

        while (n > 0U) {
            *pD = *pS;
            pD++;
            pS++;
            n--;
        }
    } else {

        pD += n;
        pS += n;

        while (n > 0U) {
            pD--;
            pS--;
            *pD = *pS;
            n--;
        }
    }

    return dest;
}


/**
 * @brief Copies the value into each of the first n characters of the object pointed to by dest.
 *
 * Copies the value (after conversion to unsigned char as if by (unsigned char)value ) into each of
 * the first len characters of the object pointed to by dest.
 *
 *  The behavior is undefined if access occurs beyond the end of the dest array.
 *  The behavior is undefined if dest is a null pointer.
 *
 * @param dst0 pointer to the object to fill
 * @param value fill byte
 * @param len number of bytes to fill
 * @return A copy of dest
 */
void* memset(void *dst0, int value, size_t len) {

    uint8_t *dst = (uint8_t *)dst0;
    uint8_t fill = (uint8_t)value;

    if (0U == ((uintptr_t)dst & 3U)) {

        LibcMin_Word_t *d32 = (LibcMin_Word_t *)dst;
        uint32_t word = (uint32_t)fill * 0x01010101UL;

        while (len >= 4U) {
            *d32 = word;
            d32++;
            len -= 4U;
        }

        dst = (uint8_t *)d32;
    }

    while (len > 0U) {
        *dst = fill;
        dst++;
        len--;
    }

    return dst0;
}

/**
 * @brief Compares the first len characters of the two objects pointed to by s1 and s2.
 *
 * Compares the first len characters of the objects pointed to by s1 and s2.
 * The comparison is done lexicographically.
 *
 * The behavior is undefined if access occurs beyond the end of either object pointed to by s1 and
 * s2. The behavior is undefined if either s1 or s2 is a null pointer.
 *
 * @param s1 pointers to the objects to compare
 * @param s2 pointers to the objects to compare
 * @param len the number of bytes to examine
 * @return Negative value if s1 appears before s2 in lexicographical order.
 *         Zero if s1 and s2 compare equal, or if len is zero.
 *         Positive value if s1 appears after s2 in lexicographical order.
 */
int memcmp(const void *s1, const void *s2, size_t len) {

    const uint8_t *pX = (const uint8_t *)s1;
    const uint8_t *pY = (const uint8_t *)s2;
    int result = 0;

    while ((len > 0U) && (0 == result)) {
        result = (int)*pX - (int)*pY;
        pX++;
        pY++;
        len--;
    }

    return result;
}

/**
 * @brief Returns the length of the given null-terminated byte string.
 *
 * Returns the length of the given null-terminated byte string, that is,
 * the number of characters in a character array whose first element is
 * pointed to by str up to and not including the first null character.
 *
 *  The behavior is undefined if str is not a pointer to a null-terminated byte string.
 *
 * @param str pointer to the null-terminated byte string to be examined
 * @return The length of the null-terminated byte string str.
 */
size_t strlen(const char *str) {

    const char *end = str;

    while ('\0' != *end) {
        end++;
    }

    return (size_t)(end - str);
}

/**
 * @brief Compares two null-terminated byte strings lexicographically.
 *
 * Compares two null-terminated byte strings lexicographically.
 *
 * The behavior is undefined if s1 or s2 are not pointers to null-terminated byte strings.
 *
 * @param s1 pointers to the null-terminated byte strings to compare
 * @param s2 pointers to the null-terminated byte strings to compare
 * @return Negative value if s1 appears before s2 in lexicographical order.
 *         Zero if s1 and s2 compare equal.
 *         Positive value if s1 appears after s2 in lexicographical order.
 */
int strcmp(const char *s1, const char *s2) {

    while (('\0' != *s1) && (*s1 == *s2)) {
        s1++;
        s2++;
    }

    return (int)(uint8_t)*s1 - (int)(uint8_t)*s2;
}

/**
 * @brief Compares at most n characters of two possibly null-terminated arrays.
 *
 * Compares at most count characters of two possibly null-terminated arrays.
 * The comparison is done lexicographically.
 *
 * The behavior is undefined when access occurs past the end of either array s1 or s2.
 * The behavior is undefined when either s1 or s2 is the null pointer.
 *
 * @param s1 pointers to the null-terminated byte strings to compare
 * @param s2 pointers to the null-terminated byte strings to compare
 * @param len maximum number of characters to compare
 * @return Negative value if s1 appears before s2 in lexicographical order.
 *         Zero if s1 and s2 compare equal, or if len is zero.
 *         Positive value if s1 appears after s2 in lexicographical order.
 */
int strncmp(const char *s1, const char *s2, size_t len) {

    int result = 0;
    bool isDone = false;

    while ((len > 0U) && (false == isDone)) {

        uint8_t a = (uint8_t)*s1;
        uint8_t b = (uint8_t)*s2;

        result = (int)a - (int)b;

        if ((0 != result) || (0U == a)) {
            isDone = true;
        }

        s1++;
        s2++;
        len--;
    }

    return result;
}

/**
  * @brief Copies at most len characters and pads the rest with NULs (the destination may stay unterminated)
  * @param dst0 Destination
  * @param src0 Source string
  * @param len Size of the destination
  * @retval dst0
  */
char* strncpy(char *dst0, const char *src0, size_t len) {

    size_t i = 0U;

    while ((i < len) && ('\0' != src0[i])) {
        dst0[i] = src0[i];
        i++;
    }

    while (i < len) {
        dst0[i] = '\0';
        i++;
    }

    return dst0;
}

/**
  * @brief Runs the preinit and init arrays. Called from the startup file before main()
  * @retval None
  */
void __libc_init_array(void) {

    size_t count = (size_t)(__preinit_array_end - __preinit_array_start);
    size_t i;

    for (i = 0U; i < count; i++) {
        __preinit_array_start[i]();
    }

    count = (size_t)(__init_array_end - __init_array_start);

    for (i = 0U; i < count; i++) {
        __init_array_start[i]();
    }
}
