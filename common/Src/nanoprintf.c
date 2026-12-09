/**
 * @file    nanoprintf.c
 * @brief   Projede nanoprintf'in ortak uygulaması
 */

// -- Gerekli bayraklar -----------------------------------------
#define NANOPRINTF_USE_FIELD_WIDTH_FORMAT_SPECIFIERS    1   // %-8s, %02X, %04lX
#define NANOPRINTF_USE_PRECISION_FORMAT_SPECIFIERS      0   // %.3s kullanılmaz
#define NANOPRINTF_USE_FLOAT_FORMAT_SPECIFIERS          0   // %f yok
#define NANOPRINTF_USE_LARGE_FORMAT_SPECIFIERS          0   // %ll, %z, %j, %t yok
#define NANOPRINTF_USE_SMALL_FORMAT_SPECIFIERS          0   // %hhu, %hu yok
#define NANOPRINTF_USE_BINARY_FORMAT_SPECIFIERS         0
#define NANOPRINTF_USE_WRITEBACK_FORMAT_SPECIFIERS      0   // %n yok

// -- Необязательные флаги --------------------------------------
#define NANOPRINTF_USE_ALT_FORM_FLAG                    0   // %#x yok
#define NANOPRINTF_USE_FLOAT_SINGLE_PRECISION           0
#define NANOPRINTF_USE_DIVISION_FREE_CONVERSION         0

#define NANOPRINTF_IMPLEMENTATION
#include "nanoprintf.h"