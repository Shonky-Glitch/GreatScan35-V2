#pragma once

#include "protocol_types.h"

bool decodeMode01(uint8_t pid, const uint8_t* value, size_t valueLength, uint32_t nowMs, LiveData& output);
bool decodeFordDid(uint32_t responseId, uint16_t did, const uint8_t* value, size_t valueLength, uint32_t nowMs, LiveData& output);

