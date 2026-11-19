#ifndef _IMAGE_H
#define _IMAGE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define IMAGE_MAGIC_APP         0xDEADC0DE
#define IMAGE_MAGIC_UPDATER     0xC0FFEE00
#define APP_ADDR                ((uint32_t)0x08004000)
#define IMAGE_TYPE_APP          2U
#define IMAGE_TYPE_UPDATER      1U
#define IMAGE_HDR_SIZE          0x200U
#define IMAGE_HDR_VERSION       0x0100U
#define IMAGE_FLAG_ENCRYPTED    (1U << 0U)
#define IMAGE_FLAG_SIGNED       (1U << 1U)

#define IMAGE_GCM_NONCE_LEN     12U
#define IMAGE_GCM_TAG_LEN       16U
#define IMAGE_SHA256_LEN        32U
#define IMAGE_ECDSA_SIG_LEN     64U
#define IMAGE_GIT_SHA_LEN       16U

#define IMAGE_HDR_RESERVED_SIZE (IMAGE_HDR_SIZE - 165U)

typedef struct {
    uint32_t image_magic;                           // IMAGE_MAGIC_APP
    uint16_t image_hdr_version;                     // IMAGE_HDR_VERSION
    uint8_t  image_type;                            // IMAGE_TYPE_APP
    uint8_t  flags;                                 // bit0: şifrelenmiş, bit1: imzalı
    uint8_t  version_major;
    uint8_t  version_minor;
    uint8_t  version_patch;
    uint8_t  key_id;                                // Gelecekte kullanılabilir
    uint32_t security_version;                      // Geriye dönüş önleme
    uint32_t vector_addr;                           // Derleme sonrası güncellenir
    uint32_t data_size;                             // Derleme sonrası güncellenir
    uint8_t aes_gcm_nonce[IMAGE_GCM_NONCE_LEN];     // AES-256-GCM nonce/IV key
    uint8_t gcm_tag[16];                            // GCM auth tag'i
    uint8_t sha256[IMAGE_SHA256_LEN];               // Text halindeki aygıt yazılımı verileri üzerinde SHA-256
    uint8_t ecdsa_signature[IMAGE_ECDSA_SIG_LEN];   // ECDSA imza
    char    git_sha[IMAGE_GIT_SHA_LEN];             // 8 karakterlik hexadecimal SHA + NUL
    uint8_t  init_complete;                         // ilk açılışta ilklendirildi mi
    uint8_t  reserved[IMAGE_HDR_RESERVED_SIZE];     // Tam olarak IMAGE_HDR_SIZE byte olacak şekilde doldurma
} __attribute__((packed)) Image_Hdr_t;

#ifdef __cplusplus
#define IMAGE_STATIC_ASSERT(c, m) static_assert(c, m)
#else
#define IMAGE_STATIC_ASSERT(c, m) _Static_assert(c, m)
#endif

IMAGE_STATIC_ASSERT(sizeof(Image_Hdr_t) == IMAGE_HDR_SIZE,
                    "Image_Hdr_t must be exactly IMAGE_HDR_SIZE bytes");
IMAGE_STATIC_ASSERT(offsetof(Image_Hdr_t, vector_addr) == IMAGE_HDR_OFF_VECTOR,
                    "vector_addr offset changed: update patch_image_header.py");
IMAGE_STATIC_ASSERT(offsetof(Image_Hdr_t, data_size) == IMAGE_HDR_OFF_DATASIZE,
                    "data_size offset changed: update patch_image_header.py");

extern const Image_Hdr_t gImageHdr;

#ifdef __cplusplus
}
#endif

#endif /* _IMAGE_H */
