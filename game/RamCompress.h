#pragma once

#include "types.h"

// The saved data's compression (PS2 RamCompress.cpp; the parameters' names are ours): data and its size into a new
// buffer and its size, or back where decompress is set; false where it fails
bool Compress(void *data, uint size, void **out, uint *out_size, bool decompress);
