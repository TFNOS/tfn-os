// (the host test of AI LIMITS: the little of esp_err.h that the QR code component needs)
#pragma once
#include <stdbool.h>  // (the real header brings these: the component counts on them)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef int esp_err_t;
#define ESP_OK              0
#define ESP_FAIL            -1
#define ESP_ERR_NO_MEM      0x101
#define ESP_ERR_INVALID_ARG 0x102
static inline const char *esp_err_to_name(esp_err_t e)
{
    return e ? "ERROR" : "ESP_OK";
}
