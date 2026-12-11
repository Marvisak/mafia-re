// The cutscenes' records of an actor (PC only, the file's name is ours, after its class's; the PC's file is the one at
// 0x5c25b0-0x5c283c, docs/game-files.md): the records' Reset and walk, then C_actor's functions on its records, the
// blocks' allocation and the flags the cutscene asks the actor for. The original's file starts with a zero vector's
// initializer (0x5c25b0, .bss 0x647f38), zero_vector.h's, as C_recorder.cpp's and unnamed_71.cpp's do.

#include "zero_vector.h"
#include "actors/C_actor.h"
#include "mission/C_recorder.h"

// Drops the records' blocks from the walks (their memory stays): nothing for no records
// FUNCTION: GAME 0x5c25e0
void C_cutscene_records::Reset()
{
    if (this)
        first_block = NULL;
}

// The size of the records up to the last key, its record included, over all the blocks (the name is ours), which the
// recorder's saves call: C_actor::GetRecordsSize on the records themselves
// FUNCTION: GAME 0x5c25f0
int C_cutscene_records::GetRecordsSize()
{
    int size = 0;
    if (!first_block)
        return 0;
    uchar *block = first_block;
    S_cutscene_record *rec = (S_cutscene_record *)(block + RECORDS_BLOCK_HEADER);
    while (rec->time < last_key_time)
    {
        rec = (S_cutscene_record *)((uchar *)rec + record_sizes[rec->type]);
        if (rec->time == RECORDS_BLOCK_END)
        {
            size += (uchar *)rec - block - RECORDS_BLOCK_HEADER;
            block = *(uchar **)block;
            rec = (S_cutscene_record *)(block + RECORDS_BLOCK_HEADER);
        }
    }
    if (rec->time == last_key_time)
        rec = (S_cutscene_record *)((uchar *)rec + record_sizes[rec->type]);
    return (uchar *)rec - block - RECORDS_BLOCK_HEADER + size;
}

// The size of a block's records, up to the last key or the block's end, the last one included
// FUNCTION: GAME 0x5c2650
int C_actor::GetBlockRecordsSize(uchar *block)
{
    S_cutscene_record *rec = (S_cutscene_record *)(block + RECORDS_BLOCK_HEADER);
    while (rec->time < records->GetLastKeyTime())
    {
        rec = (S_cutscene_record *)((uchar *)rec + records->GetRecordSize(rec->type));
        if (rec->time == RECORDS_BLOCK_END)
            break;
    }
    return (uchar *)rec + records->GetRecordSize(rec->type) - block - RECORDS_BLOCK_HEADER;
}

// The size of the records up to the last key, its record included, over all the blocks
// FUNCTION: GAME 0x5c26a0
int C_actor::GetRecordsSize()
{
    int size = 0;
    C_cutscene_records *r = records;
    uchar *block = r->GetFirstBlock();
    if (!block)
        return 0;
    S_cutscene_record *rec = (S_cutscene_record *)(block + RECORDS_BLOCK_HEADER);
    while (rec->time < r->GetLastKeyTime())
    {
        rec = (S_cutscene_record *)((uchar *)rec + r->GetRecordSize(rec->type));
        if (rec->time == RECORDS_BLOCK_END)
        {
            size += (uchar *)rec - block - RECORDS_BLOCK_HEADER;
            block = *(uchar **)block;
            rec = (S_cutscene_record *)(block + RECORDS_BLOCK_HEADER);
        }
    }
    if (rec->time == r->GetLastKeyTime())
        rec = (S_cutscene_record *)((uchar *)rec + r->GetRecordSize(rec->type));
    return (uchar *)rec - block - RECORDS_BLOCK_HEADER + size;
}

// A new block of 0x1800 bytes: the next block's pointer (none yet), the end its records stay below (AddRecord's)
// FUNCTION: GAME 0x5c2700
uchar *C_actor::NewRecordBlock(uchar *prev)
{
    uchar *block = new uchar[RECORDS_BLOCK_SIZE];
    *(uchar **)(block + 4) = block + RECORDS_BLOCK_LIMIT;
    *(uchar **)block = NULL;
    if (prev)
        *(uchar **)prev = block;
    return block;
}

// The first record of the first block (its type 1, whatever the type asked for), or the one after the current one;
// a record that would reach the last block's end starts a new block, the end marked 0xeeeeeeee
// FUNCTION: GAME 0x5c2730
void *C_actor::AddRecord(C_cutscene_records *rec, int type)
{
    if (!rec->GetFirstBlock())
    {
        rec->SetFirstBlock(NewRecordBlock(NULL));
        rec->SetLastBlock(rec->GetFirstBlock());
        rec->SetCur(rec->GetFirstBlock() + RECORDS_BLOCK_HEADER);
        ((S_cutscene_record *)rec->GetCur())->type = 1;
        rec->SetNext(rec->GetCur());
        return rec->GetCur();
    }
    uchar *p = rec->GetCur() + rec->GetRecordSize(((S_cutscene_record *)rec->GetCur())->type);
    rec->SetNext(p);
    rec->SetCur(p);
    if (p + rec->GetRecordSize(type) >= *(uchar **)(rec->GetLastBlock() + 4))
    {
        uchar *block = NewRecordBlock(rec->GetLastBlock());
        rec->SetLastBlock(block);
        *(uint *)p = RECORDS_BLOCK_END;
        rec->SetNext(block + RECORDS_BLOCK_HEADER);
        rec->SetCur(block + RECORDS_BLOCK_HEADER);
    }
    return rec->GetCur();
}

// Asks for the recording, unless the actor is recorded already, or takes both back
// FUNCTION: GAME 0x5c27b0
void C_actor::SetCutsceneRecord(bool on)
{
    if (on)
    {
        if (!(act_flags & ACTF_CUTSCENE_RECORDED))
            act_flags |= ACTF_CUTSCENE_RECORD;
    }
    else
        act_flags &= ~(ACTF_CUTSCENE_RECORD | ACTF_CUTSCENE_RECORDED);
}

// The same for the playing
// FUNCTION: GAME 0x5c27d0
void C_actor::SetCutscenePlay(bool on)
{
    if (on)
    {
        if (!(act_flags & ACTF_CUTSCENE_PLAYED))
            act_flags |= ACTF_CUTSCENE_PLAY;
    }
    else
        act_flags &= ~(ACTF_CUTSCENE_PLAY | ACTF_CUTSCENE_PLAYED);
}

// FUNCTION: GAME 0x5c27f0
void C_actor::UpdateCutsceneFlags()
{
    if (act_flags & ACTF_CUTSCENE_RECORD)
        act_flags = act_flags & ~ACTF_CUTSCENE_RECORD | ACTF_CUTSCENE_RECORDED;
    if (act_flags & ACTF_CUTSCENE_PLAY)
        act_flags = act_flags & ~ACTF_CUTSCENE_PLAY | ACTF_CUTSCENE_PLAYED;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x5c25b0
// $E2

// SYNTHETIC: GAME 0x5c25c0
// $E1

// SYNTHETIC: GAME 0x5c2810
// $E27

// SYNTHETIC: GAME 0x5c2830
// $E26
