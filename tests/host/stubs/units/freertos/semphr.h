#pragma once
typedef void *SemaphoreHandle_t;
#define xSemaphoreTake(m, t) ((void)(m), (void)(t), 1)
#define xSemaphoreGive(m)    ((void)(m), 1)
