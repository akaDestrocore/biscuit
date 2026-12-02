/**
 * @file   image_header.c
 * @brief  Firmware'in imaj başlığını uygulama flash bölgesinin başlangıcına
 *         yerleştirir (FLASH_HDR, adres 0x08004000).
 *
 * data_size ve vector_addr alanları başlangıçta sıfırdır ve
 * linkleme işleminden sonra scripts/patch_image_header.py tarafından
 * yerinde güncellenir.
 *
 * IMAGE_HDR_SIZE (0x200 = 512 byte) linker script tarafından zorunlu kılınır:
 * .image_hdr bölümü 0x200 boyutuna hizalanır/doldurulur.
 */


#include "image.h"

/* GIT_COMMIT_HASH, CMake tarafından derleme tanım stringi olarak eklenir. */
#ifndef GIT_COMMIT_HASH
#define GIT_COMMIT_HASH "00000000"
#endif

__attribute__((section(".image_hdr"), used))
const Image_Hdr_t gImageHdr = {
    .image_magic        = IMAGE_MAGIC_APP,
    .image_hdr_version  = IMAGE_HDR_VERSION,
    .image_type         = IMAGE_TYPE_APP,
    .flags              = 0U,
    .version_major      = 0U,
    .version_minor      = 0U,
    .version_patch      = 0U,
    .key_id             = 0U,
    .security_version   = 1U,
    .vector_addr        = 0U,
    .data_size          = 0U,
    .aes_gcm_nonce      = {0xFF},
    .gcm_tag            = {0xFF},
    .sha256             = {0xFF},
    .ecdsa_signature    = {0xFF},
    .git_sha            = GIT_COMMIT_HASH,
    .series             = 0xFFFFU,
    .submodel           = 0xFFFFU,
    .reserved = { [0 ... IMAGE_HDR_RESERVED_SIZE - 1U] = 0xFFU }
};
