// The races' optimal path (PS2 C_racing_optimal_path.cpp, after C_pumper.cpp as the names sort; the PC's file is the
// one at 0x481930-0x48268c, docs/game-files.md): C_racing's segments of the circuit, which the opponents drive along
// and the race times by. The segments are kept in system\ddsegment<circuit>.sav, a mirrored circuit's
// in system\ddsegmentm<circuit>.sav, which GameInit loads or makes and GameDone saves.

#include "ui/racing.h"

#include "ai/pathweb.h"
#include "collision/g_colls.h"
#include "rw_data.h"

#include <stdio.h>

// FUNCTION: GAME 0x481930
C_racing_osegment::C_racing_osegment()
{
    time = -1;
    count = 0;
}

// Adds the time to the segment now and takes the car's way (from where it was to where it is, the move from
// the car's last position) across the next cross line of the circuit: where it passes it, the place goes into the segment as a
// point, with the speed as its width, and the next line is the one to watch. The segment's last point ends it
// FUNCTION: GAME 0x481950
bool C_racing::TickSegments(uint time, const S_vector &pos, const S_vector &move, float speed)
{
    current_segment.time += time;
    for (;;)
    {
        uint index = segment_index * 9 + point_index;
        S_vector d;
        S_vector p;

        if (index >= current_circuit->GetLeftPath().size())
            index = 0;
        {
            C_web_node *node;
            C_web_node *node2;
            float dx;
            float dz;
            float cross;
            float u;
            float hx;

            p = pos;
            d = move;
            node = current_circuit->GetLeftPath()[index];
            node2 = current_circuit->GetRightPath()[index];
            S_vector npos = node->GetPos();
            S_vector seg = node2->GetPos() - node->GetPos();
            dx = seg.x;
            dz = seg.z;
            cross = d.x * dz - d.z * dx;
            if (IsAbsMrgZero(cross))
                return true;
            // Keep the crossing parameter on the x87 stack until both coordinates
            // are computed. The original spills X and keeps Z for the second test.
            double t = ((p.z - npos.z) * dx - (p.x - npos.x) * dz) / cross;
            if (!((float)t > 0.0f))
                return true;
            if (!(t < 1.0f))
                return true;
            hx = (float)(d.x * t + p.x);
            t = d.z * t + p.z;
            if (dx != 0.0f)
                u = (hx - npos.x) / dx;
            else if (dz != 0.0f)
                u = (float)((t - npos.z) / dz);
            else
                return true;
            if (!(u > -0.2f))
                return true;
            if (!(u < 1.2f))
                return true;
            current_segment.GetPos(point_index).x = hx;
            current_segment.GetPos(point_index).z = (float)t;
            current_segment.SetWidth(point_index, speed);
        }
        if (++point_index != current_segment.GetCount())
            continue;
        NextSegment(segment_index);
        TickSegments(0, pos, move, speed);
    }
}

// Makes the segments of the circuit for each of the car classes: ten points of the middle of its way to the next,
// the last point of one the first of the next, and its end where it started
// FUNCTION: GAME 0x481b80
void C_racing::CreateSegments()
{
    for (int k = 0; k < RACING_SEGMENT_IDS; k++)
    {
        C_racing_osegment *seg = new C_racing_osegment;
        uint n = 0;
        for (uint i = 0; i < current_circuit->GetLeftPath().size(); i++)
        {
            S_vector a;
            a = current_circuit->GetLeftPath()[i]->GetPos();
            S_vector b;
            b = current_circuit->GetRightPath()[i]->GetPos();
            S_vector d = b - a;
            S_vector h = d * 0.5f;
            seg->SetPos(n, current_circuit->GetLeftPath()[i]->GetPos() + h);
            seg->width[n++] = 1000.0f;
            seg->SetCount(n);
            if (n == 10)
            {
                n = 0;
                osegments[k].push_back(seg);
                seg = new C_racing_osegment;
                i--;
            }
        }
        seg->pos[n] = current_circuit->GetLeftPath()[0]->GetPos() +
            (current_circuit->GetRightPath()[0]->GetPos() - current_circuit->GetLeftPath()[0]->GetPos()) * 0.5f;
        seg->width[n++] = 1000.0f;
        seg->count = n;
        if (seg->count)
            osegments[k].push_back(seg);
    }
}

// TAIL BOUNDARY (attempt/mafia-re de7efb780, game/ui/racing.cpp:893-899 CYCLE 919 (c)): C_racing::CreateSegments
// (0x481b80) ends in its `ret` at 0x481e65; the ten bytes 0x481e66-0x481e6f are 0x90 alignment fill before the next
// original entity at 0x481e70, and no branch enters them. Our own body is longer than that distance (this build:
// recomp 0x480fa0, `ret` at 0x4812a9, six fill bytes to the next symbol 0x4812b0 = 0x310 bytes vs the 742-byte
// distance to the marker), which is the condition the tail cut needs. Donor measured 68.05 -> 68.52 with gate
// 0 worse / 0 missing. Annotation only; no body, call or codegen change.
// GLOBAL: GAME 0x481e66
// C_racing_unknown_481b80_unknown_481e66

// FUNCTION: GAME 0x481e70
bool C_racing::SaveSegments()
{
    if (current_circuit)
    {
        char name[50];
        if (mirror)
            // STRING: GAME 0x6345a8
            sprintf(name, "system\\ddsegmentm%i.sav", GetCurrentCircuitID());
        else
            // STRING: GAME 0x634590
            sprintf(name, "system\\ddsegment%i.sav", GetCurrentCircuitID());
        int file = dtaOpenWrite(name, DTA_CREATE_FILE);
        if (file != DTA_INVALID_HANDLE)
        {
            uint version = 1;
            bool ok = true;
            ok &= dtaWrite(file, &version, sizeof(version)) == sizeof(version);
            for (int k = 0; k < RACING_SEGMENT_IDS; k++)
            {
                uint count = osegments[k].size();
                ok &= dtaWrite(file, &count, sizeof(count)) == sizeof(count);
                for (uint j = 0; j < osegments[k].size(); j++)
                {
                    ok &= dtaWrite(file, &osegments[k][j]->count, sizeof(uint)) == sizeof(uint);
                    ok &= dtaWrite(file, &osegments[k][j]->time, sizeof(uint)) == sizeof(uint);
                    ok &= dtaWrite(file, osegments[k][j], osegments[k][j]->GetCount() * sizeof(S_vector)) ==
                        osegments[k][j]->count * sizeof(S_vector);
                    ok &= dtaWrite(file, osegments[k][j]->GetWidthArray(),
                        osegments[k][j]->GetCount() * sizeof(float)) == osegments[k][j]->count * sizeof(float);
                }
            }
            dtaClose(file);
            return ok;
        }
    }
    return false;
}

// FUNCTION: GAME 0x482030
bool C_racing::LoadSegments(bool unused)
{
    if (current_circuit)
    {
        char name[50];
        if (mirror)
            sprintf(name, "system\\ddsegmentm%i.sav", GetCurrentCircuitID());
        else
            sprintf(name, "system\\ddsegment%i.sav", GetCurrentCircuitID());
        int file = dtaOpen(name, false);
        if (file != DTA_INVALID_HANDLE)
        {
            uint version = 1;
            bool ok = true;
            ok &= dtaRead(file, &version, sizeof(version)) == sizeof(version);
            uint total = 0;
            for (int k = 0; k < RACING_SEGMENT_IDS; k++)
            {
                uint count;
                ok &= dtaRead(file, &count, sizeof(count)) == sizeof(count);
                for (uint j = 0; j < count; j++)
                {
                    C_racing_osegment *seg = new C_racing_osegment;
                    ok &= dtaRead(file, &seg->count, sizeof(uint)) == sizeof(uint);
                    ok &= dtaRead(file, &seg->time, sizeof(uint)) == sizeof(uint);
                    ok &= dtaRead(file, seg, seg->GetCount() * sizeof(S_vector)) == seg->count * sizeof(S_vector);
                    ok &= dtaRead(file, seg->GetWidthArray(), seg->GetCount() * sizeof(float)) ==
                        seg->count * sizeof(float);
                    total += seg->GetCount();
                    osegments[k].push_back(seg);
                }
                total -= count;
            }
            dtaClose(file);
            if (total / (float)RACING_SEGMENT_IDS != current_circuit->GetLeftPath().size())
                ok = false;
            return ok;
        }
    }
    return false;
}

// FUNCTION: GAME 0x482250
void C_racing::ClearSegments()
{
    for (int k = 0; k < RACING_SEGMENT_IDS; k++)
    {
        for (uint j = 0; j < osegments[k].size(); j++)
            delete osegments[k][j];
        osegments[k].clear();
    }
}

// FUNCTION: GAME 0x4822b0
uint C_racing::GetSegmentIdFromCarId()
{
    return GetSegmentIdFromCarIdG(human_opponent.GetCarId());
}

// The segment's end (the name is ours): the copy of the segment the car drove is the circuit's, if it was faster and
// the racing takes the times, its points moved down onto the road; the next one is the one now
// FUNCTION: GAME 0x4822c0
void C_racing::NextSegment(uint id)
{
    C_racing_osegment *seg = osegments[GetSegmentIdFromCarId()][id];
    if (current_segment.GetTime() < seg->GetTime() && keep_best_segments)
    {
        *osegments[GetSegmentIdFromCarId()][id] = current_segment;
        seg = osegments[GetSegmentIdFromCarId()][id];
        for (uint i = 0; i < seg->GetCount(); i++)
        {
            S_vector from(seg->GetPos(i).x, seg->GetPos(i).y + 1.0f, seg->GetPos(i).z);
            S_vector dir(0.0f, -10.5f, 0.0f);
            S_vector hit_pos, hit_normal;
            if (gifCollision.TestLineV(from, dir, &hit_pos, &hit_normal, COLF_ALL, 0))
                seg->SetPos(i, hit_pos);
        }
    }
    segment_index++;
    point_index = 0;
    if (segment_index == osegments[GetSegmentIdFromCarId()].size())
        segment_index = 0;
    current_segment = *osegments[GetSegmentIdFromCarId()][segment_index];
    current_segment.SetTime(0);
}

// The time the segments of a car class add up to, the lap's: -1 for a class past the last, a segment nobody has
// driven (its time is -1) adds nothing
// FUNCTION: GAME 0x482460
uint C_racing::GetSegmentTotalTime(uint segment)
{
    if (segment > RACING_SEGMENT_IDS)   // the original's slip: a segment equal to the count is let through
        return -1;
    uint total = 0;
    for (uint i = 0; i < osegments[segment].size(); i++)
    {
        uint time = osegments[segment][i]->GetTime();
        if (time != -1)
            total += time;
    }
    return total;
}

// The file's initializers by their compiler names, which reccmp pairs only by name: the original's
// .CRT$XCU entries and what they call, in the table's order (tools/enames.py keeps the names current)
// SYNTHETIC: GAME 0x482660
// $E19

// SYNTHETIC: GAME 0x482680
// $E18
