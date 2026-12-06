// The saved data's compression (PS2 RamCompress.cpp; the PC's file is the one at 0x559980-0x559ccc,
// docs/game-files.md, between racing.cpp and road_web.cpp as PS2's sorts): a run-length coding whose escape is the
// byte the data uses least, for the saved cars (C_car's SaveData and LoadData). Written whole: Compress and the
// std::ctype<unsigned short>::id initializer of <string>, which ends every game file.

#include "RamCompress.h"

#include <string.h>
#include <string>

// The packed data's header: the magic, the data's size, the packed size (header included) and the escape byte; then
// the bytes, a run of more than three (or of the escape itself) as the escape, the byte and the run's length
#define COMPRESS_MAGIC 0x504d4f43 // "COMP"
#define COMPRESS_HEADER_SIZE 13
#define COMPRESS_MAX_RUN 0xff

// FUNCTION: GAME 0x559980
bool Compress(void *data, uint size, void **out, uint *out_size, bool decompress)
{
    uchar *src = (uchar *)data;
    uchar esc;
    if (!decompress)
    {
        uint least = 0xffffffff;
        uint counts[256];
        memset(counts, 0, sizeof(counts));
        uint i;
        for (i = 0; i < size; i++)
            counts[src[i]]++;
        for (i = 0; i < 256; i++)
        {
            if (counts[i] < least)
            {
                esc = (uchar)i;
                least = counts[i];
            }
        }
        // The packed size first, then the same runs written
        uchar last = src[0];
        *out_size = 0;
        uint run = 0;
        uchar *p = src;
        for (i = 0; i < size; i++)
        {
            if (*p == last)
            {
                run++;
                if (run == COMPRESS_MAX_RUN)
                {
                    *out_size += 3;
                    run = 0;
                }
            }
            else
            {
                if (run > 3)
                    *out_size += 3;
                else if (last == esc)
                    *out_size += 3;
                else
                    *out_size += run;
                last = *p;
                run = 1;
            }
            p++;
        }
        if (run > 3)
            *out_size += 3;
        else if (last == esc)
            *out_size += 3;
        else
            *out_size += run;
        *out_size += COMPRESS_HEADER_SIZE;
        uchar *buf = new uchar[*out_size];
        if (!buf)
        {
            *out_size = 0;
            *out = NULL;
            return false;
        }
        *out = buf;
        last = src[0];
        run = 0;
        *(uint *)&buf[0] = COMPRESS_MAGIC;
        *(uint *)&buf[4] = size;
        *(uint *)&buf[8] = *out_size;
        buf[12] = esc;
        uint pos = COMPRESS_HEADER_SIZE;
        p = src;
        for (i = 0; i < size; i++)
        {
            if (*p == last)
            {
                run++;
                if (run == COMPRESS_MAX_RUN)
                {
                    buf[pos++] = esc;
                    buf[pos++] = last;
                    buf[pos++] = COMPRESS_MAX_RUN;
                    run = 0;
                }
            }
            else
            {
                if (run > 3)
                {
                    buf[pos++] = esc;
                    buf[pos++] = last;
                    buf[pos++] = (uchar)run;
                }
                else if (last == esc)
                {
                    buf[pos++] = esc;
                    buf[pos++] = last;
                    buf[pos++] = (uchar)run;
                }
                else
                {
                    switch (run)
                    {
                    case 3:
                        buf[pos++] = last;
                        buf[pos++] = last;
                        buf[pos++] = last;
                        break;
                    case 2:
                        buf[pos++] = last;
                        buf[pos++] = last;
                        break;
                    case 1:
                        buf[pos++] = last;
                        break;
                    }
                }
                last = *p;
                run = 1;
            }
            p++;
        }
        if (run > 3)
        {
            buf[pos++] = esc;
            buf[pos++] = last;
            buf[pos++] = (uchar)run;
        }
        else if (last == esc)
        {
            buf[pos++] = esc;
            buf[pos++] = last;
            buf[pos++] = (uchar)run;
        }
        else
        {
            switch (run)
            {
            case 3:
                buf[pos++] = last;
                buf[pos++] = last;
                buf[pos++] = last;
                break;
            case 2:
                buf[pos++] = last;
                buf[pos++] = last;
                break;
            case 1:
                buf[pos++] = last;
                break;
            }
        }
    }
    else
    {
        if (*(uint *)&src[0] != COMPRESS_MAGIC)
        {
            *out_size = 0;
            *out = NULL;
            return false;
        }
        *out_size = *(uint *)&src[4];
        uint packed_size = *(uint *)&src[8];
        esc = src[12];
        uint pos = COMPRESS_HEADER_SIZE;
        uchar *buf = new uchar[*out_size];
        if (!buf)
        {
            *out_size = 0;
            *out = NULL;
            return false;
        }
        *out = buf;
        uint out_pos = 0;
        while (pos < packed_size)
        {
            if (src[pos] == esc)
            {
                pos++;
                uchar c = src[pos++];
                uint n = src[pos++];
                for (uint j = 0; j < n; j++)
                    buf[out_pos++] = c;
            }
            else
                buf[out_pos++] = src[pos++];
        }
    }
    return true;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x559ca0
// $E19

// SYNTHETIC: GAME 0x559cc0
// $E18
