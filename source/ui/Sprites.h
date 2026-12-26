#pragma once
#include <cstdint>
#include "Theme.h"

namespace ui
{
    enum class SpriteId : uint8_t
    {
        Checkpoint = 0,
        Backup,
        Restore,
        Trash,
        Trophy,
        Kart,
        Driver,
        Star,
        Flag,
        Crown,
        Search,
        Check,
        Lock,
        Count
    };

    // 16x16 pixel-art sprites encoded as readable ASCII rows:
    // '.' = transparent
    // 'W' = crisp white / bright highlight
    // 'S' = silver / light muted
    // 'D' = dark outline / shadow
    // 'G' = gold / yellow
    // 'O' = amber / dark gold
    // 'E' = emerald green
    // 'R' = rose red
    // 'B' = sky blue
    // 'K' = dark slate
    inline const char* const* GetSpriteRows(SpriteId id)
    {
        static const char* const kCheckpoint[16] = {
            "................",
            "..WWWWWWWWWW....",
            "..WSSSKSSSSWW...",
            "..WSSSKSSSSS.W..",
            "..WSSSSSSSSS.W..",
            "..W........W.W..",
            "..W.KKKKKK.W.W..",
            "..W.KKKKKE.W.W..",
            "..W.KKKKEK.W.W..",
            "..W.KEKKEK.W.W..",
            "..W.KKEEK..W.W..",
            "..W.KKKEKK.W.W..",
            "..W.KKKKKK.W.W..",
            "..WWWWWWWWWWWW..",
            "................",
            "................",
        };
        static const char* const kBackup[16] = {
            "................",
            "......WWWW......",
            "......WWWW......",
            "......WWWW......",
            "......WWWW......",
            "...WWWWWWWWWW...",
            "....WWWWWWWW....",
            ".....WWWWWW.....",
            "......WWWW......",
            ".......WW.......",
            "..EE........EE..",
            "..EE........EE..",
            "..EEEEEEEEEEEE..",
            "..EEEEEEEEEEEE..",
            "................",
            "................",
        };
        static const char* const kRestore[16] = {
            "................",
            ".....BBBBBB.....",
            "...BB......BB...",
            "..BB........BB..",
            "..BB...BB....B..",
            "..BB..BBB.......",
            "..BB.BBBBBBB....",
            "..BB..BBB.......",
            "..BB...BB.......",
            "..BB........BB..",
            "...BB......BB...",
            "....BBBBBBBB....",
            "......BBBB......",
            "................",
            "................",
            "................",
        };
        static const char* const kTrash[16] = {
            "................",
            ".....RRRRRR.....",
            "..RRRRRRRRRRRR..",
            "..RRRRRRRRRRRR..",
            "................",
            "...RRRRRRRRRR...",
            "...RR.RR.R.RR...",
            "...RR.RR.R.RR...",
            "...RR.RR.R.RR...",
            "...RR.RR.R.RR...",
            "...RR.RR.R.RR...",
            "...RR.RR.R.RR...",
            "....RRRRRRRR....",
            ".....RRRRRR.....",
            "................",
            "................",
        };
        static const char* const kTrophy[16] = {
            "................",
            "...GGGGGGGGGG...",
            ".OOGGGGGGGGGGOO.",
            ".O.GGGGWWGGGG.O.",
            ".O.GGGGWWGGGG.O.",
            ".OOGGGGGGGGGGOO.",
            "..O.GGGGGGGG.O..",
            "....GGGGGGGG....",
            ".....OGGGGO.....",
            "......GGGG......",
            "......GGGG......",
            ".....GGGGGG.....",
            "....OOOOOOOO....",
            "...GGGGGGGGGG...",
            "................",
            "................",
        };
        static const char* const kKart[16] = {
            "................",
            "................",
            "......RRRR......",
            ".....RRRRRR.....",
            "....RRRWWWRR....",
            "..RRRRRRRRRRR...",
            ".RRRRRRRRRRRRR..",
            ".RRRRRWWWWWRRRR.",
            ".RKKRRRRRRRRKKR.",
            ".KKKKRRRRRRKKKK.",
            ".KSSKRRRRRRKSSK.",
            ".KKKK......KKKK.",
            "..KK........KK..",
            "................",
            "................",
            "................",
        };
        static const char* const kDriver[16] = {
            "................",
            ".....BBBBBB.....",
            "...BBBBBBBBBB...",
            "..BBBBWWWWBBBB..",
            "..BBBWWWWWWBBB..",
            "..BBBBBBBBBBBB..",
            "..BBSSSSSSSSBB..",
            "..B.SSKSSKSS.B..",
            "...SSSSSSSSSS...",
            "....SSSSSSSS....",
            "...BBBBBBBBBB...",
            "..BBBBWWWWBBBB..",
            "..BBBBBBBBBBBB..",
            "................",
            "................",
            "................",
        };
        static const char* const kStar[16] = {
            "................",
            ".......GG.......",
            "......GGGG......",
            "......GGGG......",
            ".GGGGGGGGGGGGGG.",
            "..GGGGWWWWGGGG..",
            "...GGGGWWGGGG...",
            "....GGGGGGGG....",
            "....GGGGGGGG....",
            "...GGGGGGGGGG...",
            "...GGGG..GGGG...",
            "..GGGG....GGGG..",
            "..GG........GG..",
            "................",
            "................",
            "................",
        };
        static const char* const kFlag[16] = {
            "................",
            "..SS.WWKKWWKK...",
            "..SS.WWKKWWKK...",
            "..SS.KKWWKKWW...",
            "..SS.KKWWKKWW...",
            "..SS.WWKKWWKK...",
            "..SS.WWKKWWKK...",
            "..SS.KKWWKKWW...",
            "..SS.KKWWKKWW...",
            "..SS............",
            "..SS............",
            "..SS............",
            "..SS............",
            ".SSSS...........",
            "................",
            "................",
        };
        static const char* const kCrown[16] = {
            "................",
            "................",
            ".......GG.......",
            "..GG..GGGG..GG..",
            "..GG..GGGG..GG..",
            "..GGG.GGGG.GGG..",
            "..GGGGGGGGGGGG..",
            "..GGGRGGGGGRGG..",
            "..GGGGGBBGGGGG..",
            "..GGGGGGGGGGGG..",
            "..OOOOOOOOOOOO..",
            "..GGGGGGGGGGGG..",
            "................",
            "................",
            "................",
            "................",
        };
        static const char* const kSearch[16] = {
            "................",
            "....BBBBBB......",
            "..BB......BB....",
            ".BB..WWWW..BB...",
            ".BB.WW.....BB...",
            ".BB........BB...",
            ".BB........BB...",
            "..BB......BB....",
            "....BBBBBBBB....",
            ".........BBBB...",
            "..........BBBB..",
            "...........BBBB.",
            "............BBB.",
            "................",
            "................",
            "................",
        };
        static const char* const kCheck[16] = {
            "................",
            "................",
            "............EE..",
            "...........EEE..",
            "..........EEE...",
            ".........EEE....",
            "..EE....EEE.....",
            "..EEE..EEE......",
            "...EEEEEE.......",
            "....EEEE........",
            ".....EE.........",
            "................",
            "................",
            "................",
            "................",
            "................",
        };
        static const char* const kLock[16] = {
            "................",
            ".....SSSSSS.....",
            "....SS....SS....",
            "....SS....SS....",
            "....SS....SS....",
            "...SSSSSSSSSS...",
            "...SSSSSSSSSS...",
            "...SSSSKKSSSS...",
            "...SSSSKKSSSS...",
            "...SSSSKKSSSS...",
            "...SSSSSSSSSS...",
            "...SSSSSSSSSS...",
            "....SSSSSSSS....",
            "................",
            "................",
            "................",
        };

        switch (id)
        {
            case SpriteId::Checkpoint: return kCheckpoint;
            case SpriteId::Backup:     return kBackup;
            case SpriteId::Restore:    return kRestore;
            case SpriteId::Trash:      return kTrash;
            case SpriteId::Trophy:     return kTrophy;
            case SpriteId::Kart:       return kKart;
            case SpriteId::Driver:     return kDriver;
            case SpriteId::Star:       return kStar;
            case SpriteId::Flag:       return kFlag;
            case SpriteId::Crown:      return kCrown;
            case SpriteId::Search:     return kSearch;
            case SpriteId::Check:      return kCheck;
            case SpriteId::Lock:       return kLock;
            default:                   return kCheckpoint;
        }
    }
}
