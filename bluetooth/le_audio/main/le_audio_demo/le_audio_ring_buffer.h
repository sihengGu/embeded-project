#pragma once

#include "stdint.h"

#if 1
typedef struct _ring_buffer_t
{
    uint8_t* address;     /**< memory base address      */
    uint32_t capacity;    /**< memory capacity in bytes */
    uint32_t wp;          /**< write point in bytes     */
    uint32_t rp;          /**< read point in bytes      */
    void*    dma;
    uint32_t dma_type;
}ring_buffer_t;
#endif
