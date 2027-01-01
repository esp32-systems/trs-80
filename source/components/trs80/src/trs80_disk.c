// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trs80_disk.c
//      Purpose :   Disks : JV1, JV3 and DMK
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      While it is in, a disk is every byte of each track, which wd1793.c reads and writes. Each track is one density or the other.
//      A file is one of three kinds, that nothing but its contents says :
//
//          JV1     Only the sectors : ten of 256 bytes on each track of one side, numbered from 0, in single density. Track 17 is
//                  the directory, which has another data mark
//          JV3     2901 three byte headers, for the track, the number and the rest of each sector, a byte that is $FF if it can be
//                  written, and then the sectors. Another lot like it can follow
//          DMK     A header of 16 bytes, then every byte of each track after a table of where its IDs are. In single density each
//                  byte is there twice, unless the header says not
//
//      What is written is saved when the drive has been quiet for a while. A JV3 is made again, and only what changed in the others.
//      A JV1 can't keep a track that isn't as its others are.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "trs80_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define TRACK_SIZE      (6250)                                                      // Double density. Single has half
#define MOST_DATA       (4 * 1024 * 1024)
#define SAVE_FRAMES     (60)                                                        // After it is quiet
#define MOST_SECTORS    (32)                                                        // On a track
#define JV1_SECTORS     (10)
#define JV1_DIRECTORY   (17)
#define JV3_ENTRIES     (2901)
#define JV3_HEADER      (JV3_ENTRIES * 3 + 1)
#define JV3_FREE        (0xFF)
#define DMK_HEADER      (16)
#define DMK_TABLE       (128)
#define DMK_ONE_SIDE    (0x10)
#define DMK_ONCE        (0x40)                                                      // Single density's bytes aren't there twice
#define DMK_ANY         (0x80)
#define NEW_TRACKS      (80)
#define NEW_LENGTH      (0x1900)

enum { JV1,JV3,DMK };
enum { JV3_DOUBLE = 0x80,JV3_MARK = 0x60,JV3_SIDE = 0x10,JV3_BAD = 0x08,JV3_SIZE = 0x03 };

typedef struct { int kind,length,flags; } LAYOUT;                                   // DMK : a track's length in the file, and byte 4
typedef struct { uint8_t id[4],mark;bool isBad;const uint8_t *data;int size; } SECTOR; // Where its data is

static char where[TRS_DRIVES][FS_MAXFILENAMESIZE+1];
static LAYOUT layout[TRS_DRIVES];

const char *DSKWhere(int drive) { return where[drive]; }
bool KEEPINRAM(DSKIsBusy)(void) { return trs.fdc.disk[trs.fdc.drive].data != NULL && FDCIsBusy(&trs.fdc); }

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

// *******************************************************************************************
//
//                                          Tracks
//
// *******************************************************************************************

static uint8_t *_Track(const FDCDISK *d,int track,int side) { return d->data + (side * d->tracks + track) * d->trackSize; }

static uint8_t *_Fill(uint8_t *p,uint8_t d,int count) { memset(p,d,count);return p + count; }

static uint16_t _CRC(const uint8_t *from,const uint8_t *to) {
    uint16_t crc = 0xFFFF;
    for (;from < to;from++) {
        crc ^= *from << 8;
        for (int i = 0;i < 8;i++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    return crc;
}

static uint8_t *_EndBlock(const uint8_t *from,uint8_t *p,bool isBad) {              // Its CRC, from its mark
    const uint16_t crc = _CRC(from,p) ^ (isBad ? 0xFFFF : 0);
    *p++ = crc >> 8;*p++ = crc;
    return p;
}

/**
 * @brief      Make a track, with the gaps that fit.
 */
static bool _MakeTrack(FDCDISK *d,int track,int side,const SECTOR *s,int count,bool isSingle) {
    const int size = isSingle ? d->trackSize / 2 : d->trackSize,zeros = isSingle ? 6 : 12,marks = isSingle ? 0 : 3,after = isSingle ? 11 : 22;
    const uint8_t fill = isSingle ? 0xFF : 0x4E;
    int used = 16;
    for (int i = 0;i < count;i++) used += 2 * (zeros + marks + 1 + 2) + 4 + after + s[i].size;
    int gap = (count == 0) ? 0 : (size - used) / count;
    if (count != 0 && gap < 1) return false;
    if (gap > (isSingle ? 20 : 40)) gap = isSingle ? 20 : 40;
    uint8_t *start = _Track(d,track,side),*p = _Fill(start,fill,16),*from;
    d->singles[side][track] = isSingle;
    for (int i = 0;i < count;i++,s++) {
        p = _Fill(p,0,zeros);from = p;p = _Fill(p,0xA1,marks);
        *p++ = 0xFE;memcpy(p,s->id,4);
        p = _EndBlock(from,p + 4,false);
        p = _Fill(p,fill,after);p = _Fill(p,0,zeros);from = p;p = _Fill(p,0xA1,marks);
        *p++ = s->mark;memcpy(p,s->data,s->size);
        p = _EndBlock(from,p + s->size,s->isBad);
        p = _Fill(p,fill,gap);
    }
    _Fill(p,fill,start + size - p);
    return true;
}

/**
 * @brief      Find the sectors in a track.
 *
 * @param      ids  Where the $FE of each ID is
 */
static int _ReadTrack(const FDCDISK *d,int track,int side,SECTOR *s,int *ids) {
    const bool isSingle = d->singles[side][track];
    const uint8_t *b = _Track(d,track,side);
    const int size = isSingle ? d->trackSize / 2 : d->trackSize,before = isSingle ? 0 : 3;
    int count = 0;
    bool hasID = false;
    for (int i = 2;i + before + 7 <= size && count < MOST_SECTORS;i++) {
        const bool isMark = isSingle ? b[i - 1] == 0 && b[i - 2] == 0 : b[i] == 0xA1 && b[i + 1] == 0xA1 && b[i + 2] == 0xA1;
        if (!isMark) continue;
        const uint8_t *p = b + i + before;
        if (*p == 0xFE && _CRC(b + i,p + 7) == 0) {
            if (hasID) count++;                                                     // (One without any data)
            if (count == MOST_SECTORS) break;
            memcpy(s[count].id,p + 1,4);
            s[count].data = NULL;s[count].size = 128 << (p[4] & 3);
            ids[count] = p - b;hasID = true;
            i += before + 6;
        } else if (hasID && *p >= 0xF8 && *p <= 0xFB && i + before + 1 + s[count].size + 2 <= size) {
            const uint8_t *end = p + 1 + s[count].size;
            s[count].mark = *p;s[count].data = p + 1;
            s[count].isBad = _CRC(b + i,end + 2) != 0;
            count++;hasID = false;
            i = end + 1 - b;
        }
    }
    return hasID ? count + 1 : count;
}

// *******************************************************************************************
//
//                                         Reading files
//
// *******************************************************************************************

static bool _Start(FDCDISK *d,int tracks,int sides,int trackSize) {
    d->tracks = tracks;d->sides = sides;d->trackSize = trackSize;d->isMixed = true;
    if (tracks < 1 || tracks > FDC_MOST_TRACKS) return false;
    d->data = _Allocate(tracks * sides * trackSize);
    return d->data != NULL;
}

/**
 * @brief      The later controllers can't see the mark that a WD1771 has for the directory, so there it is the one that they can.
 */
static bool _ReadJV1(FDCDISK *d,const uint8_t *data,int size) {
    static uint8_t nothing[256];
    const int each = JV1_SECTORS * 256;
    if (!_Start(d,(size + each - 1) / each,1,TRACK_SIZE)) return false;
    for (int t = 0;t < d->tracks;t++) {
        SECTOR s[JV1_SECTORS];
        for (int i = 0;i < JV1_SECTORS;i++) {
            const int n = (i & 1) ? i / 2 + 5 : i / 2,at = t * each + n * 256;      // Every other one, as TRSDOS has them
            const uint8_t mark = (t != JV1_DIRECTORY) ? 0xFB : (trs.model == MODEL_1) ? 0xFA : 0xF8;
            s[i] = (SECTOR){ { t,0,n,1 },mark,false,(at + 256 <= size) ? data + at : nothing,256 };
        }
        _MakeTrack(d,t,0,s,JV1_SECTORS,true);
    }
    return true;
}

static int _SizeJV3(const uint8_t *header) {
    const int n = header[2] & JV3_SIZE;
    return 128 << ((header[0] == JV3_FREE) ? n ^ 2 : n ^ 1);
}

static uint8_t _MarkJV3(int flags) {
    const int n = (flags & JV3_MARK) >> 5;
    if (flags & JV3_DOUBLE) return n ? 0xF8 : 0xFB;
    return 0xFB - n;
}

/**
 * @brief      Find each entry's data. entry[] is where its header is, and data[] where that is.
 */
static int _EntriesJV3(const uint8_t *file,int size,const uint8_t **entry,const uint8_t **data) {
    int count = 0,at = 0;
    for (int block = 0;block < 2 && at + JV3_HEADER <= size;block++) {
        const uint8_t *headers = file + at;
        at += JV3_HEADER;
        for (int i = 0;i < JV3_ENTRIES;i++) {
            const uint8_t *h = headers + i * 3;
            const int length = _SizeJV3(h);
            if (at + length > size) { if (h[0] != JV3_FREE) return count;continue; }
            if (h[0] != JV3_FREE) { entry[count] = h;data[count++] = file + at; }
            at += length;
        }
    }
    return count;
}

static bool _ReadJV3(FDCDISK *d,const uint8_t *file,int size) {
    const uint8_t **entry = _Allocate(JV3_ENTRIES * 4 * sizeof(uint8_t *)),**data = entry + JV3_ENTRIES * 2;
    if (entry == NULL) return false;
    const int count = _EntriesJV3(file,size,entry,data);
    int tracks = 1,sides = 1;
    for (int i = 0;i < count;i++) { if (entry[i][0] >= tracks) tracks = entry[i][0] + 1;if (entry[i][2] & JV3_SIDE) sides = 2; }
    bool ok = _Start(d,(tracks < 40) ? 40 : tracks,sides,TRACK_SIZE);
    for (int n = 0;n < d->tracks * sides && ok;n++) {
        SECTOR s[MOST_SECTORS];
        const int track = n / sides,side = n % sides;
        int found = 0;
        bool isSingle = false;
        for (int i = 0;i < count && found < MOST_SECTORS;i++) {
            const int flags = entry[i][2];
            if (entry[i][0] != track || ((flags & JV3_SIDE) != 0) != (side != 0)) continue;
            const int length = _SizeJV3(entry[i]);
            if (found == 0) isSingle = (flags & JV3_DOUBLE) == 0;
            s[found++] = (SECTOR){ { track,side,entry[i][1],(length == 128) ? 0 : (length == 256) ? 1 : (length == 512) ? 2 : 3 },
                                   _MarkJV3(flags),(flags & JV3_BAD) != 0,data[i],length };
        }
        SECTOR order[MOST_SECTORS];                                                 // Every other one, so that there is time to use each
        for (int i = 0;i < found;i++) order[i] = s[(i & 1) ? i / 2 + (found + 1) / 2 : i / 2];
        ok = _MakeTrack(d,track,side,order,found,isSingle);
    }
    free(entry);
    d->isProtected = file[JV3_HEADER - 1] == 0;
    return ok;
}

static int _LengthDMK(const uint8_t *file) { return file[2] | (file[3] << 8); }
static int _SidesDMK(const uint8_t *file) { return (file[4] & DMK_ONE_SIDE) ? 1 : 2; }

static bool _IsDMK(const uint8_t *file,int size) {
    const int length = _LengthDMK(file);
    if (size <= DMK_HEADER || (file[0] != 0 && file[0] != 0xFF) || file[1] < 1 || file[1] > FDC_MOST_TRACKS || length <= DMK_TABLE || length > 0x4000) return false;
    for (int i = 5;i < DMK_HEADER;i++) if (file[i] != 0) return false;
    return size == DMK_HEADER + file[1] * _SidesDMK(file) * length;
}

static bool _IsTwice(int flags) { return (flags & (DMK_ONCE | DMK_ANY)) == 0; }

static bool _ReadDMK(FDCDISK *d,const uint8_t *file,LAYOUT *l) {
    const int sides = _SidesDMK(file);
    l->length = _LengthDMK(file);l->flags = file[4];
    const int size = l->length - DMK_TABLE;
    if (!_Start(d,file[1],sides,(file[4] & DMK_ONCE) ? size * 2 : size & ~1)) return false;
    for (int n = 0;n < d->tracks * sides;n++) {
        const uint8_t *table = file + DMK_HEADER + n * l->length,*from = table + DMK_TABLE;
        uint8_t *to = _Track(d,n / sides,n % sides);
        const int first = table[0] | (table[1] << 8);
        const bool isSingle = (first != 0) ? (first & 0x8000) == 0 : (l->flags & DMK_ONCE) != 0;
        d->singles[n % sides][n / sides] = isSingle;
        if (isSingle && _IsTwice(l->flags)) for (int i = 0;i < size / 2;i++) to[i] = from[i * 2];
        else memcpy(to,from,(isSingle && size > d->trackSize / 2) ? d->trackSize / 2 : (size > d->trackSize) ? d->trackSize : size);
    }
    d->isProtected = file[0] == 0xFF;
    return true;
}

static bool _IsJV3(const uint8_t *file,int size) {
    if (size < JV3_HEADER || (file[JV3_HEADER - 1] != 0xFF && file[JV3_HEADER - 1] != 0)) return false;
    int used = 0;
    for (int i = 0;i < JV3_ENTRIES;i++) {
        const uint8_t *h = file + i * 3;
        if (h[0] == JV3_FREE) continue;
        if (h[0] >= FDC_MOST_TRACKS) return false;
        used++;
    }
    return used != 0 || size == JV3_HEADER;
}

// *******************************************************************************************
//
//                                         Writing files
//
// *******************************************************************************************

static bool _SaveJV1(FDCDISK *d,int32_t h) {
    bool ok = true;
    for (int t = 0;t < d->tracks;t++) {
        SECTOR s[MOST_SECTORS];
        int ids[MOST_SECTORS];
        if (!d->isChanged[0][t]) continue;
        const int count = _ReadTrack(d,t,0,s,ids);
        if (!d->singles[0][t]) ok = false;
        for (int i = 0;i < count;i++) {
            if (s[i].data == NULL || s[i].size != 256 || s[i].id[2] >= JV1_SECTORS) { ok = false;continue; }
            ok = FSSeek(h,(t * JV1_SECTORS + s[i].id[2]) * 256) >= 0 && FSWrite(h,(void *)s[i].data,256) == 256 && ok;
        }
    }
    return ok;
}

static bool _SaveJV3(FDCDISK *d,int32_t h) {
    uint8_t *headers = _Allocate(JV3_HEADER * 2);
    bool ok = headers != NULL;
    if (!ok) return false;
    memset(headers,0xFF,JV3_HEADER * 2);
    for (int i = 0;i < JV3_ENTRIES * 2;i++) headers[(i / JV3_ENTRIES) * JV3_HEADER + (i % JV3_ENTRIES) * 3 + 2] = 0xFC;
    int count = 0,at = JV3_HEADER;
    int32_t second = 0;
    ok = FSSeek(h,JV3_HEADER) >= 0;
    for (int n = 0;n < d->tracks * d->sides && ok;n++) {
        SECTOR s[MOST_SECTORS];
        int ids[MOST_SECTORS];
        const int track = n / d->sides,side = n % d->sides,found = _ReadTrack(d,track,side,s,ids);
        for (int i = 0;i < found && ok;i++) {
            if (s[i].data == NULL) continue;
            if (count == JV3_ENTRIES) { second = at;at += JV3_HEADER;ok = FSWrite(h,headers + JV3_HEADER,JV3_HEADER) == JV3_HEADER; }
            if (count == JV3_ENTRIES * 2) { ok = false;break; }
            const bool isSingle = d->singles[side][track];
            const int size = s[i].id[3] & 3;
            uint8_t *e = headers + (count / JV3_ENTRIES) * JV3_HEADER + (count % JV3_ENTRIES) * 3;
            e[0] = track;e[1] = s[i].id[2];
            e[2] = (isSingle ? (0xFB - s[i].mark) << 5 : JV3_DOUBLE | ((s[i].mark == 0xFB) ? 0 : 0x20)) | (side ? JV3_SIDE : 0) | (s[i].isBad ? JV3_BAD : 0) | (size ^ 1);
            ok = ok && FSWrite(h,(void *)s[i].data,s[i].size) == s[i].size;
            at += s[i].size;count++;
        }
    }
    ok = ok && FSSetSize(h,at) >= 0;
    ok = ok && FSSeek(h,0) >= 0 && FSWrite(h,headers,JV3_HEADER) == JV3_HEADER;
    if (second != 0) ok = ok && FSSeek(h,second) >= 0 && FSWrite(h,headers + JV3_HEADER,JV3_HEADER) == JV3_HEADER;
    free(headers);
    return ok;
}

static bool _SaveDMK(FDCDISK *d,int32_t h,const LAYOUT *l) {
    uint8_t *track = _Allocate(l->length);
    bool ok = track != NULL;
    for (int n = 0;n < d->tracks * d->sides && ok;n++) {
        SECTOR s[MOST_SECTORS];
        int ids[MOST_SECTORS];
        const int t = n / d->sides,side = n % d->sides,size = l->length - DMK_TABLE;
        if (!d->isChanged[side][t]) continue;
        const bool isSingle = d->singles[side][t],isTwice = isSingle && _IsTwice(l->flags);
        const int count = _ReadTrack(d,t,side,s,ids);
        const uint8_t *from = _Track(d,t,side);
        memset(track,0,l->length);
        for (int i = 0;i < count;i++) {
            const int at = (DMK_TABLE + (isTwice ? ids[i] * 2 : ids[i])) | (isSingle ? 0 : 0x8000);
            track[i * 2] = at;track[i * 2 + 1] = at >> 8;
        }
        if (isTwice) for (int i = 0;i < size / 2;i++) track[DMK_TABLE + i * 2] = track[DMK_TABLE + i * 2 + 1] = from[i];
        else {
            const int has = isSingle ? d->trackSize / 2 : d->trackSize;
            memcpy(track + DMK_TABLE,from,(has < size) ? has : size);
        }
        ok = FSSeek(h,DMK_HEADER + n * l->length) >= 0 && FSWrite(h,track,l->length) == l->length;
        if (!isSingle && (l->flags & DMK_ONCE)) ok = false;                         // (There is only room for single.)
    }
    free(track);
    return ok;
}

static void _Save(int drive) {
    FDCDISK *d = &trs.fdc.disk[drive];
    const LAYOUT *l = &layout[drive];
    if (d->data == NULL) return;
    bool isChanged = false;
    for (int i = 0;i < d->tracks * d->sides;i++) isChanged |= d->isChanged[i % d->sides][i / d->sides];
    if (!isChanged) return;
    const int32_t h = STGIsAvailable() ? FSOpenMode(where[drive],FSMODE_READ | FSMODE_WRITE) : -1;
    const bool ok = h >= 0 && ((l->kind == JV1) ? _SaveJV1(d,h) : (l->kind == JV3) ? _SaveJV3(d,h) : _SaveDMK(d,h,l));
    if (h >= 0) FSClose(h);
    if (!ok) LOG("Not everything could be written to %s",where[drive]);
    memset(d->isChanged,0,sizeof(d->isChanged));
}

/**
 * @brief      Make an empty disk's file : a DMK of 80 tracks and two sides, that has to be formatted. (One with 40 fits.)
 */
bool DSKCreate(const char *name) {
    static const uint8_t nothing[NEW_LENGTH];
    const uint8_t header[DMK_HEADER] = { 0,NEW_TRACKS,NEW_LENGTH & 0xFF,NEW_LENGTH >> 8 };
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0 && FSWrite(h,(void *)header,DMK_HEADER) == DMK_HEADER;
    for (int i = 0;i < NEW_TRACKS * 2 && ok;i++) ok = FSWrite(h,(void *)nothing,NEW_LENGTH) == NEW_LENGTH;
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    return ok;
}

// *******************************************************************************************
//
//                                         In the drives
//
// *******************************************************************************************

bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size) {
    FDC *f = &trs.fdc;
    FDCDISK new = { NULL };
    LAYOUT l = { JV1 };
    if (name[0] != '\0') {
        if (size < 256) return false;
        l.kind = _IsDMK(data,size) ? DMK : _IsJV3(data,size) ? JV3 : JV1;
        if (l.kind == JV1 && size % 256 != 0) return false;
        if (!((l.kind == DMK) ? _ReadDMK(&new,data,&l) : (l.kind == JV3) ? _ReadJV3(&new,data,size) : _ReadJV1(&new,data,size))) {
            free(new.data);
            return false;
        }
    }
    _Save(drive);
    if (f->drive == drive && FDCIsBusy(f)) FDCReset(f);                             // (It has a pointer to the old one.)
    free(f->disk[drive].data);
    f->disk[drive] = new;
    layout[drive] = l;
    snprintf(where[drive],sizeof(where[drive]),"%s",name);
    return true;
}

bool DSKInsert(int drive,const char *name) {
    if (name[0] == '\0') return DSKInsertData(drive,"",NULL,0);
    _Save(drive);                                                                   // (It may be the same one.)
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST_DATA) ? _Allocate(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size;
    FSClose(h);
    const bool isIn = ok && DSKInsertData(drive,name,data,size);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) trs.fdc.disk[drive].isProtected = true;
    return isIn;
}

void DSKUpdate(void) {
    static int quiet = 0;
    quiet = FDCIsBusy(&trs.fdc) ? 0 : quiet + 1;
    if (quiet == SAVE_FRAMES) DSKSave();
}
void DSKSave(void) { for (int i = 0;i < TRS_DRIVES;i++) _Save(i); }

/**
 * @brief      A JV1's directory is read by its mark, which isn't the same for the Model I : put it in again.
 */
void DSKReset(void) {
    static bool was1771 = false;
    DSKSave();
    trs.fdc.isDriveKept = trs.fdc.isFM = true;
    FDCReset(&trs.fdc);
    if (was1771 == trs.fdc.is1771) return;
    was1771 = trs.fdc.is1771;
    for (int i = 0;i < TRS_DRIVES;i++) {
        char name[FS_MAXFILENAMESIZE+1];
        strcpy(name,where[i]);
        if (name[0] != '\0' && layout[i].kind == JV1 && !DSKInsert(i,name)) LOG("%s has gone",name);
    }
}
